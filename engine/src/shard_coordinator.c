#include "tide/shard_coordinator.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shard_map.h"
#include "tide/shard_agent.h"

// See tide/shard_coordinator.h. It keeps, outside every world: which shard
// owns each advertised logical entity (the exact-key directory), which messages of each shard it
// carried and acknowledged, the players of the world, and the regions.

#define SPLIT_EVERY 30u          // Updates between looks at whether a region should split or merge
#define BUSY_SMOOTHING 0.05      // How much of a shard's busy share its last report makes
#define BUSY_SETTLING 120u       // Reports before a shard's busy share is anything to go by
#define PLAYER_AWAY_SECONDS 20.0 // How long a player of the world on no shard has to come back before PlayerLeft
#define SAVE_MAGIC 0x53444854u   // "THDS"
#define SAVE_VERSION 7u
#define SAVE_IDENTITY 61u // After the magic and the version: simulation, layout, world, sequence, flags
#define SAVE_SEALED 1u

typedef struct sighting {
    uint32_t player, shard, count;
    tide_shard_box box;
} sighting;

typedef struct cshard {
    bool used;
    bool region; // The root has none, nor a retiring shard
    tide_shard_box box;
    // A region merged into another's (`into`): it gives up what it owns, then
    // ends, and its id is never another's (receivers know its messages' numbers)
    bool retiring, gone;
    uint32_t into;
    uint64_t match; // What its host knows it by, for players' routes

    // What its last report said
    bool heard;        // Any report yet
    uint32_t applied;  // The last batch it applied
    uint32_t tick;
    uint32_t injected; // Messages handed it and not yet applied
    tide_shard_status status;
    double busy;          // Its busy share, smoothed over its reports...
    uint32_t busy_heard;  // ...of this many since its region last changed
    uint32_t *connected; // PlayerIDs...
    uint64_t *cookies;   // ...and their cookies
    uint32_t connected_count, connected_room;
    sighting *presence;
    uint32_t presence_count, presence_room;
    tide_writer outbox; // Its messages reported and not yet carried (outbox records)
    tide_writer ghosts; // ...and its ghost messages (u32 to, u32 size, bytes)
    bool sampled;       // Where its entities are, for a split
    tide_shard_box spread;
    double (*points)[3];
    uint32_t point_count;
    uint8_t *world; // Its checkpoint, while one's gathered
    uint32_t world_size, world_tick;

    uint32_t delivered; // Its messages carried, through this number...
    uint32_t acked;     // ...and acknowledged
    uint32_t arrival;   // The batch of instructions with the last ARRIVE it was given, until it applied it

    // Its next instructions
    uint32_t batch; // The last it was given
    uint8_t flags;
    tide_writer injects;
    uint32_t inject_count;
    tide_writer admits;
    uint32_t admit_count;
    tide_writer held;
    uint32_t held_count;
    uint32_t sample_stride;
    bool sample_asked;
} cshard;

typedef struct roster {
    uint64_t cookie;
    bool here;
    bool away; // ...though on no shard since `away_since`: they've a while to come back
    double away_since;
    uint32_t home;
    uint64_t route; // The route the shards were last told (its hash)...
    uint32_t *follows; // ...and the shards it names
    uint32_t follow_count, follow_room;
} roster;

typedef enum checkpoint_state { CHECKPOINT_IDLE, CHECKPOINT_GATHERING, CHECKPOINT_KEEPING } checkpoint_state;

struct tide_shard_coordinator {
    tide_shard_coordinator_desc desc;
    double now;
    uint64_t updates;
    cshard *shards;
    uint32_t count, room;
    map64 directory; // Entity key to the shard it last went to
    map64 pending_arrivals; // This step's in-flight births, not persistent history
    bool pending_arrivals_valid;
    roster *players;
    uint32_t player_count;
    // The regions as they are (each change, a version), and each region's
    // neighbours as of `neighbours_of`
    uint64_t map_version, neighbours_of;
    bool map_due; // A region's match changed since the map was last sent
    uint32_t *neighbour_first, *neighbours;
    // Checkpoints: when the last was made; whether the shape changed since;
    // a change waiting for one to be kept before it's told (the map, and
    // messages: u32 shard, u32 size, bytes)
    checkpoint_state checkpoint;
    tide_writer head; // Its own part of the checkpoint being gathered, as it was when it began
    double checkpointed;
    uint64_t world_id[2]; // The world's name, in every checkpoint of it
    uint32_t sequence;    // The last checkpoint's number
    bool changed;
    bool tell_after;
    tide_writer told_after;
    tide_writer players_after; // Lifecycle notifications committed in the checkpoint before the root applies them
    uint64_t reshaped; // The update it last looked at splitting and merging
    // Its actions since the last step, and the bytes they point into
    tide_shard_action *actions;
    uint32_t action_count, action_room;
    uint8_t **action_bytes;
    uint32_t action_bytes_count, action_bytes_room;
};

// ---------------------------------------------------------------------------
// Instructions

static void inject(tide_shard_coordinator *c, const uint32_t to, const uint8_t *data, const uint32_t size)
{
    if (to >= c->count || !c->shards[to].used) return;
    cshard *sh = &c->shards[to];
    sh->injects.grows = true;
    tide_write_u32(&sh->injects, size);
    tide_write_bytes(&sh->injects, data, size);
    if (sh->injects.overflow) tide_out_of_memory();
    sh->inject_count++;
}

static void admit(tide_shard_coordinator *c, const uint32_t to, const uint32_t player, const uint64_t cookie)
{
    cshard *sh = &c->shards[to];
    sh->admits.grows = true;
    tide_write_u32(&sh->admits, tide_player_from_index((int32_t)player).id);
    tide_write_u64(&sh->admits, cookie);
    sh->admit_count++;
}

static void admit_everywhere(tide_shard_coordinator *c, const uint32_t player)
{
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].used) admit(c, i, player, c->players[player].cookie);
    }
}

static bool near(const tide_shard_coordinator *c, const cshard *a, const cshard *b)
{
    return tide_shard_box_near(&a->box, &b->box, c->desc.range, c->desc.dims);
}

// Where each shard's ghosts go: a region's to its neighbours, the root's (and
// a retiring shard's) to every region
static void write_targets(const tide_shard_coordinator *c, const uint32_t from, tide_writer *w)
{
    const cshard *a = &c->shards[from];
    const uint32_t at = w->size;
    tide_write_u32(w, 0u);
    uint32_t count = 0;
    for (uint32_t b = 0; b < c->count; b++) {
        const cshard *t = &c->shards[b];
        if (b == from || !t->used || !t->region || (from != TIDE_SHARD_ROOT && a->region && !near(c, a, t))) continue;
        tide_write_u32(w, b);
        tide_write_u8(w, 1u);
        tide_write_bytes(w, t->box.lo, sizeof t->box.lo);
        tide_write_bytes(w, t->box.hi, sizeof t->box.hi);
        count++;
    }
    if (!w->overflow) tide_shard_patch_u32(w->data + at, count);
}

static void retarget(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].used) c->shards[i].flags |= TIDE_SHARD_DO_TARGETS;
    }
}

uint8_t *tide_shard_coordinator_instructions(tide_shard_coordinator *c, const uint32_t shard, uint32_t *size)
{
    *size = 0;
    if (!c || shard >= c->count || !c->shards[shard].used) return NULL;
    cshard *sh = &c->shards[shard];
    if (!sh->inject_count && !sh->admit_count && !sh->flags && !sh->held_count && !sh->sample_stride) return NULL;
    uint8_t flags = sh->flags;
    if (sh->held_count) flags |= TIDE_SHARD_DO_HELD;
    if (sh->sample_stride) flags |= TIDE_SHARD_DO_SAMPLE;
    tide_writer w = {.grows = true};
    tide_write_u32(&w, TIDE_SHARD_INSTRUCTIONS);
    tide_write_u32(&w, ++sh->batch);
    tide_write_u8(&w, flags);
    tide_write_u32(&w, sh->inject_count);
    tide_write_bytes(&w, sh->injects.data, sh->injects.size);
    tide_write_u32(&w, sh->admit_count);
    tide_write_bytes(&w, sh->admits.data, sh->admits.size);
    if (flags & TIDE_SHARD_DO_TARGETS) write_targets(c, shard, &w);
    if (flags & TIDE_SHARD_DO_SAMPLE) tide_write_u32(&w, sh->sample_stride);
    if (flags & TIDE_SHARD_DO_HELD) {
        tide_write_u32(&w, sh->held_count);
        tide_write_bytes(&w, sh->held.data, sh->held.size);
    }
    if (w.overflow) tide_out_of_memory();
    sh->injects.size = sh->admits.size = sh->held.size = 0;
    sh->inject_count = sh->admit_count = sh->held_count = 0;
    sh->flags = 0;
    sh->sample_stride = 0;
    *size = w.size;
    return w.data;
}

// ---------------------------------------------------------------------------
// The world's shape

