// Tide inside another program's frame loop (tide/embed.h): the standard
// host's loop (tide/host.h), called once a frame, with what that program's
// window read standing in for a window of Tide's own (embedded.h).

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__wasm__)
#define _DEFAULT_SOURCE // dlopen and readdir under strict C
#endif

#include "tide/embed.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#include "tide/debug.h"
#include "tide/embed_game.h"
#include "tide/host.h"
#include "tide/migrate.h"
#include "tide/timeline.h"
#include "audio_in.h"
#include "audio_out.h"
#include "embedded.h"
#include "gpu.h"
#include "mixer.h"

#if !defined(__wasm__)
// Loading the game's libraries as tide run's host does, on this host's state
#include "reload_library.inc"
#if !defined(_WIN32)
#include <dirent.h>
#endif
#endif

struct tide_embed {
    int unused;
};

static tide_embed the_embed;
static bool running;
#if !defined(__wasm__)
static bool from_library; // The game is the libraries tide builds in a folder, swapped in as they come
#endif
static tide_packet packet;
// What the other program reads (tide_embed_view_want), which is all the packet carries: kept here, where a game's
// taps read it between two packets, with the layout of the build its types are numbered by. Types past its room are
// all read.
#define WANTED_WORDS 1024u
static uint64_t wanted_bits[WANTED_WORDS];
static uint32_t wanted_types; // 0: everything
static uint64_t wanted_hash;
// ...and which of this machine's local entities it shows (tide_embed_view_want's `local`), by the same types
static uint64_t shown_local_bits[WANTED_WORDS];
static bool shown_local_said;
// ...and those that are a local prefab's root, by the prefab's number (tide_embed_view_want's `prefabs`)
static uint64_t shown_prefab_bits[WANTED_WORDS];
static uint32_t shown_prefab_count;
// Whether the last packet was written of time travel's local state (travel.local) rather than the game's own: the
// local entities it carries are that state's, whose writes go there alone
static bool packet_of_travel;
// How the last frame's packet was written, for tide_embed_view_again: none once its worlds may have gone
typedef enum view_kind { VIEW_NONE, VIEW_MATCH, VIEW_MATCH_UNBLENDED, VIEW_SHOWN, VIEW_REPLAYED } view_kind;
static view_kind last_view;
static uint32_t last_view_tick;
// The draw packet (tide_embed_draw), made when it's asked for, from the frame's draw list
static uint8_t *drawn;
static size_t drawn_capacity;
static char *schema;
static uint32_t schema_size;
static const tide_host_game *schema_of; // The build `schema` describes

// Time travel (tide/embed.h): the match's ticks kept and recorded, and what the frames show of them
static struct {
    float keep_seconds;          // 0: nothing kept
    tide_timeline *live;         // The match's ticks...
    const tide_session *recorded; // ...recorded from this session...
    const tide_game *game;       // ...run by this build
    bool paused;
    uint32_t shown;              // Paused: the tick shown (UINT32_MAX: the latest, whichever it is)
    bool step;                   // Paused at the latest: the match runs a tick at the next frame
    tide_timeline *replay;       // A recording shown...
    tide_timeline_about about;
    uint32_t replay_shown;       // ...its tick shown
    bool playing;                // ...going on at the tick rate
    double played;               // ...seconds into its next tick
    void *local;                 // The local state of frames that show another tick than the latest
    void *start;                 // ...and of its requests, which go nowhere
    const tide_timeline *heard_of; // ...which heard the ticks of this (the match's, or a recording's)...
    uint32_t heard_tick;         // ...up to this one
    tide_event_log events;       // ...and hears these at its next frame: what the ticks it came past sent
    uint8_t *saved;              // The last recording given out
    char refused[TIDE_EMBED_TRAVEL_TEXT];
} travel;

static void drop_travel_local(void);
static void forget_givens(void);
static void drop_live(void);
static void drop_replay(void);
#if !defined(__wasm__)
static void travel_reload(const tide_host_game *old, const tide_host_game *next);
#endif

uint32_t tide_embed_abi(void)
{
    return TIDE_EMBED_ABI;
}

// What the game and the host said, for the other program to show (tide_embed_log): each thing as it's said, on
// whichever thread says it (a system on a tick thread logs), kept until asked for. The process's, as stderr is:
// what's said while no embed could be made is asked for with none. A web program keeps none: its page's console
// has what it says.
#if !defined(__wasm__)
#define SAID_MOST (256u * 1024u) // More than that between two askings is left out, with a record saying so

static struct {
    atomic_flag busy;
    uint8_t *records; // Since the last asking: each a kind and a length (uint32_t each), then its text, to 4 bytes
    uint32_t size, capacity;
    bool over;       // Something was left out
    uint8_t *given;  // What the last asking gave, kept for the other program to read
} said = {.busy = ATOMIC_FLAG_INIT};

// Adds a record, with `said` held. False where there's no room for it.
static bool said_add(const uint32_t kind, const char *text, const size_t length)
{
    const size_t need = 8u + ((length + 3u) & ~(size_t)3u);
    if (length > SAID_MOST || said.size + need > SAID_MOST) return false;
    if (said.size + need > said.capacity) {
        uint32_t capacity = said.capacity ? said.capacity * 2u : 4096u;
        while (capacity < said.size + need) capacity *= 2u;
        uint8_t *grown = realloc(said.records, capacity);
        if (!grown) return false;
        said.records = grown;
        said.capacity = capacity;
    }
    const uint32_t head[2] = {kind, (uint32_t)length};
    memcpy(said.records + said.size, head, sizeof head);
    memset(said.records + said.size + 8u, 0, need - 8u);
    memcpy(said.records + said.size + 8u, text, length);
    said.size += (uint32_t)need;
    return true;
}

static void say(const uint32_t kind, const char *text)
{
    const size_t length = strlen(text);
    while (atomic_flag_test_and_set_explicit(&said.busy, memory_order_acquire)) {
    }
    if (!said_add(kind, text, length)) said.over = true;
    atomic_flag_clear_explicit(&said.busy, memory_order_release);
}

// The game's Debug.Log (tide_debug_log_to, of the host's engine copy and each library's)
static void heard_log(const char *text)
{
    say(TIDE_EMBED_LOG_GAME, text);
}

// Something of the host's that went wrong: a library that didn't load, an argument left out
static void heard_problem(const char *text)
{
    say(TIDE_EMBED_LOG_PROBLEM, text);
}

#endif

static void problem(const char *format, ...) __attribute__((format(printf, 1, 2)));

static void problem(const char *format, ...)
{
    char line[4608];
    va_list values;
    va_start(values, format);
    vsnprintf(line, sizeof line, format, values);
    va_end(values);
    fprintf(stderr, "%s\n", line);
#if !defined(__wasm__)
    heard_problem(line);
#endif
}

const uint8_t *tide_embed_log(tide_embed *e, uint32_t *size)
{
    (void)e; // The process's: asked with or without an embed
    if (size) *size = 0;
#if defined(__wasm__)
    return NULL;
#else
    while (atomic_flag_test_and_set_explicit(&said.busy, memory_order_acquire)) {
    }
    if (said.over) {
        // Room for this one is kept: SAID_MOST is of what's said, and the buffer's own limit is beyond it
        static const char left_out[] = "tide: more was said than is kept between two frames: the rest was left out";
        const uint32_t most = said.size + 8u + (uint32_t)sizeof left_out + 4u;
        uint8_t *grown = said.capacity < most ? realloc(said.records, most) : said.records;
        if (grown) {
            said.records = grown;
            if (said.capacity < most) said.capacity = most;
            const uint32_t head[2] = {TIDE_EMBED_LOG_PROBLEM, (uint32_t)(sizeof left_out - 1)};
            const uint32_t padded = ((uint32_t)sizeof left_out - 1u + 3u) & ~3u;
            memcpy(said.records + said.size, head, sizeof head);
            memset(said.records + said.size + 8u, 0, padded);
            memcpy(said.records + said.size + 8u, left_out, sizeof left_out - 1);
            said.size += 8u + padded;
        }
    }
    uint8_t *records = said.records;
    const uint32_t length = said.size;
    said.records = NULL;
    said.size = said.capacity = 0;
    said.over = false;
    atomic_flag_clear_explicit(&said.busy, memory_order_release);
    free(said.given); // Only the thread that asks touches it
    said.given = NULL;
    if (!length) {
        free(records);
        return NULL;
    }
    said.given = records;
    if (size) *size = length;
    return records;
#endif
}

