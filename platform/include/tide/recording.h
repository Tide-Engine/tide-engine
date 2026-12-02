#pragma once

// A match kept as it runs, and run again from what was kept.
//
// A match is its first world and what went into each tick after it (the
// server's journal records, tide_server_desc.journal: its players' inputs,
// joins and leaves, commands), so a recording of it is small, and a build of
// the same simulation makes every tick's world again from it, bit for bit, on
// any machine. tide/timeline.h keeps one in memory for a debugger, and saves
// it whole; here one is written tick by tick, to a file or wherever a host
// puts the bytes, so a match of any length is kept, and one whose host
// stopped without closing it replays up to its last whole tick.
//
// The bytes are the timeline's (platform/src/timeline.c), which reads both:
// "TIDETIME", the version, the game's layout hash and simulation, the tick
// rate, the player, the first tick, how the worlds are packed, the layout,
// the first world. A recording saved whole (version 2) then counts its
// records and has its jumps after them. One written as the match runs
// (version 3) has its records one after another, each its size and bytes, to
// a size of 0, which one closed ends with, or to the end of the bytes, which
// one whose host stopped has: a record cut short there is left out.
//
// What a recording has of a match is what its ticks read: the starting world
// (its seed, Time.seed, in it), each player's sampled input and commands,
// joins and leaves by player index, and each tick's world hash. It has no
// local state (cameras, menus, what a player looked at), no player's
// identity or address, and nothing of the network.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tide/devices.h"
#include "tide/net.h"
#include "tide/timeline.h"

#define TIDE_RECORDING_WHOLE 2u    // tide_timeline_save's: its records counted, its jumps after them
#define TIDE_RECORDING_STREAMED 3u // Written as the match runs: its records to a size of 0, or the end

// ---------------------------------------------------------------------------
// The bytes, written into a writer that grows. These need the engine alone, so
// a host with no platform layer (a managed match's reactor, tide/managed_run.h)
// writes a recording with them.

// A world as a recording has it: its size and bytes as packed (1: a delta
// from nothing, tide_game.pack_delta, which every platform reads; 2: the raw
// world), then its size and bytes as its layout has them (tide_game.pack_world,
// which a build of another layout carries over by name), 0 with `raw` false.
// False without the memory, or for a game that packs neither way.
static inline bool tide_recording_write_world(tide_writer *w, const tide_game *g, const void *world, const bool raw)
{
    const uint32_t packed = g->pack_delta ? 1u : 2u;
    if (packed == 2u && !g->pack_world) return false;
    if (packed == 1u) {
        uint32_t size = 0;
        uint8_t *bytes = g->pack_delta(world, NULL, NULL, 0, false, &size);
        if (!bytes) return false;
        tide_write_u32(w, size);
        tide_write_bytes(w, bytes, size);
        free(bytes);
    }
    // The raw world, as the first form of a game with no delta, and as the second where the layout is said
    for (uint32_t form = packed == 2u ? 0u : 1u; form < 2u; form++) {
        const uint32_t size = (form == 0u || raw) && g->pack_world ? g->pack_world(world, NULL, 0) : 0u;
        tide_write_u32(w, size);
        uint8_t *at = size ? tide_write_space(w, size) : NULL;
        if (size && (!at || g->pack_world(world, at, size) != size)) return false;
    }
    return !w->overflow;
}

// A recording's head: everything before its records. `layout` is the game's
// layout as tide_layout_pack has it (tide/migrate.h), `layout_size` bytes, or
// NULL and 0 for none. `world` is the match's as it is after `tick` ticks.
static inline bool tide_recording_write_head(tide_writer *w, const uint32_t version, const tide_game *g, const void *world,
                                             const uint32_t tick, const uint32_t tick_rate, const uint32_t player,
                                             const void *layout, const uint32_t layout_size)
{
    const bool said = layout && layout_size && g->pack_world;
    tide_write_bytes(w, "TIDETIME", 8u);
    tide_write_u32(w, version);
    tide_write_u64(w, g->hash);
    tide_write_bytes(w, g->simulation, 32u);
    tide_write_u32(w, tick_rate);
    tide_write_u32(w, player);
    tide_write_u32(w, tick);
    tide_write_u32(w, g->pack_delta ? 1u : 2u);
    tide_write_u32(w, said ? layout_size : 0u);
    if (said) tide_write_bytes(w, layout, layout_size);
    return tide_recording_write_world(w, g, world, said);
}

// A tick's journal record, after the head of a recording written as the match runs...
static inline void tide_recording_write_tick(tide_writer *w, const uint8_t *record, const uint32_t size)
{
    if (!size) return; // A size of 0 ends it
    tide_write_u32(w, size);
    tide_write_bytes(w, record, size);
}

// ...and its end, which says it was closed and not cut short.
static inline void tide_recording_write_end(tide_writer *w)
{
    tide_write_u32(w, 0u);
}

// ---------------------------------------------------------------------------
// A recording in a file, written as the match runs (platform/src/recording.c).
// Each tick's record is given to the system as its tick ends, so a host that
// crashes loses the tick it was in and no more; a machine that loses power
// loses what the system hadn't written yet.

