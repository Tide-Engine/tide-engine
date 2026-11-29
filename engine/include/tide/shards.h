#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "tide/session.h"
#include "tide/shard.h"

// The engine's orchestrator: every shard of a sharded match's world in one
// process (docs/spec.md, Shards; notes/sharding.md). Each shard is a server
// (tide/session.h) its players connect to; the orchestrator steps them
// together, which keeps their ticks in step, carries each shard's messages to
// the shards they're for, sends each shard copies of its neighbours'
// entities near its border (ghosts), splits a region whose shard holds too
// much, and saves every shard at one tick as a checkpoint.
//
// Tide's hosting service runs the same shards across machines; this one is
// for development, tests and worlds one machine holds.

typedef struct tide_shards tide_shards;

typedef struct tide_shards_desc {
    const tide_game *game;   // A sharded game's (tide_game.shards)
    uint32_t tick_rate;      // 0: the game's, or else 60
    float dt;                // 0: 1 / tick_rate
    const void *start;       // The scene the match starts in (tide_start), NULL: Main
    uint32_t seed;           // Time.seed, every shard's
    // Where the world keeps its store (Storage.Save and Load in match code:
    // tide_server_desc.io), every shard's the same; NULL: nowhere
    const struct tide_io *io;
    // Where things are: the box the regions divide, which grow past it to
    // take what goes outside. `split` regions along each axis to start with
    // (0 counts as 1).
    tide_shard_box world;
    uint32_t split[3];
    // A region whose shard owns more entities than this is split in two, by
    // where they are, down to twice the game's range across, and two
    // neighbouring regions whose shards own a quarter of it together merge
    // back into one (0: neither).
    uint32_t most_entities;
    // A region whose shard is steadily busier than this, the share of the
    // time its updates take, is split too, and regions merge only when a
    // quarter of it together (0: neither). How busy each shard is comes from
    // `busy` (its host's measure, as `user`), or without it, is each server's
    // update's time over the time since the last, as measured here. Shards in
    // one process share its machine, so splitting them by load is for a host
    // that runs them apart (Tide's hosting service), and for tests.
    float busiest;
    float (*busy)(void *user, uint32_t shard);
    // Each shard's server's transports (tide_server_desc.transports), made as
    // the shard starts: `shard` is its id. NULL: none, as in tests that only
    // tick the shards.
    void (*transports)(void *user, uint32_t shard, tide_transport out[2]);
    void *user;
    const tide_jobs *jobs;
    // A host of its own runs each shard's server as one of its matches
    // (tide/hosting.h): `host_start` makes it from `desc` and says the match
    // the host knows it by, the host updates it, and `host_stop` ends it. NULL: the
    // orchestrator makes, updates and ends them itself.
    tide_server *(*host_start)(void *user, uint32_t shard, const tide_server_desc *desc, uint64_t *match);
    void (*host_stop)(void *user, uint32_t shard, uint64_t match);
    // The world's journal, so it comes back after a crash where it was
    // (tide_shards_recover). Each shard's tick, as its record
    // (tide_server_desc.journal); then, once an update, `flush`: every record
    // so far is to be kept for good by the time it returns, as nothing a shard
    // sent goes on to another before its ticks are kept. Now and then
    // (`checkpoint_seconds`, 0: 60), and whenever the regions or the entity
    // ranges change, a checkpoint (tide_shards_save's bytes), after which the
    // records before it aren't needed. NULL: none of it.
    void (*journal)(void *user, uint32_t shard, uint32_t tick, const uint8_t *record, uint32_t size);
    void (*flush)(void *user);
    void (*checkpoint)(void *user, const uint8_t *data, uint32_t size);
    double checkpoint_seconds;
    // A new world's own name, in every checkpoint of it (tide_shard_checkpoint_id): a host's entropy, so its
    // journal's files are told from another world's. A loaded world keeps its checkpoint's.
    uint64_t world_id[2];
} tide_shards_desc;

// A dedicated server's matches as the shards (tide_shards_desc.host_start
// and .host_stop, with the tide_hosting as `user`): kept running with no one in them,
// and the root the host's front match, which players asking for match 0 join.
tide_server *tide_shards_hosting_start(void *hosting, uint32_t shard, const tide_server_desc *desc, uint64_t *match);
void tide_shards_hosting_stop(void *hosting, uint32_t shard, uint64_t match);

tide_shards *tide_shards_create(const tide_shards_desc *desc, double now);
void tide_shards_destroy(tide_shards *s);
// Runs every shard's due ticks, then carries what they sent and their ghosts
// to the shards they're for, which apply them at their next ticks.
void tide_shards_update(tide_shards *s, double now);