void tide_embed_made_by(const char *made_by)
{
#if !defined(__wasm__)
    library_made_by = made_by;
#else
    (void)made_by; // A page's program is linked with its game: nothing is loaded
#endif
}

// --seed <n>, --data-dir <folder>, --stats, and a sharded game's --shards <n>
// and --shard-width <w> from `desc`'s command line, as tide/run.h and tide run
// read them, but a bad one is left out with a line saying so: the program Tide
// is inside of goes on.
static void embed_options(const tide_embed_desc *desc)
{
    for (int i = 1; i < desc->argc; i++) {
        const char *arg = desc->argv[i];
        if (strcmp(arg, "--stats") == 0) { // The stats' drawer, open, as `tide run --stats` shows it
            tide_run_settings.stats = true;
            tide_run_drawer.open = true;
            continue;
        }
        if (i + 1 >= desc->argc) continue;
        const char *value = desc->argv[i + 1];
        if (strcmp(arg, "--seed") == 0) {
            char *end = NULL;
            const unsigned long seed = strtoul(value, &end, 10);
            if (end != value && !*end && value[0] >= '0' && value[0] <= '9' && seed <= 2147483647ul) {
                tide_run_seed = (uint32_t)seed;
                tide_run_seeded = true;
            } else {
                problem("tide: --seed takes a whole number from 0 to 2147483647, not '%s': left out", value);
            }
            i++;
        } else if (strcmp(arg, "--data-dir") == 0) {
            if (value[0] && value[0] != '-') tide_run_data_directory = value;
            else problem("tide: --data-dir takes a nonempty save directory, not '%s': left out", value);
            i++;
        } else if (strcmp(arg, "--shards") == 0 || strcmp(arg, "--shard-width") == 0) {
            const bool count = strcmp(arg, "--shards") == 0;
            char *end = NULL;
            const double number = strtod(value, &end);
            if (!tide_run_game->game->shards) {
                problem("tide: %s is for a sharded game: one with 'settings { shards = true; }': left out", arg);
            } else if (end == value || *end || !(count ? number >= 1.0 && number <= 256.0 && number == (double)(uint32_t)number
                                                      : number >= 1e-3 && number <= 1e12)) {
                if (count) problem("tide: --shards takes a whole number from 1 to 256, not '%s': left out", value);
                else problem("tide: --shard-width takes a width in world units, not '%s': left out", value);
            } else if (count) {
                tide_run_shards = (uint32_t)number;
            } else {
                tide_run_shard_width = number;
            }
            i++;
        }
    }
}

#if !defined(__wasm__)
// The highest n of a file `<prefix><n><suffix>` in `dir`, or 0 for none.
static uint32_t newest(const char *dir, const char *prefix, const char *suffix)
{
    uint32_t most = 0;
    const size_t prefix_size = strlen(prefix), suffix_size = strlen(suffix);
#ifdef _WIN32
    char pattern[4096];
    snprintf(pattern, sizeof pattern, "%s/%s*", dir, prefix);
    WIN32_FIND_DATAA found;
    const HANDLE find = FindFirstFileA(pattern, &found);
    if (find == INVALID_HANDLE_VALUE) return 0;
    do {
        const char *name = found.cFileName;
#else
    DIR *d = opendir(dir);
    if (!d) return 0;
    for (const struct dirent *entry; (entry = readdir(d)) != NULL;) {
        const char *name = entry->d_name;
#endif
        const size_t size = strlen(name);
        if (size <= prefix_size + suffix_size || strncmp(name, prefix, prefix_size) != 0
            || strcmp(name + size - suffix_size, suffix) != 0) continue;
        uint64_t n = 0;
        size_t i = prefix_size;
        for (; i < size - suffix_size && name[i] >= '0' && name[i] <= '9' && n <= UINT32_MAX; i++) n = n * 10u + (uint64_t)(name[i] - '0');
        if (i == size - suffix_size && n > most && n <= UINT32_MAX) most = (uint32_t)n;
#ifdef _WIN32
    } while (FindNextFileA(find, &found));
    FindClose(find);
#else
    }
    closedir(d);
#endif
    return most;
}

// The newest build tide made in `dir`, as reload.c loads one, with its pack: NULL after saying why.
static const tide_host_game *open_library(const char *dir)
{
    const uint32_t build = newest(dir, "game-", LIBRARY_SUFFIX);
    if (!build) {
        problem("tide: no build of the game in %s yet: tide unity makes them", dir);
        return NULL;
    }
    const size_t size = strlen(dir) + 1;
    char *kept = tide_alloc(size);
    memcpy(kept, dir, size);
    reload.dir = kept;
    reload.running = reload.loaded = build;
    const tide_host_game *game = load(build, &reload.library, true);
    if (!game) return NULL;
    const uint32_t pack = newest(dir, "pack-", "");
    reload.pack = pack ? pack - 1u : 0u; // check_pack loads the newest from here on
    return game;
}
#endif

tide_embed *tide_embed_create(const tide_embed_desc *desc)
{
    if (running || !desc || (!desc->game && !desc->library_dir)) return NULL;
    const tide_host_game *game = desc->game;
#if !defined(__wasm__)
    // What's logged from here on is the other program's to show: the host's engine copy's, and each game's. (A
    // page's console has it already, so a web program keeps none.)
    tide_debug_log_to(heard_log);
    if (game && game->debug_log_to) game->debug_log_to(heard_log);
    library_heard = heard_log;
    library_problem = heard_problem;
    from_library = false;
    tide_run_embedded = true; // Before loading: a library that won't load leaves the program going
    if (!game) {
        game = open_library(desc->library_dir);
        from_library = game != NULL;
    }
#endif
    if (!game) {
        tide_run_embedded = false;
        return NULL;
    }
    running = true;
    tide_run_game = game;
#if !defined(__wasm__)
    reload_before = travel_reload;
#endif
    tide_run_embedded = true;
    tide_platform_set_relay(desc->relay);
    tide_platform_embed_frame(NULL, tide_f2(960.0f, 540.0f), 1.0f); // A screen until the first frame says one
    // The host's own parsing ends the program at a flag that's wrong: it gets none of them
    tide_run_configure(&(tide_run_desc){.tick_rate = desc->tick_rate, .game_name = desc->game_name});
    tide_run_settings.argc = desc->argc; // What tide_run_arguments reads: --host, --join and --connect
    tide_run_settings.argv = desc->argv;
    embed_options(desc);
    if (desc->pack && desc->pack_size) {
        uint8_t *pack = tide_alloc(desc->pack_size);
        memcpy(pack, desc->pack, desc->pack_size);
        tide_run_assets_from(pack, desc->pack_size);
    }
#if !defined(__wasm__)
    if (from_library) check_pack(false); // The pack tide wrote with the build, where the game has assets
#endif
    tide_run_begin();
    return &the_embed;
}

void tide_embed_destroy(tide_embed *e)
{
    if (e != &the_embed || !running) return;
    // What time travel kept, with the code of the build that made it
    drop_travel_local();
    forget_givens();
    drop_live();
    drop_replay();
    free(travel.saved);
    memset(&travel, 0, sizeof travel);
    wanted_types = 0u; // The next game's types are its own
    shown_local_said = false;
    shown_prefab_count = 0u;
    last_view = VIEW_NONE;
    packet_of_travel = false;
    tide_platform_audio_forget(); // The clips its voices play go with the game
    // ...and what's left of its last block, and of what its microphone heard, with it: the next game starts quiet.
    // The other program's audio thread said it's done (tide_embed_audio's NULL), as it must have
    tide_mixer_flush();
    tide_audio_out_reset();
    tide_audio_in_reset();
    if (tide_run_game) {
        tide_run_end();
        if (tide_run_game->unload) tide_run_game->unload();
    }
#if !defined(__wasm__)
    if (from_library && reload.library) {
        library_close(reload.library);
        char path[4096];
        loaded_path(reload.loaded, path, sizeof path);
        remove(path);
    }
    if (from_library) {
        free((char *)(uintptr_t)reload.dir);
        memset(&reload, 0, sizeof reload);
    }
#endif
    free(tide_run_pack);
    tide_run_pack = NULL;
    tide_run_pack_size = 0;
    tide_run_game = NULL;
    tide_packet_free(&packet);
    free(drawn);
    drawn = NULL;
    drawn_capacity = 0;
    tide_gpu_record_close(); // The renderer's objects with it: the next embed's start over
    free(schema);
    schema = NULL;
    schema_of = NULL;
    tide_platform_set_relay(NULL);
    tide_run_embedded = false;
    running = false;
}