typedef struct tide_recording_file tide_recording_file;

typedef struct tide_recording_desc {
    const tide_game *game;
    // The game's data layout (tide_host_game.layout), or NULL. With it, a
    // build laid out otherwise can replay the recording (tide_timeline_load).
    const tide_layout *layout;
    uint32_t tick_rate; // The match's ticks a second; 0 for the game's (tide_game.tick_rate), or else 60
    uint32_t player;    // The machine's player (tide_player_id.id), whose side a replay shows; 0 for none (a server)
    // The file. A match begins more than once where its server changes (this
    // machine takes over another's match, a build of another layout carries
    // it over, a debugger takes it back to an earlier tick) or another match
    // starts: each beginning after the first is a file of its own, `path` with
    // its number before the extension (match.recording, match.2.recording),
    // whole by itself. Copied.
    const char *path;
} tide_recording_desc;

// Makes `folder` for recordings to go in, where it isn't there (its parent
// is): false where it can't be.
bool tide_recording_folder(const char *folder);

// Nothing is written until the match begins. NULL without the memory.
tide_recording_file *tide_recording_create(const tide_recording_desc *desc);
// Ends the file it's writing, if any, and frees it.
void tide_recording_destroy(tide_recording_file *r);

// The match is recorded from `world`, as it is after `tick` ticks: the file
// before it, if any, is ended, and a new one starts with this world. Told the
// world the file is at already (the same tick, the same hash), it goes on in
// the same file...
void tide_recording_begin(tide_recording_file *r, const void *world, uint32_t tick);
// ...then each tick's journal record, in order. One that isn't the next
// tick's ends the file, as nothing after it could be replayed.
void tide_recording_tick(tide_recording_file *r, uint32_t tick, const uint8_t *record, uint32_t size);
// The match is over, or isn't this machine's to record any more: the file is
// ended. A later tide_recording_begin starts the next.
void tide_recording_end(tide_recording_file *r);
// The recorder that does those, for tide_session_record. A match another
// machine runs is recorded through it too where the game hides nothing from
// its players (tide_session_recorder); where it hides state, nothing is.
tide_session_recorder tide_recording_recorder(tide_recording_file *r);

// The machine's player, which the next beginning says: a host learns it as
// the match starts.
void tide_recording_set_player(tide_recording_file *r, uint32_t player);
// Another build runs the game from now on (a hot reload): the file is ended,
// as its ticks are the old build's, and the next beginning says this one.
void tide_recording_set_game(tide_recording_file *r, const tide_game *game, const tide_layout *layout);

typedef struct tide_recording_status {
    uint32_t files;   // Files begun so far
    uint32_t ticks;   // Ticks written, in all of them
    uint64_t bytes;   // Bytes written, in all of them
    uint64_t start_bytes; // ...of which their heads: the starting worlds
    bool recording;   // A file is open
    bool failed;      // A file couldn't be made or written: `why` says
    char path[512];   // The file being written, or the last one
    char why[200];
} tide_recording_status;

void tide_recording_status_of(const tide_recording_file *r, tide_recording_status *out);

// ---------------------------------------------------------------------------
// A recording run again, with no window and no session: each tick made from
// the one before, its world's hash checked against the one the server's had.

// A world of a recording replayed: the game's tide_world after `tick` ticks,
// to read until the call returns. Each player's input at that tick is in it
// (tide_game.world_input), as everything the match has is.
typedef struct tide_replayed_tick {
    uint32_t tick;
    uint32_t first, last; // The recording's first tick (its starting world) and its last
    uint32_t tick_rate;   // The match's ticks a second
    uint32_t player;      // The player of the machine that recorded it (tide_player_id.id), 0 for none (a server)
    const void *world;
    // The journal record of the tick that made it (tide_server_desc.journal:
    // its tick, its frame's size, and the frame, which starts with the world's
    // hash), NULL and 0 for the first
    const uint8_t *record;
    uint32_t size;
    bool same;            // Every world to this one had the hash the recording says (a build laid out otherwise checks none)
} tide_replayed_tick;

typedef struct tide_recording_replay_desc {
    const tide_game *game;
    const tide_layout *layout; // This build's (tide_timeline_desc.layout), or NULL
    const tide_jobs *jobs;     // Threads to run ticks on, or NULL: this one
    void *user;
    // Optional: every world of the recording, in order, from its first (the
    // starting world) to its last. False stops the replay there.
    bool (*world)(void *user, const tide_replayed_tick *tick);
} tide_recording_replay_desc;

// Game C's own reader of a recording a standard host replays
// (`--replay-match`, tide/run.h): where the game's C defines it, it's called
// with every world, as tide_recording_replay_desc.world is, and false stops
// the replay. For what reads a match back out of the game that made it: its
// states for a model to learn from, its statistics, a check of its own.
bool tide_replayed(const tide_replayed_tick *tick);