static void write_regions(const tide_shard_coordinator *c, tide_writer *w)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < c->count; i++) count += c->shards[i].used && c->shards[i].region;
    tide_write_u32(w, count);
    for (uint32_t i = 0; i < c->count; i++) {
        const cshard *sh = &c->shards[i];
        if (!sh->used || !sh->region) continue;
        tide_write_u32(w, i);
        tide_write_bytes(w, sh->box.lo, sizeof sh->box.lo);
        tide_write_bytes(w, sh->box.hi, sizeof sh->box.hi);
        tide_write_u64(w, sh->match);
    }
}

// A CONFIG message: shard identity, public birth clock, and regions
static uint8_t *config_for(const tide_shard_coordinator *c, const uint32_t id, uint32_t *size)
{
    tide_writer w = {.grows = true};
    tide_shard_header(&w, TIDE_SHARD_CONFIG, TIDE_SHARD_ORCHESTRATOR, 0u);
    tide_write_u32(&w, id);
    tide_write_u8(&w, id == TIDE_SHARD_ROOT ? TIDE_SHARD_ROOT_ROLE : TIDE_SHARD_REGION);
    tide_write_u64(&w, c->shards[TIDE_SHARD_ROOT].status.identity_clock ? c->shards[TIDE_SHARD_ROOT].status.identity_clock : 1u);
    write_regions(c, &w);
    if (w.overflow) tide_out_of_memory();
    *size = w.size;
    return w.data;
}

static uint32_t new_shard(tide_shard_coordinator *c)
{
    if (c->count == c->room) {
        const uint32_t room = c->room ? c->room * 2u : 8u;
        cshard *grown = realloc(c->shards, room * sizeof *grown);
        if (!grown) tide_out_of_memory();
        memset(grown + c->room, 0, (room - c->room) * sizeof *grown);
        c->shards = grown;
        c->room = room;
    }
    return c->count++;
}

static void free_shard(cshard *sh)
{
    free(sh->connected);
    free(sh->cookies);
    free(sh->presence);
    free(sh->outbox.data);
    free(sh->ghosts.data);
    free(sh->points);
    free(sh->world);
    free(sh->injects.data);
    free(sh->admits.data);
    free(sh->held.data);
}

// ---------------------------------------------------------------------------
// Actions

static uint8_t *keep_bytes(tide_shard_coordinator *c, uint8_t *bytes)
{
    if (c->action_bytes_count == c->action_bytes_room) {
        c->action_bytes_room = c->action_bytes_room ? c->action_bytes_room * 2u : 16u;
        c->action_bytes = realloc(c->action_bytes, c->action_bytes_room * sizeof *c->action_bytes);
        if (!c->action_bytes) tide_out_of_memory();
    }
    c->action_bytes[c->action_bytes_count++] = bytes;
    return bytes;
}

static tide_shard_action *act(tide_shard_coordinator *c, const tide_shard_action_kind kind, const uint32_t shard)
{
    if (c->action_count == c->action_room) {
        c->action_room = c->action_room ? c->action_room * 2u : 16u;
        c->actions = realloc(c->actions, c->action_room * sizeof *c->actions);
        if (!c->actions) tide_out_of_memory();
    }
    tide_shard_action *a = &c->actions[c->action_count++];
    *a = (tide_shard_action){.kind = kind, .shard = shard};
    return a;
}

static void clear_actions(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->action_bytes_count; i++) free(c->action_bytes[i]);
    c->action_bytes_count = 0;
    c->action_count = 0;
}

uint32_t tide_shard_coordinator_actions(const tide_shard_coordinator *c, const tide_shard_action **out)
{
    *out = c ? c->actions : NULL;
    return c ? c->action_count : 0u;
}

// A shard started anew from its CONFIG, at `tick`
static void start_anew(tide_shard_coordinator *c, const uint32_t id, const uint32_t tick)
{
    uint32_t size;
    uint8_t *config = keep_bytes(c, config_for(c, id, &size));
    tide_shard_action *a = act(c, TIDE_SHARD_ACTION_START, id);
    a->config = config;
    a->config_size = size;
    a->tick = tick;
    c->shards[id].used = true;
    c->shards[id].flags |= TIDE_SHARD_DO_TARGETS;
}

// The regions as they are, to every shard
static void send_map(tide_shard_coordinator *c)
{
    c->map_due = false;
    tide_writer w = {.grows = true};
    tide_shard_header(&w, TIDE_SHARD_MAP, TIDE_SHARD_ORCHESTRATOR, 0u);
    write_regions(c, &w);
    if (w.overflow) tide_out_of_memory();
    for (uint32_t i = 0; i < c->count; i++) inject(c, i, w.data, w.size);
    free(w.data);
}

// The regions, told every shard: at once, or once a checkpoint of them is
// kept, when checkpoints are made, so no record depends on a shape none has
static void tell_map(tide_shard_coordinator *c)
{
    c->map_version++;
    c->changed = true;
    send_map(c);
    retarget(c);
}

static void reshaped(tide_shard_coordinator *c)
{
    c->changed = true;
    if (c->desc.checkpoints) c->tell_after = true;
    else tell_map(c);
}

// A message told once the change it's part of is in a kept checkpoint
static void tell_after(tide_shard_coordinator *c, const uint32_t to, const uint8_t *data, const uint32_t size)
{
    if (!c->desc.checkpoints) {
        inject(c, to, data, size);
        return;
    }
    c->told_after.grows = true;
    tide_write_u32(&c->told_after, to);
    tide_write_u32(&c->told_after, size);
    tide_write_bytes(&c->told_after, data, size);
}

// ---------------------------------------------------------------------------
// Creating, loading

static bool setup(tide_shard_coordinator *c, const tide_shard_coordinator_desc *desc, const double now)
{
    if (!desc || !desc->dims || desc->dims > 3u || !(desc->range > 0.0)) return false;
    c->desc = *desc;
    c->now = now;
    c->checkpointed = now;
    c->player_count = desc->players;
    c->world_id[0] = desc->world_id[0];
    c->world_id[1] = desc->world_id[1];
    c->players = tide_alloc_zeroed(c->player_count ? c->player_count : 1u, sizeof *c->players);
    return true;
}

tide_shard_coordinator *tide_shard_coordinator_create(const tide_shard_coordinator_desc *desc, const double now)
{
    tide_shard_coordinator *c = calloc(1, sizeof *c);
    if (!c || !setup(c, desc, now)) {
        free(c);
        return NULL;
    }
    // The root, then a region for each cell of the split world; a world of one
    // cell is the root's alone, which splits as it fills
    const uint32_t root = new_shard(c);

    uint32_t n[3];
    for (uint32_t k = 0; k < 3u; k++) n[k] = desc->split[k] ? desc->split[k] : 1u;
    if (desc->dims == 2u) n[2] = 1u;
    if (n[0] * n[1] * n[2] == 1u) {
        cshard *sh = &c->shards[root];
        sh->region = true;
        for (uint32_t k = 0; k < 3u; k++) {
            sh->box.lo[k] = -INFINITY;
            sh->box.hi[k] = INFINITY;
        }
        n[0] = n[1] = n[2] = 0u;
    }
    for (uint32_t z = 0; z < n[2]; z++) {
        for (uint32_t y = 0; y < n[1]; y++) {
            for (uint32_t x = 0; x < n[0]; x++) {
                const uint32_t id = new_shard(c);
                cshard *sh = &c->shards[id];
                sh->region = true;
                const uint32_t cell[3] = {x, y, z};
                for (uint32_t k = 0; k < 3u; k++) {
                    const double lo = desc->world.lo[k], hi = desc->world.hi[k];
                    const double step = (hi - lo) / (double)n[k];
                    // The outer edges reach past the world, so what goes outside it stays in a region
                    sh->box.lo[k] = cell[k] == 0 ? -INFINITY : lo + step * (double)cell[k];
                    sh->box.hi[k] = cell[k] == n[k] - 1u ? INFINITY : lo + step * (double)(cell[k] + 1u);
                    if (k == 2 && desc->dims == 2u) {
                        sh->box.lo[k] = -INFINITY;
                        sh->box.hi[k] = INFINITY;
                    }
                }
                sh->used = true; // So the regions written into configs have it

            }
        }
    }
    for (uint32_t i = 0; i < c->count; i++) start_anew(c, i, 0u);
    c->map_version = 1;
    c->changed = true; // A first checkpoint, of the world as it starts
    return c;
}

void tide_shard_coordinator_destroy(tide_shard_coordinator *c)
{
    if (!c) return;
    for (uint32_t i = 0; i < c->count; i++) free_shard(&c->shards[i]);
    free(c->shards);
    for (uint32_t p = 0; p < c->player_count; p++) free(c->players[p].follows);
    free(c->players);
    free(c->neighbour_first);
    free(c->neighbours);
    free(c->told_after.data);
    free(c->players_after.data);
    free(c->head.data);
    clear_actions(c);
    free(c->actions);
    free(c->action_bytes);
    map_free(&c->directory);
    map_free(&c->pending_arrivals);
    free(c);
}

// ---------------------------------------------------------------------------
// Reports

static bool read_box(tide_reader *r, tide_shard_box *box)
{
    const uint8_t *lo = tide_read_bytes(r, 24u), *hi = tide_read_bytes(r, 24u);
    if (!lo || !hi) return false;
    memcpy(box->lo, lo, 24u);
    memcpy(box->hi, hi, 24u);
    return true;
}