// The packet about to be written carries what's read, where that was said of the build running
static void packet_wanted(const bool again)
{
    const bool said = wanted_types && tide_run_game && tide_run_game->game->hash == wanted_hash;
    packet.wanted = said ? wanted_bits : NULL;
    packet.wanted_types = said ? wanted_types : 0u;
    packet.shown_local = said && shown_local_said ? shown_local_bits : NULL;
    packet.shown_local_types = said && shown_local_said ? wanted_types : 0u;
    packet.shown_local_prefabs = said && shown_prefab_count ? shown_prefab_bits : NULL;
    packet.shown_local_prefab_count = said ? shown_prefab_count : 0u;
    packet.again = again;
}

// The frame's view packet, from the worlds the frame's views drew; `again` for the last frame's, written again.
static void write_view(const bool unblended, const bool again)
{
    const tide_embed_game *embed = tide_run_game ? tide_run_game->embed : NULL;
    last_view = unblended ? VIEW_MATCH_UNBLENDED : VIEW_MATCH;
    packet_of_travel = false;
    packet_wanted(again);
    if (!embed || !embed->view) {
        tide_packet_begin(&packet);
        tide_packet_end(&packet, tide_run_game ? tide_run_game->game->hash : 0, false, 0, 0, 1.0f, 0);
        return;
    }
    tide_view_worlds view = tide_session_view(tide_run_session);
    if (unblended) {
        view.previous = NULL;
        view.alpha = 1.0f;
    }
    const tide_session_status status = tide_session_status_of(tide_run_session);
    if (tide_run_game->frame_shards) { // A sharded match's other shards this machine follows: in the packet too
        tide_view_worlds more[TIDE_SESSION_VIEWS];
        uint32_t shards[TIDE_SESSION_VIEWS];
        const uint32_t n = tide_session_views(tide_run_session, more, shards, TIDE_SESSION_VIEWS);
        tide_run_game->frame_shards(more, n < TIDE_SESSION_VIEWS ? n : TIDE_SESSION_VIEWS);
    }
    embed->view(view.current, view.previous, view.alpha, tide_run_local, status.client.verified_tick, &packet);
}

// ---------------------------------------------------------------------------
// Time travel

static uint32_t travel_rate(void)
{
    if (tide_run_settings.tick_rate > 0) return (uint32_t)tide_run_settings.tick_rate;
    return tide_run_game && tide_run_game->game->tick_rate ? tide_run_game->game->tick_rate : 60u;
}

static uint32_t travel_keep_ticks(void)
{
    const double ticks = (double)travel.keep_seconds * (double)travel_rate() + 0.5;
    return ticks < 2.0 ? 2u : ticks > 1e6 ? 1000000u : (uint32_t)ticks;
}

// What the other program gave the game's local fields (tide_embed_local_texture, _object), kept while time travel
// keeps anything: frames that show another tick run on a local state of their own (show_frame), which is given the
// same as it's made and as more is given, so a tick shown again draws with the other program's images and meshes
// as the match's own frames do. By field and entity, the latest of each; of the build that's running (another
// layout's fields are elsewhere, and the other program gives them again).
typedef struct embed_given {
    uint32_t type, offset, size;
    uint64_t birth, lineage;
    uint8_t value[sizeof(tide_texture_ref)];
} embed_given;
enum { EMBED_GIVEN_MOST = 16384 }; // Past this many the oldest goes: a debugger's memory, not a game's

static embed_given *givens;
static uint32_t given_count, given_capacity, given_next;
static uint64_t givens_of; // The layout's hash they're of

static void forget_givens(void)
{
    free(givens);
    givens = NULL;
    given_count = given_capacity = given_next = 0;
}

static void give_again(void *local)
{
    const tide_embed_game *embed = tide_run_game ? tide_run_game->embed : NULL;
    if (!embed || !embed->set_local || givens_of != tide_run_game->game->hash) return;
    for (uint32_t i = 0; i < given_count; i++) {
        const embed_given *g = &givens[i];
        embed->set_local(local, (int32_t)g->type, g->offset, g->birth, g->lineage, g->value, g->size);
    }
}

static void remember_given(const uint32_t type, const uint32_t offset, const uint64_t birth, const uint64_t lineage,
                           const void *value, const uint32_t size);

// The local state of frames showing another tick, let go with the code of the build that made it
static void drop_travel_local(void)
{
    last_view = VIEW_NONE; // What the last packet was written from may go with it: not written again
    if (travel.local && tide_run_game) tide_run_game->local_free(travel.local);
    free(travel.local);
    free(travel.start);
    travel.local = travel.start = NULL;
    travel.heard_of = NULL;
    tide_event_log_free(&travel.events);
}

static void drop_live(void)
{
    last_view = VIEW_NONE;
    if (travel.live && tide_run_session && travel.recorded == tide_run_session) tide_session_record(tide_run_session, NULL);
    tide_timeline_destroy(travel.live);
    travel.live = NULL;
    travel.recorded = NULL;
    travel.game = NULL;
    travel.paused = travel.step = false;
}

static void drop_replay(void)
{
    last_view = VIEW_NONE;
    tide_timeline_destroy(travel.replay);
    travel.replay = NULL;
    travel.playing = false;
}

// Why the match can't pause now; "" when it can. `recorded`: and it must have been recorded
static const char *travel_why(const bool recorded)
{
    if (!tide_run_session || !tide_run_game) return "there's no match";
    const tide_session_status status = tide_session_status_of(tide_run_session);
    if (!status.server && status.client.state != TIDE_SESSION_CONNECTED) {
        return status.client.state == TIDE_SESSION_OFFLINE ? "this machine is in no match" : "this machine isn't in the match yet";
    }
    if (travel.keep_seconds <= 0.0f) return "time travel is off";
    if (recorded && !tide_timeline_started(travel.live)) {
        return status.server && !tide_run_game->game->shards ? "the match hasn't started"
                                                             : "none of the match's ticks is confirmed here yet";
    }
    return "";
}

static bool travel_background(void);

// A match another machine runs, followed (tide_session_recorder.verified): each tick this machine has had confirmed
// is kept, but while the frames hold a tick of it (or show a recording): the ticks they can show stay as they were at
// the pause, and it's followed again, from its latest, as they go on
static void travel_verified(void *user, const uint32_t tick, const void *world, const tide_event_log *heard)
{
    if (!travel.paused || !travel_background()) tide_timeline_follow(user, tick, world, heard);
}

// ...and a sharded match's other worlds beside it (tide_session_recorder.beside), held alike. A sharded match this
// machine runs with nobody else in it really pauses, so it's followed through a pause: its steps are kept as they're
// confirmed
static void travel_beside(void *user, const uint32_t tick, const uint32_t count, const void *const *worlds,
                          const uint32_t *shards)
{
    if (!travel.paused || !travel_background()) tide_timeline_follow_beside(user, tick, count, worlds, shards);
}

#if !defined(__wasm__)
// A build of the same layout keeps what was kept, which it shows and frees from now on; another, or a full
// reload, starts it over. Before the old build's code goes (reload_library.inc's reload_before).
static void travel_reload(const tide_host_game *old, const tide_host_game *next)
{
    drop_travel_local();
    if (next && next->game->hash == old->game->hash && next->local_size == old->local_size) {
        tide_timeline_set_game(travel.live, next->game);
        tide_timeline_set_game(travel.replay, next->game);
        tide_timeline_set_layout(travel.live, next->layout); // The old build's description goes with its code
        tide_timeline_set_layout(travel.replay, next->layout);
        if (travel.live) travel.game = next->game;
        return;
    }
    const bool paused = travel.paused;
    drop_live();
    drop_replay();
    travel.paused = paused; // ...at the latest tick of the match as it goes on
    travel.shown = UINT32_MAX;
}
#endif

