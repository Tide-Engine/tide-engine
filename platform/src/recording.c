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

bool tide_recording_replay_file(const tide_recording_replay_desc *desc, const char *path, tide_recording_replayed *out)
{
    tide_recording_replayed none;
    if (!out) out = &none;
    *out = (tide_recording_replayed){0};
    FILE *f = path ? open_file(path, "rb") : NULL;
    if (!f) {
        snprintf(out->why, sizeof out->why, "the file can't be opened");
        return false;
    }
    bool ok = fseek(f, 0, SEEK_END) == 0;
    const long size = ok ? ftell(f) : -1;
    ok = size >= 0 && fseek(f, 0, SEEK_SET) == 0;
    uint8_t *bytes = ok ? malloc(size ? (size_t)size : 1u) : NULL;
    ok = bytes && fread(bytes, 1, (size_t)size, f) == (size_t)size;
    fclose(f);
    if (!ok) {
        free(bytes);
        snprintf(out->why, sizeof out->why, "the file can't be read");
        return false;
    }
    const bool loaded = tide_recording_replay(desc, bytes, (size_t)size, out);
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
