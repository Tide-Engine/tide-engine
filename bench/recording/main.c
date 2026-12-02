// A match recorded and run again (tide/recording.h), measured: Duel's or Sumo's, played by bots at their own machines
// over the loopback network, each a client that predicts and is corrected as a player's is.
//
//   bench_recording_<game> record <file> [--players n] [--seconds s]   the match's ticks kept in the file as it runs
//   bench_recording_<game> replay <file>                                the file's ticks run again and checked
//   bench_recording_<game> threads <file>                               ...on one thread and on the pool's, side by side
//   bench_recording_<game> cost [--players n] [--seconds s]             a server's update with no recording and with one
//   bench_recording_<game> --quick [--expect 0x<hash>]                  twelve seconds of two players recorded, then run again
//
// `--threads 1` has the server tick, and the replay run, on this thread alone and not the pool's.
//
// The same build on desktop and under Node's WASI (cmake/run_wasi.mjs) reads and writes files in the folder it runs
// in, so a file one made is what the other replays: `replay` says SAME where every tick's world has the hash the
// recording's server had.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "tide/platform.h"
#include "tide/recording.h"
#include "tide/time.h"

#define MOST 8

typedef struct run run;

// Whose input a client samples, and the match, whose server knows where they are
typedef struct hand {
    int who;
    run *in;
    int32_t chose, asked; // Duel: the round a card was picked in, and the match begun again
} hand;

struct run {
    tide_loopback *net;
    tide_server *server;
    tide_client *players[MOST];
    hand hands[MOST];
    int count;
    double now;
    tide_recording_file *file;
    bool count_only;
    uint64_t records, record_bytes, server_ns, write_ns;
};

#ifdef RECORDING_SUMO
#define GAME "sumo"
#define GAME_MOST 8

static tide_entity ball_of(const tide_world *w, const int seat)
{
    for (uint32_t i = 0; i < w->entities.next_unused; i++) {
        const tide_entity e = tide_entity_in_slot(&w->entities, i);
        if (tide_has_Ball(w, e) && tide_get_Ball(w, e).seat == seat) return e;
    }
    return (tide_entity){0};
}

// For most of every four seconds, each to their own beat, a player heads for the middle of the ring charging and
// letting go; otherwise they roll one of eight ways (examples/sumo/test/sumo_test.c's players).
static void play(void *user, const uint32_t tick, void *input)
{
    static const float ways[8][2] = {{0, 1}, {0.7071f, 0.7071f}, {1, 0}, {0.7071f, -0.7071f}, {0, -1}, {-0.7071f, -0.7071f}, {-1, 0},
                                     {-0.7071f, 0.7071f}};
    const hand *mine = user;
    Controls controls = {0};
    const uint32_t beat = (tick + (uint32_t)mine->who * 37u) % 240u;
    int way = (int)((tick / 90u + (uint32_t)mine->who * 3u) % 8u);
    const tide_world *authority = tide_server_world(mine->in->server);
    const tide_entity ball = authority ? ball_of(authority, mine->who) : (tide_entity){0};
    if (beat < 150u && authority && tide_has_Ball(authority, ball)) {
        const tide_float3 at = tide_get_Box3D_Body(authority, ball).position;
        float most = -1e9f;
        for (int k = 0; k < 8; k++) {
            const float towards = -at.x * ways[k][0] - at.z * ways[k][1];
            if (towards > most) {
                most = towards;
                way = k;
            }
        }
    }
    controls.move = tide_f2(ways[way][0], ways[way][1]);
    controls.charge = beat >= 60u && beat < 110u;
    memcpy(input, &controls, sizeof controls);
}

static void act(run *r, const int who)
{
    (void)r;
    (void)who;
}

static void describe(const tide_world *w)
{
    int balls = 0, bodies = 0;
    for (uint32_t i = 0; i < w->entities.next_unused; i++) {
        const tide_entity e = tide_entity_in_slot(&w->entities, i);
        if (tide_has_Ball(w, e)) balls++;
        if (tide_has_Box3D_Body(w, e)) bodies++;
    }
    printf("  the ring at its end: %d balls among %d bodies\n", balls, bodies);
}
#else
#define GAME "duel"
#define GAME_MOST 2

