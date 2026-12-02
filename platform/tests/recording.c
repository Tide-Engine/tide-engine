// A match kept in a file as it runs and run again from it (tide/recording.h): players over a network that loses
// packets, the file whole, cut short and changed, and the worlds a replay gives what reads them.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "tide/recording.h"
#include "tide_test.h"

#define FILE_1 "tide-recording-test.recording"
#define FILE_2 "tide-recording-test.2.recording"

typedef struct match {
    tide_loopback *net;
    tide_server *server;
    tide_client *players[2];
    tide_recording_file *file;
    double now;
} match;

static void sample(void *user, const uint32_t tick, void *input)
{
    // A step that changes every few ticks, each player's own
    const int32_t who = (int32_t)(uintptr_t)user;
    *(Controls *)input = (Controls){.step = who + (int32_t)(tick / 7u % 5u)};
}

static void journal(void *user, const uint32_t tick, const uint8_t *record, const uint32_t size)
{
    tide_recording_tick(((match *)user)->file, tick, record, size);
}

static void advance(match *m, const int updates)
{
    for (int i = 0; i < updates; i++) {
        m->now += 1.0 / 60;
        tide_loopback_set_time(m->net, m->now);
        for (int k = 0; k < 2; k++) {
            if (m->players[k]) tide_client_update(m->players[k], m->now);
        }
        tide_server_update(m->server, m->now);
    }
}

// A server recorded from its first world, and two players who join it
static void start(match *m, const uint32_t player)
{
    *m = (match){.net = tide_loopback_create(77)};
    tide_loopback_set_conditions(m->net, (tide_net_conditions){.latency = 0.03, .jitter = 0.01, .loss = 0.1});
    remove(FILE_1);
    remove(FILE_2);
    m->file = tide_recording_create(&(tide_recording_desc){.game = &tide_game_api, .player = player, .path = FILE_1});
    TIDE_REQUIRE(m->file != NULL);
    m->server = tide_server_create(&(tide_server_desc){.game = &tide_game_api, .tick_rate = 60, .journal = journal,
                                                       .journal_user = m,
                                                       .transports = {tide_loopback_endpoint(m->net, 1)}}, m->now);
    TIDE_REQUIRE(m->server != NULL);
    tide_recording_begin(m->file, tide_server_world(m->server), tide_server_tick(m->server));
    for (int k = 0; k < 2; k++) {
        m->players[k] = tide_client_create(&(tide_client_desc){.game = &tide_game_api,
                                                               .transport = tide_loopback_endpoint(m->net, (uint32_t)k + 2u),
                                                               .server = tide_loopback_address(1), .lead = 2, .sample = sample,
                                                               .user = (void *)(uintptr_t)(k * 3 + 1)}, m->now);
        TIDE_REQUIRE(m->players[k] != NULL);
        advance(m, 20); // The second joins a match that's going
    }
}

static void finish(match *m)
{
    for (int k = 0; k < 2; k++) tide_client_destroy(m->players[k]);
    tide_server_destroy(m->server);
    tide_recording_destroy(m->file);
    tide_loopback_destroy(m->net);
    remove(FILE_1);
    remove(FILE_2);
}

static uint8_t *read_file(const char *path, uint32_t *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *bytes = NULL;
    *size = 0;
    if (!f) return NULL;
    for (;;) {
        uint8_t *more = realloc(bytes, *size + 65536u);
        if (!more) break;
        bytes = more;
        const size_t n = fread(bytes + *size, 1, 65536u, f);
        *size += (uint32_t)n;
        if (n < 65536u) break;
    }
    fclose(f);
    return bytes;
}

// What a replay's reader saw
typedef struct seen {
    uint32_t worlds, first, last, stop_at;
    bool in_order, records, same;
    uint64_t last_hash;
    int32_t last_total, joined;
} seen;