// The match recorded, as time travel is on and there's one this machine runs; and a pause that can't last ends
static void travel_follow(void)
{
    const bool wanted = travel.keep_seconds > 0.0f && tide_run_session && tide_run_game;
    if (!wanted || (travel.live && (travel.recorded != tide_run_session || travel.game != tide_run_game->game))) {
        const bool paused = travel.paused;
        drop_live();
        travel.paused = paused && wanted;
    }
    if (wanted && !travel.live) {
        travel.live = tide_timeline_create(&(tide_timeline_desc){
            .game = tide_run_game->game, .keep = travel_keep_ticks(), .jobs = tide_run_jobs(),
            .layout = tide_run_game->layout});
        if (!travel.live) return;
        travel.recorded = tide_run_session;
        travel.game = tide_run_game->game;
        tide_session_recorder recorder = tide_timeline_recorder(travel.live);
        recorder.verified = travel_verified;
        recorder.beside = travel_beside;
        tide_session_record(tide_run_session, &recorder);
    }
    // A match kept the other way than it is now (this machine took over one it followed, say): it starts over with
    // what the session says next. Followed: a sharded match wherever it runs (its player's shards' confirmed worlds),
    // and another machine's in a game that hides state; any other is recorded, another machine's from what it sends
    const bool follows = tide_run_game->game->shards
        || (!tide_session_status_of(tide_run_session).server && tide_run_game->game->client_state);
    if (travel.live && tide_timeline_started(travel.live) && tide_timeline_follows(travel.live) != follows) {
        const bool paused = travel.paused;
        drop_live();
        travel.paused = paused;
        return;
    }
    if (travel.paused && !travel.replay && travel_why(true)[0]) travel.paused = travel.step = false; // It goes on
}

// Ticks a frame comes past at most with each of them heard: a jump further on, like one back, hears the tick it
// lands on alone
#define TRAVEL_HEARD_MOST 64u

// What the frames showing `t`'s ticks hear as they come to show `tick`, for show_frame's local handlers (and the
// packet's EVENTS): what each tick sent that they came past since the one they last showed, in order, as the machine
// that ran the match heard it (each run again: tide_timeline_heard); or, at a tick they didn't come to that way (the
// first one shown, one before it, one far after it), what the tick that made its world sent. A tick shown again
// sends nothing again. Before its world is asked for, which this may make another.
static void travel_gather(tide_timeline *t, const uint32_t tick)
{
    const bool following = travel.local && travel.heard_of == t;
    if (following && travel.heard_tick == tick) return;
    uint32_t from = tick;
    if (following && tick > travel.heard_tick && tick - travel.heard_tick <= TRAVEL_HEARD_MOST) from = travel.heard_tick + 1u;
    if (tide_run_game->events) {
        for (uint32_t at = from; at >= from && at <= tick; at++) tide_timeline_heard(t, at, &travel.events);
    }
    travel.heard_of = t;
    travel.heard_tick = tick;
}

// The world after `tick` ticks of `t` for a frame to show, what it hears of it gathered first
static const void *travel_world(tide_timeline *t, const uint32_t tick)
{
    travel_gather(t, tick);
    return tide_timeline_world(t, tick);
}

// A sharded match's other worlds kept beside the tick shown (travel_gather's timeline), handed to the game as a
// frame's are (tide_session_views): for the frame or the packet that comes next, which lets go of them
static void hand_beside(const uint32_t tick)
{
    if (!tide_run_game->frame_shards) return;
    const void *worlds[TIDE_SESSION_VIEWS];
    uint32_t shards[TIDE_SESSION_VIEWS];
    tide_view_worlds more[TIDE_SESSION_VIEWS];
    const uint32_t n = travel.heard_of ? tide_timeline_beside(travel.heard_of, tick, worlds, shards, TIDE_SESSION_VIEWS) : 0u;
    for (uint32_t i = 0; i < n; i++) {
        more[i] = (tide_view_worlds){.current = worlds[i], .alpha = 1.0f, .verified = worlds[i], .verified_alpha = 1.0f,
                                     .verified_tick = tick};
    }
    tide_run_game->frame_shards(more, n);
}

// A frame showing `world`, the world after `tick` ticks, with `player` this machine's: the views on a local state
// of their own, with no session, as nothing of it may reach the match. Its local handlers hear what travel_gather
// found; `sounds`: and what the frame plays is heard (not beside the match's own frame, whose sound is the frame's).
static void show_frame(const void *world, const uint32_t tick, const uint32_t player, const tide_embed_input *input,
                       const float width, const float height, const float scale, const bool sounds)
{
    const tide_host_game *game = tide_run_game;
    if (!travel.local) {
        travel.local = calloc(1, game->local_size);
        travel.start = calloc(1, game->game->start_size ? game->game->start_size : 1u);
        if (!travel.local || !travel.start) tide_out_of_memory();
        tide_run_bind_io(game, travel.local);
        game->local_init(travel.local);
        give_again(travel.local); // What the other program gave the match's own local fields
    }
    void *local = travel.local;
    tide_platform_embed_frame(input, tide_f2(width, height), scale);
    tide_platform_poll(&tide_run_devices);
    game->frame_time(local, 0.0f);
    const tide_player_id who = player ? tide_player_from_index((int32_t)player - 1) : (tide_player_id){0};
    game->set_session(local, TIDE_SESSION_CONNECTED, who, 0, true, false, "");
    tide_draw_reset(&tide_run_draw);
    tide_draw_screen_size(&tide_run_draw, tide_platform_screen_size());
    tide_run_draw.target_pixels = tide_platform_target_pixels;
    tide_run_draw.target_content = tide_platform_target_content;
    tide_run_draw.screen_scale = tide_platform_screen_scale();
    if (tide_run_view_camera) {
        tide_draw_set_camera_matrices(&tide_run_draw, tide_run_view_camera_transform, tide_run_view_camera_projection);
    }
    tide_audio_reset(&tide_run_audio);
    tide_run_gui.safe_area = tide_platform_safe_area();
    tide_gui_begin(&tide_run_gui, &tide_run_devices, tide_platform_screen_size(), tide_platform_measure_text);
    tide_run_gui.copy = tide_platform_copy;
    tide_run_gui.jobs = tide_platform_jobs();
    // What the ticks it came past sent: its local handlers run first, as a frame's do (tide/host.h)
    if (game->events) game->events(local, &travel.events);
    if (game->audio) game->audio(local, &tide_run_audio);
    const tide_jobs *const loops_before = tide_loops_enter(tide_run_gui.jobs); // As a frame's views have it (tide/host.h)
    hand_beside(tick);
    game->frame(world, NULL, 1.0f, world, NULL, 1.0f, local, &tide_run_draw, &tide_run_gui);
    tide_loops_leave(loops_before);
    tide_gui_end(&tide_run_gui, &tide_run_draw);
    if (sounds) tide_platform_audio(&tide_run_audio);
    // What's pressed, sent or asked for on another tick's picture goes nowhere
    tide_devices_consume(&tide_run_devices);
    if (game->command && game->command_sent) {
        for (uint32_t i = 0; i <= tide_game_command_channels(game->game); i++) {
            const uint32_t channel = tide_run_command_channel(i);
            uint32_t size;
            while (game->command(local, channel, &size)) game->command_sent(local, channel);
        }
    }
    tide_session_request request;
    while (game->take_request(local, &request, travel.start)) {}
    const tide_embed_game *embed = game->embed;
    last_view = travel.replay ? VIEW_REPLAYED : VIEW_SHOWN;
    last_view_tick = tick;
    packet_of_travel = true;
    packet_wanted(false);
    if (embed && embed->view) {
        hand_beside(tick); // In the packet too, as write_view's
        embed->view(world, NULL, 1.0f, local, tick, &packet);
    }
}

// Players of other machines are in the match, or it's another machine's: it never stops for them
static bool travel_background(void)
{
    return tide_run_session
        && (tide_session_remote_players(tide_run_session) > 0u || !tide_session_status_of(tide_run_session).server);
}

// The match's frame, unseen, while the frames show another tick: as if this machine's player let go of everything
static void background_frame(const float dt, const float width, const float height, const float scale)
{
    static const tide_embed_input none;
    tide_platform_embed_frame(&none, tide_f2(width, height), scale);
    tide_run_frame(NULL, dt);
    // What the match's own handlers heard of it is in no packet: the one the frame shows has the tick shown's
    // (the other program's taps keep what they hear until a packet takes it)
    write_view(false, false);
}

static uint32_t own_player(void)
{
    return tide_run_session ? tide_session_status_of(tide_run_session).client.player.id : 0u;
}

