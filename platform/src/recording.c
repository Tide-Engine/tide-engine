// A match kept in a file as it runs, and run again from one (tide/recording.h).

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__wasm__)
#define _DEFAULT_SOURCE // Folders under strict C
#endif

#include "tide/recording.h"

#include <stdio.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "tide/migrate.h"

#ifdef _WIN32
// A UTF-8 path as Windows' own calls take it
static wchar_t *wide(const char *path)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
    if (w && MultiByteToWideChar(CP_UTF8, 0, path, -1, w, n) != n) {
        free(w);
        w = NULL;
    }
    return w;
}
#endif

static FILE *open_file(const char *path, const char *mode)
{
#ifdef _WIN32
    wchar_t *w = wide(path), *m = wide(mode);
    FILE *f = w && m ? _wfopen(w, m) : NULL;
    free(w);
    free(m);
    return f;
#else
    return fopen(path, mode);
#endif
}

bool tide_recording_folder(const char *folder)
{
    if (!folder || !folder[0]) return false;
#ifdef _WIN32
    wchar_t *w = wide(folder);
    const DWORD found = w ? GetFileAttributesW(w) : INVALID_FILE_ATTRIBUTES;
    const bool ok = w && (CreateDirectoryW(w, NULL) || (found != INVALID_FILE_ATTRIBUTES && (found & FILE_ATTRIBUTE_DIRECTORY)));
    free(w);
    return ok;
#else
    struct stat s;
    return mkdir(folder, 0777) == 0 || (stat(folder, &s) == 0 && S_ISDIR(s.st_mode));
#endif
}

struct tide_recording_file {
    const tide_game *game;
    const tide_layout *layout;
    uint32_t tick_rate, player;
    char *path;
    FILE *file;
    uint32_t next; // The server's tick whose record comes next
    uint64_t at;   // The hash of the world the file is at: its first, or the one its last record says its tick made
    tide_recording_status status;
};

tide_recording_file *tide_recording_create(const tide_recording_desc *desc)
{
    if (!desc || !desc->game || !desc->path || !desc->path[0]) return NULL;
    tide_recording_file *r = calloc(1, sizeof *r);
    const size_t n = strlen(desc->path) + 1u;
    char *path = malloc(n);
    if (!r || !path) {
        free(r);
        free(path);
        return NULL;
    }
    memcpy(path, desc->path, n);
    r->game = desc->game;
    r->layout = desc->layout;
    r->tick_rate = desc->tick_rate ? desc->tick_rate : desc->game->tick_rate ? desc->game->tick_rate : 60u;
    r->player = desc->player;
    r->path = path;
    return r;
}

static void failed(tide_recording_file *r, const char *what)
{
    if (r->file) fclose(r->file);
    r->file = NULL;
    r->status.recording = false;
    if (r->status.failed) return; // The first is the one to say
    r->status.failed = true;
    snprintf(r->status.why, sizeof r->status.why, "%s", what);
}

void tide_recording_end(tide_recording_file *r)
{
    if (!r || !r->file) return;
    const uint8_t end[4] = {0};
    const bool written = fwrite(end, 1, sizeof end, r->file) == sizeof end;
    const bool closed = fclose(r->file) == 0;
    r->file = NULL;
    r->status.recording = false;
    if (written) r->status.bytes += sizeof end;
    if (!written || !closed) failed(r, "its end couldn't be written (the disk may be full): it replays as one never closed");
}

void tide_recording_destroy(tide_recording_file *r)
{
    if (!r) return;
    tide_recording_end(r);
    free(r->path);
    free(r);
}

// The file of the beginning numbered `number`, from 1: the path itself, then its number before its extension
static void file_path(const tide_recording_file *r, const uint32_t number, char *out, const size_t size)
{
    if (number <= 1u) {
        snprintf(out, size, "%s", r->path);
        return;
    }
    const char *name = r->path, *dot = NULL;
    for (const char *p = r->path; *p; p++) {
        if (*p == '/' || *p == '\\') name = p + 1;
    }
    for (const char *p = name; *p; p++) {
        if (*p == '.' && p != name) dot = p;
    }
    if (!dot) snprintf(out, size, "%s.%u", r->path, (unsigned)number);
    else snprintf(out, size, "%.*s.%u%s", (int)(dot - r->path), r->path, (unsigned)number, dot);
}