static bool world_seen(void *user, const tide_replayed_tick *tick)
{
    seen *s = user;
    const tide_world *w = tick->world;
    if (!s->worlds) {
        s->first = tick->tick;
        s->in_order = s->records = s->same = true;
        if (tick->record || tick->size) s->records = false; // The starting world has none
    } else {
        uint32_t said = 0;
        if (tick->tick != s->last + 1u) s->in_order = false;
        // The record that made it: the tick before's, as the journal numbers them
        if (!tick->record || !tide_replay_tick(tick->record, tick->size, &said) || said + 1u != tick->tick) s->records = false;
    }
    if (w->State.ticks != (int32_t)tick->tick || tick->tick_rate != 60u) s->in_order = false;
    if (!tick->same) s->same = false;
    s->worlds++;
    s->last = tick->tick;
    s->last_hash = tide_game_api.hash_world(w);
    s->last_total = w->State.total;
    s->joined = w->State.joined;
    return !s->stop_at || tick->tick < s->stop_at;
}

TIDE_TEST(recording_a_match_kept_in_a_file_is_run_again_the_same)
{
    match m;
    start(&m, 0);
    advance(&m, 300);
    tide_recording_status status;
    tide_recording_status_of(m.file, &status);
    const uint32_t ticks = tide_server_tick(m.server);
    TIDE_CHECK(status.files == 1u && status.recording && !status.failed && status.ticks == ticks && ticks >= 300u);
    TIDE_CHECK(status.start_bytes > 68u && status.bytes > status.start_bytes && strcmp(status.path, FILE_1) == 0);
    // Told the world it's at, it goes on in its file (a session begins its recorder again where one is set as the
    // match runs)
    tide_recording_begin(m.file, tide_server_world(m.server), ticks);
    tide_recording_status_of(m.file, &status);
    TIDE_CHECK(status.files == 1u && status.recording);
    const tide_world *w = tide_server_world(m.server);
    const uint64_t hash = tide_game_api.hash_world(w);
    const int32_t total = w->State.total;
    TIDE_CHECK(w->State.joined == 2 && total > 0);

    // The file as it is while its host still writes it: every tick it ran is in it
    uint32_t size = 0;
    uint8_t *open = read_file(FILE_1, &size);
    TIDE_REQUIRE(open != NULL);
    TIDE_CHECK(size == status.bytes);
    tide_recording_replayed found;
    seen saw = {0};
    const tide_recording_replay_desc desc = {.game = &tide_game_api, .user = &saw, .world = world_seen};
    TIDE_CHECK(tide_recording_replay(&desc, open, size, &found));
    TIDE_CHECK(found.loaded && found.same && found.unfinished && found.first == 0u && found.last == ticks && found.replayed == ticks);
    TIDE_CHECK(saw.worlds == ticks + 1u && saw.in_order && saw.records && saw.same && saw.last_hash == hash && saw.last_total == total);
    // ...and with its last record cut anywhere (its host stopped as it wrote it), the ticks before it
    for (uint32_t cut = 1; cut <= 9u; cut += 4u) {
        saw = (seen){0};
        TIDE_CHECK(tide_recording_replay(&desc, open, size - cut, &found));
        TIDE_CHECK(found.loaded && found.same && found.unfinished && found.last == ticks - 1u && saw.worlds == ticks && saw.in_order);
    }
    free(open);

    // Ended, it says so, and replays from the file
    tide_recording_end(m.file);
    tide_recording_status_of(m.file, &status);
    TIDE_CHECK(!status.recording && !status.failed && status.bytes == (uint64_t)size + 4u);
    saw = (seen){0};
    TIDE_CHECK(tide_recording_replay_file(&desc, FILE_1, &found));
    TIDE_CHECK(found.loaded && found.same && !found.unfinished && !found.stopped && found.last == ticks && found.replayed == ticks);
    TIDE_CHECK(found.about.tick_rate == 60u && found.about.player == 0u && !found.about.other_build && !found.about.other_layout);
    TIDE_CHECK(saw.worlds == ticks + 1u && saw.in_order && saw.records && saw.same && saw.last_hash == hash && saw.joined == 2);
    char text[256];
    tide_recording_replayed_text(&found, text, sizeof text);
    char expected[64];
    snprintf(expected, sizeof expected, "SAME: %u ticks (0 to %u)", (unsigned)ticks, (unsigned)ticks);
    TIDE_CHECK(strcmp(text, expected) == 0);
    // A reader that has what it wanted stops it
    saw = (seen){.stop_at = 40};
    TIDE_CHECK(tide_recording_replay_file(&desc, FILE_1, &found));
    TIDE_CHECK(found.same && found.stopped && found.replayed == 40u && saw.worlds == 41u && saw.last == 40u);
    // With no reader, and on no threads but this one, it's checked all the same
    TIDE_CHECK(tide_recording_replay_file(&(tide_recording_replay_desc){.game = &tide_game_api}, FILE_1, &found));
    TIDE_CHECK(found.same && found.replayed == ticks && found.check.checked == ticks);

    // A tick's hash changed in the file (or a build whose rules make another world of it): different, at that tick
    uint8_t *bytes = read_file(FILE_1, &size);
    TIDE_REQUIRE(bytes != NULL);
    uint32_t at = (uint32_t)status.start_bytes;
    for (uint32_t i = 0; i < 120u; i++) at += 4u + ((uint32_t)bytes[at] | (uint32_t)bytes[at + 1u] << 8 | (uint32_t)bytes[at + 2u] << 16);
    bytes[at + 4u + 8u] ^= 0x40u; // Past its size, its tick and its frame's size: the server's hash of the world it made
    saw = (seen){0};
    TIDE_CHECK(tide_recording_replay(&desc, bytes, size, &found));
    TIDE_CHECK(found.loaded && !found.same && found.check.differs == 121u && found.check.expected != found.check.got);
    TIDE_CHECK(!saw.same && saw.worlds == ticks + 1u); // Its reader is told from that world on, and the rest still run
    tide_recording_replayed_text(&found, text, sizeof text);
    TIDE_CHECK(strncmp(text, "DIFFERENT at tick 121: ", 23) == 0);
    bytes[at + 4u + 8u] ^= 0x40u;
    // Another build of the same layout (its simulation differs: other rules, the same data) runs it and is checked
    // like this one, and says so
    bytes[20] ^= 1u;
    TIDE_CHECK(tide_recording_replay(&desc, bytes, size, &found) && found.same && found.about.other_build);
    tide_recording_replayed_text(&found, text, sizeof text);
    TIDE_CHECK(strstr(text, "SAME: ") == text && strstr(text, "another build of the same layout"));
    // ...and bytes that are no recording aren't replayed, with why
    bytes[0] ^= 1u;
    TIDE_CHECK(!tide_recording_replay(&desc, bytes, size, &found) && !found.loaded && found.why[0]);
    tide_recording_replayed_text(&found, text, sizeof text);
    TIDE_CHECK(strncmp(text, "NOT REPLAYED: ", 14) == 0);
    TIDE_CHECK(!tide_recording_replay(&desc, bytes, 40u, &found) && !found.loaded && found.why[0]);
    TIDE_CHECK(!tide_recording_replay_file(&desc, "tide-recording-test.none", &found) && !found.loaded && found.why[0]);
    free(bytes);
    finish(&m);
}