typedef struct tide_recording_replayed {
    bool loaded;         // False: it couldn't be replayed at all, and `why` says
    bool same;           // Every tick replayed made the world the server's had
    bool stopped;        // The callback stopped it
    bool unfinished;     // It was written as the match ran and never closed: its host stopped, or is still writing
    uint32_t first, last; // Its first tick and its last
    uint32_t replayed;   // Ticks run again
    tide_timeline_check check; // Where it differs (`differs`, with both hashes), or can't be run (`unreadable`)
    tide_timeline_about about;
    char why[200];
} tide_recording_replayed;

// The bytes of the file at `path`, to free(), with their size: NULL, saying why into `why`, where it can't be read.
uint8_t *tide_recording_read(const char *path, size_t *size, char *why, size_t why_size);

// Replays the recording in `data`. True where it loaded, whatever it found:
// `out` says.
bool tide_recording_replay(const tide_recording_replay_desc *desc, const uint8_t *data, size_t size,
                           tide_recording_replayed *out);
// ...and the one in the file at `path`.
bool tide_recording_replay_file(const tide_recording_replay_desc *desc, const char *path, tide_recording_replayed *out);
// What a replay found, on a line, as a host says it: "SAME: 3600 ticks (0 to 3600)", "DIFFERENT at tick 812: ...".
void tide_recording_replayed_text(const tide_recording_replayed *replayed, char *out, size_t size);

// ---------------------------------------------------------------------------
// A player's side of a match: what their machine's own code read, frame by
// frame (platform/src/recording.c).
//
// A recording is the match, the same bytes whichever machine wrote it. What a
// player saw of it also hangs on what no match holds: the mouse, keys and
// touches their game's local code read, how long each frame was, which tick
// each one showed, their ping. A side is those, written by the player's own
// machine as it plays, in a file beside the recording and not in it: the
// match's recordings stay the same for everyone, and a player's side is one
// small part their machine can send by itself. Replayed with a recording of
// the match (`--replay-match`, with `--replay-side`), the game's local code
// runs again on what it read then, in that player's place.
//
// It is what local code read, not what it made of it: local state at the
// side's first frame is a fresh game's, and a frame shows its tick as the
// server made it, where the player's machine showed its own guess of it.
//
// The bytes: "TIDESIDE", the version (1), the game's layout hash and
// simulation, the ticks a second, the player (tide_player_id.id), the size of
// a tide_devices; then its frames, each its size and bytes, to a size of 0,
// which one closed ends with, or the end of the bytes. A frame: the tick shown
// (ticks run, predicted ones too), the last tick the server confirmed, the
// frame's seconds, how far it was between its two ticks, the ping in
// milliseconds, the screen's width, height and scale, what the session says
// (bit 0: this machine runs the match, bit 1: it's open, bit 2: the room's
// code follows, where it changed: a byte for its length, and its bytes), then
// the devices as what changed since the frame before's (all zeros before the
// first): pairs of bytes that stayed (u16) and bytes that changed (u16), and
// those bytes.

#define TIDE_SIDE_VERSION 1u

typedef struct tide_side_frame {
    uint32_t tick;          // The tick its views showed: ticks this machine had run, predicted ones included
    uint32_t verified_tick; // ...and the last the server had confirmed to it
    float seconds;          // The frame's length
    float alpha;            // How far the frame was between the tick before and the one shown, 0 to 1
    uint32_t ping_ms;
    tide_float2 screen;     // The screen's size, and its pixels to a point
    float scale;
    bool server, open;      // Session.server and Session.open: this machine ran the match, and others could join it
    char room[64];          // Session.room (TIDE_NETWORK_ADDRESS_BYTES), "" for none
    tide_devices devices;   // What the frame's local code read
} tide_side_frame;

typedef struct tide_side_file tide_side_file;

// Nothing is written until a frame is. `path` is copied; a side begun again
// (tide_side_end, then a frame) is the next file, its number before its
// extension, as a recording's. NULL without the memory.
tide_side_file *tide_side_create(const tide_game *game, uint32_t tick_rate, const char *path);
void tide_side_destroy(tide_side_file *s);
// A frame of a match this machine's `player` is in, given to the system as it's written.
void tide_side_write(tide_side_file *s, uint32_t player, const tide_side_frame *frame);
// The match is over for this machine: the file is ended.
void tide_side_end(tide_side_file *s);
// As a recording's: `ticks` are its frames, and `start_bytes` its heads.
void tide_side_status_of(const tide_side_file *s, tide_recording_status *out);

typedef struct tide_side_about {
    uint32_t tick_rate;
    uint32_t player;
    uint32_t frames;     // Whole frames in it
    uint32_t first, last; // The ticks its first and last frames showed
    bool unfinished;     // Never closed: its machine stopped, or is still writing it
    bool other_build;    // Of another build of the same layout
} tide_side_about;

typedef struct tide_side tide_side;

// A side's bytes, copied, to read frame by frame with `game`'s build. NULL,
// saying why into `why`, for bytes that aren't one, or of a build whose data
// or devices are laid out otherwise.
tide_side *tide_side_load(const tide_game *game, const uint8_t *data, size_t size, tide_side_about *about, char *why,
                          size_t why_size);
// The next frame, in order: false at its end.
bool tide_side_next(tide_side *s, tide_side_frame *frame);
void tide_side_free(tide_side *s);