// A recording's frame: its ticks made as they come at the tick rate while it plays, the one reached shown
static void replay_frame(const float dt, const tide_embed_input *input, const float width, const float height,
                         const float scale, const bool sounds)
{
    tide_timeline *r = travel.replay;
    const uint32_t last = tide_timeline_last(r);
    if (travel.playing) {
        const uint32_t rate = travel.about.tick_rate ? travel.about.tick_rate : travel_rate();
        travel.played += dt;
        if (travel.played > 0.25) travel.played = 0.25; // A frame that took long doesn't race through the ticks after it
        while (travel.played * rate >= 1.0 && travel.replay_shown < last) {
            travel.played -= 1.0 / rate;
            if (!travel_world(r, travel.replay_shown + 1u)) {
                travel.playing = false;
                break;
            }
            travel.replay_shown++;
        }
        if (travel.replay_shown >= last) travel.playing = false;
    }
    const void *world = travel_world(r, travel.replay_shown);
    if (world) show_frame(world, travel.replay_shown, travel.about.player, input, width, height, scale, sounds);
}

double tide_embed_frame(tide_embed *e, const float seconds, const tide_embed_input *input, const float width, const float height,
                        const float scale)
{
    if (e != &the_embed || !running) return 0.0;
    // The session's clock is the frames' sum: a length that's none (NaN too) adds nothing
    const float dt = seconds >= 0.0f && seconds <= 3600.0f ? seconds : 0.0f;
    last_view = VIEW_NONE;
#if !defined(__wasm__)
    if (from_library) { // A new build, as tide run's host takes one: between two frames, paused or not
        reload.since_check += dt;
        if (reload.since_check >= 0.1f) {
            reload.since_check = 0.0f;
            check();
        }
        take_waiting(); // Every frame: a sharded match can change build only now and then
        if (reload.restart_requested && tide_run_game) {
            check();
            restart();
            reload.restart_requested = false;
        }
    }
#endif
    if (!tide_run_game) return 0.0; // A build that didn't load after a restart: it said why
    travel_follow();
    const bool background = (travel.replay || travel.paused) && travel_background();
    if (background) background_frame(dt, width, height, scale);
    if (travel.replay) {
        replay_frame(dt, input, width, height, scale, !background);
        return 1.0 / travel_rate();
    }
    if (travel.paused) {
        const uint32_t last = tide_timeline_last(travel.live);
        const void *world = travel.shown < last ? travel_world(travel.live, travel.shown) : NULL;
        if (!world && background) world = travel_world(travel.live, travel.shown = last); // Gone: the latest
        if (world) {
            show_frame(world, travel.shown, own_player(), input, width, height, scale, !background);
            return 1.0 / travel_rate();
        }
        // The latest tick, as it is: no time passes for the match but a step's, to just past its next tick
        tide_platform_embed_frame(input, tide_f2(width, height), scale);
        const float step = travel.step ? (float)(tide_session_until_tick(tide_run_session) + 1e-6) : 0.0f;
        // What local code (or the other program) sent while paused goes into the step's tick, not the one after
        if (travel.step) tide_run_send_commands();
        travel.step = false;
        tide_run_unblended = true;
        tide_run_frame(NULL, step);
        tide_run_unblended = false;
        travel.shown = tide_timeline_last(travel.live);
        write_view(true, false);
        return 1.0 / travel_rate();
    }
    tide_platform_embed_frame(input, tide_f2(width, height), scale);
    tide_run_frame(NULL, dt);
#if !defined(__wasm__)
    if (from_library) rejoin(dt);
#endif
    write_view(false, false);
    return tide_session_until_tick(tide_run_session);
}

void tide_embed_travel_of(const tide_embed *e, tide_embed_travel *out)
{
    *out = (tide_embed_travel){0};
    if (e != &the_embed || !running || !tide_run_game) return;
    snprintf(out->why, sizeof out->why, "%s", travel_why(true));
    snprintf(out->refused, sizeof out->refused, "%s", travel.refused);
    out->tick_rate = travel_rate();
    const void *shown = NULL;
    if (travel.replay) {
        tide_timeline *r = travel.replay;
        out->state = TIDE_TRAVEL_REPLAY;
        out->first = tide_timeline_first(r);
        out->kept = tide_timeline_kept(r);
        out->last = tide_timeline_last(r);
        out->shown = travel.replay_shown;
        out->playing = travel.playing;
        out->other_build = travel.about.other_layout ? 2u : travel.about.other_build ? 1u : 0u;
        out->fields_reset = travel.about.fields_reset;
        out->entities_dropped = travel.about.entities_dropped;
        out->tasks_dropped = travel.about.tasks_dropped;
        if (travel.about.tick_rate) out->tick_rate = travel.about.tick_rate;
        tide_timeline_check check;
        tide_timeline_check_of(r, &check);
        out->checked = check.checked;
        out->differs = check.differs;
        out->unreadable = check.unreadable;
        out->expected = check.expected;
        out->got = check.got;
        shown = tide_timeline_world(r, travel.replay_shown);
    } else if (travel.live && tide_timeline_started(travel.live)) {
        tide_timeline *t = travel.live;
        out->first = tide_timeline_first(t);
        out->kept = tide_timeline_kept(t);
        out->last = tide_timeline_last(t);
        out->state = travel.paused ? TIDE_TRAVEL_PAUSED : out->why[0] ? TIDE_TRAVEL_NONE : TIDE_TRAVEL_LIVE;
        out->background = travel_background();
        out->followed = tide_timeline_follows(t) ? (tide_run_game->game->shards ? 2u : 1u)
                      : tide_session_status_of(tide_run_session).server ? 0u : 3u;
        out->shown = travel.paused && travel.shown < out->last ? travel.shown : out->last;
        if (travel.paused) shown = tide_timeline_world(t, out->shown);
    } else {
        out->state = travel.keep_seconds > 0.0f ? TIDE_TRAVEL_NONE : TIDE_TRAVEL_OFF;
    }
    if (shown) out->hash = tide_run_game->game->hash_world(shown);
}

void tide_embed_travel_keep(tide_embed *e, const float seconds)
{
    if (e != &the_embed || !running) return;
    const float keep = seconds > 0.0f && seconds <= 3600.0f ? seconds : 0.0f;
    if (keep == travel.keep_seconds) return;
    const bool paused = travel.paused;
    drop_live(); // Made again at the next frame, keeping as many
    travel.keep_seconds = keep;
    travel.paused = paused && keep > 0.0f;
    travel.shown = UINT32_MAX;
    if (keep <= 0.0f) {
        drop_replay();
        drop_travel_local();
    }
}

bool tide_embed_pause(tide_embed *e, const bool paused)
{
    if (e != &the_embed || !running || !tide_run_game) return false;
    if (travel.replay) {
        if (!paused && travel.replay_shown >= tide_timeline_last(travel.replay)) {
            travel.replay_shown = tide_timeline_first(travel.replay); // Played to its end: again from its start
        }
        travel.playing = !paused;
        travel.played = 0.0;
        return true;
    }
    travel_follow();
    if (!paused) {
        travel.paused = travel.step = false;
        return travel.live != NULL;
    }
    if (travel_why(true)[0]) return false;
    if (!travel.paused) {
        travel.paused = true;
        travel.step = false;
        travel.shown = tide_timeline_last(travel.live); // Where it stays while the match goes on behind it
    }
    return true;
}

bool tide_embed_step(tide_embed *e)
{
    if (e != &the_embed || !running || !tide_run_game) return false;
    if (travel.replay) {
        travel.playing = false;
        if (travel.replay_shown >= tide_timeline_last(travel.replay)
            || !tide_timeline_world(travel.replay, travel.replay_shown + 1u)) return false;
        travel.replay_shown++;
        return true;
    }
    if (!travel.paused || !travel.live) return false;
    const uint32_t last = tide_timeline_last(travel.live);
    if (travel.shown < last) {
        travel.shown++;
        return true;
    }
    if (travel_background()) return false; // The match goes on by itself
    travel.step = true;
    return true;
}

bool tide_embed_continue(tide_embed *e)
{
    if (e != &the_embed || !running || !tide_run_game || travel.replay || !travel.paused || !travel.live) return false;
    last_view = VIEW_NONE; // The match's world is another from here
    const uint32_t last = tide_timeline_last(travel.live);
    const uint32_t tick = travel.shown < last ? travel.shown : last;
    const void *world = tide_timeline_world(travel.live, tick);
    if (!world || !tide_session_rewind(tide_run_session, world)) return false;
    tide_timeline_cut(travel.live, tick, tide_session_server_world(tide_run_session));
    travel.paused = travel.step = false;
    return true;
}