TIDE_TEST(recording_begun_again_is_another_file_whole_by_itself)
{
    match m;
    start(&m, 7);
    advance(&m, 100);
    const uint32_t first_ticks = tide_server_tick(m.server);
    // The match isn't this file's any more (another machine's, a build's that took over, a tick gone back to): the
    // next beginning is a file of its own, from the world it's told
    tide_recording_end(m.file);
    advance(&m, 30); // Ticks nobody recorded
    tide_recording_set_player(m.file, 9);
    const uint32_t from = tide_server_tick(m.server);
    tide_recording_begin(m.file, tide_server_world(m.server), from);
    advance(&m, 100);
    const uint32_t last = tide_server_tick(m.server);
    const uint64_t hash = tide_game_api.hash_world(tide_server_world(m.server));
    tide_recording_status status;
    tide_recording_status_of(m.file, &status);
    TIDE_CHECK(status.files == 2u && status.recording && !status.failed && strcmp(status.path, FILE_2) == 0);
    TIDE_CHECK(status.ticks == first_ticks + (last - from));
    // A tick that isn't the next one ends it: nothing after it could be made again
    const uint8_t stray[16] = {0};
    tide_recording_tick(m.file, last + 5u, stray, sizeof stray);
    tide_recording_status_of(m.file, &status);
    TIDE_CHECK(!status.recording && status.files == 2u);
    advance(&m, 10);
    tide_recording_status_of(m.file, &status);
    TIDE_CHECK(status.ticks == first_ticks + (last - from));

    tide_recording_replayed found;
    seen saw = {0};
    const tide_recording_replay_desc desc = {.game = &tide_game_api, .user = &saw, .world = world_seen};
    TIDE_CHECK(tide_recording_replay_file(&desc, FILE_1, &found));
    TIDE_CHECK(found.same && !found.unfinished && found.first == 0u && found.last == first_ticks && found.about.player == 7u);
    saw = (seen){0};
    TIDE_CHECK(tide_recording_replay_file(&desc, FILE_2, &found));
    TIDE_CHECK(found.same && !found.unfinished && found.first == from && found.last == last && found.about.player == 9u);
    TIDE_CHECK(saw.first == from && saw.worlds == last - from + 1u && saw.in_order && saw.records && saw.last_hash == hash);
    char text[256], expected[64];
    tide_recording_replayed_text(&found, text, sizeof text);
    snprintf(expected, sizeof expected, "SAME: %u ticks (%u to %u)", (unsigned)(last - from), (unsigned)from, (unsigned)last);
    TIDE_CHECK(strcmp(text, expected) == 0);
    finish(&m);

    // A file that can't be made is said, and the match runs on
    tide_recording_file *nowhere = tide_recording_create(&(tide_recording_desc){
        .game = &tide_game_api, .path = "tide-recording-test-no-folder/match.recording"});
    TIDE_REQUIRE(nowhere != NULL);
    tide_world *w = calloc(1, sizeof *w);
    TIDE_REQUIRE(w != NULL);
    tide_world_init(w, 1.0f / 60.0f);
    tide_recording_begin(nowhere, w, 0);
    tide_recording_status_of(nowhere, &status);
    TIDE_CHECK(status.failed && !status.recording && status.why[0] && status.files == 0u);
    tide_recording_destroy(nowhere);
    tide_world_free(w);
    free(w);
}