// A player keeps their distance from the other, aims at them, fires in bursts, and jumps and blocks to a beat of
// their own
static void play(void *user, const uint32_t tick, void *input)
{
    const hand *mine = user;
    Controls controls = {.aim = {mine->who == 0 ? 1.0f : -1.0f, 0.0f}};
    const tide_world *w = tide_server_world(mine->in->server);
    const tide_entity me = mine->who == 0 ? w->Duel.blue : w->Duel.orange, them = mine->who == 0 ? w->Duel.orange : w->Duel.blue;
    if (tide_has_Body(w, me) && tide_has_Body(w, them)) {
        const tide_float2 at = tide_get_Body(w, me).position, to = tide_get_Body(w, them).position;
        const float dx = to.x - at.x, dy = to.y - at.y, far = sqrtf(dx * dx + dy * dy);
        if (far > 1.0f) controls.aim = tide_f2(dx / far, dy / far);
        const float near = 140.0f + (float)((tick / 150u + (uint32_t)mine->who) % 4u) * 40.0f;
        const float side = dx < 0.0f ? -1.0f : 1.0f, apart = dx < 0.0f ? -dx : dx;
        controls.move = apart > near + 120.0f ? side : apart < near ? -side : (tick / 40u + (uint32_t)mine->who) % 3u == 0u ? side : 0.0f;
    }
    controls.jump = (tick + (uint32_t)mine->who * 31u) % 75u < 5u;
    controls.fire = (tick + (uint32_t)mine->who * 17u) % 60u < 38u;
    controls.block = (tick + (uint32_t)mine->who * 53u) % 210u < 14u;
    memcpy(input, &controls, sizeof controls);
}

static void send(run *r, const int who, const uint32_t id, const tide_entity target, const int32_t a, const int32_t b, const int fields)
{
    uint8_t bytes[TIDE_COMMAND_BYTES];
    tide_bits bits = {bytes, sizeof bytes, 0, false};
    tide_bits_put(&bits, id, 16);
    tide_bits_put(&bits, (uint32_t)target.birth, 32);
    tide_bits_put(&bits, (uint32_t)(target.birth >> 32), 32);
    tide_bits_put(&bits, (uint32_t)target.lineage, 32);
    tide_bits_put(&bits, (uint32_t)(target.lineage >> 32), 32);
    tide_bits_put_varint(&bits, tide_zigzag(a));
    if (fields > 1) tide_bits_put_varint(&bits, tide_zigzag(b));
    (void)tide_client_send_command(r->players[who], bytes, tide_bits_end(&bits));
}

// What a player does at the game's menus, as commands: one alone picks practice, the round's loser picks a card,
// and the first asks for another match when one is over
static void act(run *r, const int who)
{
    const tide_world *w = tide_server_world(r->server);
    hand *mine = &r->hands[who];
    if (tide_client_status_of(r->players[who]).state != TIDE_SESSION_CONNECTED) return;
    if (r->count == 1 && w->Duel.attract && mine->asked != -w->Duel.match) {
        mine->asked = -w->Duel.match;
        send(r, who, TIDE_COMMAND_ID_Practice, (tide_entity){0}, w->Duel.match, 0, 1);
    } else if (w->Duel.phase == Phase_Draft && w->Duel.draftSide == who && w->Duel.timer <= 0.4f && mine->chose != w->Duel.round) {
        mine->chose = w->Duel.round;
        send(r, who, TIDE_COMMAND_ID_ChooseCard, who == 0 ? w->Duel.blue : w->Duel.orange, w->Duel.round,
             (w->Duel.round + who) % 3, 2);
    } else if (w->Duel.phase == Phase_Finished && who == 0 && w->Duel.timer <= 2.0f && mine->asked != w->Duel.match) {
        mine->asked = w->Duel.match;
        send(r, who, TIDE_COMMAND_ID_Rematch, (tide_entity){0}, w->Duel.match, 0, 1);
    }
}