void tide_recording_begin(tide_recording_file *r, const void *world, const uint32_t tick)
{
    if (!r || !world) return;
    // The world the file is at already, told again (the session begins its recorder again where one is set while the
    // match runs, and where this machine takes over the match it was recording): its ticks go on in the same file
    const uint64_t hash = r->game->hash_world ? r->game->hash_world(world) : 0u;
    if (r->file && r->game->hash_world && tick == r->next && hash == r->at) return;
    tide_recording_end(r);
    uint32_t layout_size = 0;
    void *layout = r->layout && r->game->pack_world ? tide_layout_pack(r->layout, &layout_size) : NULL;
    tide_writer w = {.grows = true};
    const bool ok = tide_recording_write_head(&w, TIDE_RECORDING_STREAMED, r->game, world, tick, r->tick_rate, r->player,
                                              layout, layout ? layout_size : 0u);
    free(layout);
    char path[sizeof r->status.path];
    file_path(r, r->status.files + 1u, path, sizeof path);
    snprintf(r->status.path, sizeof r->status.path, "%s", path);
    if (!ok) {
        free(w.data);
        failed(r, "the match's first world couldn't be packed (out of memory, or a game that packs none)");
        return;
    }
    r->file = open_file(path, "wb");
    if (!r->file) {
        free(w.data);
        failed(r, "the file couldn't be made (its folder must exist, and take files)");
        return;
    }
    const bool written = fwrite(w.data, 1, w.size, r->file) == w.size && fflush(r->file) == 0;
    const uint32_t head = w.size;
    free(w.data);
    if (!written) {
        failed(r, "the file couldn't be written (the disk may be full)");
        return;
    }
    r->next = tick;
    r->at = hash;
    r->status.files++;
    r->status.bytes += head;
    r->status.start_bytes += head;
    r->status.recording = true;
}

void tide_recording_tick(tide_recording_file *r, const uint32_t tick, const uint8_t *record, const uint32_t size)
{
    if (!r || !r->file || !record || !size) return;
    if (tick != r->next) { // Not the next tick's: nothing after it could be made again from this file
        tide_recording_end(r);
        return;
    }
    const uint8_t n[4] = {(uint8_t)size, (uint8_t)(size >> 8), (uint8_t)(size >> 16), (uint8_t)(size >> 24)};
    // To the system as the tick ends: a host that stops has every tick before the one it was in
    if (fwrite(n, 1, sizeof n, r->file) != sizeof n || fwrite(record, 1, size, r->file) != size || fflush(r->file) != 0) {
        failed(r, "the file couldn't be written (the disk may be full): it has the ticks before");
        return;
    }
    r->next = tick + 1u;
    // What the server's world was after it: a record is its tick, its frame's size, and the frame, which starts with it
    r->at = 0;
    for (uint32_t k = 0; size >= 16u && k < 8u; k++) r->at |= (uint64_t)record[8u + k] << (8u * k);
    r->status.ticks++;
    r->status.bytes += sizeof n + (uint64_t)size;
}

void tide_recording_set_player(tide_recording_file *r, const uint32_t player)
{
    if (r) r->player = player;
}

void tide_recording_set_game(tide_recording_file *r, const tide_game *game, const tide_layout *layout)
{
    if (!r || !game) return;
    tide_recording_end(r);
    r->game = game;
    r->layout = layout;
}

void tide_recording_status_of(const tide_recording_file *r, tide_recording_status *out)
{
    *out = r ? r->status : (tide_recording_status){0};
}

static void recorder_begin(void *user, const void *world, const uint32_t tick)
{
    tide_recording_begin(user, world, tick);
}

static void recorder_tick(void *user, const uint32_t tick, const uint8_t *record, const uint32_t size, const void *world)
{
    (void)world;
    tide_recording_tick(user, tick, record, size);
}

tide_session_recorder tide_recording_recorder(tide_recording_file *r)
{
    return (tide_session_recorder){.user = r, .begin = recorder_begin, .tick = recorder_tick};
}

// ---------------------------------------------------------------------------
// Run again