// Where an entity a shard owns is, from its report on going on from a checkpoint
static void know_owned(tide_shard_coordinator *c, const uint32_t shard, const tide_entity e)
{
    map_put(&c->directory, e, shard);
}

bool tide_shard_coordinator_report(tide_shard_coordinator *c, const uint8_t *report, const uint32_t size)
{
    if (!c || !report) return false;
    tide_reader r = {report, size, 0, false};
    if (tide_read_u32(&r) != TIDE_SHARD_REPORT) return false;
    const uint32_t id = tide_read_u32(&r);
    if (r.failed || id >= c->count || !c->shards[id].used) return false;
    cshard *sh = &c->shards[id];
    const uint32_t applied = tide_read_u32(&r);
    const uint32_t tick = tide_read_u32(&r);
    const uint32_t injected = tide_read_u32(&r);
    const uint32_t busy_bits = tide_read_u32(&r);
    float busy;
    memcpy(&busy, &busy_bits, sizeof busy);
    tide_shard_status status;
    status.id = (int32_t)tide_read_u32(&r);
    status.role = tide_read_u32(&r);
    status.owned = tide_read_u32(&r);
    status.ghosts = tide_read_u32(&r);
    status.waiting = tide_read_u32(&r);
    status.outbox = tide_read_u32(&r);
    status.lent = tide_read_u32(&r);
    status.identity_clock = tide_read_u64(&r);
    const uint32_t connected = tide_read_u32(&r);
    if (r.failed || connected > (r.size - r.at) / 12u) return false;
    if (connected > sh->connected_room) {
        sh->connected_room = connected;
        sh->connected = realloc(sh->connected, connected * sizeof *sh->connected);
        sh->cookies = realloc(sh->cookies, connected * sizeof *sh->cookies);
        if (!sh->connected || !sh->cookies) tide_out_of_memory();
    }
    for (uint32_t i = 0; i < connected; i++) {
        sh->connected[i] = tide_read_u32(&r);
        sh->cookies[i] = tide_read_u64(&r);
    }
    sh->connected_count = connected;
    const uint32_t present = tide_read_u32(&r);
    if (r.failed || present > (r.size - r.at) / 56u) return false;
    if (present > sh->presence_room) {
        sh->presence_room = present;
        sh->presence = realloc(sh->presence, present * sizeof *sh->presence);
        if (!sh->presence) tide_out_of_memory();
    }
    for (uint32_t i = 0; i < present; i++) {
        const tide_player_id player = {tide_read_u32(&r)};
        const int32_t p = tide_player_index(player);
        sh->presence[i].player = p < 0 ? UINT32_MAX : (uint32_t)p;
        sh->presence[i].shard = id;
        sh->presence[i].count = tide_read_u32(&r);
        if (!read_box(&r, &sh->presence[i].box)) return false;
    }
    sh->presence_count = present;
    // Its messages and ghosts, kept until the step carries them
    const uint32_t messages = tide_read_u32(&r);
    if (r.failed || messages > (r.size - r.at) / 32u) return false;
    for (uint32_t i = 0; i < messages && !r.failed; i++) {
        const uint32_t from = r.at;
        for (uint32_t k = 0; k < 7u; k++) tide_read_u32(&r);
        tide_read_bytes(&r, tide_read_u32(&r));
        if (r.failed) return false;
        sh->outbox.grows = true;
        tide_write_bytes(&sh->outbox, report + from, r.at - from);
    }
    const uint32_t ghosts = tide_read_u32(&r);
    if (r.failed || ghosts > (r.size - r.at) / 8u) return false;
    for (uint32_t i = 0; i < ghosts && !r.failed; i++) {
        const uint32_t from = r.at;
        tide_read_u32(&r);
        tide_read_bytes(&r, tide_read_u32(&r));
        if (r.failed) return false;
        sh->ghosts.grows = true;
        tide_write_bytes(&sh->ghosts, report + from, r.at - from);
    }
    if (tide_read_u8(&r)) { // Where its entities are
        if (!read_box(&r, &sh->spread)) return false;
        const uint32_t n = tide_read_u32(&r);
        if (r.failed || n > (r.size - r.at) / 24u) return false;
        free(sh->points);
        sh->points = tide_alloc((n ? n : 1u) * sizeof *sh->points);
        for (uint32_t i = 0; i < n; i++) memcpy(sh->points[i], tide_read_bytes(&r, 24u), 24u);
        sh->point_count = n;
        sh->sampled = true;
        sh->sample_asked = false;
    }
    if (tide_read_u8(&r)) { // What it owns, having gone on from a checkpoint
        const uint32_t n = tide_read_u32(&r);
        if (r.failed || n > (r.size - r.at) / 16u) return false;
        for (uint32_t i = 0; i < n; i++) know_owned(c, id, read_entity(&r));
    }
    if (tide_read_u8(&r)) { // ...and the ghosts it holds: their shards know it holds them
        const uint32_t n = tide_read_u32(&r);
        if (r.failed || n > (r.size - r.at) / 20u) return false;
        for (uint32_t i = 0; i < n; i++) {
            const tide_entity key = read_entity(&r);
            const uint32_t source = tide_read_u32(&r);
            if (source >= c->count || !c->shards[source].used || source == id) continue;
            cshard *from = &c->shards[source];
            from->held.grows = true;
            tide_write_u32(&from->held, id);
            write_entity(&from->held, key);
            from->held_count++;
        }
    }
    if (tide_read_u8(&r)) { // Its checkpoint
        const uint32_t world_tick = tide_read_u32(&r);
        const uint32_t n = tide_read_u32(&r);
        const uint8_t *world = tide_read_bytes(&r, n);
        if (!world) return false;
        free(sh->world);
        sh->world = tide_alloc(n ? n : 1u);
        memcpy(sh->world, world, n);
        sh->world_size = n;
        sh->world_tick = world_tick;
    }
    if (r.failed || r.at != r.size) return false;
    sh->heard = true;
    sh->applied = applied;
    sh->tick = tick;
    sh->injected = injected;
    sh->status = status;
    if (isfinite(busy) && busy >= 0.0f) {
        sh->busy = sh->busy_heard ? sh->busy + (busy - sh->busy) * BUSY_SMOOTHING : busy;
        sh->busy_heard++;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Carrying messages

// Where a message for a shard goes: to it, or for one that merged into
// another and ended, to that one (an entity lent to it on the way is that one's)
static uint32_t live_shard(const tide_shard_coordinator *c, uint32_t id)
{
    for (uint32_t left = c->count; left-- && id < c->count && c->shards[id].gone;) id = c->shards[id].into;
    return id;
}

int32_t tide_shard_coordinator_owner(const tide_shard_coordinator *c, const tide_entity e)
{
    const uint64_t *moved = map_find(&c->directory, key_of(e));
    if (moved) return (int32_t)*moved;
    return -1;
}

// The handles of an ARRIVE's tree (after its header, flags and lender) go to
// the directory as the shard it went to's
static void note_tree(tide_shard_coordinator *c, const uint8_t *data, const uint32_t size, const uint32_t to)
{
    if (size < 18u) return;
    if (to < c->count) c->shards[to].arrival = c->shards[to].batch + 1u; // Its next instructions have it
    tide_reader r = {data, size, 9u, false};
    tide_read_u8(&r);
    tide_read_u32(&r);
    const uint32_t count = tide_read_u32(&r);
    for (uint32_t i = 0; i < count && !r.failed; i++) {
        const uint32_t record = tide_read_u32(&r);
        if (r.failed || record < 16u || record > r.size - r.at) return;
        tide_reader e = {r.data + r.at, record, 0, false};
        tide_entity handle;
        handle.birth = tide_read_u64(&e);
        handle.lineage = tide_read_u64(&e);
        r.at += record;
        map_put(&c->directory, handle, to);
    }
}

// A birth may leave its spawning shard in the same tick and therefore never
// appear in its owned-key report. Protect every queued ARRIVE before carrying
// any sender's requests. Once handed, note_tree retains its directory entry
// through delayed injection; only an explicit lifetime end removes it.
static void protect_pending_arrivals(tide_shard_coordinator *c)
{
    map64 *pending = &c->pending_arrivals;
    if (pending->room) memset(pending->keys, 0, (size_t)pending->room * sizeof *pending->keys);
    pending->count = 0;
    c->pending_arrivals_valid = false;
    for (uint32_t shard = 0; shard < c->count; shard++) {
        const cshard *sh = &c->shards[shard];
        if (!sh->used) continue;
        tide_reader out = {sh->outbox.data, sh->outbox.size, 0, false};
        tide_shard_outgoing message;
        while (tide_shard_next_outgoing(&out, &message)) {
            if (message.data[0] != TIDE_SHARD_ARRIVE) continue;
            if (message.size < 18u) return;
            tide_reader tree = {message.data, message.size, 9u, false};
            tide_read_u8(&tree);
            tide_read_u32(&tree);
            const uint32_t count = tide_read_u32(&tree);
            if (tree.failed || !count || count > (tree.size - tree.at) / 20u) return;
            for (uint32_t i = 0; i < count; i++) {
                const uint32_t size = tide_read_u32(&tree);
                if (tree.failed || size < 16u || size > tree.size - tree.at) return;
                tide_reader record = {tree.data + tree.at, size, 0, false};
                const tide_entity key = read_entity(&record);
                if (record.failed || tide_entity_is_null(key)) return;
                map_put(pending, key, 1u);
                tree.at += size;
            }
        }
        if (out.failed || out.at != out.size) return;
    }
    c->pending_arrivals_valid = true;
}

static bool known_absent(const tide_shard_coordinator *c, const tide_entity key)
{
    // Birth zero belongs to unkeyed trusted C; its allocation has no public
    // logical-clock proof. Future/same-clock births and missing/recovering
    // shard reports likewise cannot prove a key absent.
    if (!key.birth || !c->pending_arrivals_valid || map_find(&c->directory, key)
        || map_find(&c->pending_arrivals, key)) return false;
    for (uint32_t i = 0; i < c->count; i++) {
        const cshard *sh = &c->shards[i];
        if (sh->used && (!sh->heard || sh->status.identity_clock <= key.birth)) return false;
    }
    return true;
}

static void tell_absent(tide_shard_coordinator *c, const uint32_t from, const tide_shard_outgoing *message)
{
    uint32_t asker = from;
    if (message->data[0] == TIDE_SHARD_BORROW) {
        if (message->size < 13u) return;
        tide_reader request = {message->data, message->size, 9u, false};
        asker = tide_read_u32(&request);
        if (request.failed || asker >= c->count || !c->shards[asker].used) return;
    }
    uint8_t data[32];
    tide_writer w = {data, sizeof data, 0, false, false};
    tide_shard_header(&w, TIDE_SHARD_GONE, TIDE_SHARD_ORCHESTRATOR, 0u);
    write_entity(&w, message->entity);
    inject(c, asker, data, w.size);
}

static void carry(tide_shard_coordinator *c, const uint32_t from)
{
    cshard *sh = &c->shards[from];
    tide_reader r = {sh->outbox.data, sh->outbox.size, 0, false};
    tide_shard_outgoing m;
    while (tide_shard_next_outgoing(&r, &m)) {
        if (!m.number || m.number <= c->shards[from].delivered) continue;
        c->shards[from].delivered = m.number;
        const uint8_t kind = m.data[0];
        switch (m.route) {
        case TIDE_SHARD_TO_SHARD: {
            const uint32_t to = live_shard(c, m.target);
            if (kind == TIDE_SHARD_ARRIVE) note_tree(c, m.data, m.size, to);
            inject(c, to, m.data, m.size);
            break;
        }
        case TIDE_SHARD_TO_OWNER: {
            const int32_t owner = tide_shard_coordinator_owner(c, m.entity);
            if (owner < 0 && kind != TIDE_SHARD_ARRIVE) {
                if (known_absent(c, m.entity)) tell_absent(c, from, &m);
                break;
            }
            // An entity with no position, to where the one it goes with is
            // (or back, where that's no shard's)
            const uint32_t to = owner >= 0 ? live_shard(c, (uint32_t)owner) : from;
            if (kind == TIDE_SHARD_ARRIVE) note_tree(c, m.data, m.size, to);
            inject(c, to, m.data, m.size);
            break;
        }
        case TIDE_SHARD_TO_RELEASE: {
            map_remove(&c->directory, m.entity);
            // Other shards may retain private AWAY metadata for this exact
            // key. Death releases it everywhere, without physical home ranges.
            for (uint32_t i = 0; i < c->count; i++) {
                if (i != from && c->shards[i].used) inject(c, i, m.data, m.size);
            }
            break;
        }
        case TIDE_SHARD_TO_ALL:
            for (uint32_t i = 0; i < c->count; i++) {
                if (i != from) inject(c, i, m.data, m.size);
            }
            break;
        default: break;
        }
    }
    sh = &c->shards[from];
    sh->outbox.size = 0;
    // Its ghosts, to the shards they're for
    tide_reader g = {sh->ghosts.data, sh->ghosts.size, 0, false};
    while (g.at < g.size) {
        const uint32_t to = tide_read_u32(&g);
        const uint32_t n = tide_read_u32(&g);
        const uint8_t *message = tide_read_bytes(&g, n);
        if (!message) break;
        inject(c, live_shard(c, to), message, n);
    }
    sh->ghosts.size = 0;
}

// Whether every shard has applied all it was given and handed: nothing is on
// its way but in the outboxes, which are in the worlds
static bool drained(const tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        const cshard *sh = &c->shards[i];
        if (!sh->used) continue;
        if (!sh->heard || sh->applied != sh->batch || sh->injected) return false;
    }
    return true;
}

// Every sender lets go of what it sent that was applied: each shard's ticks
// were kept (its journal's) before it reported, so nothing it let go of can
// be lost with a shard
static void acknowledge(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *sh = &c->shards[i];
        if (!sh->used || sh->acked == sh->delivered) continue;
        sh->acked = sh->delivered;
        uint8_t ack[16];
        tide_writer w = {ack, sizeof ack, 0, false, false};
        tide_shard_header(&w, TIDE_SHARD_ACK, TIDE_SHARD_ORCHESTRATOR, 0u);
        tide_write_u32(&w, sh->acked);
        inject(c, i, ack, w.size);
    }
}