bool tide_embed_show(tide_embed *e, const uint32_t tick)
{
    if (e != &the_embed || !running || !tide_run_game) return false;
    if (travel.replay) {
        if (!tide_timeline_world(travel.replay, tick)) return false;
        travel.replay_shown = tick;
        travel.played = 0.0;
        return true;
    }
    if (!travel.paused || !travel.live) return false;
    const uint32_t last = tide_timeline_last(travel.live);
    if (tick < tide_timeline_first(travel.live) || tick > last) return false;
    if (tick < last && !tide_timeline_world(travel.live, tick)) return false;
    travel.shown = tick;
    travel.step = false;
    return true;
}

const uint8_t *tide_embed_recording(tide_embed *e, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !size || !travel.live) return NULL;
    free(travel.saved);
    travel.saved = tide_timeline_save(travel.live, travel_rate(), own_player(), size);
    return travel.saved;
}

bool tide_embed_replay(tide_embed *e, const uint8_t *data, const uint32_t size)
{
    travel.refused[0] = '\0';
    if (e != &the_embed || !running || !tide_run_game) return false;
    travel_follow();
    // A match this machine is in pauses while the recording shows, which only one it runs, closed, can
    const bool in_match = tide_run_session && tide_session_status_of(tide_run_session).client.state != TIDE_SESSION_OFFLINE;
    const char *why = in_match ? travel_why(true) : "";
    if (why[0]) {
        snprintf(travel.refused, sizeof travel.refused, "%s", why);
        return false;
    }
    char said[TIDE_EMBED_TRAVEL_TEXT];
    tide_timeline_about about;
    tide_timeline *r = tide_timeline_load(&(tide_timeline_desc){.game = tide_run_game->game,
                                                                .keep = travel.keep_seconds > 0.0f ? travel_keep_ticks() : 0u,
                                                                .jobs = tide_run_jobs(),
                                                                .layout = tide_run_game->layout},
                                          data, size, &about, said, sizeof said);
    if (!r) {
        snprintf(travel.refused, sizeof travel.refused, "%s", said);
        return false;
    }
    drop_replay();
    travel.replay = r;
    travel.about = about;
    travel.replay_shown = tide_timeline_first(r);
    travel.playing = false;
    travel.played = 0.0;
    if (in_match && !travel.paused) {
        travel.paused = true;
        travel.step = false;
        travel.shown = tide_timeline_last(travel.live);
    }
    return true;
}

void tide_embed_replay_end(tide_embed *e)
{
    if (e != &the_embed || !running) return;
    drop_replay();
}

const uint8_t *tide_embed_view(const tide_embed *e, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !packet.size) return NULL;
    if (size) *size = packet.size;
    return packet.bytes;
}

void tide_embed_view_want(tide_embed *e, const uint64_t *bits, uint32_t types, const uint64_t *local, const uint64_t *prefabs,
                          uint32_t prefab_count)
{
    if (e != &the_embed || !running) return;
    if (!bits || !types || !tide_run_game) {
        wanted_types = 0u;
        shown_local_said = false;
        shown_prefab_count = 0u;
        return;
    }
    if (types > WANTED_WORDS * 64u) types = WANTED_WORDS * 64u; // The rest are read, as any type past them is
    memcpy(wanted_bits, bits, (size_t)((types + 63u) / 64u) * sizeof *bits);
    wanted_types = types;
    wanted_hash = tide_run_game->game->hash;
    // Local entities: none past the types said, as none before the first call
    shown_local_said = local != NULL;
    if (local) memcpy(shown_local_bits, local, (size_t)((types + 63u) / 64u) * sizeof *local);
    // ...and by their prefab: none past the prefabs said
    if (!prefabs) prefab_count = 0u;
    if (prefab_count > WANTED_WORDS * 64u) prefab_count = WANTED_WORDS * 64u;
    shown_prefab_count = prefab_count;
    if (prefab_count) memcpy(shown_prefab_bits, prefabs, (size_t)((prefab_count + 63u) / 64u) * sizeof *prefabs);
}

bool tide_embed_view_again(tide_embed *e)
{
    if (e != &the_embed || !running || !tide_run_game) return false;
    const tide_embed_game *embed = tide_run_game->embed;
    if (!embed || !embed->view) return false;
    switch (last_view) {
    case VIEW_MATCH:
    case VIEW_MATCH_UNBLENDED:
        write_view(last_view == VIEW_MATCH_UNBLENDED, true);
        return true;
    case VIEW_SHOWN:
    case VIEW_REPLAYED: { // The tick shown, as its frame found it
        tide_timeline *kept = last_view == VIEW_REPLAYED ? travel.replay : travel.live;
        const void *world = kept && travel.local ? tide_timeline_world(kept, last_view_tick) : NULL;
        if (!world) return false;
        packet_of_travel = true;
        packet_wanted(true);
        hand_beside(last_view_tick);
        embed->view(world, NULL, 1.0f, travel.local, last_view_tick, &packet);
        return true;
    }
    default:
        return false;
    }
}

static size_t draw_part(const size_t at, const uint64_t count, const size_t each, uint64_t *total)
{
    const size_t from = (at + 7u) & ~(size_t)7u;
    *total = (uint64_t)from + count * each;
    return from;
}

// The list as the packet has it: a command for each plain shape (tide_draw_expand, its color its bytes over 255),
// and its quads (TIDE_DRAW_QUADS) as the meshes they were, a TIDE_DRAW_MESH command over their corners and triangles
// after the list's own, to the bit (tide_draw_quad_corner). A list with neither is as it is.
static tide_draw_command *unquad_commands;
static tide_vertex *unquad_vertices;
static uint32_t *unquad_indices;
static size_t unquad_command_room, unquad_vertex_room, unquad_index_room;

static bool unquad_room(void **items, size_t *room, const size_t count, const size_t size)
{
    if (count <= *room) return true;
    void *grown = realloc(*items, count * size);
    if (!grown) return false;
    *items = grown;
    *room = count;
    return true;
}

static bool unquad(const tide_draw_list *d, tide_draw_list *out)
{
    *out = *d;
    if (!d->quad_count && !d->plain_count) return true;
    const uint32_t commands = tide_draw_expand(d, NULL, 0);
    const size_t vertices = (size_t)d->vertex_count + 4u * (size_t)d->quad_count;
    const size_t indices = (size_t)d->index_count + 6u * (size_t)d->quad_count;
    if (!unquad_room((void **)&unquad_commands, &unquad_command_room, commands, sizeof(tide_draw_command))
        || !unquad_room((void **)&unquad_vertices, &unquad_vertex_room, vertices, sizeof(tide_vertex))
        || !unquad_room((void **)&unquad_indices, &unquad_index_room, indices, sizeof(uint32_t))) return false;
    tide_draw_expand(d, unquad_commands, commands);
    if (d->vertex_count) memcpy(unquad_vertices, d->vertices, d->vertex_count * sizeof(tide_vertex));
    if (d->index_count) memcpy(unquad_indices, d->indices, d->index_count * sizeof(uint32_t));
    uint32_t vertex_count = d->vertex_count, index_count = d->index_count;
    for (uint32_t i = 0; i < commands; i++) {
        tide_draw_command *c = &unquad_commands[i];
        if (c->kind != TIDE_DRAW_QUADS) continue;
        const uint32_t from = c->mesh.first < d->quad_count ? c->mesh.first : d->quad_count;
        const uint32_t count = c->mesh.count < d->quad_count - from ? c->mesh.count : d->quad_count - from;
        c->kind = TIDE_DRAW_MESH;
        c->mesh.first = index_count;
        c->mesh.count = 6u * count;
        for (uint32_t k = 0; k < count; k++) {
            const tide_draw_quad *q = &d->quads[from + k];
            static const uint32_t corners[4] = {0, 1, 2, 5}; // p, q, r and s of p q r p r s
            static const uint32_t triangles[6] = {0, 1, 2, 0, 2, 3};
            for (uint32_t v = 0; v < 4u; v++) unquad_vertices[vertex_count + v] = tide_draw_quad_corner(q, corners[v]);
            for (uint32_t t = 0; t < 6u; t++) unquad_indices[index_count + t] = vertex_count + triangles[t];
            vertex_count += 4u;
            index_count += 6u;
        }
    }
    out->commands = unquad_commands;
    out->count = commands;
    out->plains = NULL;
    out->plain_count = 0;
    out->vertices = unquad_vertices;
    out->vertex_count = vertex_count;
    out->indices = unquad_indices;
    out->index_count = index_count;
    out->quads = NULL;
    out->quad_count = 0;
    return true;
}