bool tide_recording_replay(const tide_recording_replay_desc *desc, const uint8_t *data, const size_t size,
                           tide_recording_replayed *out)
{
    tide_recording_replayed none;
    if (!out) out = &none;
    *out = (tide_recording_replayed){0};
    if (!desc || !desc->game) {
        snprintf(out->why, sizeof out->why, "there's no game to replay it with");
        return false;
    }
    // Two worlds kept: a tick's and the one it's made from. A consumer that wants more keeps its own
    tide_timeline *t = tide_timeline_load(&(tide_timeline_desc){.game = desc->game, .keep = 2u, .jobs = desc->jobs,
                                                                .layout = desc->layout},
                                          data, size, &out->about, out->why, sizeof out->why);
    if (!t) return false;
    out->loaded = true;
    out->unfinished = out->about.unfinished;
    out->first = tide_timeline_first(t);
    out->last = tide_timeline_last(t);
    for (uint32_t tick = out->first;; tick++) {
        const void *world = tide_timeline_world(t, tick);
        if (!world) break; // One this build can't run: the check says which
        if (tick > out->first) out->replayed++;
        if (desc->world) {
            tide_replayed_tick told = {.tick = tick, .first = out->first, .last = out->last, .tick_rate = out->about.tick_rate,
                                       .player = out->about.player, .world = world};
            told.record = tide_timeline_record(t, tick, &told.size);
            tide_timeline_check_of(t, &out->check);
            told.same = !out->check.differs || out->check.differs > tick;
            if (!desc->world(desc->user, &told)) {
                out->stopped = true;
                break;
            }
        }
        if (tick == out->last) break;
    }
    tide_timeline_check_of(t, &out->check);
    // A recording of another layout has nothing to check its ticks against: it isn't the same, it's unchecked
    out->same = !out->check.differs && !out->check.unreadable && !out->about.other_layout
             && (out->stopped || out->check.checked == out->last);
    tide_timeline_destroy(t);
    return true;
}

uint8_t *tide_recording_read(const char *path, size_t *size, char *why, const size_t why_size)
{
    *size = 0;
    FILE *f = path ? open_file(path, "rb") : NULL;
    if (!f) {
        snprintf(why, why_size, "the file can't be opened");
        return NULL;
    }
    bool ok = fseek(f, 0, SEEK_END) == 0;
    const long end = ok ? ftell(f) : -1;
    ok = end >= 0 && fseek(f, 0, SEEK_SET) == 0;
    uint8_t *bytes = ok ? malloc(end ? (size_t)end : 1u) : NULL;
    ok = bytes && fread(bytes, 1, (size_t)end, f) == (size_t)end;
    fclose(f);
    if (!ok) {
        free(bytes);
        snprintf(why, why_size, "the file can't be read");
        return NULL;
    }
    *size = (size_t)end;
    return bytes;
}

bool tide_recording_replay_file(const tide_recording_replay_desc *desc, const char *path, tide_recording_replayed *out)
{
    tide_recording_replayed none;
    if (!out) out = &none;
    *out = (tide_recording_replayed){0};
    size_t size = 0;
    uint8_t *bytes = tide_recording_read(path, &size, out->why, sizeof out->why);
    if (!bytes) return false;
    const bool loaded = tide_recording_replay(desc, bytes, size, out);
    free(bytes);
    return loaded;
}

void tide_recording_replayed_text(const tide_recording_replayed *p, char *out, const size_t size)
{
    if (!p->loaded) {
        snprintf(out, size, "NOT REPLAYED: %s", p->why[0] ? p->why : "it couldn't be read");
        return;
    }
    const unsigned first = (unsigned)p->first, last = (unsigned)p->last, ticks = (unsigned)p->replayed;
    const char *tail = p->unfinished ? ", never closed (its host stopped, or is still writing it)" : "";
    if (p->check.unreadable && (!p->check.differs || p->check.unreadable <= p->check.differs)) {
        snprintf(out, size, "UNREADABLE at tick %u: this build can't run that tick's record (another input, command or "
                            "player count); %u ticks replayed of %u (%u to %u)%s",
                 (unsigned)p->check.unreadable, ticks, last - first, first, last, tail);
    } else if (p->check.differs) {
        snprintf(out, size, "DIFFERENT at tick %u: the recording's world hash is %016llx, this build's %016llx; %u ticks "
                            "replayed of %u (%u to %u)%s",
                 (unsigned)p->check.differs, (unsigned long long)p->check.expected, (unsigned long long)p->check.got, ticks,
                 last - first, first, last, tail);
    } else if (p->about.other_layout) {
        snprintf(out, size, "UNCHECKED: %u ticks (%u to %u) of a build laid out otherwise, carried over by name, with "
                            "nothing to check them against%s", ticks, first, last, tail);
    } else {
        snprintf(out, size, "SAME: %u ticks (%u to %u)%s%s%s", ticks, first, p->stopped ? first + ticks : last,
                 p->stopped ? ", stopped there" : "",
                 p->about.other_build ? ", recorded by another build of the same layout" : "", tail);
    }
}