static void describe(const tide_world *w)
{
    printf("  the duel at its end: match %d, round %d, %d to %d\n", (int)w->Duel.match, (int)w->Duel.round, (int)w->Duel.scoreBlue,
           (int)w->Duel.scoreOrange);
}
#endif

static uint64_t entropy_at;
static uint64_t entropy(void)
{
    entropy_at += UINT64_C(0x9e3779b97f4a7c15);
    return entropy_at;
}

static void journal(void *user, const uint32_t tick, const uint8_t *record, const uint32_t size)
{
    run *r = user;
    r->records++;
    r->record_bytes += size;
    if (r->count_only) return;
    const uint64_t began = tide_time_now_ns();
    tide_recording_tick(r->file, tick, record, size);
    r->write_ns += tide_time_now_ns() - began;
}

// A server, recorded where `path` says, counted only (its ticks' records made and let go) or neither, and its
// players, who join half a second apart
static bool start(run *r, const int players, const char *path, const bool count_only, const tide_jobs *jobs)
{
    *r = (run){.net = tide_loopback_create(9100u + (uint32_t)players), .count = players, .count_only = count_only};
    tide_loopback_set_conditions(r->net, (tide_net_conditions){.latency = 0.03, .jitter = 0.01, .loss = 0.02});
    entropy_at = 0;
    if (path) {
        r->file = tide_recording_create(&(tide_recording_desc){.game = &tide_game_api, .path = path});
        if (!r->file) return false;
    }
    r->server = tide_server_create(&(tide_server_desc){.game = &tide_game_api, .tick_rate = 60, .jobs = jobs,
                                                       .seed = 0x51d0u + (uint32_t)players, .entropy = entropy,
                                                       .journal = path || count_only ? journal : NULL, .journal_user = r,
                                                       .transports = {tide_loopback_endpoint(r->net, 1)}}, r->now);
    if (!r->server) return false;
    tide_recording_begin(r->file, tide_server_world(r->server), tide_server_tick(r->server));
    return true;
}

static void advance(run *r)
{
    r->now += 1.0 / 60;
    tide_loopback_set_time(r->net, r->now);
    for (int i = 0; i < r->count; i++) {
        if (!r->players[i]) continue;
        act(r, i);
        tide_client_update(r->players[i], r->now);
    }
    const uint64_t began = tide_time_now_ns();
    tide_server_update(r->server, r->now);
    r->server_ns += tide_time_now_ns() - began;
}

static bool play_for(run *r, const double seconds)
{
    const int updates = (int)(seconds * 60.0);
    for (int i = 0; i < updates; i++) {
        const int who = i / 30;
        if (i % 30 == 0 && who < r->count) {
            r->hands[who] = (hand){.who = who, .in = r};
            r->players[who] = tide_client_create(&(tide_client_desc){.game = &tide_game_api,
                                                                    .transport = tide_loopback_endpoint(r->net, (uint32_t)who + 2u),
                                                                    .server = tide_loopback_address(1), .lead = 2, .sample = play,
                                                                    .user = &r->hands[who]}, r->now);
            if (!r->players[who]) return false;
        }
        advance(r);
    }
    for (int i = 0; i < r->count; i++) {
        if (tide_client_status_of(r->players[i]).state != TIDE_SESSION_CONNECTED) {
            fprintf(stderr, "player %d isn't in the match at its end\n", i + 1);
            return false;
        }
    }
    return true;
}

static void finish(run *r)
{
    for (int i = 0; i < r->count; i++) tide_client_destroy(r->players[i]);
    tide_server_destroy(r->server);
    tide_recording_destroy(r->file);
    tide_loopback_destroy(r->net);
}