// The frame numbered `i` of a player's side made up here: a mouse that moves, a key held for a while, a button tapped,
// text typed now and then, a room that changes once
static tide_side_frame side_frame(const uint32_t i)
{
    static tide_side_frame f; // A frame's devices are a few kilobytes
    memset(&f, 0, sizeof f);
    f.tick = 3u + i + i / 40u; // Ahead of its server, and catching up now and then
    f.verified_tick = i;
    f.seconds = i % 7u ? 1.0f / 60.0f : 1.0f / 30.0f;
    f.alpha = (float)(i % 4u) * 0.25f;
    f.ping_ms = 30u + i % 5u;
    f.screen = (tide_float2){640.0f, 360.0f};
    f.scale = 1.5f;
    f.server = false;
    f.open = i >= 10u;
    snprintf(f.room, sizeof f.room, "%s", i < 50u ? "AAAAAA" : "K7QF2M/12");
    f.devices.mouse.position = (tide_float2){100.0f + (float)i, 200.0f - (float)(i % 13u)};
    f.devices.mouse.delta = (tide_float2){1.0f, i % 13u ? -1.0f : 12.0f};
    f.devices.keyboard.d.pressed = i >= 20u && i < 70u;
    f.devices.keyboard.d.down = i == 20u;
    f.devices.keyboard.d.up = i == 70u;
    f.devices.mouse.left.pressed = i % 25u == 3u;
    if (i % 30u == 9u) {
        f.devices.keyboard.text.count = 2u;
        f.devices.keyboard.text.chars[0] = 'h';
        f.devices.keyboard.text.chars[1] = 0x1F600u + i;
    }
    f.devices.touchscreen.touches.at[TIDE_TOUCHES - 1].position = (tide_float2){(float)i, 4.0f};
    return f;
}