// ---------------------------------------------------------------------------
// A player's side

#define SIDE_HEAD 64u  // The magic, version, layout hash, simulation, tick rate, player, devices' size
#define SIDE_FIXED 36u // A frame's bytes before its room, where it says one, and its devices
#define SIDE_SERVER 1u
#define SIDE_OPEN 2u
#define SIDE_ROOM 4u

struct tide_side_file {
    const tide_game *game;
    uint32_t tick_rate;
    char *path;
    FILE *file;
    tide_devices before; // The frame before's, which the next is written as changes from
    char room[64];       // ...and its room
    tide_recording_status status;
};

tide_side_file *tide_side_create(const tide_game *game, const uint32_t tick_rate, const char *path)
{
    if (!game || !path || !path[0]) return NULL;
    tide_side_file *s = calloc(1, sizeof *s);
    const size_t n = strlen(path) + 1u;
    char *copy = malloc(n);
    if (!s || !copy) {
        free(s);
        free(copy);
        return NULL;
    }
    memcpy(copy, path, n);
    s->game = game;
    s->tick_rate = tick_rate ? tick_rate : game->tick_rate ? game->tick_rate : 60u;
    s->path = copy;
    return s;
}

static void side_failed(tide_side_file *s, const char *what)
{
    if (s->file) fclose(s->file);
    s->file = NULL;
    s->status.recording = false;
    if (s->status.failed) return;
    s->status.failed = true;
    snprintf(s->status.why, sizeof s->status.why, "%s", what);
}

void tide_side_end(tide_side_file *s)
{
    if (!s || !s->file) return;
    const uint8_t end[4] = {0};
    const bool written = fwrite(end, 1, sizeof end, s->file) == sizeof end;
    const bool closed = fclose(s->file) == 0;
    s->file = NULL;
    s->status.recording = false;
    if (written) s->status.bytes += sizeof end;
    if (!written || !closed) side_failed(s, "its end couldn't be written (the disk may be full): it reads as one never closed");
}

void tide_side_destroy(tide_side_file *s)
{
    if (!s) return;
    tide_side_end(s);
    free(s->path);
    free(s);
}

void tide_side_status_of(const tide_side_file *s, tide_recording_status *out)
{
    *out = s ? s->status : (tide_recording_status){0};
}

static void side_write_f32(tide_writer *w, const float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    tide_write_u32(w, bits);
}

// The file's head, as the side begins
static bool side_begin(tide_side_file *s, const uint32_t player)
{
    const tide_recording_file named = {.path = s->path};
    char path[sizeof s->status.path];
    file_path(&named, s->status.files + 1u, path, sizeof path);
    snprintf(s->status.path, sizeof s->status.path, "%s", path);
    tide_writer w = {.grows = true};
    tide_write_bytes(&w, "TIDESIDE", 8);
    tide_write_u32(&w, TIDE_SIDE_VERSION);
    tide_write_u64(&w, s->game->hash);
    tide_write_bytes(&w, s->game->simulation, 32);
    tide_write_u32(&w, s->tick_rate);
    tide_write_u32(&w, player);
    tide_write_u32(&w, (uint32_t)sizeof(tide_devices));
    s->file = w.overflow ? NULL : open_file(path, "wb");
    const bool ok = s->file && fwrite(w.data, 1, w.size, s->file) == w.size;
    if (!s->file) side_failed(s, "the file can't be made (its folder isn't there, or can't be written in)");
    else if (!ok) side_failed(s, "its head couldn't be written (the disk may be full)");
    if (ok) {
        s->status.files++;
        s->status.recording = true;
        s->status.bytes += w.size;
        s->status.start_bytes += w.size;
        memset(&s->before, 0, sizeof s->before);
        memset(s->room, 0, sizeof s->room);
    }
    free(w.data);
    return ok;
}