// The match recorded in `path`. Its last world's hash in `hash`.
static bool record(const char *path, const int players, const double seconds, const bool one_thread, uint64_t *hash)
{
    run r;
    if (!start(&r, players, path, false, one_thread ? NULL : tide_platform_jobs()) || !play_for(&r, seconds)) return false;
    uint32_t resyncs = 0;
    for (int i = 0; i < r.count; i++) resyncs += tide_client_status_of(r.players[i]).resyncs;
    const tide_world *w = tide_server_world(r.server);
    *hash = tide_game_api.hash_world(w);
    const uint32_t ticks = tide_server_tick(r.server);
    tide_recording_end(r.file);
    tide_recording_status status;
    tide_recording_status_of(r.file, &status);
    printf(GAME " with %d player%s, %u ticks (%.0f s at 60 a second):\n", players, players == 1 ? "" : "s", (unsigned)ticks,
           (double)ticks / 60.0);
    describe(w);
    if (status.failed || status.ticks != ticks) {
        fprintf(stderr, "%s: %s\n", status.path, status.failed ? status.why : "not every tick was recorded");
        finish(&r);
        return false;
    }
    const uint64_t of_ticks = status.bytes - status.start_bytes;
    printf("  %s: %llu bytes, %llu of them its starting world and head\n", status.path, (unsigned long long)status.bytes,
           (unsigned long long)status.start_bytes);
    printf("  %.1f bytes a tick, %.2f MB an hour; the world packed whole at its end is %u bytes\n", (double)of_ticks / ticks,
           (double)of_ticks / ticks * 216000.0 / 1e6, (unsigned)tide_game_api.pack_world(w, NULL, 0));
    printf("  final world hash 0x%016llx; the server ran on %s, and its players were sent their world again %u times\n",
           (unsigned long long)*hash, one_thread ? "one thread" : "the pool's threads", (unsigned)resyncs);
    finish(&r);
    return true;
}

typedef struct read_back {
    uint64_t hash;
    uint32_t worlds;
} read_back;

static bool world_read(void *user, const tide_replayed_tick *tick)
{
    read_back *back = user;
    back->worlds++;
    if (tick->tick == tick->last) back->hash = tide_game_api.hash_world(tick->world);
    return true;
}

// The file's ticks run again. 0 the same, 1 not, 2 not replayed at all.
static int replay(const char *path, const bool one_thread, uint64_t *hash)
{
    tide_recording_replayed found;
    read_back back = {0};
    const uint64_t began = tide_time_now_ns();
    tide_recording_replay_file(&(tide_recording_replay_desc){.game = &tide_game_api, .jobs = one_thread ? NULL : tide_platform_jobs(),
                                                             .user = &back, .world = world_read}, path, &found);
    const double seconds = (double)(tide_time_now_ns() - began) * 1e-9;
    char text[512];
    tide_recording_replayed_text(&found, text, sizeof text);
    printf("%s: %s\n", path, text);
    if (!found.loaded) return 2;
    if (hash) *hash = back.hash;
    printf("  %u ticks in %.3f s: %.0f ticks a second, %.1f times the match's rate, on %s; final world hash 0x%016llx\n",
           (unsigned)found.replayed, seconds, seconds > 0 ? found.replayed / seconds : 0.0,
           seconds > 0 ? found.replayed / seconds / 60.0 : 0.0, one_thread ? "one thread" : "the pool's threads",
           (unsigned long long)back.hash);
    return found.same ? 0 : 1;
}

static uint32_t u32_at(const uint8_t *at)
{
    return (uint32_t)at[0] | (uint32_t)at[1] << 8 | (uint32_t)at[2] << 16 | (uint32_t)at[3] << 24;
}