// ---------------------------------------------------------------------------
// Splitting a region whose shard holds too much, merging quiet neighbours,
// and ending a retired shard

static int compare_double(const void *a, const void *b)
{
    const double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

// Whether a region's shard holds too much: more entities than a region takes,
// or busier than a shard should be, steadily
static bool too_much(const tide_shard_coordinator *c, const cshard *sh)
{
    if (c->desc.most_entities && sh->status.owned > c->desc.most_entities) return true;
    return c->desc.busiest > 0.0f && sh->busy_heard >= BUSY_SETTLING && sh->busy > (double)c->desc.busiest;
}

// Whether two regions' shards are quiet enough together to be one: a
// quarter of what splits one at most, by entities and by how busy, so the
// merged one doesn't split again soon
static bool quiet_together(const tide_shard_coordinator *c, const cshard *a, const cshard *b)
{
    if (c->desc.most_entities && ((uint64_t)a->status.owned + b->status.owned) * 4u > c->desc.most_entities) return false;
    if (c->desc.busiest > 0.0f
        && (a->busy_heard < BUSY_SETTLING || b->busy_heard < BUSY_SETTLING || (a->busy + b->busy) * 4.0 > (double)c->desc.busiest))
        return false;
    return true;
}

static bool maybe_split(tide_shard_coordinator *c, const uint32_t id)
{
    cshard *sh = &c->shards[id];
    if (!too_much(c, sh) || sh->status.owned < 2u) return false;
    if (!sh->sampled) { // Where its entities are, first
        if (!sh->sample_asked) {
            sh->sample_stride = sh->status.owned / 4096u + 1u;
            sh->sample_asked = true;
        }
        return false;
    }
    sh->sampled = false;
    // Across its longest side where its entities are, at their middle, keeping
    // each half twice the range across
    uint32_t axis = 0;
    double widest = -1.0;
    for (uint32_t k = 0; k < c->desc.dims; k++) {
        const double lo = sh->box.lo[k] > sh->spread.lo[k] ? sh->box.lo[k] : sh->spread.lo[k];
        const double hi = sh->box.hi[k] < sh->spread.hi[k] ? sh->box.hi[k] : sh->spread.hi[k];
        if (hi - lo > widest) {
            widest = hi - lo;
            axis = k;
        }
    }
    const uint32_t n = sh->point_count;
    double *values = tide_alloc((n ? n : 1u) * sizeof *values);
    for (uint32_t i = 0; i < n; i++) values[i] = sh->points[i][axis];
    qsort(values, n, sizeof *values, compare_double);
    const double cut = n ? values[n / 2u] : 0.0;
    free(values);
    const double floor = 2.0 * c->desc.range;
    if (!(cut - sh->box.lo[axis] >= floor && sh->box.hi[axis] - cut >= floor)) return false;
    const uint32_t added = new_shard(c);
    sh = &c->shards[id]; // The array may have moved
    cshard *half = &c->shards[added];
    half->region = true;
    half->box = sh->box;
    half->box.lo[axis] = cut;
    sh->box.hi[axis] = cut;
    half->used = true;
    sh->busy_heard = 0; // Each half's own, from now

    // It starts at the world's tick, the root's, holding nothing
    start_anew(c, added, c->shards[TIDE_SHARD_ROOT].tick);
    for (uint32_t p = 0; p < c->player_count; p++) {
        if (c->players[p].here) admit(c, added, p, c->players[p].cookie);
    }
    // Every shard learns the new regions, and what's in the new half moves
    // there as its shard's next tick ends
    reshaped(c);
    return true;
}

// Whether two regions make one box, and which
static bool joins(const tide_shard_coordinator *c, const tide_shard_box *a, const tide_shard_box *b, tide_shard_box *both)
{
    uint32_t touching = 3u;
    for (uint32_t k = 0; k < c->desc.dims; k++) {
        if (a->lo[k] == b->lo[k] && a->hi[k] == b->hi[k]) continue;
        if (touching != 3u || !(a->hi[k] == b->lo[k] || b->hi[k] == a->lo[k])) return false;
        touching = k;
    }
    if (touching == 3u) return false;
    *both = *a;
    both->lo[touching] = a->lo[touching] < b->lo[touching] ? a->lo[touching] : b->lo[touching];
    both->hi[touching] = a->hi[touching] > b->hi[touching] ? a->hi[touching] : b->hi[touching];
    return true;
}

// A region merging into another, `a`, which takes its box (`both`): it's told
// RETIRE once the new shape's checkpoint is kept
static void merge_into(tide_shard_coordinator *c, const uint32_t a, const uint32_t b, const tide_shard_box *both)
{
    c->shards[a].box = *both;
    c->shards[a].region = true;
    c->shards[a].busy_heard = 0;
    c->shards[b].region = false;
    c->shards[b].retiring = true;
    c->shards[b].into = a;
    uint8_t data[16];
    tide_writer w = {data, sizeof data, 0, false, false};
    tide_shard_header(&w, TIDE_SHARD_RETIRE, TIDE_SHARD_ORCHESTRATOR, 0u);
    tide_write_u32(&w, a);
    tell_after(c, b, data, w.size);
    reshaped(c);
}

// One merge at a time, of two regions quiet enough together; and the last
// region into the root, when that has none: a quiet world is one shard
static bool maybe_merge(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].retiring) return false;
    }
    cshard *root = &c->shards[TIDE_SHARD_ROOT];
    uint32_t regions = 0, last = 0;
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].used && c->shards[i].region) {
            regions++;
            last = i;
        }
    }
    if (root->used && !root->region && regions == 1u && quiet_together(c, root, &c->shards[last])) {
        const tide_shard_box all = c->shards[last].box;
        merge_into(c, TIDE_SHARD_ROOT, last, &all);
        return true;
    }
    for (uint32_t a = 0; a < c->count; a++) {
        if (!c->shards[a].used || !c->shards[a].region) continue;
        for (uint32_t b = a + 1u; b < c->count; b++) {
            if (!c->shards[b].used || !c->shards[b].region) continue;
            tide_shard_box both;
            if (!joins(c, &c->shards[a].box, &c->shards[b].box, &both)) continue;
            if (!quiet_together(c, &c->shards[a], &c->shards[b])) continue;
            merge_into(c, a, b, &both);
            return true;
        }
    }
    return false;
}