void tide_side_write(tide_side_file *s, const uint32_t player, const tide_side_frame *frame)
{
    if (!s || !frame || s->status.failed) return;
    if (!s->file && !side_begin(s, player)) return;
    // The devices as runs of bytes that stayed and bytes that changed: a frame nothing moved in is a few bytes
    uint8_t bytes[4u + SIDE_FIXED + 1u + sizeof s->room + sizeof(tide_devices) + 4u * (sizeof(tide_devices) / 2u + 2u)];
    tide_writer w = {.data = bytes, .capacity = sizeof bytes};
    tide_write_u32(&w, 0u); // Its size, once known
    tide_write_u32(&w, frame->tick);
    tide_write_u32(&w, frame->verified_tick);
    side_write_f32(&w, frame->seconds);
    side_write_f32(&w, frame->alpha);
    tide_write_u32(&w, frame->ping_ms);
    side_write_f32(&w, frame->screen.x);
    side_write_f32(&w, frame->screen.y);
    side_write_f32(&w, frame->scale);
    char room[sizeof s->room] = {0};
    snprintf(room, sizeof room, "%s", frame->room);
    const bool moved = memcmp(room, s->room, sizeof room) != 0;
    tide_write_u32(&w, (frame->server ? SIDE_SERVER : 0u) | (frame->open ? SIDE_OPEN : 0u) | (moved ? SIDE_ROOM : 0u));
    if (moved) {
        const size_t length = strlen(room);
        tide_write_u8(&w, (uint8_t)length);
        tide_write_bytes(&w, room, (uint32_t)length);
    }
    const uint8_t *now = (const uint8_t *)&frame->devices, *was = (const uint8_t *)&s->before;
    for (size_t at = 0; at < sizeof(tide_devices);) {
        size_t same = at;
        while (same < sizeof(tide_devices) && now[same] == was[same]) same++;
        if (same == sizeof(tide_devices)) break; // Nothing more changed
        // A change goes on over short stretches that stayed: a run's own four bytes cost more than they do
        size_t end = same + 1u, quiet = 0;
        while (end < sizeof(tide_devices) && quiet < 4u) {
            quiet = now[end] == was[end] ? quiet + 1u : 0u;
            end++;
        }
        end -= quiet;
        tide_write_u16(&w, (uint16_t)(same - at));
        tide_write_u16(&w, (uint16_t)(end - same));
        tide_write_bytes(&w, now + same, end - same);
        at = end;
    }
    const uint32_t size = (uint32_t)(w.size - 4u);
    memcpy(bytes, &(uint8_t[4]){(uint8_t)size, (uint8_t)(size >> 8), (uint8_t)(size >> 16), (uint8_t)(size >> 24)}, 4);
    if (w.overflow || fwrite(bytes, 1, w.size, s->file) != w.size || fflush(s->file) != 0) {
        side_failed(s, "a frame couldn't be written (the disk may be full): the file has the frames before it");
        return;
    }
    s->before = frame->devices;
    memcpy(s->room, room, sizeof room);
    s->status.ticks++;
    s->status.bytes += w.size;
}

// What a frame is read over: the frame before's devices and room
typedef struct side_before {
    tide_devices devices;
    char room[64];
} side_before;

struct tide_side {
    uint8_t *data;
    size_t size, at;
    side_before before;
};

static uint32_t side_u32(const uint8_t *at)
{
    return (uint32_t)at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
}

static float side_f32(const uint8_t *at)
{
    const uint32_t bits = side_u32(at);
    float value;
    memcpy(&value, &bits, sizeof value);
    return tide_is_finite_f(value) ? value : 0.0f;
}

