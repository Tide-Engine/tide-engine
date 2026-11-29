# Shards: one world across servers

## `tide_server_shards_store` failed again: a second checkpoint at the start took the saving ticks out of the journal (2026-11-29)

**What failed.** Build run 46298502421 (MinGW release, job 141458040625), after both fixes below: "after a killed
server went on: mover 0's save isn't in .../store/Tide/store: no folder". Locally it passed 30 of 30.

**Cause.** The coordinator marks a new world `changed` ("a first checkpoint, of the world as it starts"), and a
recovered one too (`tell_map`), so it begins a checkpoint at its first drained step. `tide_serve` has already
kept its own checkpoint of that world (`tide_shards_save`) before the first update, which the coordinator doesn't
know of. When that first update runs no tick (this machine: the start's sync is quick), the coordinator's
checkpoint is the same world again. When it runs one or more (a slow sync on CI), the root's tick 0 saves the
movers first, and the coordinator's checkpoint holds them already saved and removes the logs with that tick.
The store was settled before it, so nothing was lost: the test then removed saves that no crash could have
lost, and the journal had no tick to make them again. A 100 ms pause before the first update made it fail 3 of 4.

**Fix.** `tide_shards_kept(s)` (`tide/shards.h`), over `tide_shard_coordinator_saved(c)`: a host kept what
`tide_shards_save` last gave, so the coordinator's next checkpoint is due at its next change or
`checkpoint_seconds` on, not at once. It does nothing while one of the coordinator's own is under way, a reshape
waits for one (`tell_after`), or player changes wait (`players_after`). `tide_serve` calls it after the checkpoint
it keeps of a world that starts, goes on or is taken up. No world, hash, journal record or wire format changed;
one whole-world checkpoint and its syncs fewer at each start. Hosts that don't save the start themselves
(managed hosting, the e2e tests) call nothing and still get the coordinator's first checkpoint.

With the pause: 6 of 6 pass. Without it, `tide_server_shards*` pass and the store test passes 20 of 20 looped
(Windows sanitize). Linux, macOS and MinGW are CI's.

## A shard's tick run again asked the store what its thrown-away runs asked (2026-11-29)

**What was wrong.** A sharded tick (`gen_shard_tick`) runs again, with the world copied back as the tick found it,
when code touched what the shard doesn't own. The copy put back the world and the local event log, but not the
`tide_storage` the server binds to the world (`tide_storage_bind`), which `tide_storage_ask` appends to as the code
runs. So a `Storage.Save` (or `Delete`, `Load`, `List`) made by code before it touched across the border stayed in the
tick's requests after its run was thrown away, and reached the provider's files or a managed host's `keep` though the
world that made it was gone. A journal's replay runs ticks the same way and kept them too (`tide_storage_take_writes`),
so `carry_again` wrote them again after a crash. A load or listing a dropped run asked was answered to a world that
never asked: an event-form `Loaded`/`Listed` with nobody waiting for it, or a task answer the task would ask for again.

**Evidence.** The new fixture's left bank saves `paid/<tick>`, then pays the right's bank through the World every 8
ticks, six times. Before the fix, its world saved at ticks 32, 40, 48, 56, 66 and 74, and the store had 10 files: also
30 and 31 (the first payment waited two ticks for the right's bank to be lent), and 64 and 65 (the bank had gone back,
so the fifth waited again). Recovering from the journal wrote the same four again.

**Fix.** `tide_storage_marked(world)` (how far the world's bound requests go: the store and its count and bytes) and
`tide_storage_rewind(mark)` (back to there, the index made again at the next ask), in `engine/src/storage.c`.
`gen_shard_tick` takes the mark as it copies the world, and rewinds to it wherever it copies the world back, in a game
that uses the store (`prog->uses_storage`; other games' generated C is unchanged). The tick's last run stands,
including one that ends with what crossed the border dropped (`TIDE_SHARD_RUNS`, code 0), and only what it asked
reaches the store. On a player's machine nothing is bound and the mark is empty. No world state, hash, journal record,
snapshot or wire format changed: the store's requests are no part of the match.

**Tests.** `tidec_e2e_storage_shards_rerun` (`storage_shards_rerun.tide`, `_test.c`, on the engine's orchestrator):
`storage_shards_keep_only_the_saves_of_runs_that_stand` checks the payer's six saves are the store's six `paid/` files,
the first payment waited (its tick is past 30, and `paid/30` isn't there), and its file holds its tick;
`storage_shards_recovered_from_a_journal_keep_only_the_saves_of_runs_that_stood` removes the files and recovers from a
checkpoint before any tick and the journal: the same six, and only those. Both fail without the rewind. Windows debug:
those, `tide_server_shards*` (with `_journal` and `_store`), `tidec_e2e_shards*`, `_storage*`, `_managed_store*`, the
physics and embed shard tests and the storage error fixtures, 45 of 45; the new test 10 of 10 repeated. The web build
and other platforms are CI's.

**Gaps.** The fixture saves only: a dropped run's load or listing is rewound by the same code, and what it did before
(an answer nobody asked for) is from reading the code, not a test. The managed host's `keep` gets the same requests the
provider does, so it's covered by the same rewind, but the service wasn't run against it.

## `tide_server_shards_store` failed now and then: the fixture took a tick for granted (2026-11-29)

**What failed.** CI's linux-x64 release run 46278466969 (job 141395245443) failed with "after a killed
server went on: mover 0's save isn't in .../store/Tide/store: no folder". Its Windows run of 2026-11-28
(job 140985404344) failed the same way, but in the first run, the one that stops by itself and is never
killed. So no journal or recovery was involved, and nothing was lost between the journal and the store.
No mover save was ever asked for. It failed 1 in 40 looped runs on Windows debug.

**Cause.** `storage_await_shards.tide` saved at `time.tick == 1` and loaded at `== 3`. The root's start
spawns the movers, they run tick 0 on the root, and the root hands them off at that tick's end. Their
`ARRIVE`s reach the left region at the orchestrator's next round, which comes after each update's ticks
(`tide_shards_update`). A server's first update runs every tick due since the world was made, and before
that update `tide_serve` settles the store and writes the start's checkpoint, syncing both. With one
tick due, the left has the movers by its tick 1. With two or more due (a slow sync on CI's disks, or this
machine's debug build writing to stderr), the left runs tick 1 empty, the movers arrive at tick 3 or
later, and no `Move` ever runs at tick 1. A temporary 50 ms pause before the first update made it fail
every time. The orchestrated e2e tests step 1/120 s at a time, so they always had one tick due.

The design doesn't promise otherwise (spec, Shards, Decided: "Results depend on when messages crossed
between shards"). How many ticks an entity takes between shards depends on how many ticks each server
runs per update. Delivering one round inside `tide_shards_create` was tried and doesn't help: it
delivers only the CONFIG, as the start hands nothing off until tick 0 ends. Handing the start's entities
off before tick 0 would take the movers' first tick off the root, which `shards.tide`'s bags rely on.

**Fix (tests only).**
- The fixture saves on the first tick a mover runs, wherever that is, and loads two of its ticks later
  (`Mover.fetchAt`: 0, then that tick, then -1 once asked). In the orchestrated tests that's still a
  save on tick 1 and a load on tick 3, as `until_waiting` expects. On the server the save is made at
  the root's tick 0, and the load whenever the mover next runs.
- `server_store.mjs` no longer kills 1.5 s after the start. It kills once all eight saves are on the
  disk, which the store does only after their ticks' records are kept. Then it removes them, so the run
  that goes on has to save them again from the ticks it replays. The killed run's only checkpoint is its
  start's (the next is a minute on, and nothing reshapes without `--shard-most`), so those ticks are
  always in the journal. With `carry_again` skipped, the test now fails with the same message CI gave.
  Before, the saves the killed process had written were still on the disk and hid that.

Windows debug, looped at below-normal priority, two at a time: before, 39 of 40 passed; after, 100
of 100. `tidec_e2e_storage_await_shards` passes 5 of 5. Linux and the web build of the fixture are CI's.

## Exact-build recovery, sealed upgrades and the store across a crash (2026-11-20)

The engine review found two things. A checkpoint with no journal record since
it loaded under any build that could decode the world, because the build is
checked only when a player joins. And a tick's store requests went to the
provider before the tick's journal record was written, while a replay asked
the store nothing, so after a crash the store could hold a save of a tick the
world doesn't have and lack one of a tick it has. Both were confirmed by
scratch probes on Windows ASan before anything changed. The owner left the
decisions to Claude (2026-11-20, "go with your gut"); they're Provisional in
the spec (Shards, A kept world is its build's; The server's store, Across a
crash) and listed under Picks below.

### A checkpoint is its build's (envelope 7)

- After the magic and `SAVE_VERSION` 7 the head has 61 bytes of identity: the
  32-byte simulation identity, the layout identity (`tide_game.hash`), the
  world's 16-byte name, a sequence number and a flags byte (bit 0: sealed).
  `tide_shard_checkpoint_identity` reads it; `tide_shard_checkpoint_fits`
  compares it with a build as admission does: the simulation, or for a table
  with none, the layout.
- `tide_shard_coordinator_load` refuses another build's, so `tide_shards_load`
  and `_recover` do. `tide_shards_restart` checks before it stops the shard
  it has. The managed module's `coordinator_load` and `checkpoint_world`
  refuse too (it fills the identity from `tide_game_api`, and a new world's
  name from the entropy import), so a shard is never staged from another
  build's checkpoint. The service needs no change: it reads checkpoints only
  through the module's exports, and each release has its own module.
- The world's name is the host's (`tide_shards_desc.world_id`, the
  coordinator desc's) for a new world and the checkpoint's for a loaded one.
  The sequence counts every checkpoint the coordinator makes, gathered or
  `tide_shard_coordinator_save`'s (which is why that takes a coordinator that
  isn't const now).
- `tide_shard_checkpoint_rewrite` gained `simulation` and `layout`: with them
  the result is that build's and unsealed, and with no `world` function every
  world stays as it is. It's the one way across builds. `platform/src/reload.c`
  stamps the new build on both its paths (it copied the bytes where the layout
  was the same, which the new program would now refuse), and
  `tide_shards_rebuilt` gives the coordinator the new build's identity
  (`tide_shard_coordinator_identity`) for a reload in place.
- Journal records are as they were. With the checkpoint's build equal to the
  running one, the per-tick hash check covers them.
- `tide_game.hash` is the generated header's hash without its first line; the
  simulation identity is appended after it's taken. It covers every type, the
  world's tables and each task table's code-and-frame fingerprint, which is
  what reload already trusts for "the same layout". A `--define` shows in the
  header, so two builds that differ by a define have different layouts.

### Sealing and taking a world up

- `tide_shards_seal`: NULL unless `tide_shards_quiet`; then `tide_shards_settle`
  and a checkpoint with the sealed flag. A sealed checkpoint loads as any.
- `tide_serve`, with `--shard-journal`:
  - Reads all of the folder before changing any of it (`serve_open`): this
    build's checkpoint and its records, another build's (refused, both
    simulations named, or with `--shard-upgrade` checked for sealed, the same
    layout and no records after it), or nothing.
  - A new world is checkpointed before the server listens, after what its
    start saved is in the store. So records with no checkpoint are a folder
    that lost its checkpoint, and are refused. This replaces the same day's
    pick of removing them and starting anew, which was for a server that
    ended before its first checkpoint; that can't happen now.
  - Each log starts with 32 bytes: `TSLG`, a version, the world's name, the
    sequence of the checkpoint it follows and its shard. A log of an earlier
    sequence is from before the checkpoint (a crash between the checkpoint's
    move and the logs' removal) and is passed over and said. Another world's,
    another shard's or a later sequence's is refused. A file shorter than a
    head is a cut-short one, passed over as a cut-short record is.
  - As it stops (a signal, or `--frames` running out) it tries for two
    seconds to seal the world, updating meanwhile, and says which it did. A
    world that isn't sealed keeps its journal.
  - `--shard-seal` goes on from the folder, skips the service loop, seals and
    exits 0, or 1 if it couldn't.
  - `--shard-upgrade` writes the sealed checkpoint beside as
    `checkpoint.<first 8 bytes of its simulation, hex>`, rewrites it for this
    build in memory, loads it and writes this build's checkpoint over
    `checkpoint`. Until that move the folder is the old build's.
  - `--shard-verify` runs before the port is opened, with shards the
    orchestrator makes itself, no journal callbacks and no store: it recovers
    (or with `--shard-upgrade` takes the world up and runs 240 updates),
    prints each shard's tick and world hash and exits. Nothing is written.
  - On POSIX the folder is synced after a checkpoint's move and in the flush
    after a log is made (`serve_sync_folder`). Windows keeps names with the
    file.
- `tide run --server` passes the three flags on (`compiler/cli/main.c`,
  `help.c`).

### The store keeps step with the journal

- `tide_server_desc.hold_store`: `tick_end` moves the tick's requests to
  `held` instead of sending them, and `tide_server_store_release` sends them.
  `shards.c` sets it for every shard of a world with a journal and releases
  after `flush` in `tide_shards_update`, in `tide_shards_settle` and as a shard
  stops. Before a server's first tick a release also sends what the start
  asked, which no record has. A server with no journal is as before.
- `tick_end` now hands requests over after `journal_tick`, not before, for
  every server. A managed module's host gets the journal import before `keep`.
  Answers reach the same tick as before.
- `tide_storage_settle` waits for a line's batches and for the provider's
  flush, leaving the answers. `tide_shards_settle` flushes the journal,
  releases and settles every shard. A checkpoint action settles first and
  aborts if the store couldn't write; `tide_serve` settles before the
  checkpoints it saves itself.
- `replay` in `shards.c` binds a store to the world while its records run and
  keeps each tick's saves and deletes (`tide_storage_take_writes`). After
  every shard has replayed, `carry_again` sorts them by ticks since the
  checkpoint and then shard, carries them out on this thread
  (`tide_storage_serve`) and waits for the flush, before `tide_shards_recover`
  returns. `tide_shards_desc.io` is where; `tide_serve` sets it to the
  hosting's. A journal's tick numbers are each shard's own count, so "ticks
  since the checkpoint" is the common clock: every shard's cursor is the same
  update.
- `tide_shards_restart` drops what its replay gathered: the shard's `stop`
  released and finished its line, and the provider is still this process's.
- `tide_serve` keeps a journaled world's store in `<folder>/store`
  (`tide_platform_io_init`'s directory), so the folder is all of the world.

### Picks

1. Envelope 7 with the identity, refused on a mismatch at every entry point.
   Envelope 6 saves aren't read.
2. Upgrades only from a sealed checkpoint, by `--shard-upgrade`, the same
   layout, the source kept beside. A server seals as it stops.
3. The store is never ahead of or behind the recovered world (option B of the
   proposal). No stamp per key.
4. A journaled world's store is in its journal folder.
5. No way back after an upgrade but a copy of the folder.

### Tests

- `tests/test_shard_identity.c`, `shard_checkpoint_is_its_build_s_alone`:
  identity read back, sequence counting, another simulation refused, tables
  with no simulation by layout, envelope 6, a cut-short head and unknown flags
  refused, seal, and a rewrite that is the other build's and unsealed with
  every world's bytes as they were. The bounds test's offsets moved by 61.
- `shards_refuse_a_checkpoint_of_another_build_with_no_records_since`
  (`shards_test.c`): load, recover and restart refuse, none of the other
  build's rules ran, the original recovers to its hash; then seal, rewrite,
  load under the other build, whose rules run, and its checkpoint keeps the
  world's name with a later sequence. The existing divergent-replay test no
  longer changes the simulation, so it still reaches the replayed tick.
- `storage_shards_ask_the_store_once_their_ticks_are_kept`
  (`storage_await_shards_test.c`): no request reaches the provider between a
  record being written and the next flush, and no checkpoint is handed over
  with a request still posted, with checkpoints every 0.05 s.
- `storage_shards_recovered_from_a_journal_save_again_what_their_ticks_saved`:
  eight saves of journaled ticks removed from the disk are there again as
  `tide_shards_recover` returns, with their bytes, and the waiting tasks find
  them.
- Each of the three fails with its fix taken out (identity compared as equal;
  `hold_store` false; `carry_again` skipped).
- `tide_server_shards_journal` (`server_journal.mjs`, now with a second server,
  `tide_server_shards_next`: the same game with `shards_players_walk_next.tide`
  in place of `shards_players_walk.tide`, one function's body, so the same
  header and another simulation): records with no checkpoint refused; the next
  build refused, and refused with `--shard-upgrade` while unsealed;
  `--shard-verify` exits 0 with every file's SHA-256 unchanged; both
  recoveries seal as they stop and leave no log; the next build is refused on
  the sealed world, verifies it with `--shard-upgrade`, takes it up, leaves
  `checkpoint.<id>` equal to the sealed bytes; the first build is then
  refused; the next build's killed run is sealed by `--shard-seal`.
- `tide_server_shards_store` (`server_store.mjs`, `storage_await_shards.tide` as
  a server): the start's save and the eight movers' are under
  `<folder>/store/Tide/store` after a run that stopped, and after a killed
  server went on from its journal. This is the platform's real provider and
  its flush. Since 2026-11-29 (the section at the top) the server is killed
  once the saves are on the disk, and they're removed before it goes on, so
  going on must write them again.
- Windows ASan: those, with `tidec_e2e_shards`, `_shards_players`,
  `_shards_visibility`, `_storage`, `_storage_await`, `_storage_await_hidden`,
  `_managed_store`, `_managed_store_shards`, `tide_server_shards` and
  `earth_tests`, 13 of 13.

### Gaps

- A kept world can't cross to a build with another layout. Reload carries one
  over with the old build's layout description, which a server build doesn't
  have and a checkpoint doesn't hold.
- An event-form load whose answer was on its way at a crash isn't asked
  again (the proposal's step 4). It needs each shard's unanswered requests in
  the checkpoint and matched against the records' answers. Waiting tasks do
  ask again.
- The managed side replays one shard beside live ones and writes nothing
  again; that needs the stamp per key (option C) or the service's own fence.
  The service's tests weren't run against this build.
- Two shards saving one key in one update are written again in tick-then-
  shard order, which can differ from the provider's first order.
- The fixture has no `Storage.Delete`, so a delete run again is covered only
  by `tide_storage_take_writes` keeping the tick's order.
- POSIX folder syncs and MinGW are CI's.

## A journal that can't be read stops the start (2026-11-20)

**The bug** (review of `ec94d6ca7`, Windows ASan): `platform/src/serve.c`'s
`serve_read` returned NULL for any failure, and its callers took NULL as "no
such file". A valid `shard-0.log` held open by another handle that denied
reads and allowed deletion was skipped: `--shard-journal` reported a
successful recovery, exited 0, saved a checkpoint without that shard's ticks
(a different world from a readable control) and removed the log. The same
conflation made an unreadable `checkpoint` start a new world over the old
one's folder. `tide_server_shards_journal` passed throughout.

**Now** (native host only; the engine's `tide_shards_recover`, replay and
the checkpoint format are unchanged):

- `serve_read` answers absent (`ENOENT` from `fopen`), read, or unreadable
  with a reason: any other open failure, a path that isn't a file (POSIX
  opens folders for reading, so it's checked with `fstat`), a size that
  can't be had or is over 4 GiB, or a short read.
- Starting reads the whole folder before changing anything in it. An
  unreadable checkpoint, a folder that can't be listed, or any unreadable
  `shard-<id>.log` prints which file and why and exits 1 with every file as
  it was. Only after `tide_shards_recover` succeeds is the new checkpoint
  written and the logs removed, as before.
- Logs are found by listing the folder (`serve_list`: `FindFirstFileA`,
  `opendir`), parsed strictly as `serve_log` names them. This replaces the
  scan that gave up after 64 ids with no file: ids a merge ended are never
  given again (`gone`), so a long-lived world's active ids can be further
  apart than that, and its later shards' records were silently skipped. The
  ids found are a list (`serve_world.left`), not a dense array, so a far id
  costs nothing. The checkpoint's own membership isn't needed: the replay
  asks only for the shards the coordinator loaded, and a log no shard of the
  checkpoint has (a shard started since, whose shape was never told) is
  removed with the rest at the checkpoint the start makes. An unreadable log
  fails the start whether or not the checkpoint has its shard.
- Each log is indexed once as it's read (`serve_kept.records`);
  `serve_records` no longer walks from the file's start for every record.
- Three cases, kept apart: a log that isn't there is a shard with no ticks
  since the checkpoint (a checkpoint removes every log); an unreadable one
  fails; bytes after the last whole record are a record cut short as it was
  written, passed over as before, and now said on stderr with the count.
- My pick, which the owner left to me for now (2026-11-20): a folder with logs and no checkpoint (a server that
  ended before its first checkpoint was kept) says so, removes them and
  starts anew. Before, the new world appended its records after the old
  one's until its first checkpoint removed them, and a crash between that
  checkpoint and the removal could replay the old world's record at the new
  one's tick and fail recovery.

**Tests.** `platform/tests/server_journal.mjs`, between the kill and the two
recoveries, each against the killed run's real files: a folder in the log's
place, then in the checkpoint's (unreadable on every platform), must exit 1
naming the file, with no new world and every file's SHA-256 as it was; a
folder named `shard-900.log` must be refused too (the old scan never reached
it); on Windows, PowerShell holds the log with `FileShare.Delete` only, as
found, and the log must still be there with the folder unchanged. Then the
log gets a cut-short record after its last whole one and a three-byte
`shard-900.log` is added: the recovery must name both ends it passed over,
and `shard-900.log` must be gone after it. On the old `serve.c` the test
fails at the first case, the server having already replaced the checkpoint.
Windows ASan: `tide_server_shards_journal` passes in 3.7 s, and
`tide_server_smoke`. POSIX (`opendir`, `fstat`) and MinGW are CI's.

**Gaps.** A length damaged in the middle of a log can't be told from a
cut-short end: the records have no checksum of their own, so everything
after it is passed over (records replayed are still checked by their world
hashes). That's the journal's format, which is being designed elsewhere.
The folder must exist before the server starts, as before. The managed
host's journal is the service's and wasn't looked at here.

## Persistent-world upgrades (2026-11-19 audit and proposal)

- **Admission.** `engine/src/session.c` (protocol 27) and `engine/src/hosting.c`
  (protocol 2) compare the generated 32-byte simulation identity exactly. The
  compiler combines the checked graph with the Tide version and the CMake
  source digest (`compiler/src/asset_usage.c`, `compiler/CMakeLists.txt`). The
  digest covers compiler and engine sources and headers, build flags and some
  host/CLI code. A source-only or version change can invalidate admission even
  when the game layout and a captured replay agree. `tide_game.hash` serves
  layout and reload, and an immutable managed release ID selects the shipped
  module, pack and client. Each answers a different question.
- **Checkpoint and journal.** `engine/src/shards.c` loads the coordinator
  envelope (currently version 6), then unpacks each generated world with its
  game's layout. The recovery entry points do not check a release or simulation
  ID in those bytes. They skip records older than the saved shard cursor and
  require every subsequent record to run at its expected position and reproduce
  its full-world hash through `tide_replay`. A readable checkpoint only checks
  what the current reader can decode. A successful replay checks the captured
  history. The native `--shard-journal` host relies on the operator starting the
  matching executable and pack. The managed worker uses `shard_stage`,
  `shard_replay` and `shard_begin` in that order, abandoning startup on a replay
  failure. The ordinary managed checkpoint carries session metadata (including
  reconnect identities, cookie digests and bans) beside the world. A game's C
  save/load hooks replace the payload codec for that ordinary checkpoint.
- **External storage.** A replay consumes recorded storage answers. It does
  not redo external writes, and unanswered awaited requests can be reissued
  when the recovered server starts. A checkpoint and the key/value store can
  represent different points in time, especially across a shard crash. A
  world handoff has to account for the store namespace and outstanding writes
  and reads as well as the checkpoint and journal. See `notes/voxels.md`, §3d.
- **Managed release selection.** Read-only service audit at
  `Tide-Engine/tide-services` `702da514`. Ordinary match recovery reads the
  saved match's immutable release and verifies its checkpoint digest before
  restore (`hosting/matches.mjs`). A running sharded world uses its own bundle,
  including for shard replacement, and match-zero serves that world's client.
  On service restart, `Worlds.recover` calls the same `front`/`start` path as
  an idle-world start for worlds it had recorded as running. If the project
  points at a different release, `start`
  discards the old world's row, checkpoint and journal files before starting a
  fresh world, even when the two releases have equal simulation IDs. Release
  pruning protects starting/running sharded worlds, while a stopped sharded
  save alone does not pin its release (`hosting/maintenance.mjs`). The audited
  service revision did not call the engine's managed key/value-store exports.
  A scratch probe using that revision's `Store`, `Worlds` and `Maintenance`,
  with a stub coordinator and disposable files, confirmed original-release
  recovery and the changed-release discard on service restart.

### Proposed first upgrade rehearsal

1. Recover a copy with the original immutable server and pack. Check each
   shard's journal against its saved cursor and hashes. Abort on a gap or
   divergence. For a cutover, stop admission and player input, drain
   old-build handoffs and pending lifecycle work, and flush old journal and
   storage writes. Capture one complete coordinator checkpoint with all shard
   cursors and the corresponding store state. `tide_shards_quiet` is a local
   guard against pending old-code deliveries and checkpoint gathering. The
   managed barrier would also need to coordinate the external store and hosts.
2. Stage the target with that checkpoint on a copy. Start with a release pair
   whose coordinator envelope, world layout, pending task frames and values
   are compatible. For a later layout change, local reload shows a possible
   implementation using the old layout, `tide_shard_checkpoint_rewrite` and
   `tide_migrate_world`. Rewrite handles world payloads inside the current
   envelope; a changed coordinator format or versioned game values need their
   own explicit conversion. Reject unsupported work or state loss. Begin the
   target's journal at the captured cursors, with every historical tick replayed
   by the source build.
3. Check entity keys, ownership, roster and reconnects, task state, and store
   values against the cutover checkpoint. Drive bounded target ticks and
   recover them with the target bundle to reproduce their hashes. For a live
   cutover, publish the new generation's checkpoint, release and client
   routing together only after the checks pass. Retain the source generation
   through staging. Rolling back after the target accepts play or changes the
   store requires a policy for those writes.

The first owner decision is whether to keep saved sharded worlds pinned to
their release until explicit replacement. That determines the retention and
release-selection work required before any managed upgrade can safely stage a
candidate. Rollout, retention, schema conversion and post-cutover rollback
remain open. The spec's exact-release recovery contract still applies.

**Regression.** `shards_reject_divergent_replay_after_decoding_a_checkpoint`
uses a real generated checkpoint and retained shard records. A copy of the
game table models a changed release with the same layout and reader. It reaches
the replayed tick, changes a match value and is rejected. The original table
recovers from the same bytes to the original full-world hash. This is a replay
boundary check within one fixture. On Windows ASan and WASI, all five focused
targets passed (`shards`, `managed_store`, `managed_store_shards`, `net`,
`hosting`). The native `tide_server_shards_journal` process test also passed
on Windows ASan. The change is limited to tests and notes.

## Logical keys, tagged dependencies and private slots (2026-11-06)

The owner-approved Entity128 migration removes physical index ranges from shard
allocation and routing. Every complete logical key enters the coordinator's owner
directory when first advertised by an owning shard, and ARRIVE changes its owner.
The agent compares current/previous live ownership sets and reports new keys,
including births on a region, without retaining dead history or resending the
whole directory. A death removes the directory key and releases matching private
AWAY metadata on other shards. Exact-key hash maps preserve all 128 bits; root
singleton hashes have separate storage, rather than a sentinel Entity key.

Unknown is distinct from dead. An unknown ARRIVE returns to its sender. Other
unknown requests are dropped and retried until an authoritative absence proof
is available: the nonzero logical birth clock is strictly older than every
live shard's reported clock, every live/recovering shard has reported, the key
is absent from the owner directory and no pending ARRIVE protects it. Birth zero,
same-clock and future keys never gain this proof. Restarting clears the report
barrier until the recovered shard reports again. This lets an old destroyed key
remain harmless after its private slot has been reused, without retaining global
dead-key history or confusing a delayed birth with a death.

Critical invariant: every step first collects complete keys from all pending
ARRIVE trees into a bounded transient set, before carrying any sender. A newly
spawned entity can move in its first tick, appearing in no owned-key report.
Malformed tree framing disables absence proof for the whole step. Once an ARRIVE
is carried, its directory entry remains through delayed injection; only explicit
FREED removes it. The protected-key set is cleared each step and retains at most
its high-water capacity, never lifetime history. Tests cover requester-before-
sender ordering, delayed injection, missing/recovering reports, same/future/zero
births, malformed trees and a destroyed key whose private slot has been reused.

A shard keeps parked dependencies and retries outstanding requests after the
existing 30-tick pin interval. Asked records carry the exact tagged reference and
unsigned tick; subtraction is wrap-safe. Records no longer held by a waiting
dependency or current handoff request are purged. Retrying can add about half a
second at 60 Hz after a late ownership advertisement, without a forwarding loop
or false GONE response. The request pass includes already parked commands, so
an expired request is retried even when no new system run touched the key.

The retry regression covers both unsigned zero wrap and the signed
`INT32_MAX` to `INT32_MIN` boundary (2026-11-07). Resumed handler delay uses
Tide's wrapping integer subtraction instead of C signed subtraction. The
negative-clock case also exposed a generic async deadline helper overflow;
its widened, saturating arithmetic and the tick increment are compiler fixes
recorded with the corresponding language validation.
The updated shard fixture and dedicated task-clock fixture pass on Windows
ASan and WASI, including both signed boundaries; Linux UBSan remains CI coverage.

Singleton dependencies use explicit `tide_shard_ref` tags, with zero Entity words
for a singleton. No Entity bits are reserved for internal markers. Internal mixed
records use 24-byte hidden words (full key plus tag, or a number and zero tail),
retaining their logical record strides. The reader checks reference tags and
canonical zeros; generated world validation checks complete list shapes and
nonapplicable words before adoption. Parked/deferred references carry their tags.

CONFIG carries the public 64-bit identity clock from the authoritative root, so
new empty shards inherit that endpoint's birth clock. Per-entity causal identity
excludes the current shard, preserving it through handoff. Checkpoint envelope 6
uses full keys and no physical allocator ranges; hosts and generated games rebuild
together. The status API exposes `identity_clock` instead of range counters.

The shard protocol/horizon filter passes 10/10 on Windows ASan and WASI (nine
new protocol cases and the existing private journal replay). All five generated
shard integration targets pass on Windows ASan and WASI after the final horizon change:
movement/checkpoint/recovery, players, visibility, Box2D and Box3D. New generated
tests reject malformed
word tags, nonzero inactive words and bad record shapes before raw adoption,
and exercise retries across uint32 tick wrap plus unused-request reclamation.
Final broad integration results are recorded with the completed migration.


## Journal recovery budget on hosted runners (2026-10-29)

Nightly `40960903022` at `cfbb6d15d` failed only the journal test in its
Windows native suite. The second process reported recovery and its immediate
checkpoint after 0.43 seconds, then all three journal files kept growing
through the final sample at 24.19 seconds. Its fixed 25-second deadline killed
it before the 200 service updates finished. `RUN_SERIAL` was already active.
This is evidence of ongoing recovery-test work, not a stalled startup; the
log does not isolate disk latency from other hosted scheduling costs. This
ordinary release job had no sanitizer instrumentation.

The harness now allows 60 seconds per process. CTest allows 130 seconds for
the initial 2.5-second crash run, two recoveries and cleanup. Both recoveries
still require all 200 real-time updates, normal exit and the recovery report.
The server's durable flush/checkpoint behavior, process isolation, diagnostics,
kill/reap cleanup and assertions are unchanged. File progress never resets
the deadline. Hosted Windows and MinGW must confirm the extra budget suffices;
this is a correctness-test allowance, not a claim about journal performance.

Validation: the freshly built Windows ASan `tide_server_shards` passes the
actual `tide_server_shards_journal` CTest in 3.50 seconds (Clang 23.1.2,
Node 24.22.1). CTest JSON confirms `RUN_SERIAL: true` and `TIMEOUT: 130`.
Scratch child-process doubles with two 26-second recoveries make the old
harness fail after 27.78 seconds and the revised one pass after 54.77 seconds.
A recovery that keeps writing but never exits still fails after its fixed
60-second budget (62.80 seconds overall); exit 7 and a missing recovery report
also fail. Every probe verifies all child processes and temporary journals
are gone. Node syntax and whitespace checks pass. No runtime code changed;
this native-only fixture needs no web rerun or full suite.

After merging dev's independent interactive-host changes, the affected native
targets rebuild cleanly and the journal CTest passes again in 3.56 seconds.
The accompanying Render3D correction also passes its native ASan Vulkan/OpenGL
and web WebGL/WebGPU checks against that merged platform code.

## Isolate the durable journal integration test (2026-10-29)

Build `40787272828` failed the MinGW journal test inside its second process's
own 25-second budget. Recovery and its immediate checkpoint had completed
after 3.19 seconds; the timeout found a checkpoint and three new shard logs.
Unlike the earlier shared-deadline failure below, this process had its full
budget. The log has no intermediate file/update history, so it does not show
whether the remaining time was spent progressing slowly or stalled.

CTest ran the journal process beside `tide_cli_installers` (62.62 seconds),
`tide_platform_rooms` (68.26 seconds), and successive Earth/Newton/shader tests
with four-way parallelism. Its 200 service updates use real time and durable
disk commits, rather than a fixed wall-clock duration. `RUN_SERIAL` now keeps
this disk-synchronous integration test apart from other CTests; ordinary
machine activity remains uncontrolled. Runtime flush ordering, the killed
first process, both 200-update recoveries, all assertions, the 25-second
per-process limits and the 80-second CTest limit remain unchanged.

`server_journal.mjs` also records its initial journal file sizes and changed
sizes at most once a second in the existing per-process timeout log. This is
bounded diagnostic sampling, not a progress-based deadline extension or a
success condition. A repeat failure can distinguish unchanged files from
ongoing writes/checkpoint replacement. The interval ends with its child;
failure still kills/reaps that child before removing the temporary directory.

Validation: a warning-free native optimized server build and the actual
`tide_server_shards_journal` CTest pass (3.39 seconds), with Clang 23.1.2 and
Node 24.22.1. Configured native CTest JSON confirms `RUN_SERIAL: true` and
`TIMEOUT: 80`. A scratch process double keeps appending journal bytes but
never exits its recovery: the harness still fails at that process's unchanged
25-second deadline (27.6 seconds overall), reports 24 changed-size snapshots,
and leaves neither child running nor its journal directory. Node syntax and
scoped whitespace checks pass. This checkout has no configured MinGW tree,
so the next CI run must confirm that platform and whether isolation removes
the hosted failure. No full suite or manual CI dispatch was run; no runtime
or persistence behavior changed.

## Journal integration-test deadlines (2026-10-26)

Build `40338328972` at `195c8f1d` failed only
`tide_server_shards_journal` in the completed MinGW suite: the third process
began 19 seconds into the shared 25-second deadline and was stopped six
seconds later, after reporting successful recovery and listening. The log
does not identify the disk/scheduling cost of the preceding recovery.

`platform/tests/server_journal.mjs` now gives each server process 25 seconds.
The kill-after-2.5-seconds case and both 200-update recoveries retain their
work and assertions. CTest allows 80 seconds for the three bounded processes;
the adjacent UDP/room tests retain 30 seconds. On failure the harness kills
and reaps its current server before removing the journal directory, including
when its deadline fires, instead of exiting with the child still running.
Runtime persistence, flush ordering and recovery behavior are unchanged.

Validation: the freshly built native optimized server passes the real CTest
in 3.39 seconds (Clang 23.1.2, Node 24.22.1). Scratch process doubles delaying
each recovery 13 seconds make the old harness fail in its third run at 25.09
seconds and the new harness pass at 28.65 seconds. A stalled recovery still
fails at its own deadline (27.62 seconds including the first run); exit 7 and
missing recovery output also fail. Every new-harness probe leaves no child
or journal folder. Regenerated CTest metadata confirms only this test's
deadline changed; Node syntax and whitespace checks pass. MinGW and other
hosted platforms remain CI confirmation; no workflow was manually dispatched.

## Border and recovery audit (2026-10-24)

The owner reported further disconnects, a zero online count and a car being
pushed back at an apparent border. The production checkpoint contained a live
car with `Roster.online == 0`; replaying its retained records also reproduced
a negative count after the final departure. Raw captures stay in ignored build
storage. The invisible town edge was a separate Earth projection bug
(`notes/docs-site.md`, Town-edge collision correction).

The audit reproduced and fixed these engine failures:

- A needed neighbour that timed out stayed in `clients` forever, so `follow`
  never reached it again. Lost neighbours now release their failed endpoint
  for one update, then go through admission again with the original cookie.
  That absent update lets `update_admissions` discard the detached endpoint.
  Refusals and kicks are terminal. `outlive_home` no longer hides a home kick
  by selecting another connected shard; its reason and message reach the caller.
- A world's journal could contain a departure newer than the coordinator's
  checkpoint. Loading replayed the departure, then the coordinator sent it
  again after its absence grace. Joins newer than the checkpoint also lacked
  their saved cookie. With checkpoints enabled, connection changes are now
  batched and checkpointed before the root gets their PlayerJoined/PlayerLeft
  notifications. Membership/cookie tracking waits while that checkpoint is
  gathered or kept, so its header and captured worlds agree.
- Checkpoint envelope 5 stores the pending notifications with that roster.
  Loading reissues them. Generated `tide_shard_state.members` is a bounded
  bitset in match state, updated before dispatching those notifications, so
  replay or reissue cannot deliver the same logical arrival/departure twice.
  It uses existing checked list/COW operations and adds no runtime function
  called by generated code. The wire protocol remains 18; the internal world
  layout and simulation identity change. Older releases retain their own code
  and checkpoint reader; their raw saves are not this new layout.
- A restarted root reconciles committed membership, leaving uncommitted
  notifications behind their checkpoint barrier. A shard restarted while a
  checkpoint is gathering is asked for its replacement snapshot.
- Anonymous joins could take slots reserved for recovery when the game was
  full. The server's reuse search now excludes admitted slots. Global
  departures revoke admissions on every shard (a zero-cookie admission
  instruction); `tide_server_unadmit` frees an unused slot's old identity so
  the next player's cookie can be admitted there, while live connections and
  migration reservations remain intact.

`shards_players_test.c` now covers repeated crossings, reversals and a
four-region corner at 60/144/240 updates per second, with up to 100 ms one-way
latency, 50 ms jitter and 15% loss: one visible avatar, never two authoritative
owners, stable identity and continued verification. A seven-second outage of
an already-followed neighbour must recover before crossing into it. Further
regressions cover a kick with a healthy neighbour, reserved-slot rejection and
reuse, and invalid lifecycle player IDs without changing the world.

Earth's tests cover a departure replayed just before a crash, joins cut both
before and after their first game tick, a root-only restart, original cookies
and avatars, repeated lifecycle notifications, and ordinary leave/rejoin churn.
The pre-fix departure, neighbour, kick and reservation regressions all failed.
Checkpoint-enabled worlds now pay for one checkpoint per batch of membership
changes, in addition to periodic/shape checkpoints. This is durability work
on joins/leaves, not an optimization of steady tick traffic.

Validation: warning-free native/web debug builds; all 2,621 enabled native
and 2,479 enabled web CTests pass, including the 12 shard-player and 15 Earth
checks, native Vulkan/OpenGL and web WebGL/D3D11/WebGPU. Both retain the
existing disabled MicroDuck right-turn limitation. Optimized native and web
Earth builds, native town/car captures, muted WebGL/WebGPU landing/walking
checks and the 64-bot dynamic-merge run pass (`notes/benchmarks.md`). Release
ordinary/split pins agree with debug/WASI. The companion hosting service's
Svelte check/build and all 58 tests pass against the staged compiler/runtime,
including real room border crossing, host loss and checkpoint/journal recovery.
Node is 24.22.1. Android, other operating systems, MinGW and sanitizers remain
CI coverage; no workflow was manually dispatched. Merging dev's session-parser
and scene/compiler changes was clean in code; both new notes sections were
retained when resolving their prepend conflicts. Both full builds pass again,
as do the overlapping 283 native and 275 web checks (all compiler end-to-end,
prefab/startup, engine, dedicated server/room, Earth and its benchmark pins).
The merged staged toolchain also passes all 58 companion hosting tests again.

Published merged source `2848e7ce` to the existing Earth project as release
`0909a3821941f523d8a6780e213bb0acf310a1333cc003ba0d183a4c7cb0424a`.
The downloaded production client's embedded payload matches the bundle.
Two muted Chrome clients, WebGL and WebGPU, each walk for 75 seconds through
the live relay, retain room 966ANR and show two online players on one shard,
with no renderer errors. After both close and more than the empty-world
minute elapses, a fresh client joins, walks and shows one online player on
one shard. Production remains one shard; the real multi-host/border/outage
coverage above is isolated service/test coverage, not a provisioned live fleet.
No service code, fleet size or hosting limits change in this audit. A local
DNS outage required command-scoped resolver overrides for publishing and
browser checks; no persistent computer/network settings were changed.

The language-level design, agreed with the owner on 2026-10-22, is `docs/spec.md`, Shards: what's Decided there is the owner's, what's Provisional the agent's picks. This file is how it's built, what code relies on, the tests and what's left.

## Status

Built (2026-10-23): the language surface, the generated shard code, the session's shard messages, the engine's orchestrator, players moving between shards (`tide/shard_client.h`), a sharded match on this machine through `tide_session_start` (the standard host's `--shards`), and a sharded world on a dedicated server (`tide_serve --shards`), joined at its front and followed over UDP. End-to-end tests cover moving, ghosts, waiting on borders, forwarded events, checkpoints, splitting, a player following their avatar, and a real server and client process. Since then (same day): crash recovery from journals, the orchestrator split into agents and a coordinator that the hosting service runs across machines (`Tide-Engine/tide-services`), regions split and merged by load, hot reload of every shard at once (native and web), visibility, and Box3D and Box2D across borders. Then (same day): a world of one region is the root alone and a quiet world comes back together into it, the root's settings on every shard, parts and joints across borders, copies of every shape, indices given back by entities destroyed away from home, and clients sending at most once a tick unless they have news. Then (same day): watching an area far from the player (`Session.Watch`), views drawing every shard a machine follows, and two handoff gaps closed (a ghost dropped while its entity arrived, and routes letting a shard go while an entity was on its way to it). The gaps below are what's left.


## The language side

The owner's rule (2026-10-23): shards aren't a game's concern, and what a game declares is a fact about the game, not an instruction about shards. A game writes `shards` and `reach`; a C library's package writes `[Native]` and `[Together]`. They replaced, the same day, `shardRange`, `[Partition]`, `[PerShard]` (singleton and field), `[Shared]`, `[Ghosts]`, `[GoesWith]` and `Shards.moves`.

- `settings { shards = true; reach = 64; }` (`check_settings` in `compiler/src/check.c`; internally still `prog->shard_range`): `reach` is required with `shards` and means nothing without it; both errors say why.
- **Where an entity is**: `[Position]` vectors of two or three axes on match components (`note_position` from the `[Position]` check, into `prog->positions`). `tide_shard_where` tries the game's in declaration order, then the packages' (`shard_position`), then `Transform`'s `localPosition` (a root's is its world position). `check_shard_fields` makes every one in a sharded game have as many axes (`position_axes`). A spawn of an archetype with any of them, or `Transform`, is placed and gets no `tide_follows`.
- `Shards.Owns(entity)` and `Shards.delay` (`compiler/src/builtins.c`): `tide_shard_owns_now` (the world the thread's tick or frame registered with `tide_shard_use`) and the thread-local `tide_shard_delay_now`. In a game that isn't sharded `Shards.Owns` compiles to `true` (`gen_builtin_call`), so a library's loop over other shards' entities compiles away.
- `ensure_shards` adds two hidden declarations: the sparse component `tide_ghost { int source; }`, which every match archetype can have (`derive_archetypes`), and the singleton `tide_shard_state`: `shard` (the id + 1, 0 for a world that's no shard), `role`, `sent` (the last number its messages had), `acked`, `next`/`end` (the entity index range it gives from), `singletons` (a bit for each of the game's singletons it owns), `moves` (arrivals and departures, which C libraries read with `tide_shard_moves_now`), and lists of plain numbers and bytes: `regions` (7 doubles each: shard, box lo, box hi), `ranges`, `heard` (per sender, the last number applied), `pins` (borrowed entities kept until a tick), `asked`, `gone`, `held`, `outbox`, `waits` and `shared`. They're match state like any, so snapshots, hashes, packing and the clients' worlds keep them.
- Every per-entity match system and handler is filtered `without tide_ghost` before archetypes are derived: a shard runs code for what it owns, and reads ghosts through queries and `World`.
- A per-entity match system taking a game singleton `mut` warns in a sharded game (`warn_shard_singletons`): each region's shard would borrow it from the root in turn, every tick. Code for no entity runs on the root, which has the singletons, and doesn't warn. Fixture: `compiler/tests/warnings/shard_singleton_rows.tide`.
- **`[Native]`** (`field.native`, the last member of `field`, so positional initializers end in a `false`): on a match component, a number or a bool with no default, 0 on a ghost and on a record taken in; on a match singleton, anything, and the singleton is `decl.native_state`. Such a singleton isn't shared (`shard_shares`): each shard keeps its `[Native]` fields, and its other fields are the root's, which `singletons_of` appends to the root's singleton ghosts (`tide_shard_put_shared`), a region's `GHOSTS` receive keeps (`tide_shard_state.shared`) and every tick starts by applying (`tide_shard_apply_shared`), in the world's own heap (`tide_world_tick_on` sets it first: until 2026-10-23 it read the list in whatever heap the thread had last, which a session, running servers and clients on one thread, made a client's every tick diverge as soon as a game had such a singleton; the box tests, servers alone, were lucky). A region's code that wrote those fields (code for an entity) sends them to the root at the tick's end when they differ from the root's it holds (`tide_shard_send_shared`, `TIDE_SHARD_SHARED`, numbered), and keeps them as the root's meanwhile; the root takes them as its own (`tide_shard_take_shared`), and they reach every shard as the root's do. Two regions writing at once: the one the root applies last. `check_shard_fields` makes those other fields plain values. Code for no entity taking one runs on every shard when it's declared in the same package (`shard_everywhere`, `same_package`): the library's own; a game's runs once, on the root, so its writes to the settings are the root's and reach every shard.
- **`[Together]`** on a match component's `Entity` field (`prog->together`, `struct field_mark`): handoff keeps what it names with the entity that has it (below).
- The visibility directory (`tide_visibility_state`) is shared like a game singleton (`shard_shares`), and `tide_visibility_create_group`/`_set_group`/`_destroy_group` call `tide_shard_singleton_may` in a sharded game, so a region's change waits and borrows it. Its ghost and take code releases its maps through `put_singleton_release`, as builtin singletons have no `tide_release_` of their own.
- A machine's home can end under it (`outlive_home`, `engine/src/shard_client.c`): a region merged into another stops once what it owned has gone there, but the machine moves its home only once its verified world shows that, which corrections can put a second behind. Before 2026-10-24 it went offline (`TIDE_DISCONNECT_SERVER_LEFT`), found by `bench_earth --split 4 --busiest 25`, with the regions merging while few were in. Now it plays on in the shard its route last named as its home (`wanted`), or another it follows, or else comes back in at the root with its cookie, which every route reaches. Making the retiring shard wait for its players instead kept a drained shard running that the rest of the protocol takes as gone (`shards_merge_quiet_regions`' index check failed).
- An entity's record (`tide_shard_put_one`, `tide_shard_take_one`) writes its components with the recipient-state codec, which leaves out `Visibility`'s hidden `overrides` (who may have each restricted component: a recipient isn't told). `shard_hidden_fields` writes and reads them too, after the rest of the `Visibility`. Until 2026-10-24 they were left out, so a component restricted by `visibility.Set<T>(audience)` went to everyone once its entity had changed shards, until the game set it again (found by Earth's players' walkers).

## Generated code (`compiler/src/shard_codegen.inc`, `shard_messages_codegen.inc`, `shard_world_codegen.inc`)

- **Ownership.** `tide_shard_owned(w, e)`: alive here and no ghost, spawned this tick, destroyed here (`tide_entity_died_here`), or confirmed gone by its owner (`gone`). `tide_shard_may` is what `World.Set`, `Add`, `Remove`, `Destroy`, `Unload`, `Snap` and parenting call first: false, noting the running code's identity and what it touched (`tide_shard_note`), for anything else. A `mut` shared singleton is checked as a system or handler starts (`tide_shard_singleton_may`; a singleton is noted as the entity `{number, TIDE_ENTITY_TEMPORARY}`).
- **Identity.** A system sets `tide_shard_code` (1 + its index) and `tide_shard_this` as its body starts, and returns at once when the tick's skip set has it. Event deliveries do the same in the dispatcher (1 + systems + the event's number, and each code's occurrence count this run); a skipped delivery is parked (`tide_shard_park_<Event>`: its code, target, the tick it first tried, a command's sender, what it touched and the event's value) instead of run. `Destroyed`'s handlers are noted by its code and the entity the destroy is of (`tide_shard_dying`, set by the shard's `destroy_now`, occurrence 0), and what waits is the destroy (below). A task's resume is noted by its kind's code (after the events'), its owner and its start order as the occurrence; one the skip set has is left as it was, due again next tick, as a system's row is. Code with no identity, code 0, can't wait: its changes across a border are dropped and counted (every system, delivery, destroy and task resume has one).
- **The tick** (`gen_shard_tick`): `tide_world_tick_on` copies the world, runs the tick (`tide_world_tick_once`), and when anything was noted, takes the noted runs into the skip set, restores the copy and runs again, up to `TIDE_SHARD_RUNS` (8) runs; code 0 noting anything ends it at once. Both end with what was noted dropped and counted (`tide_shard_dropped`). Each run is deterministic, so a shard's clients do the same with nothing sent. The local event log is rewound with the world. After the last run, `tide_shard_after`: what waiting code needs is `held`, what it touched and doesn't own is asked for (`BORROW`, or `BORROW_SINGLETON` to the root), requests waiting to be lent are lent when they can be, borrowed singletons whose pins ran out go back to the root, and entities that left the region move (`tide_shard_handoff`).
- **Lending and priority.** A shard lends what it owns when asked, unless it's pinned (borrowed less than `TIDE_SHARD_PIN_TICKS`, 30 ticks, ago) or `held`, and the asker's number is higher than its own: then the request waits (`TIDE_SHARD_LEND` in `waits`). The lower shard always gets what it asks for, so code waiting on several shards' entities can't wait on each other forever; the first end-to-end run, before this rule, had two banks swapping places every 30 ticks for good.
- **Waiting deliveries** run first in `tide_apply_commands` (`tide_shard_resume`), each in full through its event's dispatcher, once this shard owns all it touched, with `Shards.delay` the ticks since it first tried.
- **Destroys that wait.** A shard's `destroy_now` asks `tide_shard_destroy_waits` first: when the skip set has `Destroyed`'s code for the entity, the destroy doesn't happen. It's parked like a delivery (with the entity among what it needs, as it can be lent meanwhile) and the entity's tree is marked with the hidden sparse `tide_dying` (`since`: the tick it first waited), which every match archetype can have and every per-entity match system and handler is filtered without, as for ghosts. `tide_shard_resume` unmarks the tree and destroys it again, which runs its handlers or waits again. The tag travels with the entity's records. Handoff leaves `held` entities where they are, so a dying entity stays until it's destroyed; one lent away comes back by position once its pin runs out.
- **Moving.** `tide_shard_handoff` sends each owned root whose position is in another region, a quarter of the range past its own, unless pinned: an `ARRIVE` with the tree's records, and the tree stays as ghosts of the shard it went to. The root removes it unless it has a region of its own (`tide_shard_regional`: a world of one region, or one merged back into the root), when it holds ghosts near its region like any shard.
- **Groups.** Handoff first ties entities into groups (`tide_shard_ties_of`, a union-find over a hash of entity keys, `tide_shard_tie`): every live entity, owned or a ghost, joins what each of its `[Together]` fields names, and an entity of an archetype with no position (`shard_placed`) and no parent joins the first entity its fields name that's alive here (`shard_named`, `tide_shard_first_named_<archetype>`: the archetype's components' `Entity` fields in order, the engine's aside). A group's lead is its member with a position and the lowest key, so every shard that sees the group picks the same one, and a closed ring of joints has one lead rather than each member waiting on the next. A member whose lead is a ghost here goes to that ghost's shard; one whose lead is this shard's stays (`stays`/`led_by`) and goes with it in the same tick if it goes. The lead goes by its position. A shard whose lead stays asks for every member it only has a ghost of (`BORROW`, `asked`), so a joint's far body comes to its joint's shard. An entity with no position whose first named entity isn't here and isn't known gone goes `TO_OWNER` of it; with none, by its spawner (`tide_follows`).
- **Followers.** A command records the entity whose code recorded it (`tide_command.spawner`: `tide_shard_this` in a shard's code, null outside its ticks, so nothing from another world or test leaks in), and a spawn of an archetype with no position (no `[Position]` vector and no `Transform`) and no scene of its own gets the hidden sparse `tide_follows { of }` naming it. Handoff sends an unpositioned root to where `of` is: to the shard a ghost of it came from, or else `TO_OWNER` of `of` (`tide_shard_send_tree_with`, which keeps no ghost); the orchestrator notes the tree where it routed it, and sends one whose `of` is no shard's back. One whose `of` this shard owns, or that died here, stays. A follower that later gets a position goes by it.
- **Tasks** go with the entity they belong to (`tide_shard_send_tasks` after the tree in an `ARRIVE`, `gen_shard_tasks`): the tree's waiting tasks, in the order they started, each its kind, wake, owner, scene and frame, taken out of the sender's tables and started on the receiver in that order (`tide_task_order`). Frames go through value codecs appended to the others after `gen_tasks`, as a frame's fields are only known once its code is generated. Ghost records carry none. A task that awaits the server's store (`await Storage.Load(key)`, 2026-11-15, notes/voxels.md section 3d) asks again as it's taken in (`tide_stored_ask_*` in `tide_shard_take_tasks`), with the receiver's store bound around the messages it takes before a tick (session.c's `dispatch_injected`): the answer to the shard it left finds no task there. Test: `tidec_e2e_storage_await_shards`.
- **Records.** An entity is its size, handle, archetype (the same build on every shard numbers them alike), snaps, scene, each component (sparse ones after whether they're there) through the value codecs recipient projections use, and its hierarchy links. A `[Native]` field is set to 0 as each value is decoded, and `tide_shard_mark_one` zeroes them on an entity becoming a ghost in place. `tide_shard_take_one` reads every value before changing anything, installs the handle (`tide_entity_install`), puts the row in its archetype or updates it in place, and sets the ghost tag; a ghost of something this shard owns is skipped.
- **Events** to an entity this shard doesn't own go to the shard that does (`tide_shard_forward_<Event>`, an `EVENT` routed by entity) and run there. Batched and split event dispatch is off in sharded games (`generating_shards`) so every delivery passes the check.
- **Indices.** Spawns take handles from the shard's ranges (`tide_shard_create`, through `tide_new_entity_by` and `tide_tick_systems.create` for systems that settle spawns on threads). An index is listed free only when the shard gave it (`tide_shard_free_slot`); an entity that left, or another shard's, is forgotten (`tide_entity_forget`, `TIDE_ARCHETYPE_AWAY` when it lives on), so no index is ever two entities. An entity destroyed away from home gives its index back: `tide_shard_free_slot` posts `FREED` (`TIDE_SHARD_TO_RANGE`), which the coordinator carries to the shard whose range has the index (`range_owner`) and takes out of the directory; there `tide_entity_release` lists the index free (its generation moved on), unless a later handle of it is already alive there. The directory now holds only entities alive away from their range's shard: one back home is taken out (`note_tree`). `check_away` in `shards_test.c` checks every shard's away indices are its entities alive elsewhere; without the release a busy run had 33 away against 27.
- **Views** (`gen_shard_views`, the frame in `gen_game_api`): a sharded game's header has `tide_frame_shards(more, count)`, which the host (`tide_host_game.frame_shards`, from `tide_session_views`) calls before each `tide_frame` with the other shards' worlds this machine follows, for that frame alone (`tide_view_more`, cleared as the frame ends; `tide_view_home` is the frame's own). A view for each entity runs again for each of them (`tide_view_switch`: `tide_view_drawing`, `Shards.Owns` through `tide_shard_use`, and the match heap, and the confirmed world's where a view takes `verified`), and its row loop leaves out what `tide_view_hides` says another world draws (`g->view_rows`, in `gen_chunk`): a ghost of what a drawn world owns, or of what none owns that an earlier drawn world (the home's first) has a copy of. The source shard isn't asked: what's on its way between two is a ghost in both for a moment, and the first rule, by the source, left it undrawn then. A view's query (`gen_query_fill`) has every drawn world's rows: `_most` and `_in` per world, the latter after `tide_view_switch`, copying what a row of a world other than the one the view runs on holds of its heap into the scratch area (`gen_scratch_value`: text, lists, maps and sets, through their elements; a grid can't hold cells in the scratch area, so it's copied into the local state's heap, `tide_grid_copy_from` (engine/src/grid.c) with every chunk, kept in `tide_view_grids` and released as the frame ends, `tide_view_drop_grids`). Local fields are kept while any drawn world has their entity (`gen_forget`). `World` reads (`Get`, `Has`, `TryGet`, `Parent`, `LocalToWorld`, `ParentToWorld`; `view_reads` in codegen.c), a view's and any function's or handler's in a sharded game, go through `tide_view_get_<Component>` and the like: the world drawn that owns the entity, else the one the view runs on when it has a copy, else the first with one (`tide_view_world_of`); a value from another world has its heap's text, lists, maps and sets copied as a query's are. In a tick no other world is drawn, so they're the world's own reads, a branch later. With no other world given, the frame is what it was.
- **What reaches far** (`Shards.Spans(entity, center, size)`, `Shards.on`): a run notes spans on its tick (`tide_shard_span_note`, under the lock), and after the last run `tide_shard_spanning` keeps, sorted by key and merged, those reaching past the entity's position by more than `reach` (`tide_shard_state.spanned`, keys, and `spans`, 6 doubles each), every tick anew. The border (`tide_shard_border`, the agent's) shares an owned tree whose position is near the target or whose span reaches it (`tide_shard_near`, `tide_shard_spans_into`). `Shards.on` is `TIDE_SHARDS_ON`, a constant. Box3D and Box2D note each owned static body's box (`b3t_span`/`b2t_span`, the body's AABB) in `CopyBodies`; Newton notes a plane's body as reaching everywhere (1e30 across). Test: `tide_box3d_shards`' floor 70 m long placed at x = -25, under a crate falling onto it at x = 6 on the right: it lands (fails without the span).
- **Entities with no position** were never shared by a region (the border took only what has a position, and the root's unpositioned ones): a part on a body by the border had no copy on the other side. The border now shares one where the first entity it names is near (`tide_shard_first_named_<a>`). Test: the post by the border in `tide_box3d_shards` and its part, which the right holds a copy of (fails without).
- **`Shards.Of(entity)`** (2026-10-24, Provisional, for the Earth demo on the docs' home page): `tide_shard_of`, generated beside `tide_view_world_of`: of the world `tide_shard_use` registered (the drawn world in a view, through `tide_shard_world_now`, `engine/src/shard.c`), the world drawn that owns the entity (`tide_view_world_of`), then its own shard (`tide_shard_self`) or, for a copy, the ghost's `source`; -1 when it isn't alive there. `check.c` refuses it in a match system or handler (`shards_of_in_match`); a game that isn't sharded compiles it to 0 (`gen_builtin_call`). Test: `shards_a_machine_watches_an_area_far_from_its_player` adds up `Shards.Of` of each marker a view for each and a query drew: 2 (the right's) for the left's copy of the near one, 8 for four from the right while watching, and the avatar 1 then 2 as it crosses; with the copy's `source` left out (each world's own shard), it fails.
- **Embedded** (`tide/embed.h`, `tidec --embed`): the view packet is every drawn world's as the frame's views are (`gen_embed_worlds_begin`/`_end` in embed_codegen.inc around its entity and component rows, each row under `tide_view_hides`, parents by `tide_view_parent_of`, places sized by the largest world); `platform/src/embed.c`'s `write_view` hands it the other worlds again (`frame_shards`), and the packet clears them, as a frame does. The embed host takes `--shards` and `--shard-width` as `tide run` does (`embed_options`, a bad one left out). Test: `tide_platform_embed_shards` (six rocks over two regions, no player, a view watching all: each in the packet once; it fails without `write_view`'s handing over).
- **Local handlers and availability.** Every followed shard's client records what its ticks send, and the shard client hands each log to the host, the home's first, but for their Shown and Hidden (`TIDE_HEARD_AVAILABILITY`): an event is recorded where it's delivered, so each comes once. Until this, the shard client's logs were never marked `taken`, so no client recorded anything and a sharded game's local handlers heard nothing at all; they now follow the host's log. Shown and Hidden come from the frame (`gen_availability_shards`): each drawn world is compared with its copy from the last frame, kept by shard (`tide_kept_worlds`, predicted and verified), a shard no longer drawn with nothing, and a Shown passes only for an entity no other drawn world had, a Hidden only for one no other has now, each once (by entity, event and handlers). Genuine destructions are of entities no drawn world has. Which listeners an entity satisfies is each world's to say: one another world has counts as available, whatever its components there.
- **Corrections** (`[Position]` smoothing): every followed shard's client reports its own (`tide_client_set_beside` marks all but the home's, `tide_view_correction.beside`); a beside one corrects only entities its world owns and never starts the rest over. In a sharded game no ghost is corrected, and a correction stays while any drawn world has its entity (`tide_corrections_prune`).
- **Starting.** A region's world starts empty (`tide_shard_starting_empty` skips the start scene and Main's return), at the root's tick. `PlayerJoined`/`PlayerLeft` aren't sent by a shard's session: the root sends them when the orchestrator says (`PLAYER`). A region never ends the match. The orchestrator runs the root's start itself (`shards.c`'s `start`), before its server is made: what it asks of the server's store (a `Spawned` handler's `Storage.Save`, `Load`, `List`) is kept in a `tide_storage` bound to that world as it runs and handed to the server (`tide_server_desc.asked`), which carries it out with its first tick's requests (2026-11-15, after review: nothing was bound, so it went nowhere). A shard made from a checkpoint's world asks again what its tasks wait for (`tide_game.stored_again` in `tide_server_create`), as one recovered from the journal too, after the records' answers. Tests: `tidec_e2e_storage_await_shards`.

## The session (`engine/src/session.c`, `PROTOCOL` 18)

- `tide_server_inject` queues a shard message for the server's coming ticks; `dispatch_injected` applies them before the tick (`tide_shard_game.receive`), after the tick's commands, and writes them in the frame (`FRAME_SHARD`): inline up to `TIDE_COMMAND_BYTES`, else published as a big command is and named by its download, the tick waiting for every player to have it. At most `TIDE_SHARD_MESSAGES_PER_TICK` (64) a tick, up to `TIDE_SHARD_MESSAGE_LIMIT` (64 MiB) each.
- Clients apply them from the frame at the same point. A frame with shard messages is never "as predicted" (`as_predicted`): before that, a region shard's clients asked for the world again every tick.
- A shard message over `TIDE_COMMAND_BYTES` is published and its players download it; a sharded game's clients report download progress (the `MSG_CLIENT` and `on_client` fields) whether or not the game has commands. Before, a game without commands never acknowledged one, and the server held it and everything after it for good: a merge's trees froze `shards_split_a_busy_region_and_merge_quiet_ones` until this.
- `tide_server_injected_message` and `tide_server_drop_injected` let the orchestrator read and drop messages still waiting (a reload's quiet check and dropped ghosts).
- Admission: a region's server is made closed, and takes only players the orchestrator admitted (`tide_server_admit`: a player and the cookie the root gave them), as that player, so a player is one PlayerID in every shard. `tide_server_connected` and `tide_server_cookie` are what the orchestrator reads to see who's in the world.
- `tide_session_start` of a sharded game (`start_shards`) runs a `tide_shards` in the session over loopback, its servers at endpoints 1 to 512 and this machine's clients from 513 (`SHARDS_HERE`), with `shard_world`/`shard_split`/`shard_most` from the session's desc, and this machine's player a `tide_shard_client`. The session's world, events and status are its home's; `status.server` is true. `tide_session_migrate` is false for a sharded session: a sharded match starts over.
- `tide_session_join` of a sharded game makes a `tide_shard_client` of what it joined, taken as the root. When what it joined is a hosting admission's transport (`tide_hosting_client_of`: the host's, which outlives the match), each other shard its route names is reached as an admission beside it (`shard_join_reach`, `tide_hosting_client_beside`: over the same connection, asking for that shard's match with a fresh nonce), its client made once admitted (`shard_handed`: the admission keeps its endpoint until then and isn't made again). Joined any other way, only the first shard is ever played in.

## The journal and recovering from a crash

Visibility journals (2026-10-24): the server now records private shard
messages and commands in a separate full replay frame, even though recipient
frames omit them. Earth's hosted checkpoint exposed the missing messages;
its four-region test now replays every recorded tick through player joins,
town travel and leaves, then checks each shard's complete hash. Existing
records that omitted effects remain unrecoverable. Details and full
native/web validation: notes/netcode.md, A server's journal.

- **A server's journal** (`tide_server_desc.journal`, `journal_tick` in `engine/src/session.c`): after each tick, a record of the tick's frame as players get it (joins and leaves, changed inputs, commands, shard messages) and the bytes of each big command or message the frame names by download (`frame_names_each` finds them; a named download the server no longer has aborts, as it's kept until its frame goes). `tide_replay` runs the tick again on the world from before it, as a client applies a frame, and checks the world's hash against the frame's. Inputs come as deltas from what the world keeps, which a checkpointed world has. A server's tick counter starts at 0 whatever world it starts from; `tide_replay_tick` reads a record's.
- **The orchestrator's journal** (`tide_shards_desc.journal`, `flush`, `checkpoint`, `checkpoint_seconds`): every shard's records, numbered on across restarts (`ticks_before`, patched into a record's first word); `flush` once an update after the servers ticked and before anything is carried, so no message leaves a shard before the ticks that made it are kept.
- **Acknowledging** (`acknowledge`): a sender lets go of a message only once every shard has applied everything it was handed (`drained`: no server has injected messages waiting) and those ticks were flushed. Until this change, carrying a message acknowledged it at once, so a crash between a receiver taking a message and applying it lost it.
- **Reshaping** (`reshape`): more entity ranges, splits, merges and retired shards ending happen only when drained, and any of them (or `checkpoint_seconds` passing) is followed at once by a checkpoint. So no record kept after a checkpoint depends on a shape it doesn't have, and an orchestrator message on its way at a checkpoint is one loading sends again (map, ranges, retirement) or rebuilds (ghosts, routes).
- **Recovering** (`tide_shards_recover`): the checkpoint, then each shard's records with ticks from the one it saved, through `tide_replay`; a gap, bytes that aren't a record or a hash that differs fail. What was carried and not applied is in its sender's outbox, sent again; what was applied, receivers drop by number. Players of the world have 20 seconds to come back as themselves (`PLAYER_AWAY_SECONDS`, also for a player who drops out briefly: `PlayerLeft` only after it), admitted with their cookies.
- **A dedicated server's journal** (`--shard-journal <folder>`, `platform/src/serve.c`; since 2026-11-20 a checkpoint at the world's start, a head on each log, the store in the folder, and sealing, verifying and upgrading: the section at the top): `checkpoint` (written beside as `checkpoint.next`, synced, then moved over it) and `shard-<id>.log` (a u32 size and a record, over and over), synced by `flush` when a tick wrote records since the last (an update with none syncs nothing: on Windows each sync flushes the disk's cache, which CI's runners took long enough over, an update at a time, for `tide_server_shards_journal` to overrun 25 seconds; with each sync made 3 ms, a 400-update run took 5.1 s before and 1.9 s after); a checkpoint removes every log. Started with a folder holding a checkpoint, the server recovers from it (a record a crash cut short is passed over) and checkpoints at once, so nothing is written after a cut-short record. A journal that can't be written stops the server, and one that can't all be read stops the start with the folder as it was (2026-11-20, the section at the top).

## Players (`tide/shard_client.h`, `engine/src/shard_client.c`; the orchestrator's `track_players`, `route_players`)

- A player joins the world at the root. Once any shard has them connected, the orchestrator admits them everywhere with the root's cookie and has the root send `PlayerJoined` (`PLAYER`); `PlayerLeft` once no shard has them.
- Each shard reports, for every player, how many entities they own there and the box around them (`tide_shard_game.presence`). A player's home is the shard owning the most; they follow every shard owning any, and every region within the range of their entities' box. Only what each shard has is gathered (`sighting`s, sorted by player), and the regions near a player's entities are looked for among the neighbours of the regions owning them (`find_neighbours`: regions within 1.25 ranges of each other, found again when `tell_map` changes the map), so no table of players by shards is made. A `ROUTE` (the home and, for each followed shard, its id and its host's match) goes to every shard when that changes, so every client of every shard has every player's route as match state (`tide_shard_game.route`).
- `tide_shard_client` keeps a `tide_client` per followed shard, all with the same player and cookie and the same `sample`, so input reaches every shard owning any of the player's entities. It moves its home to the route's once that shard's client is connected: local code sees that world (views draw every followed one, through `tide_shard_client_views`), and only the home's local events go on to the host (each client records into its own log). A client the route no longer names is closed, never the home.
- A player's avatar spawned by `PlayerJoined` on the root moves to its region by position like anything else, and the player's home follows it.
- **While an entity moves**, no shard owns it: the sender's presence lost it in the report its ARRIVE is in, and the receiver's has it only once a tick applied it. A route then lost the receiver for an update or two, and the machine closed its client of it and joined it again a moment later, a whole world's download. Now `note_tree` marks the receiver's next batch (`cshard.arrival`), and while any ARRIVE is carried and not applied (`moving`), `route_players` adds the shards a player's route had (`roster.follows`) to the new one: a route only lets a shard go once nothing is on its way. A busy world follows a shard a little longer.
- **Watching an area** (`Session.Watch(center, size)`, `Session.Unwatch()`, local code): `tide_request_watch` turns it into a box and asks the host (`TIDE_REQUEST_WATCH`, `tide_session_request.area`) only when it changed (`tide_watch_told`); the host gives it to `tide_session_watch`, which holds it across matches and hands it to the shard client every update (`tide_shard_client_watch`). The client finds the shards whose regions are within `reach` of the box in the map every world has (`tide_shard_game.regions`: `tide_shard_state.regions` and, beside it, `matches`, the match each region's host knows it by) and follows them beside its route's (`add_watched`, up to `FOLLOWS_MOST` in all), closing those neither names. Nothing goes to the server: every shard admitted the player when it joined. For the match to be there, MAP and CONFIG carry each region's match (`write_regions`), and a match a host sets after the map was told (`tide_shard_coordinator_set_match`, which comes after its START) sends the map again at the next step (`map_due`), unless a new shape waits for its checkpoint, which tells it.

## Dedicated servers (`platform/src/serve.c`, `engine/src/hosting.c`)

- `tide_serve` of a sharded game runs a `tide_shards` over its `tide_hosting`, each shard a hosted match (`tide_shards_hosting_start`/`_stop`): kept running with no players (`tide_hosting_keep`), the root the host's front (`tide_hosting_front`), so a request for match 0 joins the world. `--shards N` (regions along x), `--shard-width W` (each region's width, 16 times `reach` without it) and `--shard-most N` (`most_entities`); they're errors for a game that isn't sharded. `--max-matches` must take every shard, splits included.
- One connection carries every shard a player follows, UDP or a room alike (so web players follow shards too): the hosting envelope routes each datagram by its admission's route id, and admissions beside one another share their transport (`host_link`: whichever is updated reads it, each datagram goes to the admission it's for, the last to go closes it). A region's match is open (`tide_hosting_open`, set by `tide_shards_hosting_start`): a join request for it needs no credential or `authorize`, as its closed server takes only players the root admitted, by cookie.

## The orchestrator: agents and a coordinator (`tide/shard_agent.h`, `tide/shard_coordinator.h`, `tide/shards.h`)

The orchestrator is two halves that talk in bytes, so the same code runs in one process and across machines (the hosting service's).

- **A shard's agent** (`engine/src/shard_agent.c`) sits beside its server. After each update it reports (`TIDE_SHARD_REPORT`): the last instruction batch applied, the shard's journal tick, messages handed and not yet applied, its status, the players connected (PlayerID and cookie), each player's presence, its world's outbox messages since the last report (`reported`), and its ghost messages for each target: what changed of what it owns near the target's region since it last sent it, by each tree's bytes' hash, and drops (the root also sends its unpositioned entities and its singletons, to every region). Ghost diffing lives here, as only this shard has its world; the maps of what it sent each target are the agent's (`sent`), with the bytes it last sent of each tree (`bases`). A tree it sent before, whose bytes it knows (not after a restart, a rebuild or an arrival, which mark them unknown), goes as what changed of those bytes (GHOSTS' form 1: runs of bytes the same and bytes changed, XOR the base, `write_changes`), and the receiver, server and clients alike, packs its ghost to get the base (`tide_shard_take_changes`): `[Native]` values are packed as 0, as every receiver holds them, so a ghost packs to what it was sent. The base's hash is checked; one that differs changes nothing and asks the sender for the tree whole (`TIDE_SHARD_STALE`, which the sender's agent reads as it's handed, `note_stale`). Before this every changed tree went whole, every tick, in every frame of the receiver's players: in `tide_box3d_shards` that was 419,326 bytes, now 97,371 (`tide_shards_ghost_bytes`, checked under 150,000). `shards_send_what_changed_of_a_ghost_against_what_it_was` sends a left shard what changed of its ghost of the near marker against the right base (taken, nothing asked) and a wrong one (STALE asked). When asked, it adds where its entities are (`load`, `sample`), and its checkpoint; having gone on from a checkpoint (`fresh`), its first report says what it owns and the ghosts it holds.
- It applies instructions (`TIDE_SHARD_INSTRUCTIONS`): messages to hand the server (an `ARRIVE` from a region marks its tree as sent toward the lender, which holds it as a ghost, and as `arriving`: its server's world hasn't got it until its next tick, so a report before that tick, which updates at twice the tick rate always had, dropped the lender's ghost, and the entity was in neither world for a tick; `arriving` keeps it from the drops until nothing handed is waiting), players to admit, its ghost targets (`DO_TARGETS`: shard, whether a region, box), a sample request, ghosts of its own other shards hold (`DO_HELD`, after a recovery), and a checkpoint (`DO_CHECKPOINT`), taken of the world as the batch finds it, before its messages are handed over.
- **The coordinator** (`engine/src/shard_coordinator.c`) touches no world. From reports it carries messages (`carry`: `TO_SHARD` by `live_shard`, `TO_OWNER` by the directory or the range an index is in, `TO_ALL`; an `ARRIVE` updates the directory), routes ghost messages, acknowledges (`acknowledge`, only when `drained`: every shard applied its last batch and has nothing handed waiting), follows the players (`track_players`, `route_players`), gives ranges, splits and merges (`reshape`), and makes checkpoints. Its decisions are per-shard instructions and actions for the host (`TIDE_SHARD_ACTION_START`, from a CONFIG at a tick or from a world and journal tick; `_STOP`; `_CHECKPOINT`, which the host keeps and confirms with `tide_shard_coordinator_kept`).
- **The root's region.** A world split into one region (`n[0]*n[1]*n[2] == 1`) is the root alone, its region the whole world (an infinite box): a hosted world, a dedicated server without `--shards`, a session's world. The root targets every region for ghosts (`write_targets`), and its agent reports arrivals from any shard, the root's own included (`note_arrival`). Sample requests go out even when nothing else does, so a lone root is measured and splits.
- Ranges of 2^20 indices; a shard with less than half a range left gets another.
- Splitting: every 30 updates, a region whose shard owns more than `most_entities` is asked where its entities are; with that, it's cut across its longest side at the median, keeping both halves at least twice the range across, and the new shard starts at the root's tick.
- **Load** (`tide_shard_agent_busy`, `tide_shard_coordinator_desc.busiest`): a host says how busy each shard is, the share of the time its updates take; the agent reports it (after `injected`) and the coordinator smooths it (`BUSY_SMOOTHING` 0.05 a report) and trusts it after `BUSY_SETTLING` (120) reports since the region last changed. `too_much` splits a region by entities or by `busy > busiest`; `quiet_together` merges two only if both are a quarter of each limit set. `tide_shards` times each server's update over the time since the last (`busy`), unless `tide_shards_desc.busy` says (tests, hosts); `tide_session` and `tide_serve` don't set `busiest`, as their shards share one machine. Managed: `tide_managed_shard_busy`, and `busiest` is the coordinator description's last f32.
- Merging: two regions whose boxes make one box (`joins`: equal on every axis but one, where they touch) and whose shards together own a quarter of `most_entities` at most merge, one at a time: the lower id's region becomes both, and the other leaves the map and is told `RETIRE` (into the lower), which its world keeps (`tide_shard_state.into`, the id + 1): its handoff sends what it owns by position, and what has no position (roots of trees) to that shard. Once it owns nothing, has nothing waiting, lent or unacknowledged, and nothing handed to apply, it's stopped (`finish_retiring`). Its id is never given again (`gone`: receivers keep its messages' last number), and a message routed to it goes to the shard it merged into (`live_shard`), so an entity lent to it on the way isn't lost. When the last region left is quiet with the root (which then has no region: it split away), it merges into the root (`maybe_merge`, `merge_into(c, ROOT, last, box)`), whose region becomes the whole world: the world is one shard again, as it started.
- **A change of shape waits for its checkpoint.** With checkpoints on, a split or merge is decided and its new shard started, but the map (and a `RETIRE`) is told only once a checkpoint with the new shape is kept (`tell_after`, released by `kept`). So no shard's journal depends on a shape no checkpoint has. Without checkpoints it's told at once.
- **Checkpoints** (`SAVE_VERSION` 7 since 2026-11-20, whose head says which build made it: the section at the top): when drained, idle and due (`checkpoint_seconds`, or the shape or ranges changed), the coordinator captures its own part (ranges, directory, players: whether each is in the world and their cookie) and asks every shard for its world; once all are in, the checkpoint is an action. Acknowledgements wait while one is gathered or kept. Loading starts every shard from its world (and journal records, recovering), and its first report rebuilds the directory from what it owns (one outside its own range, or in none, is listed) and tells each shard which of its entities others hold as ghosts; it sends each shard its ranges, a retiring one its `RETIRE` and every shard the regions again, as orchestrator messages on their way were lost with the servers, and admits the players everywhere with their cookies. `next_index` is the checkpoint's: a range is given only when drained and the change checkpointed.
- **One shard started again** (`tide_shard_coordinator_restarted`, `tide_shards_restart` in one process, `tide_shard_checkpoint_world` to find its world in a checkpoint): its host failed, so it starts elsewhere from the last checkpoint and its journal records. What it was handed and hadn't applied went with it, so every shard reports its unacknowledged messages again (`DO_FROM_START`, `delivered` back to `acked`; receivers drop what they had) and its ghosts whole (`DO_TARGETS` marks every entry of what it sent as of unknown bytes, so all goes again and what's gone is still dropped); the shard is told the regions, its ranges, its retirement and the players again, every route is told again, and its first report rebuilds where everything is. Tested by `shards_restart_one_shard_where_it_was`: shard 1 is started again mid-run, at the tick and hash it had, and the world goes on to the same end.
- **Managed instances** (`platform/include/tide/managed_run.h`, for a game whose header defines `TIDE_GAME_SHARDED`): `tide_managed_shard_new` (from a CONFIG), `_stage`/`_replay`/`_begin` (from a checkpoint's world and its records), `_report`, `_apply`, and the coordinator's `tide_managed_coordinator_create`/`_load`/`_report`/`_step`/`_actions` (as bytes)/`_instructions`/`_kept`/`_restarted`/`_checkpointing`/`_count`/`_set_match`, with `tide_managed_checkpoint_world` and `tide_managed_checkpoint_ticks` (each shard's tick in a checkpoint: its journal's records from before it can go); bytes given the host are in `tide_managed_bytes()`. The shard's journal goes to the host through the import `tide_host.journal`, which only a sharded game's module imports, so other games' modules are as they were.
- **In one process** (`engine/src/shards.c`), `tide_shards_update` updates every server, flushes the journal, then does a round: every agent reports, the coordinator steps, its actions are done (servers started from a CONFIG or a world, replaying records when recovering; stopped; checkpoints handed to `tide_shards_desc.checkpoint` and confirmed at once) and every agent applies its instructions. A checkpoint begun is gathered in another round within the same update. `tide_shards_save` packs every world at once (`tide_shard_coordinator_save`).

## Hot reload (`tide_session_can_reload`, `tide_shards_quiet`, `tide_shards_rebuilt`)

- A sharded match changes build at a quiet moment: no shard has `waiting` (a parked delivery or destroy, whose bytes are the old build's and whose event is chosen by a code that shifts with the systems), no `ARRIVE`, `EVENT` or `SINGLETON` is still handed to a server, and no checkpoint is being gathered. Between frames every outbox message has been reported and carried, so that's all there is. In `shards_test`'s busy world 86% of updates are quiet and the longest stretch without one is 16 updates.
- `tide_session_set_game` sets every shard's server's game and every followed client's, and `tide_shards_rebuilt`; `tide_session_migrate` of a sharded session prepares every shard's server and every followed client (one of this machine's shards takes its server's world, `take_server_world`; another machine's carries its own over), then commits them all or none. `tide_shards_rebuilt` drops `GHOSTS` still handed (`tide_server_drop_injected`), has every agent send its ghosts whole again (`tide_shard_agent_rebuilt`), and with a new layout asks for a checkpoint soon (`tide_shard_coordinator_rebuilt`).
- The native host (`reload_library.inc`) keeps a loaded build waiting (`reload.waiting`) and tries it every frame (`take_waiting`); after 3 seconds it swaps it in by starting over (`swap(..., unsettled)`), saying why. A newer build replaces a waiting one; a restart takes it.
- The web page asks the old program `tide_reload_ready` until it is, 3 seconds at most; `tide_reload_save` hands the match over as a checkpoint (`tide_session_save_shards`) and this machine's player's cookie, and the new program carries each shard's world over in it (`tide_shard_checkpoint_rewrite` with `tide_migrate_world`) and starts from it (`tide_session_start_shards_from`, which runs one orchestrator round first so the shards take their players back before this machine's client says hello).

## Physics (`packages/box3d`, `packages/box2d`; `notes/box3d.md`, `notes/box2d.md`)

- `Physics`' internal state is `[Native]` (its maps, lists, Box3D's resident state, Box2D's image, counters) and its settings the world's; `Body.position` is a `[Position]`, which decides where a body is. Handles in components are `[Native]` (`Body.id`, `settingsApplied`; shapes' `cache`; `Part`'s shapes and body; `Joint.id`, Box2D's `configuration`), so an arrival has none and is made anew from its `Body`.
- `Physics.shardMoves` follows `tide_shard_moves_now()`, read in C: the C topology check (`b3t_topology`, `b2t_topology`) calls a change in it a change of topology, so `Begin` looks over what each body's entity is, dropping bodies (and Box2D's fixtures, and sensors) whose entity this shard doesn't own any more.
- Copies: `CopyBodies`, a system for no entity with a query of every `Body`, makes or moves a body of its type for each one `Shards.Owns` says isn't this shard's (a dynamic one dynamic, with the body's gravity scale and dampings, as heavy as its shapes make it: until 2026-10-23 every copy was kinematic, infinite mass, so a crate running into one across the border stopped dead while the other left as fast as it came; `b3t_copy`/`b2t_copy` put it back each tick, and what's done to it in a step is no one's), with every shape it has (`CopyShapes`: Box3D's box, sphere, capsule, mesh, hull and height field; Box2D's box, circle, capsule, polygon, segment and chain), kept in `Physics.copies` (by entity, with the tick it was last seen) and `copyOf`; `CopyParts` (a query of every `Part`) puts each ghost part's shapes on its body's copy (`copiedParts`); `DropCopies` drops the ones not seen last tick or owned here now. `b3t_copy`/`b2t_copy` leave a copy at rest alone. `Report` names a copy's entity (`BodyOwner`) and sends events only to entities this shard owns.
- Settings are the root's on every shard: a game sets them as in any game.
- Newton (`notes/newton.md`, Sharded worlds): it keeps no native state between ticks, so its step's lists are `[Native]`, joints are `[Together]`, and `CollectNeighbours` puts neighbours' bodies in the step as they are, dynamic ones with their mass. Its contacts name no pairs, so it ties none: two bodies touching across a border stay on their own shards, each pushed by the other's lagging copy.
- Touching: `Report` (now with a `World`) says `Shards.Together(a, b)` as two dynamic bodies begin to touch (`Pushing`: what static or kinematic is pushes as its copy does, and tying a floor to everything on it would put a whole world on one shard) and `Shards.Apart(a, b)` for every touch that ends, so a pair that changed type meanwhile still balances. In codegen these are `tide_shard_pair_note` on the tick's runs (`tide_shard_tick.pairs`, under its lock, as systems run on threads; each run starts them over), and `tide_shard_touching` sums the last run's into `tide_shard_state.touching` (two keys, lower first, and a count) after sorting them, so the list is the same whatever order threads said them in; a pair goes at 0 or once neither entity is here. `tide_shard_ties_of` joins each pair, so the two go where their group's lead is, and its shard borrows the other. In a game that isn't sharded they compile to nothing; no world-hash pin moved.
- Joints: `Joint.a` and `Joint.b` are `[Together]`, so the joint and both its bodies are one group on one shard and it holds; `Part.of` is the first entity a part names, which it goes with. A joint whose bodies aren't both owned here (a moment, on the way) drops its native joint and waits (`SynchronizeJoints`).
- `Physics` grew (Box3D 352 bytes, Box2D 312; since, 376 and 336), so every world-hash pin of the packages, Sumo and Towers changed; bodies' and answers' pins didn't. `Body` is 176 and 96 bytes again since `heldBy` went with `[GoesWith]`, which moved the world and image pins again; the packages' system orders have `CopyBodies` and `CopyParts` in every game now (they do nothing in one that isn't sharded), and Box2D's `RemoveJoints` and an unordered game system swapped.

## Tests

`compiler/tests/e2e/shards.tide` and `shards_test.c`: twenty movers crossing the border of two regions, two banks paying each other through `World.Set` every four ticks (each change across the border waits until one shard owns both), and movers paying a bank with events forwarded across. Six couriers on the left are destroyed over a few seconds, each paying its purse to the right's bank from a `Destroyed` handler; their destroys wait until the left owns the bank (one is seen `tide_dying`), and every purse arrives. Four movers carry a task (an async handler) counting 600 ticks, then paying the right's bank through the World: every tick is counted wherever the mover was, and the payment of one that ends on the left waits for the bank. Five movers spawn a bag with no position in their first tick on the root: each ends on the shard that owns its mover, owned once throughout. Every step, no mover is owned by two shards and what the shards own never holds more coins than there are; at the end, at a moment nothing is in flight, every entity is owned once, all 200 event payments arrived once, every coin is accounted for and every transfer happened; no change was dropped; each shard's client was connected throughout with no resync. The same after a checkpoint restored mid-run, and with splitting on (a fourth and fifth shard appear). With `most_entities` 1,000 the two regions merge into one, the other's server ends, and nothing is lost or dropped. Journaled to memory with a checkpoint every 3 seconds, killed after 8.5 and recovered from the last checkpoint and the records since: every shard's world is at the tick and hash it was, and the world goes on to the same end; the same with splits along the way (a checkpoint after each). The watchers join at the root and the regions with its cookie, as players do.

`compiler/tests/e2e/shards_players.tide` and `shards_players_test.c`: a player joins at the root, whose `PlayerJoined` spawns their avatar at x = -12; it moves to the left region and the player's home with it; walking right for four seconds takes it across x = 0, the home following. Every step the avatar has one owner; at the end it's where its input put it (it moved on every tick input said to, whichever shard had it), the player is one PlayerID on every shard followed and no client resynced. The same through a `tide_hosting` (the shards its matches, the player let in at match 0 and each further shard beside its first admission), and through `tide_session_start` on this machine.

`shards_a_machine_watches_an_area_far_from_its_player` (`shards_players_test.c`, the fixture's markers and views): a player on the left sees the left region's copy of the marker near the border, once; watching the right (`Session.Watch` in a view, the request handed to the shard client as a host would) it follows the right's shard and draws all four markers once each, the near one from the right's world, and a query's rows read the far ones' names from the right's heap; unwatching closes that client. Then the avatar walks across the border: every frame draws it once, and the right's shard is joined once. It fails without `tide_view_hides`, without the copies, with the ghost dropped on arrival and with routes letting a shard go mid-move. The same test reads the far markers' names through a view's `World`, and a grid's cell from each marker as a query has it (it fails without the copies), counts the right's markers' blinks heard by a local handler (none before it watches, and only since the fix above any at all), and counts Shown and Hidden of markers through watching, unwatching and walking: each marker shown once, the far ones hidden when unwatched and shown again as the walk comes near, the near one never again; it fails without the filter. `shards_a_player_joins_a_dedicated_sharded_world` then watches the left through `tide_session_watch`: it's let into the left's match by the match the map has (it fails without `map_due`). Error fixtures: `session_watch_*`.

The physics shards tests (`tide_box3d_shards`, `tide_box2d_shards`) have a crate from the left run into one at rest across the border: one shard has both and they share its speed (about 2 m/s each from 4). It fails with kinematic copies, and the pair isn't on one shard without `Shards.Together`. That case also found the following: a shard message over `TIDE_COMMAND_BYTES` is published for download, and a server kept at most `PUBLISHED_MOST` (64) published, for as long as its history; ghost messages over 1 KB every tick (a dozen crates crossing at once) filled it in a second, after which every shard message waited, and both shards' queues stalled for seconds. Players' big commands still count against 64; shard messages, the orchestrator's, have as much room as they need (`publish_place`). Error fixture: `shards_together_in_view`. `shards_a_player_follows_their_avatar_across_borders` has the avatar's own code write `Tuning.speed` (a singleton with a `[Native]` field) on the right region, and every shard has it at the end; it fails without `TIDE_SHARD_SHARED`. The session test's world has that singleton too, which is how the heap above was found.

`tide_server_shards_journal` (`platform/tests/server_journal.mjs`): the sharded server with `--shard-journal`, killed outright after 2.5 seconds, starts again from its journal for 200 updates, and again from the checkpoint that made; timing out, it says which run it was in and what the server said.

`shards_split_a_busy_region_and_merge_quiet_ones` (`shards_test.c`): a host's busy measure (`tide_shards_desc.busy`), the left region's shard at 0.9 of `busiest` 0.5: it alone splits; all at 0: the regions merge back into one and that into the root, every entity accounted for, nothing dropped, through big shard messages in a game without commands. `shards_a_world_of_one_shard_splits_on_demand_and_comes_back_together`: a world of one region is one shard; every shard busy, it splits and splits again; all quiet, it's one shard, the root, owning everything, with nothing lost or dropped (`check_one_shard`). Every run's end checks the index space (`check_away`).

`shards_a_sharded_match_reloads_every_shard_at_once` and `shards_a_sharded_match_goes_on_in_another_program` (`shards_players_test.c`): a session swapped to another copy of the game's table, then migrated to one with another layout as the avatar crosses the border, each swapped-out table zeroed; and a session saved, rewritten and started again in a new session, its player back as themselves (one avatar on all shards, at the right place).

`shards_keep_a_group_hidden_on_every_shard_and_open_it_from_a_region` (`compiler/tests/e2e/shards_visibility.tide`): a group made on the root hides four movers from player 1 on every shard, owned or ghost, and from player 1's real client of the right region, while player 0 sees them; code on the right region opens the group (waiting on the border), and then both see them. It fails when the directory is each shard's own. The movers' `Secret` is restricted to player 0 by their own `Visibility` (`Set<Secret>`) all along: player 1's client of the right region has the movers without it, which fails when a record leaves the overrides out.

`tide_box3d_shards` and `tide_box2d_shards` (`packages/*/test/shards.tide`): weightless crates crossing the border keep their speed and place, one body each on the shard that owns them, two meet and push each other on the right, and a crate sliding into a wall's copy on the right stops there and hears `Hit`; a wall of a hull (Box2D: polygon) stops another; a body with a part crosses with its part; two jointed bodies cross and stay 2 m apart; Box3D's also has a ring of three bodies, each jointed to the next, which crosses whole, each 2 m from the next. Gravity is set in `Main`, on the root only, and the regions fall alike. They fail without `[Native]` and without copies.

Error fixtures: `native_field_default`, `native_field_type`, `native_singleton_list`, `position_axes`, `together_not_entity`, `together_singleton`, `shards_of_in_match`. `platform/tests/reload_web.mjs` checks the page waits for `tide_reload_ready`.

`tide_server_shards` (root `CMakeLists.txt`, `platform/tests/server_pack.mjs shards`, `platform/tests/server_shards_client.c`): the same game's dedicated server with `--shards 2 --shard-width 40` and a separate client process over UDP, and `tide_server_shards_room` the same through the server's WebRTC room (`shards-room`, a local relay), which waits until it plays where its avatar is, walks it right for three seconds and checks it's owned in its home world at x ≈ 12, connected with no resync. The client updates 60 times a second, as a host would (a client sends at most once a tick unless it has news, `notes/netcode.md`), and the hosting service's router (which the same program goes through in `Tide-Engine/tide-services`' `worlds.test.mjs`) now allows each admission 256 a second with a burst of 128 (`tide-services/notes/managed-hosting.md`).

`earth_tests` (`examples/earth/test/earth_test.c`, the docs' home page game): in four regions along x, 1,600 m wide, a player's walker goes to a town on one shard, then to one on another, one shard owning it at every step and their machine's home moving with it, every townsperson and car owned once, and 25 seconds after they've gone, the root's `PlayerLeft` destroys the walker on the region that has it (a destroy waiting on a border). It found a game's mistake worth knowing for any sharded game: a shard that has an entity before its player's input guesses an input of zeros, so an input field that asks for something must mean nothing at zero (the walker took a different `moves` count as a request, and went back and forth between two shards with neither owning it; it takes only a newer one now).

## Gaps

- A copy is where its owner last had it, a tick or two ago: two bodies racing toward each other meet a little late on one side and early on the other until they're on one shard. Each side reports only its own entities' touches.
- Bodies jointed together go together, so a long chain of jointed bodies is one shard's whatever its length.
- Visibility on regions lags the root's directory by a tick or two, so a group's narrowing shows a region's clients the old audience that long. Kept so (the owner, 2026-10-24): switching every shard at one tick only delays the root too. The spec says so.
- A game's code for no entity runs on the root, so its queries of a library's `[Native]` state (a raycast over the physics world from code for no entity) see the root's world only. Code for an entity sees its shard's.
- Host migration doesn't apply (shards are servers).
- The hosting service runs sharded worlds across machines (`Tide-Engine/tide-services`, its `notes/sharded-worlds.md`): its gaps (deploying hosts) are recorded there.