const uint8_t *tide_embed_draw(const tide_embed *e, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !tide_run_game) return NULL;
    tide_draw_list shown;
    if (!unquad(&tide_run_draw, &shown)) return NULL;
    const tide_draw_list *d = &shown;
    const tide_float2 screen = tide_platform_screen_size();
    const tide_embed_draw_header header = {
        .magic = TIDE_EMBED_DRAW_MAGIC, .version = TIDE_EMBED_DRAW_VERSION,
        .commands = d->count, .shapes = d->shape_count, .vertices = d->vertex_count, .indices = d->index_count,
        .text = d->text_used, .matrices = d->matrix_count, .turns = d->turn_count,
        .command_size = (uint32_t)sizeof(tide_draw_command), .shape_size = (uint32_t)sizeof(tide_draw_shape_data),
        .vertex_size = (uint32_t)sizeof(tide_vertex),
        .screen_width = screen.x, .screen_height = screen.y, .screen_scale = tide_platform_screen_scale().x,
    };
    uint64_t end = sizeof header;
    const size_t commands = draw_part((size_t)end, header.commands, sizeof(tide_draw_command), &end);
    const size_t shapes = draw_part((size_t)end, header.shapes, sizeof(tide_draw_shape_data), &end);
    const size_t vertices = draw_part((size_t)end, header.vertices, sizeof(tide_vertex), &end);
    const size_t indices = draw_part((size_t)end, header.indices, sizeof(uint32_t), &end);
    const size_t text = draw_part((size_t)end, header.text, 1, &end);
    const size_t matrices = draw_part((size_t)end, header.matrices, sizeof(tide_float4x4), &end);
    const size_t turns = draw_part((size_t)end, header.turns, sizeof(tide_float2x2), &end);
    if (end > UINT32_MAX / 2u) return NULL; // No frame draws so much
    if (end > drawn_capacity) {
        uint8_t *grown = realloc(drawn, (size_t)end);
        if (!grown) return NULL;
        drawn = grown;
        drawn_capacity = (size_t)end;
    }
    memset(drawn, 0, (size_t)end); // Padding between the parts too
    memcpy(drawn, &header, sizeof header);
    if (header.commands) memcpy(drawn + commands, d->commands, header.commands * sizeof(tide_draw_command));
    if (header.shapes) memcpy(drawn + shapes, d->shapes, header.shapes * sizeof(tide_draw_shape_data));
    if (header.vertices) memcpy(drawn + vertices, d->vertices, header.vertices * sizeof(tide_vertex));
    if (header.indices) memcpy(drawn + indices, d->indices, header.indices * sizeof(uint32_t));
    if (header.text) memcpy(drawn + text, d->text, header.text);
    if (header.matrices) memcpy(drawn + matrices, d->matrices, header.matrices * sizeof(tide_float4x4));
    if (header.turns) memcpy(drawn + turns, d->turns, header.turns * sizeof(tide_float2x2));
    if (size) *size = (uint32_t)end;
    return drawn;
}

void tide_embed_status_of(const tide_embed *e, tide_embed_status *out)
{
    *out = (tide_embed_status){0};
    if (e != &the_embed || !running || !tide_run_session) return;
    const tide_session_status s = tide_session_status_of(tide_run_session);
    const tide_client_status *c = &s.client;
    *out = (tide_embed_status){
        .state = (uint32_t)c->state,
        .reason = (uint32_t)c->reason,
        .player = c->player.id,
        .ping_ms = c->ping_ms,
        .verified_tick = c->verified_tick,
        .predicted_tick = c->predicted_tick,
        .delay_ticks = c->delay_ticks,
        .resyncs = c->resyncs,
        .sent_bytes = s.sent_bytes,
        .received_bytes = s.received_bytes,
        .server = s.server,
        .open = s.open,
        .typing = tide_platform_embed_typing(),
        .cursor_locked = tide_platform_embed_cursor_lock(),
        .microphone = tide_platform_embed_microphone(),
        .quit = tide_run_quit,
    };
    memcpy(out->room, tide_run_room, sizeof out->room);
    out->room[sizeof out->room - 1] = '\0';
    memcpy(out->message, c->message, sizeof out->message);
    out->message[sizeof out->message - 1] = '\0';
}

void tide_embed_audio(tide_embed *e, float *out, const uint32_t frames, const uint32_t rate, const uint32_t channels)
{
    if (!out || !frames) {
        tide_mixer_rendered_elsewhere(false); // The other program's audio stopped
        return;
    }
    if (channels < 1 || channels > 8) return;
    if (e != &the_embed || !running) {
        memset(out, 0, (size_t)frames * channels * sizeof *out);
        return;
    }
    tide_mixer_rendered_elsewhere(true); // So a reload's forget waits for this thread to let the old clips go
    tide_audio_out_fill(out, frames, rate, channels);
}

void tide_embed_microphone(tide_embed *e, const float *samples, const uint32_t frames, const uint32_t rate, const uint32_t channels)
{
    if (e != &the_embed || !running || !samples || !frames || channels < 1 || channels > 8) return;
    tide_audio_in_push(samples, frames, rate, channels);
}

bool tide_embed_request(tide_embed *e, const tide_session_request_kind kind, const char *text, const uint32_t port)
{
    if (e != &the_embed || !running || !tide_run_game) return false;
    last_view = VIEW_NONE; // A match may end or start with it
    tide_session_request request = {.kind = kind, .port = port};
    switch (kind) {
    case TIDE_REQUEST_START: // Main's match, or a scene by its name
        if (text) {
            const tide_embed_game *embed = tide_run_game->embed;
            if (!embed || !embed->start || !embed->start(tide_run_start, text)) return false;
            tide_run_request(&request, tide_run_start);
            return true;
        }
        break;
    case TIDE_REQUEST_JOIN:
    case TIDE_REQUEST_CONNECT:
        if (!text || !text[0]) return false;
        break;
    case TIDE_REQUEST_OPEN:
    case TIDE_REQUEST_CLOSE:
    case TIDE_REQUEST_LEAVE:
    case TIDE_REQUEST_END:
    case TIDE_REQUEST_KICK_ALL:
        break;
    default:
        return false;
    }
    if (text) snprintf(request.text, sizeof request.text, "%s", text);
    tide_run_request(&request, NULL);
    return true;
}

bool tide_embed_command(tide_embed *e, const uint32_t type, const uint64_t target_birth, const uint64_t target_lineage,
                        const void *value, const uint32_t size)
{
    if (e != &the_embed || !running || !tide_run_game || !value || type > INT32_MAX) return false;
    const tide_embed_game *embed = tide_run_game->embed;
    return embed && embed->command
        && embed->command(tide_run_local, (int32_t)type, target_birth, target_lineage, value, size);
}

// Whether `type` is a component of local entities (tide_embed_game.placement_of, by its own type): its writes go to
// the local state whose entities the last packet carried, time travel's while it showed another tick, else the game's
// own, and to that one alone, as each local state's entities are its own (another's of the same handle is another)
static bool local_entity_type(const tide_embed_game *embed, const uint32_t type)
{
    for (uint32_t i = 0; embed->placement_of && i < embed->placement_count; i++) {
        if ((uint32_t)embed->placement_of[i] == type) return true;
    }
    return false;
}

static void *packet_local(void)
{
    return packet_of_travel ? travel.local : tide_run_local;
}

bool tide_embed_local_texture(tide_embed *e, const uint32_t type, const uint32_t offset, const uint64_t birth,
                              const uint64_t lineage, const uint32_t image, const uint32_t width, const uint32_t height,
                              const uint32_t filter, const uint32_t wrap)
{
    if (e != &the_embed || !running || !tide_run_game || !tide_run_local || type > INT32_MAX) return false;
    const tide_embed_game *embed = tide_run_game->embed;
    if (!embed || !embed->set_local) return false;
    tide_texture_ref texture = {0};
    if (image) {
        texture = tide_texture_external(image, width, height, tide_sampling_bits((int32_t)filter, (int32_t)wrap));
        if (!tide_texture_is_external(texture)) return false;
    }
    if (local_entity_type(embed, type)) { // Not remembered: another local state's entities are others
        void *local = packet_local();
        return local && embed->set_local(local, (int32_t)type, offset, birth, lineage, &texture, (uint32_t)sizeof texture);
    }
    if (!embed->set_local(tide_run_local, (int32_t)type, offset, birth, lineage, &texture, (uint32_t)sizeof texture)) return false;
    remember_given(type, offset, birth, lineage, &texture, (uint32_t)sizeof texture);
    return true;
}