// A retiring shard ends once it owns nothing, nothing it said is
// unacknowledged, no code of it waits and nothing for it is still to be applied
static void finish_retiring(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *sh = &c->shards[i];
        if (!sh->used || !sh->retiring || c->tell_after) continue;
        if (sh->status.owned || sh->status.waiting || sh->status.lent || sh->status.outbox || sh->injected) continue;
        act(c, TIDE_SHARD_ACTION_STOP, i);
        free_shard(sh);
        const uint32_t into = sh->into;
        *sh = (cshard){.gone = true, .into = into};
        c->changed = true;
        retarget(c);
    }
}

// More indices before a shard runs out, splits and merges, and retired
// shards ending, at a moment nothing is on its way and no checkpoint is
static void reshape(tide_shard_coordinator *c)
{
    if ((c->desc.most_entities || c->desc.busiest > 0.0f) && !c->tell_after) {
        const uint32_t count = c->count;
        bool split = false;
        for (uint32_t i = 0; i < count; i++) {
            if (c->shards[i].used && c->shards[i].region && (c->shards[i].sampled || c->updates - c->reshaped >= SPLIT_EVERY))
                split |= maybe_split(c, i);
        }
        if (c->updates - c->reshaped >= SPLIT_EVERY) {
            c->reshaped = c->updates;
            if (!split) (void)maybe_merge(c);
        }
    }
    finish_retiring(c);
}

// ---------------------------------------------------------------------------
// Players: a player joins the world at the root, which gives them a cookie;
// every other shard takes them as the same player with it. The root sends
// PlayerJoined and PlayerLeft as they come and go from the world as a whole.

void tide_shard_coordinator_player(tide_shard_coordinator *c, const tide_player_id player, const bool joined)
{
    uint8_t data[16];
    tide_writer w = {data, sizeof data, 0, false, false};
    tide_shard_header(&w, TIDE_SHARD_PLAYER, TIDE_SHARD_ORCHESTRATOR, 0u);
    tide_write_u8(&w, joined ? 1u : 0u);
    tide_write_u32(&w, player.id);
    inject(c, TIDE_SHARD_ROOT, data, w.size);
}

static void player_changed(tide_shard_coordinator *c, const tide_player_id player, const bool joined)
{
    if (!c->desc.checkpoints) { tide_shard_coordinator_player(c, player, joined); return; }
    // Keep the identity/cookie and the notification together. Otherwise the
    // world's journal can replay a leave while the coordinator still remembers
    // that player as present, or replay a join whose cookie was never saved.
    c->players_after.grows = true;
    tide_write_u8(&c->players_after, joined ? 1u : 0u);
    tide_write_u32(&c->players_after, player.id);
    if (c->players_after.overflow) tide_out_of_memory();
    c->changed = true;
}

static void tell_players(tide_shard_coordinator *c)
{
    tide_reader r = {c->players_after.data, c->players_after.size, 0, false};
    while (r.at < r.size) {
        const bool joined = tide_read_u8(&r) != 0;
        const tide_player_id player = {tide_read_u32(&r)};
        tide_shard_coordinator_player(c, player, joined);
    }
    c->players_after.size = 0;
}

static void track_players(tide_shard_coordinator *c)
{
    // The checkpoint header must not change while its worlds are gathered or
    // the host keeps it. Further connection changes join the next batch.
    if (c->checkpoint != CHECKPOINT_IDLE || c->players_after.size) return;
    for (uint32_t p = 0; p < c->player_count; p++) {
        roster *r = &c->players[p];
        const tide_player_id id = tide_player_from_index((int32_t)p);
        bool here = false;
        uint64_t cookie = 0;
        for (uint32_t i = 0; i < c->count && !here; i++) {
            const cshard *sh = &c->shards[i];
            if (!sh->used) continue;
            for (uint32_t k = 0; k < sh->connected_count; k++) {
                if (sh->connected[k] != id.id) continue;
                here = true;
                cookie = sh->cookies[k];
                break;
            }
        }
        if (here) {
            r->away = false;
            if (r->here) continue;
            r->here = true;
            r->cookie = cookie;
            admit_everywhere(c, p);
            player_changed(c, id, true);
            continue;
        }
        // On no shard: they've a while to come back, as a server gives them
        if (!r->here) continue;
        if (!r->away) {
            r->away = true;
            r->away_since = c->now;
            continue;
        }
        if (c->now - r->away_since < PLAYER_AWAY_SECONDS) continue;
        r->here = r->away = false;
        for (uint32_t i = 0; i < c->count; i++) if (c->shards[i].used) admit(c, i, p, 0);
        player_changed(c, id, false);
    }
}

static int by_player(const void *a, const void *b)
{
    const sighting *x = a, *y = b;
    if (x->player != y->player) return x->player < y->player ? -1 : 1;
    return x->shard < y->shard ? -1 : x->shard > y->shard ? 1 : 0;
}

static int by_number(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

// Each region's neighbours: the regions near enough that what it owns (up to
// a quarter of the range past it) can be within the range of them
static void find_neighbours(tide_shard_coordinator *c)
{
    if (c->neighbour_first && c->neighbours_of == c->map_version) return;
    c->neighbours_of = c->map_version;
    free(c->neighbour_first);
    free(c->neighbours);
    c->neighbour_first = calloc((size_t)c->count + 1u, sizeof *c->neighbour_first);
    uint32_t room = 16u, count = 0;
    c->neighbours = malloc(room * sizeof *c->neighbours);
    if (!c->neighbour_first || !c->neighbours) tide_out_of_memory();
    for (uint32_t a = 0; a < c->count; a++) {
        c->neighbour_first[a] = count;
        if (!c->shards[a].used || !c->shards[a].region) continue;
        for (uint32_t b = 0; b < c->count; b++) {
            if (a == b || !c->shards[b].used || !c->shards[b].region) continue;
            if (!tide_shard_box_near(&c->shards[a].box, &c->shards[b].box, 1.25 * c->desc.range, c->desc.dims)) continue;
            if (count == room) {
                room *= 2u;
                c->neighbours = realloc(c->neighbours, room * sizeof *c->neighbours);
                if (!c->neighbours) tide_out_of_memory();
            }
            c->neighbours[count++] = b;
        }
    }
    c->neighbour_first[c->count] = count;
}

// Whether an entity is on its way from one shard to another: an ARRIVE was
// carried that its shard hasn't applied yet. Then no shard owns it, and no
// shard says whose it is.
static bool moving(tide_shard_coordinator *c)
{
    bool any = false;
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *sh = &c->shards[i];
        if (!sh->used || !sh->arrival) continue;
        if (sh->applied - sh->arrival < UINT32_MAX / 2u && !sh->injected) sh->arrival = 0; // Applied, and in its world
        else any = true;
    }
    return any;
}