// The file's ticks run in two worlds side by side, one on this thread and one on the pool's: the first tick after
// which their hashes differ, and which hashed part of the world it is. Threads may not change a world
// (AGENTS.md, Determinism), so anything this finds is a bug in what the tick ran, not in the recording. 0 for none.
static int threads(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 2;
    uint8_t *b = NULL;
    uint32_t size = 0;
    for (;;) {
        uint8_t *more = realloc(b, size + 65536u);
        if (!more) return 2;
        b = more;
        const size_t n = fread(b + size, 1, 65536u, f);
        size += (uint32_t)n;
        if (n < 65536u) break;
    }
    fclose(f);
    // Its head (tide/recording.h): to the layout's size, the layout, then the first world packed and whole
    if (size < 76u || memcmp(b, "TIDETIME", 8) != 0 || u32_at(b + 8) != TIDE_RECORDING_STREAMED || u32_at(b + 64) != 1u) return 2;
    uint32_t at = 68u;
    at += 4u + u32_at(b + at);
    const uint32_t world_size = u32_at(b + at);
    at += 4u;
    tide_world *one = calloc(1, sizeof *one), *pool = calloc(1, sizeof *pool);
    if (!one || !pool || !tide_game_api.unpack_delta(one, NULL, b + at, world_size)
        || !tide_game_api.unpack_delta(pool, NULL, b + at, world_size)) return 2;
    at += world_size;
    at += 4u + u32_at(b + at);
    uint32_t ticks = 0;
    int found = 0;
    while (!found && at + 4u <= size) {
        const uint32_t n = u32_at(b + at);
        at += 4u;
        if (!n || at + n > size) break;
        uint64_t expected = 0, got = 0; // Against each other here, not the recording's server
        if (tide_replay_check(&tide_game_api, one, b + at, n, NULL, &expected, &got) == TIDE_REPLAY_UNREADABLE
            || tide_replay_check(&tide_game_api, pool, b + at, n, tide_platform_jobs(), &expected, &got) == TIDE_REPLAY_UNREADABLE) {
            return 2;
        }
        ticks++;
        at += n;
        if (tide_game_api.hash_world(one) == tide_game_api.hash_world(pool)) continue;
        found = 1;
        printf("%s: after tick %u the world ticked on the pool's threads has another hash than the one ticked on one thread\n",
               path, (unsigned)ticks);
        printf("  entities %s, heaps %s, commands %s, inputs %s\n",
               tide_entities_hash(1, &one->entities) == tide_entities_hash(1, &pool->entities) ? "the same" : "DIFFER",
               tide_heaps_hash(1, &one->heap) == tide_heaps_hash(1, &pool->heap) ? "the same" : "DIFFER",
               tide_queue_hash(1, &one->commands) == tide_queue_hash(1, &pool->commands) ? "the same" : "DIFFER",
               memcmp(one->inputs, pool->inputs, sizeof one->inputs) == 0 ? "the same" : "DIFFER");
        for (uint32_t slot = 0; slot < tide_heap_count; slot++) {
            const tide_heap *x = tide_heaps_of(&one->heap, tide_heap_ids[slot]), *y = tide_heaps_of(&pool->heap, tide_heap_ids[slot]);
            if (tide_heap_hash(1, x) == tide_heap_hash(1, y)) continue;
            printf("  heap %u: %u and %u places, %llu and %llu bytes handed out, its places %s\n", (unsigned)tide_heap_ids[slot],
                   (unsigned)x->pages, (unsigned)y->pages, (unsigned long long)x->taken, (unsigned long long)y->taken,
                   x->pages == y->pages && memcmp(x->place, y->place, x->pages * sizeof *x->place) == 0 ? "the same" : "DIFFER");
        }
    }
    if (!found) printf("%s: %u ticks, the same on one thread and on the pool's\n", path, (unsigned)ticks);
    tide_game_api.free_world(one);
    tide_game_api.free_world(pool);
    free(one);
    free(pool);
    free(b);
    return found;
}