static void remember_given(const uint32_t type, const uint32_t offset, const uint64_t birth, const uint64_t lineage,
                           const void *value, const uint32_t size)
{
    if (travel.keep_seconds <= 0.0f || size > sizeof givens->value || !tide_run_game) return;
    if (givens_of != tide_run_game->game->hash) {
        given_count = given_next = 0;
        givens_of = tide_run_game->game->hash;
    }
    embed_given *g = NULL;
    for (uint32_t i = 0; i < given_count && !g; i++) {
        if (givens[i].type == type && givens[i].offset == offset && givens[i].birth == birth && givens[i].lineage == lineage) g = &givens[i];
    }
    if (!g && given_count < EMBED_GIVEN_MOST) {
        if (given_count == given_capacity) {
            const uint32_t capacity = given_capacity ? given_capacity * 2u : 64u;
            givens = tide_realloc(givens, given_capacity * sizeof *givens, capacity * sizeof *givens);
            given_capacity = capacity;
        }
        g = &givens[given_count++];
    }
    if (!g) g = &givens[given_next++ % EMBED_GIVEN_MOST];
    *g = (embed_given){.type = type, .offset = offset, .size = size, .birth = birth, .lineage = lineage};
    memcpy(g->value, value, size);
    // ...and to the frames showing another tick now
    if (travel.local) tide_run_game->embed->set_local(travel.local, (int32_t)type, offset, birth, lineage, value, size);
}

bool tide_embed_local_object(tide_embed *e, const uint32_t type, const uint32_t offset, const uint64_t birth,
                             const uint64_t lineage, const uint32_t object)
{
    if (e != &the_embed || !running || !tide_run_game || !tide_run_local || type > INT32_MAX) return false;
    const tide_embed_game *embed = tide_run_game->embed;
    if (!embed || !embed->set_local) return false;
    const tide_external_ref value = {object};
    if (local_entity_type(embed, type)) {
        void *local = packet_local();
        return local && embed->set_local(local, (int32_t)type, offset, birth, lineage, &value, (uint32_t)sizeof value);
    }
    if (!embed->set_local(tide_run_local, (int32_t)type, offset, birth, lineage, &value, (uint32_t)sizeof value)) return false;
    remember_given(type, offset, birth, lineage, &value, (uint32_t)sizeof value);
    return true;
}

bool tide_embed_local_value(tide_embed *e, const uint32_t type, const uint64_t birth, const uint64_t lineage, const void *value,
                            const uint32_t size)
{
    if (e != &the_embed || !running || !tide_run_game || !tide_run_local || !value || type > INT32_MAX) return false;
    const tide_embed_game *embed = tide_run_game->embed;
    if (!embed || !embed->write_local) return false;
    if (local_entity_type(embed, type)) {
        void *local = packet_local();
        return local && embed->write_local(local, (int32_t)type, birth, lineage, value, size);
    }
    if (!embed->write_local(tide_run_local, (int32_t)type, birth, lineage, value, size)) return false;
    // ...and to the frames showing another tick now, whose views draw with their own local state
    if (travel.local) embed->write_local(travel.local, (int32_t)type, birth, lineage, value, size);
    return true;
}

// The frame's one-shots that are the other program's to play, out of what the frame recorded (tide_run_audio, which
// stays as the frame left it until the next one starts)
static tide_embed_sound *embed_sounds;
static uint32_t embed_sound_capacity;

const tide_embed_sound *tide_embed_sounds(tide_embed *e, uint32_t *count)
{
    if (count) *count = 0;
    if (e != &the_embed || !running || !count) return NULL;
    uint32_t found = 0;
    for (uint32_t i = 0; i < tide_run_audio.voice_count; i++) {
        const tide_voice *v = &tide_run_audio.voices[i];
        if (v->id || !v->clip.external || !v->playing) continue;
        if (found == embed_sound_capacity) {
            const uint32_t capacity = embed_sound_capacity ? embed_sound_capacity * 2u : 16u;
            embed_sounds = tide_realloc(embed_sounds, embed_sound_capacity * sizeof *embed_sounds, capacity * sizeof *embed_sounds);
            embed_sound_capacity = capacity;
        }
        embed_sounds[found++] = (tide_embed_sound){v->clip.external, v->volume, v->pitch};
    }
    // Said once: a frame asked again has none left
    for (uint32_t i = 0; i < tide_run_audio.voice_count; i++) {
        if (!tide_run_audio.voices[i].id) tide_run_audio.voices[i].clip.external = 0;
    }
    *count = found;
    return found ? embed_sounds : NULL;
}

void tide_embed_camera(tide_embed *e, const float *transform, const float *projection)
{
    if (e != &the_embed || !running) return;
    bool finite = transform && projection;
    for (int i = 0; finite && i < 16; i++) finite = tide_is_finite_f(transform[i]) && tide_is_finite_f(projection[i]);
    tide_run_view_camera = false;
    if (!finite) return;
    memcpy(&tide_run_view_camera_transform, transform, sizeof(tide_float4x4));
    memcpy(&tide_run_view_camera_projection, projection, sizeof(tide_float4x4));
    // One that sees nothing (a projection of zeros, or a transform that flattens the world) is none
    tide_run_view_camera = tide_determinant_f4x4(tide_run_view_camera_projection) != 0.0f
                        && tide_determinant_f4x4(tide_run_view_camera_transform) != 0.0f;
}

const uint8_t *tide_embed_render(tide_embed *e, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !tide_run_game || !size) return NULL;
    return tide_platform_embed_render(&tide_run_draw, size);
}

const uint8_t *tide_embed_render_view(tide_embed *e, const float *transform, const float *projection, const int width,
                                      const int height, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !tide_run_game || !size || !transform || !projection) return NULL;
    if (width < 1 || height < 1 || width > 16384 || height > 16384) return NULL;
    for (int i = 0; i < 16; i++) {
        if (!tide_is_finite_f(transform[i]) || !tide_is_finite_f(projection[i])) return NULL;
    }
    tide_float4x4 place, project;
    memcpy(&place, transform, sizeof place);
    memcpy(&project, projection, sizeof project);
    if (tide_determinant_f4x4(place) == 0.0f) return NULL;
    // From the world to what the camera sees, which looks down -z, as tide_draw_set_camera_matrices has it
    tide_float4x4 view = tide_inverse_f4x4(place);
    view.c0.z = -view.c0.z, view.c1.z = -view.c1.z, view.c2.z = -view.c2.z, view.c3.z = -view.c3.z;
    return tide_platform_embed_render_view(&tide_run_draw, tide_mul_f4x4(project, view), width, height, size);
}

void tide_embed_render_reset(tide_embed *e)
{
    if (e != &the_embed) return;
    tide_platform_embed_render_reset();
}

void tide_embed_render_formats(tide_embed *e, const uint32_t formats)
{
    if (e != &the_embed) return;
    tide_gpu_record_block_formats(formats);
    tide_platform_embed_render_reset(); // What was made as RGBA, made again as the blocks they are
}

void tide_embed_render_read(tide_embed *e, const uint32_t token, const void *data, const uint32_t size)
{
    if (e != &the_embed) return;
    tide_gpu_record_read(token, data, size);
}

void tide_embed_background(tide_embed *e, const bool background)
{
    if (e != &the_embed || !running || !background || !tide_run_game) return;
#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
    tide_run_request(&(tide_session_request){.kind = TIDE_REQUEST_LEAVE}, NULL);
#endif
}

static void make_schema(void)
{
    const tide_host_game *game = tide_run_game;
    free(schema);
    schema = NULL;
    schema_size = 0;
    schema_of = game;
    if (!game || !game->embed || !game->embed->schema) return;
    const uint32_t size = game->embed->schema(NULL, 0);
    if (!size) return;
    schema = tide_alloc((size_t)size + 1u);
    schema_size = game->embed->schema(schema, size + 1u);
}

const char *tide_embed_schema(const tide_embed *e, uint32_t *size)
{
    if (size) *size = 0;
    if (e != &the_embed || !running || !tide_run_game) return NULL;
    if (schema_of != tide_run_game) make_schema(); // A new build came in
    if (size) *size = schema_size;
    return schema;
}