// Where each player's entities are: their home is the shard that owns the
// most of them, and their machine follows each shard owning any, and each
// region within the range of any. The shards are told when that changes,
// every shard every player's. While an entity is on its way between two, a
// route keeps the shards it had: its player's machine keeps the one the
// entity left and the one it's going to, rather than letting one go and
// joining it again a moment later.
static void route_players(tide_shard_coordinator *c)
{
    if (!c->player_count) return;
    find_neighbours(c);
    const bool keep = moving(c);
    uint32_t seen_count = 0;
    for (uint32_t i = 0; i < c->count; i++) seen_count += c->shards[i].used ? c->shards[i].presence_count : 0u;
    sighting *seen = tide_alloc((seen_count ? seen_count : 1u) * sizeof *seen);
    seen_count = 0;
    for (uint32_t i = 0; i < c->count; i++) {
        const cshard *sh = &c->shards[i];
        if (!sh->used) continue;
        for (uint32_t k = 0; k < sh->presence_count; k++) {
            if (sh->presence[k].player < c->player_count) seen[seen_count++] = sh->presence[k];
        }
    }
    if (seen_count) qsort(seen, seen_count, sizeof *seen, by_player);
    uint32_t *follows = NULL;
    uint32_t follows_room = 0;
    for (uint32_t p = 0, at = 0; p < c->player_count; p++) {
        const uint32_t first = at;
        while (at < seen_count && seen[at].player == p) at++;
        roster *r = &c->players[p];
        uint32_t count = 0;
        if (r->here) {
            uint32_t home = r->home, most = 0;
            for (uint32_t k = first; k < at; k++) {
                if (seen[k].count > most) {
                    most = seen[k].count;
                    home = seen[k].shard;
                }
            }
            if (home >= c->count || !c->shards[home].used) home = TIDE_SHARD_ROOT;
            r->home = home;
            // Its home, the shards owning any of its entities, and the regions near those
            uint32_t most_follows = 1u + (at - first);
            for (uint32_t k = first; k < at; k++) {
                if (seen[k].count) most_follows += c->neighbour_first[seen[k].shard + 1u] - c->neighbour_first[seen[k].shard];
            }
            if (most_follows > follows_room) {
                follows_room = most_follows * 2u;
                follows = realloc(follows, follows_room * sizeof *follows);
                if (!follows) tide_out_of_memory();
            }
            follows[count++] = home;
            for (uint32_t k = first; k < at; k++) {
                follows[count++] = seen[k].shard;
                if (!seen[k].count) continue;
                for (uint32_t n = c->neighbour_first[seen[k].shard]; n < c->neighbour_first[seen[k].shard + 1u]; n++) {
                    const uint32_t b = c->neighbours[n];
                    if (tide_shard_box_near(&seen[k].box, &c->shards[b].box, c->desc.range, c->desc.dims)) follows[count++] = b;
                }
            }
            if (keep && r->follow_count) { // ...and those it had
                if (count + r->follow_count > follows_room) {
                    follows_room = (count + r->follow_count) * 2u;
                    follows = realloc(follows, follows_room * sizeof *follows);
                    if (!follows) tide_out_of_memory();
                }
                for (uint32_t k = 0; k < r->follow_count; k++) {
                    if (r->follows[k] < c->count) follows[count++] = r->follows[k];
                }
            }
            qsort(follows, count, sizeof *follows, by_number);
            uint32_t kept = 0;
            for (uint32_t k = 0; k < count; k++) {
                if (c->shards[follows[k]].used && (!kept || follows[kept - 1u] != follows[k])) follows[kept++] = follows[k];
            }
            count = kept;
        }
        // Told again only when it changed
        uint64_t hash = tide_hash_more(TIDE_HASH_START, &r->home, sizeof r->home);
        hash = tide_hash_more(hash, follows, count * sizeof *follows);
        hash = tide_hash_end(hash) | 1u;
        if (!r->here) hash = 0;
        if (hash == r->route) continue;
        r->route = hash;
        if (count > r->follow_room) {
            r->follow_room = count * 2u;
            r->follows = realloc(r->follows, r->follow_room * sizeof *r->follows);
            if (!r->follows) tide_out_of_memory();
        }
        if (count) memcpy(r->follows, follows, count * sizeof *follows);
        r->follow_count = count;
        tide_writer w = {.grows = true};
        tide_shard_header(&w, TIDE_SHARD_ROUTE, TIDE_SHARD_ORCHESTRATOR, 0u);
        tide_write_u32(&w, tide_player_from_index((int32_t)p).id);
        tide_write_u32(&w, r->home);
        tide_write_u32(&w, count);
        for (uint32_t k = 0; k < count; k++) {
            tide_write_u32(&w, follows[k]);
            tide_write_u64(&w, c->shards[follows[k]].match);
        }
        if (w.overflow) tide_out_of_memory();
        for (uint32_t i = 0; i < c->count; i++) inject(c, i, w.data, w.size);
        free(w.data);
    }
    free(follows);
    free(seen);
}

// ---------------------------------------------------------------------------
// Checkpoints: a header, the directory and the players, then each
// shard, the tick its journal goes on from and its world

static void save_head(const tide_shard_coordinator *c, tide_writer *w)
{
    tide_write_u32(w, SAVE_MAGIC);
    tide_write_u32(w, SAVE_VERSION);
    tide_write_bytes(w, c->desc.simulation, 32u);
    tide_write_u64(w, c->desc.layout);
    tide_write_u64(w, c->world_id[0]);
    tide_write_u64(w, c->world_id[1]);
    tide_write_u32(w, c->sequence);
    tide_write_u8(w, 0u); // Flags: sealed is its maker's to set (tide_shard_checkpoint_seal)
    tide_write_u32(w, c->directory.count);
    for (uint32_t i = 0; i < c->directory.room; i++) {
        if (tide_entity_is_null(c->directory.keys[i])) continue;
        write_entity(w, c->directory.keys[i]);
        tide_write_u32(w, (uint32_t)c->directory.values[i]);
    }
    // Who's in the world, and their cookies: they come back as themselves
    tide_write_u32(w, c->player_count);
    for (uint32_t p = 0; p < c->player_count; p++) {
        tide_write_u8(w, c->players[p].here ? 1u : 0u);
        tide_write_u64(w, c->players[p].here ? c->players[p].cookie : 0u);
    }
    tide_write_u32(w, c->players_after.size / 5u);
    tide_write_bytes(w, c->players_after.data, c->players_after.size);
    tide_write_u32(w, c->count);
}

static void save_shard(const tide_shard_coordinator *c, const uint32_t i, tide_writer *w, const uint8_t *world,
                       const uint32_t world_size, const uint32_t tick)
{
    const cshard *sh = &c->shards[i];
    tide_write_u8(w, sh->used ? 1u : 0u);
    tide_write_u8(w, sh->gone ? 1u : sh->retiring ? 2u : 0u);
    tide_write_u32(w, sh->into);
    if (!sh->used) return;
    tide_write_u8(w, sh->region ? 1u : 0u);
    tide_write_bytes(w, sh->box.lo, sizeof sh->box.lo);
    tide_write_bytes(w, sh->box.hi, sizeof sh->box.hi);
    tide_write_u32(w, tick);
    tide_write_u32(w, world_size);
    tide_write_bytes(w, world, world_size);
}

// The magic, the version and the identity: false for bytes that aren't a checkpoint's head
static bool read_identity(tide_reader *r, tide_shard_checkpoint_id *out)
{
    if (tide_read_u32(r) != SAVE_MAGIC || tide_read_u32(r) != SAVE_VERSION) return false;
    const uint8_t *simulation = tide_read_bytes(r, 32u);
    tide_shard_checkpoint_id id = {0};
    id.layout = tide_read_u64(r);
    id.world_id[0] = tide_read_u64(r);
    id.world_id[1] = tide_read_u64(r);
    id.sequence = tide_read_u32(r);
    const uint8_t flags = tide_read_u8(r);
    if (r->failed || !simulation || flags > SAVE_SEALED) return false;
    memcpy(id.simulation, simulation, 32u);
    id.sealed = (flags & SAVE_SEALED) != 0;
    if (out) *out = id;
    return true;
}

bool tide_shard_checkpoint_identity(const uint8_t *data, const uint32_t size, tide_shard_checkpoint_id *out)
{
    tide_reader r = {data, size, 0, false};
    return read_identity(&r, out);
}

static bool same_build(const tide_shard_checkpoint_id *id, const uint8_t simulation[32], const uint64_t layout)
{
    static const uint8_t none[32] = {0};
    if (memcmp(id->simulation, simulation, 32u) != 0) return false;
    return memcmp(simulation, none, 32u) != 0 || id->layout == layout;
}

tide_shard_checkpoint_fit tide_shard_checkpoint_fits(const uint8_t *data, const uint32_t size, const uint8_t simulation[32],
                                                     const uint64_t layout)
{
    tide_shard_checkpoint_id id;
    if (!tide_shard_checkpoint_identity(data, size, &id)) return TIDE_SHARD_CHECKPOINT_UNREADABLE;
    return same_build(&id, simulation, layout) ? TIDE_SHARD_CHECKPOINT_FITS : TIDE_SHARD_CHECKPOINT_OTHER_BUILD;
}