// The same match three times: with no recording, with each tick's record made and let go, and kept in a file. What
// the server's updates took in each, the least of `rounds` runs.
static bool cost(const int players, const double seconds, const bool one_thread)
{
    static const char *const names[3] = {"no recording", "records made and let go", "recorded in a file"};
    double least[3] = {0}, write = 0;
    uint64_t hashes[3] = {0};
    uint32_t ticks = 0;
    // A run nobody counts first, and each round in another order: a process's first match is quicker than its later
    // ones (Sumo's, whose physics keeps one arena for the process), which would otherwise be the first kind's alone
    for (int round = -1; round < 3; round++) {
        for (int turn = 0; turn < 3; turn++) {
            const int kind = (turn + (round < 0 ? 0 : round)) % 3;
            run r;
            if (!start(&r, players, kind == 2 ? "bench-recording-cost.recording" : NULL, kind == 1, one_thread ? NULL : tide_platform_jobs())
                || !play_for(&r, seconds)) return false;
            ticks = tide_server_tick(r.server);
            hashes[kind] = tide_game_api.hash_world(tide_server_world(r.server));
            const double each = (double)r.server_ns / ticks;
            if (round < 0) {
                finish(&r);
                break;
            }
            if (round == 0 || each < least[kind]) {
                least[kind] = each;
                if (kind == 2) write = (double)r.write_ns / ticks;
            }
            finish(&r);
        }
    }
    remove("bench-recording-cost.recording");
    printf(GAME " with %d player%s, %u ticks on %s, the server's update a tick (the least of 3 runs):\n", players,
           players == 1 ? "" : "s", (unsigned)ticks, one_thread ? "one thread" : "the pool's threads");
    for (int kind = 0; kind < 3; kind++) {
        printf("  %-24s %9.1f us%s\n", names[kind], least[kind] / 1e3, hashes[kind] == hashes[0] ? "" : "  (ANOTHER WORLD)");
    }
    printf("  of the last, writing a tick's record to the file and giving it to the system: %.2f us\n", write / 1e3);
    return hashes[1] == hashes[0] && hashes[2] == hashes[0];
}

int main(int argc, char **argv)
{
    int players = 2;
    double seconds = 60;
    bool one_thread = false, quick = false, expects = false;
    uint64_t expect = 0;
    const char *mode = NULL, *path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--players") == 0 && i + 1 < argc) players = atoi(argv[++i]);
        else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) seconds = atof(argv[++i]);
        else if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) one_thread = atoi(argv[++i]) == 1;
        else if (strcmp(argv[i], "--quick") == 0) quick = true;
        else if (strcmp(argv[i], "--expect") == 0 && i + 1 < argc) {
            expect = strtoull(argv[++i], NULL, 16);
            expects = true;
        } else if (!mode && argv[i][0] != '-') mode = argv[i];
        else if (!path && argv[i][0] != '-') path = argv[i];
        else mode = "";
    }
    const bool takes_file = mode && (strcmp(mode, "record") == 0 || strcmp(mode, "replay") == 0 || strcmp(mode, "threads") == 0);
    if (players < 1 || players > GAME_MOST || seconds <= 0 || (!quick && !mode) || (quick && mode) || (takes_file && !path)
        || (mode && !takes_file && strcmp(mode, "cost") != 0)) {
        fprintf(stderr, "usage: record <file> | replay <file> | threads <file> | cost | --quick [--expect 0x<hash>], with "
                        "--players 1 to %d, --seconds <s> and --threads 1\n", GAME_MOST);
        return 2;
    }
    uint64_t hash = 0, again = 0;
    if (quick) {
        // Recorded, then run again from the file: every tick the same, and the world every platform ends with
        const char *file = "bench-recording-" GAME ".recording";
        if (!record(file, 2, 12, one_thread, &hash)) return 1;
        const int replayed = replay(file, one_thread, &again);
        remove(file);
        if (replayed != 0 || again != hash) {
            fprintf(stderr, "the recording didn't run again the same\n");
            return 1;
        }
        if (expects && hash != expect) {
            fprintf(stderr, "the match ended with the world 0x%016llx, not 0x%016llx\n", (unsigned long long)hash,
                    (unsigned long long)expect);
            return 1;
        }
        return 0;
    }
    if (strcmp(mode, "record") == 0) return record(path, players, seconds, one_thread, &hash) ? 0 : 1;
    if (strcmp(mode, "threads") == 0) return threads(path);
    if (strcmp(mode, "replay") == 0) return replay(path, one_thread, NULL);
    return cost(players, seconds, one_thread) ? 0 : 1;
}
