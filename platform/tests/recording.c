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