bool tide_shard_checkpoint_seal(uint8_t *data, const uint32_t size)
{
    if (!tide_shard_checkpoint_identity(data, size, NULL)) return false;
    data[8u + SAVE_IDENTITY - 1u] |= SAVE_SEALED;
    return true;
}

void tide_shard_coordinator_identity(tide_shard_coordinator *c, const uint8_t simulation[32], const uint64_t layout)
{
    memcpy(c->desc.simulation, simulation, 32u);
    c->desc.layout = layout;
}

void tide_shard_coordinator_world(const tide_shard_coordinator *c, uint64_t world_id[2], uint32_t *sequence)
{
    world_id[0] = c->world_id[0];
    world_id[1] = c->world_id[1];
    *sequence = c->sequence;
}

uint8_t *tide_shard_coordinator_save(tide_shard_coordinator *c, const tide_shard_world_fn world, void *user,
                                     uint32_t *size)
{
    c->sequence++;
    tide_writer w = {.grows = true};
    save_head(c, &w);
    for (uint32_t i = 0; i < c->count; i++) {
        uint32_t n = 0, tick = 0;
        uint8_t *bytes = c->shards[i].used ? world(user, i, &n, &tick) : NULL;
        save_shard(c, i, &w, bytes, n, tick);
        free(bytes);
    }
    if (w.overflow) tide_out_of_memory();
    *size = w.size;
    return w.data;
}

void tide_shard_coordinator_saved(tide_shard_coordinator *c)
{
    if (!c || c->checkpoint != CHECKPOINT_IDLE || c->tell_after || c->players_after.size) return;
    c->changed = false;
    c->checkpointed = c->now;
}

bool tide_shard_checkpoint_world(const uint8_t *data, const uint32_t size, const uint32_t shard, const uint8_t **world,
                                 uint32_t *world_size, uint32_t *tick)
{
    tide_reader r = {data, size, 0, false};
    if (!read_identity(&r, NULL)) return false;
    const uint32_t moved = tide_read_u32(&r);
    if (r.failed || moved > (r.size - r.at) / 20u) return false;
    tide_read_bytes(&r, moved * 20u);
    const uint32_t players = tide_read_u32(&r);
    if (r.failed || players > (r.size - r.at) / 9u) return false;
    tide_read_bytes(&r, players * 9u);
    const uint32_t notifications = tide_read_u32(&r);
    if (r.failed || notifications > (r.size - r.at) / 5u) return false;
    tide_read_bytes(&r, notifications * 5u);
    const uint32_t count = tide_read_u32(&r);
    for (uint32_t i = 0; i < count && !r.failed; i++) {
        const bool used = tide_read_u8(&r) != 0;
        tide_read_u8(&r);
        tide_read_u32(&r);
        if (!used) continue;
        tide_read_bytes(&r, 1u + 48u);
        const uint32_t at = tide_read_u32(&r);
        const uint32_t n = tide_read_u32(&r);
        const uint8_t *bytes = tide_read_bytes(&r, n);
        if (i == shard && bytes) {
            *world = bytes;
            *world_size = n;
            *tick = at;
            return true;
        }
    }
    return false;
}

uint8_t *tide_shard_checkpoint_rewrite(const uint8_t *data, const uint32_t size, const tide_shard_rewrite_fn world,
                                       void *user, const uint8_t *simulation, const uint64_t layout, uint32_t *out_size)
{
    tide_reader r = {data, size, 0, false};
    if (!read_identity(&r, NULL)) return NULL;
    const uint32_t moved = tide_read_u32(&r);
    if (r.failed || moved > (r.size - r.at) / 20u) return NULL;
    tide_read_bytes(&r, moved * 20u);
    const uint32_t players = tide_read_u32(&r);
    if (r.failed || players > (r.size - r.at) / 9u) return NULL;
    tide_read_bytes(&r, players * 9u);
    const uint32_t notifications = tide_read_u32(&r);
    if (r.failed || notifications > (r.size - r.at) / 5u) return NULL;
    tide_read_bytes(&r, notifications * 5u);
    const uint32_t count = tide_read_u32(&r);
    if (r.failed) return NULL;
    // The head as it was, then each shard with its world as `world` makes it
    tide_writer w = {.grows = true};
    tide_write_bytes(&w, data, r.at);
    if (simulation && !w.overflow) { // Another build's from here on, and no longer what its maker sealed
        memcpy(w.data + 8u, simulation, 32u);
        for (uint32_t k = 0; k < 8u; k++) w.data[40u + k] = (uint8_t)(layout >> (8u * k));
        w.data[8u + SAVE_IDENTITY - 1u] = 0u;
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t from = r.at;
        const bool used = tide_read_u8(&r) != 0;
        tide_read_u8(&r);
        tide_read_u32(&r);
        if (!used) {
            if (!r.failed) tide_write_bytes(&w, data + from, r.at - from);
            continue;
        }
        tide_read_bytes(&r, 1u + 48u);
        tide_read_u32(&r);
        const uint32_t before = r.at;
        const uint32_t n = tide_read_u32(&r);
        const uint8_t *bytes = tide_read_bytes(&r, n);
        uint32_t made = 0;
        if (bytes && !world) { // As it is
            tide_write_bytes(&w, data + from, r.at - from);
            continue;
        }
        uint8_t *remade = bytes ? world(user, i, bytes, n, &made) : NULL;
        if (!remade) {
            free(w.data);
            return NULL;
        }
        tide_write_bytes(&w, data + from, before - from);
        tide_write_u32(&w, made);
        tide_write_bytes(&w, remade, made);
        free(remade);
    }
    if (r.failed || r.at != r.size || w.overflow) {
        free(w.data);
        return NULL;
    }
    *out_size = w.size;
    return w.data;
}

// Every running shard makes a checkpoint of its world for its next report
static void begin_checkpoint(tide_shard_coordinator *c)
{
    c->checkpoint = CHECKPOINT_GATHERING;
    c->sequence++;
    c->head = (tide_writer){.data = c->head.data, .capacity = c->head.capacity, .grows = true};
    save_head(c, &c->head);
    if (c->head.overflow) tide_out_of_memory();
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *sh = &c->shards[i];
        if (!sh->used) continue;
        free(sh->world);
        sh->world = NULL;
        sh->flags |= TIDE_SHARD_DO_CHECKPOINT;
    }
}

// Once every shard's world is in, the checkpoint, for the host to keep
static void gather_checkpoint(tide_shard_coordinator *c)
{
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].used && !c->shards[i].world) return;
    }
    tide_writer w = {.grows = true};
    tide_write_bytes(&w, c->head.data, c->head.size);
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *sh = &c->shards[i];
        save_shard(c, i, &w, sh->world, sh->world_size, sh->world_tick);
        free(sh->world);
        sh->world = NULL;
    }
    if (w.overflow) tide_out_of_memory();
    tide_shard_action *a = act(c, TIDE_SHARD_ACTION_CHECKPOINT, 0u);
    a->data = keep_bytes(c, w.data);
    a->size = w.size;
    c->checkpoint = CHECKPOINT_KEEPING;
}

void tide_shard_coordinator_kept(tide_shard_coordinator *c)
{
    if (!c || c->checkpoint != CHECKPOINT_KEEPING) return;
    c->checkpoint = CHECKPOINT_IDLE;
    c->checkpointed = c->now;
    // The change it has, told now
    if (c->tell_after) {
        c->tell_after = false;
        tell_map(c);
        tide_reader r = {c->told_after.data, c->told_after.size, 0, false};
        while (r.at < r.size) {
            const uint32_t to = tide_read_u32(&r);
            const uint32_t n = tide_read_u32(&r);
            const uint8_t *message = tide_read_bytes(&r, n);
            if (!message) break;
            inject(c, to, message, n);
        }
        c->told_after.size = 0;
    }
    tell_players(c);
    c->changed = false;
}