// A hot reload swaps every shard's build at once, between updates, once the
// world is quiet: no shard has a delivery or destroy waiting on a border, no
// message holding values (an entity arriving, an event, a singleton) is on
// its way to a server, and no checkpoint is being gathered, as the new build
// can't read what the old one wrote of those.
bool tide_shards_quiet(const tide_shards *s);
// The game's build changed (its servers' too, which the caller sets): ghosts
// on their way are dropped and sent again whole, and with a new layout
// (`laid_out_anew`), a checkpoint follows soon.
void tide_shards_rebuilt(tide_shards *s, const tide_game *game, bool laid_out_anew);

// Shards are numbered from 0, the root; one that was merged away is NULL.
uint32_t tide_shards_count(const tide_shards *s);
tide_server *tide_shards_server(const tide_shards *s, uint32_t shard);
const void *tide_shards_world(const tide_shards *s, uint32_t shard);
bool tide_shards_region(const tide_shards *s, uint32_t shard, tide_shard_box *out); // False for the root
// The bytes of the ghost messages its shards have sent one another, for tests and tools
uint64_t tide_shards_ghost_bytes(const tide_shards *s);
void tide_shards_status(const tide_shards *s, uint32_t shard, tide_shard_status *out);
// Which shard owns an entity now, as the orchestrator knows it: the shard it
// last went to, or the one that gave its handle. -1 for none.
int32_t tide_shards_owner(const tide_shards *s, tide_entity e);
// A player joined the world, or left it: the root sends PlayerJoined or PlayerLeft.
void tide_shards_player(tide_shards *s, tide_player_id player, bool joined);
// The shard whose region holds a position, or the root's (0) outside them all.
uint32_t tide_shards_at(const tide_shards *s, const double p[3]);

// A checkpoint: every shard's world and what the orchestrator keeps, at one
// tick, between updates; bytes to free(). Loading one makes the orchestrator
// it was, its shards' servers new (players connect again).
// A checkpoint says which build made it (the game's simulation identity, tide_shard_checkpoint_identity), and
// loading, recovering and restarting refuse another build's: tide_shard_checkpoint_fits says so beforehand.
uint8_t *tide_shards_save(const tide_shards *s, uint32_t *size);
// A host kept what tide_shards_save last gave, for good: the orchestrator's next checkpoint is due at its next
// change or `checkpoint_seconds` on, not at once for a world that starts or goes on (whose first it otherwise makes).
void tide_shards_kept(tide_shards *s);
// With a journal, the store hears of a tick only once its record is kept, and a checkpoint is kept only once the
// store has everything asked before it. This returns once every shard's requests so far are carried out and on
// the disk: for a host that saves a checkpoint itself (tide_shards_save). False where the store couldn't write.
bool tide_shards_settle(tide_shards *s);
// A sealed checkpoint: the world with nothing on its way between shards, nothing waiting on a border and
// nothing owed to the store, so no journal goes with it and another build can take it up
// (tide_shard_checkpoint_rewrite). NULL while the world isn't quiet (tide_shards_quiet): update and try again.
uint8_t *tide_shards_seal(tide_shards *s, uint32_t *size);
// The world's name and its last checkpoint's number (tide_shard_checkpoint_id).
void tide_shards_identity(const tide_shards *s, uint64_t world_id[2], uint32_t *sequence);
tide_shards *tide_shards_load(const tide_shards_desc *desc, const uint8_t *data, uint32_t size, double now);
// A checkpoint, then each shard's journal records kept since it, run again:
// the world as it was at the last records kept. `records` gives shard
// `shard`'s records in turn (the `index`th from 0), false past the last;
// records from before the checkpoint are passed over. NULL for a world whose
// records don't make the ticks they say. What the replayed ticks asked the store to save and delete is carried
// out again before it returns (`desc->io`), in the order of their ticks since the checkpoint and then their
// shards: a save a crash kept from the disk is there again, and one that was there is written as it was.
typedef bool (*tide_shards_records)(void *user, uint32_t shard, uint32_t index, const uint8_t **record, uint32_t *size);
tide_shards *tide_shards_recover(const tide_shards_desc *desc, const uint8_t *data, uint32_t size,
                                 tide_shards_records records, void *records_user, double now);
// One shard started again from the last checkpoint (`data`) and its journal
// records since, the rest going on: as when its machine failed
// (tide_shard_coordinator_restarted). False for records that don't make the
// ticks they say, or a shard the checkpoint hasn't.
bool tide_shards_restart(tide_shards *s, uint32_t shard, const uint8_t *data, uint32_t size,
                         tide_shards_records records, void *records_user, double now);