// The frame at `*at`, which moves past it, read over `before`'s devices: false at the side's end, or at bytes that
// aren't a whole frame
static bool side_read(const uint8_t *data, const size_t size, size_t *at, side_before *before, tide_side_frame *frame)
{
    if (*at + 4u > size) return false;
    const uint32_t n = side_u32(data + *at);
    if (!n || n < SIDE_FIXED || n > size - *at - 4u) return false;
    const uint8_t *b = data + *at + 4u;
    tide_side_frame f = {.tick = side_u32(b), .verified_tick = side_u32(b + 4), .seconds = side_f32(b + 8),
                         .alpha = side_f32(b + 12), .ping_ms = side_u32(b + 16),
                         .screen = {side_f32(b + 20), side_f32(b + 24)}, .scale = side_f32(b + 28),
                         .devices = before->devices};
    const uint32_t says = side_u32(b + 32);
    f.server = (says & SIDE_SERVER) != 0u;
    f.open = (says & SIDE_OPEN) != 0u;
    memcpy(f.room, before->room, sizeof f.room);
    uint32_t i = SIDE_FIXED;
    if (says & SIDE_ROOM) {
        if (n - i < 1u || b[i] >= sizeof f.room || b[i] > n - i - 1u) return false;
        memset(f.room, 0, sizeof f.room);
        memcpy(f.room, b + i + 1u, b[i]);
        i += 1u + b[i];
    }
    // What a frame's code is given is in range whatever the file says
    if (f.seconds < 0.0f) f.seconds = 0.0f;
    if (f.seconds > 1.0f) f.seconds = 1.0f;
    if (f.alpha < 0.0f) f.alpha = 0.0f;
    if (f.alpha > 1.0f) f.alpha = 1.0f;
    uint8_t *devices = (uint8_t *)&f.devices;
    size_t to = 0;
    while (i < n) {
        if (n - i < 4u) return false;
        const uint32_t same = (uint32_t)b[i] | (uint32_t)b[i + 1u] << 8, changed = (uint32_t)b[i + 2u] | (uint32_t)b[i + 3u] << 8;
        i += 4u;
        if (same > sizeof(tide_devices) - to || changed > sizeof(tide_devices) - to - same || changed > n - i) return false;
        memcpy(devices + to + same, b + i, changed);
        to += same + changed;
        i += changed;
    }
    if (f.devices.keyboard.text.count > TIDE_TEXT_MAX) f.devices.keyboard.text.count = TIDE_TEXT_MAX;
    before->devices = f.devices;
    memcpy(before->room, f.room, sizeof f.room);
    *frame = f;
    *at += 4u + n;
    return true;
}

tide_side *tide_side_load(const tide_game *game, const uint8_t *data, const size_t size, tide_side_about *about, char *why,
                          const size_t why_size)
{
    tide_side_about none;
    if (!about) about = &none;
    *about = (tide_side_about){0};
    if (!game || !data || size < SIDE_HEAD || memcmp(data, "TIDESIDE", 8) != 0) {
        snprintf(why, why_size, "it isn't a player's side of a match");
        return NULL;
    }
    if (side_u32(data + 8) != TIDE_SIDE_VERSION) {
        snprintf(why, why_size, "it's version %u of a side, and this build reads version %u", (unsigned)side_u32(data + 8),
                 (unsigned)TIDE_SIDE_VERSION);
        return NULL;
    }
    uint64_t hash = 0;
    for (uint32_t k = 0; k < 8u; k++) hash |= (uint64_t)data[12u + k] << (8u * k);
    if (hash != game->hash || side_u32(data + 60) != sizeof(tide_devices)) {
        snprintf(why, why_size, "it's of a build whose data or devices are laid out otherwise");
        return NULL;
    }
    tide_side *s = calloc(1, sizeof *s);
    uint8_t *copy = malloc(size);
    if (!s || !copy) {
        free(s);
        free(copy);
        snprintf(why, why_size, "there wasn't enough memory");
        return NULL;
    }
    memcpy(copy, data, size);
    s->data = copy;
    s->size = size;
    s->at = SIDE_HEAD;
    about->other_build = memcmp(data + 20, game->simulation, 32) != 0;
    about->tick_rate = side_u32(data + 52);
    about->player = side_u32(data + 56);
    // Its frames counted, to where they end
    size_t at = SIDE_HEAD;
    side_before before = {0};
    for (tide_side_frame f; side_read(copy, size, &at, &before, &f); about->frames++) {
        if (!about->frames) about->first = f.tick;
        about->last = f.tick;
    }
    about->unfinished = !(at + 4u == size && side_u32(copy + at) == 0u);
    return s;
}

bool tide_side_next(tide_side *s, tide_side_frame *frame)
{
    return s && side_read(s->data, s->size, &s->at, &s->before, frame);
}

void tide_side_free(tide_side *s)
{
    if (!s) return;
    free(s->data);
    free(s);
}