static bool side_frames_same(const tide_side_frame *a, const tide_side_frame *b)
{
    return a->tick == b->tick && a->verified_tick == b->verified_tick && a->seconds == b->seconds && a->alpha == b->alpha
        && a->ping_ms == b->ping_ms && a->screen.x == b->screen.x && a->screen.y == b->screen.y && a->scale == b->scale
        && a->server == b->server && a->open == b->open && strcmp(a->room, b->room) == 0
        && memcmp(&a->devices, &b->devices, sizeof a->devices) == 0;
}

// How many of the made-up frames the side in `bytes` has, in order and as they were written: UINT32_MAX where one isn't
static uint32_t side_frames(const uint8_t *bytes, const uint32_t size, tide_side_about *about)
{
    char why[200] = "";
    tide_side *s = tide_side_load(&tide_game_api, bytes, size, about, why, sizeof why);
    if (!s) return UINT32_MAX;
    uint32_t n = 0;
    static tide_side_frame got;
    while (tide_side_next(s, &got)) {
        const tide_side_frame made = side_frame(n);
        if (!side_frames_same(&got, &made)) {
            tide_side_free(s);
            return UINT32_MAX;
        }
        n++;
    }
    tide_side_free(s);
    return n == about->frames ? n : UINT32_MAX;
}