void tide_shard_coordinator_restarted(tide_shard_coordinator *c, const uint32_t shard)
{
    if (!c || shard >= c->count || !c->shards[shard].used) return;
    cshard *sh = &c->shards[shard];
    sh->heard = false; // Until it reports, as a new agent
    sh->status.identity_clock = 0;
    sh->injected = 0;
    sh->outbox.size = sh->ghosts.size = 0;
    sh->injects.size = sh->admits.size = sh->held.size = 0;
    sh->inject_count = sh->admit_count = sh->held_count = 0;
    if (c->checkpoint == CHECKPOINT_GATHERING) {
        free(sh->world);
        sh->world = NULL;
        sh->flags |= TIDE_SHARD_DO_CHECKPOINT;
    }
    // Everything unacknowledged, again from every shard: what it was handed went with it
    for (uint32_t i = 0; i < c->count; i++) {
        cshard *other = &c->shards[i];
        if (!other->used) continue;
        other->delivered = other->acked;
        other->outbox.size = 0;
        other->flags |= TIDE_SHARD_DO_FROM_START | TIDE_SHARD_DO_TARGETS; // ...and their ghosts whole
    }
    // What the orchestrator told it since, again
    if (sh->retiring) {
        uint8_t retire[16];
        tide_writer w = {retire, sizeof retire, 0, false, false};
        tide_shard_header(&w, TIDE_SHARD_RETIRE, TIDE_SHARD_ORCHESTRATOR, 0u);
        tide_write_u32(&w, sh->into);
        inject(c, shard, retire, w.size);
    }
    tide_writer w = {.grows = true};
    tide_shard_header(&w, TIDE_SHARD_MAP, TIDE_SHARD_ORCHESTRATOR, 0u);
    write_regions(c, &w);
    if (w.overflow) tide_out_of_memory();
    inject(c, shard, w.data, w.size);
    free(w.data);
    tide_player_set pending = {0};
    tide_reader changes = {c->players_after.data, c->players_after.size, 0, false};
    while (changes.at < changes.size) {
        tide_read_u8(&changes);
        const uint32_t id = tide_read_u32(&changes);
        if (id) tide_players_add(&pending, id - 1u);
    }
    for (uint32_t p = 0; p < c->player_count; p++) {
        if (c->players[p].here) admit(c, shard, p, c->players[p].cookie);
        // A root restored before a committed lifecycle notification applied
        // must still receive it. Its match membership makes this idempotent.
        if (shard == TIDE_SHARD_ROOT && !tide_players_has(&pending, p))
            tide_shard_coordinator_player(c, tide_player_from_index((int32_t)p), c->players[p].here);
        c->players[p].route = 0; // Every route told again
    }
}

void tide_shard_coordinator_rebuilt(tide_shard_coordinator *c)
{
    if (c) c->changed = true;
}

bool tide_shard_coordinator_checkpointing(const tide_shard_coordinator *c)
{
    return c && c->checkpoint != CHECKPOINT_IDLE;
}

tide_shard_coordinator *tide_shard_coordinator_load(const tide_shard_coordinator_desc *desc, const uint8_t *data,
                                                    const uint32_t size, const double now)
{
    tide_shard_coordinator *c = calloc(1, sizeof *c);
    if (!c || !setup(c, desc, now)) {
        free(c);
        return NULL;
    }
    tide_reader r = {data, size, 0, false};
    tide_shard_checkpoint_id id;
    if (!read_identity(&r, &id) || !same_build(&id, desc->simulation, desc->layout)) goto fail;
    c->world_id[0] = id.world_id[0];
    c->world_id[1] = id.world_id[1];
    c->sequence = id.sequence;
    const uint32_t moved = tide_read_u32(&r);
    if (r.failed || moved > (r.size - r.at) / 20u) goto fail;
    for (uint32_t i = 0; i < moved; i++) {
        const tide_entity key = read_entity(&r);
        const uint32_t owner = tide_read_u32(&r);
        if (tide_entity_is_null(key) || map_find(&c->directory, key)) goto fail;
        map_put(&c->directory, key, owner);
    }
    const uint32_t players = tide_read_u32(&r);
    if (r.failed || players != c->player_count) goto fail;
    for (uint32_t p = 0; p < players; p++) {
        c->players[p].here = tide_read_u8(&r) != 0;
        c->players[p].cookie = tide_read_u64(&r);
        // Every player who was in the world has a while to come back
        c->players[p].away = c->players[p].here;
        c->players[p].away_since = now;
    }
    const uint32_t notifications = tide_read_u32(&r);
    if (r.failed || notifications > players || notifications > (r.size - r.at) / 5u) goto fail;
    c->players_after.grows = true;
    for (uint32_t i = 0; i < notifications; i++) {
        const uint8_t joined = tide_read_u8(&r);
        const uint32_t id = tide_read_u32(&r);
        if (joined > 1u || !id || id > players || (joined != 0) != c->players[id - 1u].here) goto fail;
        tide_write_u8(&c->players_after, joined);
        tide_write_u32(&c->players_after, id);
    }
    const uint32_t count = tide_read_u32(&r);
    if (r.failed || count > (r.size - r.at)) goto fail;
    for (uint32_t i = 0; i < c->directory.room; i++) {
        if (!tide_entity_is_null(c->directory.keys[i]) && c->directory.values[i] >= count) goto fail;
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t id = new_shard(c);
        cshard *sh = &c->shards[id];
        const bool used = tide_read_u8(&r) != 0;
        const uint8_t state = tide_read_u8(&r);
        sh->gone = state == 1u;
        sh->retiring = state == 2u;
        sh->into = tide_read_u32(&r);
        if (r.failed || state > 2u || (sh->gone && used) || (sh->retiring && !used) || ((sh->gone || sh->retiring) && sh->into >= count)) goto fail;
        if (!used) continue;
        sh->region = tide_read_u8(&r) != 0;
        if (!read_box(&r, &sh->box)) goto fail;
        const uint32_t tick = tide_read_u32(&r);
        const uint32_t bytes = tide_read_u32(&r);
        const uint8_t *world = tide_read_bytes(&r, bytes);
        if (!world) goto fail;
        uint8_t *copy = tide_alloc(bytes ? bytes : 1u);
        memcpy(copy, world, bytes);
        tide_shard_action *a = act(c, TIDE_SHARD_ACTION_START, id);
        a->world = keep_bytes(c, copy);
        a->world_size = bytes;
        a->tick = tick;
        sh->used = true;
        sh->tick = tick;
        sh->flags |= TIDE_SHARD_DO_TARGETS;
    }
    if (r.failed || r.at != r.size) goto fail;
    // Orchestrator messages on their way when it was saved went with the
    // servers: a retiring shard's retirement, the
    // regions, and the players, admitted everywhere with their cookies
    for (uint32_t i = 0; i < c->count; i++) {
        if (!c->shards[i].used || !c->shards[i].retiring) continue;
        uint8_t retire[16];
        tide_writer w = {retire, sizeof retire, 0, false, false};
        tide_shard_header(&w, TIDE_SHARD_RETIRE, TIDE_SHARD_ORCHESTRATOR, 0u);
        tide_write_u32(&w, c->shards[i].into);
        inject(c, i, retire, w.size);
    }
    for (uint32_t p = 0; p < c->player_count; p++) {
        if (c->players[p].here) admit_everywhere(c, p);
    }
    tell_players(c);
    tell_map(c);
    c->checkpointed = now;
    return c;
fail:
    tide_shard_coordinator_destroy(c);
    return NULL;
}

// ---------------------------------------------------------------------------

void tide_shard_coordinator_step(tide_shard_coordinator *c, const double now)
{
    if (!c) return;
    clear_actions(c);
    c->now = now;
    c->updates++;
    if (c->checkpoint == CHECKPOINT_GATHERING) gather_checkpoint(c);
    if (c->checkpoint == CHECKPOINT_IDLE && drained(c)) {
        reshape(c);
        const double every = c->desc.checkpoint_seconds > 0.0 ? c->desc.checkpoint_seconds : 60.0;
        if (c->desc.checkpoints && (c->changed || now - c->checkpointed >= every)) begin_checkpoint(c);
        else acknowledge(c);
        if (!c->desc.checkpoints) c->changed = false;
    }
    // Unless a new shape waits for its checkpoint, which tells the map with this
    if (c->map_due && !c->tell_after) send_map(c);
    track_players(c);
    protect_pending_arrivals(c);
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->shards[i].used) carry(c, i);
    }
    route_players(c);
}

// ---------------------------------------------------------------------------

uint32_t tide_shard_coordinator_count(const tide_shard_coordinator *c)
{
    return c ? c->count : 0u;
}

bool tide_shard_coordinator_running(const tide_shard_coordinator *c, const uint32_t shard)
{
    return c && shard < c->count && c->shards[shard].used;
}

bool tide_shard_coordinator_region(const tide_shard_coordinator *c, const uint32_t shard, tide_shard_box *out)
{
    if (!c || shard >= c->count || !c->shards[shard].used || !c->shards[shard].region) return false;
    *out = c->shards[shard].box;
    return true;
}

void tide_shard_coordinator_status(const tide_shard_coordinator *c, const uint32_t shard, tide_shard_status *out)
{
    memset(out, 0, sizeof *out);
    out->id = TIDE_SHARD_NONE;
    if (c && shard < c->count && c->shards[shard].used && c->shards[shard].heard) *out = c->shards[shard].status;
}

uint32_t tide_shard_coordinator_at(const tide_shard_coordinator *c, const double p[3])
{
    for (uint32_t i = 0; c && i < c->count; i++) {
        const cshard *sh = &c->shards[i];
        if (sh->used && sh->region && tide_shard_box_holds(&sh->box, p, c->desc.dims)) return i;
    }
    return TIDE_SHARD_ROOT;
}

void tide_shard_coordinator_set_match(tide_shard_coordinator *c, const uint32_t shard, const uint64_t match)
{
    if (!c || shard >= c->count || c->shards[shard].match == match) return;
    c->shards[shard].match = match;
    // The map says where each region's shard is, for machines watching an
    // area: sent again at the next step, once for all that changed
    if (c->shards[shard].used && c->shards[shard].region) c->map_due = true;
}