// A player's side of a match (tide/recording.h): what their machine's local code read each frame, written as the match
// runs and read back the same; one cut short where its machine stopped reads to its last whole frame; a frame nothing
// changed in is a few bytes; bytes that aren't one, or are another build's, are refused; and whatever a file says, the
// frames it gives are in range.
TIDE_TEST(recording_a_players_side_is_read_back_frame_by_frame)
{
    const char *path = "tide-recording-test.side";
    remove(path);
    remove("tide-recording-test.2.side");
    tide_side_file *w = tide_side_create(&tide_game_api, 60u, path);
    TIDE_REQUIRE(w != NULL);
    tide_recording_status status;
    tide_side_status_of(w, &status);
    TIDE_CHECK(status.files == 0u && !status.recording); // Nothing is written before a frame
    const uint32_t frames = 120u;
    uint64_t quiet = 0;
    for (uint32_t i = 0; i < frames; i++) {
        const tide_side_frame f = side_frame(i);
        tide_side_status_of(w, &status);
        const uint64_t before = status.bytes;
        tide_side_write(w, 2u, &f);
        if (i == 5u) { // The same frame again: nothing of its devices is written
            tide_side_status_of(w, &status);
            const uint64_t moved = status.bytes;
            tide_side_end(w);
            tide_side_status_of(w, &status);
            TIDE_CHECK(!status.recording && status.files == 1u && moved > before);
            tide_side_write(w, 2u, &f); // A side begun again is the next file, whole by itself
            tide_side_write(w, 2u, &f);
            tide_side_status_of(w, &status);
            quiet = status.bytes;
            tide_side_write(w, 2u, &f);
            tide_side_status_of(w, &status);
            quiet = status.bytes - quiet;
            TIDE_CHECK(status.files == 2u && strcmp(status.path, "tide-recording-test.2.side") == 0);
            tide_side_end(w);
            tide_side_destroy(w);
            w = tide_side_create(&tide_game_api, 60u, path); // ...and the test's own, from its start
            TIDE_REQUIRE(w != NULL);
            for (uint32_t k = 0; k <= i; k++) {
                const tide_side_frame again = side_frame(k);
                tide_side_write(w, 2u, &again);
            }
        }
    }
    TIDE_CHECK(quiet == 40u); // Its size, and what it says but for its devices
    tide_side_status_of(w, &status);
    TIDE_CHECK(status.recording && !status.failed && status.ticks == frames);

    // Read while its machine still writes it: every frame so far, and it says it was never closed
    uint32_t size = 0;
    uint8_t *bytes = read_file(path, &size);
    TIDE_REQUIRE(bytes != NULL);
    tide_side_about about;
    TIDE_CHECK(side_frames(bytes, size, &about) == frames);
    TIDE_CHECK(about.unfinished && about.player == 2u && about.tick_rate == 60u && !about.other_build);
    TIDE_CHECK(about.first == side_frame(0).tick && about.last == side_frame(frames - 1u).tick);
    // Cut short in its last frame: the frames before it
    for (uint32_t cut = 1; cut <= 9u; cut += 4u) TIDE_CHECK(side_frames(bytes, size - cut, &about) == frames - 1u && about.unfinished);
    free(bytes);

    tide_side_destroy(w); // Ends it
    bytes = read_file(path, &size);
    TIDE_REQUIRE(bytes != NULL);
    TIDE_CHECK(side_frames(bytes, size, &about) == frames && !about.unfinished);

    // Another build of the same layout reads it, and says so; another layout's, another version's and bytes that
    // aren't a side are refused
    char why[200] = "";
    bytes[20] ^= 1u;
    TIDE_CHECK(side_frames(bytes, size, &about) == frames && about.other_build);
    bytes[20] ^= 1u;
    bytes[12] ^= 1u;
    TIDE_CHECK(tide_side_load(&tide_game_api, bytes, size, &about, why, sizeof why) == NULL && strstr(why, "laid out otherwise"));
    bytes[12] ^= 1u;
    bytes[8] = 9u;
    TIDE_CHECK(tide_side_load(&tide_game_api, bytes, size, &about, why, sizeof why) == NULL && strstr(why, "version 9"));
    bytes[8] = (uint8_t)TIDE_SIDE_VERSION;
    bytes[0] = 'X';
    TIDE_CHECK(tide_side_load(&tide_game_api, bytes, size, &about, why, sizeof why) == NULL && strstr(why, "isn't a player's side"));
    bytes[0] = 'T';
    TIDE_CHECK(tide_side_load(&tide_game_api, bytes, 40u, &about, why, sizeof why) == NULL);

    // Whatever a file says, what a frame's code is given is in range: a frame's seconds and blend, typed text's
    // count, a change that would write past the devices. The first frame starts at 64, its size, then its fields.
    const uint32_t first = 64u + 4u;
    const float huge = 1e30f;
    memcpy(bytes + first + 8u, &huge, 4);  // Its seconds
    memcpy(bytes + first + 12u, &huge, 4); // Its blend
    tide_side *s = tide_side_load(&tide_game_api, bytes, size, &about, why, sizeof why);
    TIDE_REQUIRE(s != NULL);
    static tide_side_frame got;
    TIDE_CHECK(tide_side_next(s, &got) && got.seconds == 1.0f && got.alpha == 1.0f);
    tide_side_free(s);
    // Every byte of the frames changed in turn: frames are read or the side ends there, with typed text never
    // counted past what it holds (under the sanitizer, nothing is read or written out of bounds)
    for (uint32_t at = 64u; at < size; at += 3u) {
        const uint8_t was = bytes[at];
        bytes[at] = (uint8_t)(was ^ 0xFFu);
        s = tide_side_load(&tide_game_api, bytes, size, &about, why, sizeof why);
        TIDE_REQUIRE(s != NULL);
        while (tide_side_next(s, &got)) {
            TIDE_CHECK(got.devices.keyboard.text.count <= TIDE_TEXT_MAX && got.seconds >= 0.0f && got.seconds <= 1.0f
                       && got.room[sizeof got.room - 1u] == '\0');
        }
        tide_side_free(s);
        bytes[at] = was;
    }
    free(bytes);

    // A file that can't be made says why, once, and nothing more is written
    w = tide_side_create(&tide_game_api, 60u, "no-such-folder-for-tide/side.side");
    TIDE_REQUIRE(w != NULL);
    const tide_side_frame f = side_frame(0);
    tide_side_write(w, 1u, &f);
    tide_side_write(w, 1u, &f);
    tide_side_status_of(w, &status);
    TIDE_CHECK(status.failed && status.why[0] && status.ticks == 0u);
    tide_side_destroy(w);
    remove(path);
    remove("tide-recording-test.2.side");
}
