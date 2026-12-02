# Match recordings: a match kept in a file, and run again

`platform/include/tide/recording.h`, `platform/src/recording.c`, `platform/src/timeline.c`, the standard host's
`--record-match` / `--replay-match`, `tide_serve`'s `--record-matches`, `tide_hosting_desc.record_*`, the managed
reactor's `tide_managed_recording*`, `bench/recording/`. Built 2026-12-02 (Claude). Off everywhere unless asked.

The last two sections are **proposals for the owner**, not decisions: what a training pipeline still lacks, and the
service side (storage, upload, stitching, consent, identity). Nothing in them is built or agreed.

## What it is for

A match is its first world and what went into each tick after it (the server's journal record,
`tide_server_desc.journal`: the world's hash, each player's sampled input, joins and leaves, commands, named
downloads). A build of the same simulation makes every tick's world again from those, bit for bit. The dev menu's
timeline already did this in memory and saved it whole (`tide_timeline_save`, notes/standard-host.md, Pausing,
stepping and going back). What is new: a match of any length written tick by tick by any host that runs one, and a
replay with no window that checks every tick and hands each world to the game's C.

## The format: the timeline's, version 3

One format, read by one loader (`tide_timeline_load`). The head is the timeline's, unchanged:

| At | What |
|---|---|
| 0 | `TIDETIME` |
| 8 | version, u32 |
| 12 | layout hash, u64 (`tide_game.hash`) |
| 20 | simulation ID, 32 bytes |
| 52 | ticks a second |
| 56 | the recording machine's player (`tide_player_id.id`), 0 for a server |
| 60 | first tick |
| 64 | how worlds are packed: 1 `pack_delta` from nothing, 2 raw |
| 68 | layout: size, bytes (0 for none) |
| then | first world: size and bytes packed; then size and bytes as `pack_world` has them, 0 without a layout |

The seed is in the starting world (`Time.seed`). Joins and leaves are in the records, by player index.

- **Version 2, whole** (`TIDE_RECORDING_WHOLE`, what `tide_timeline_save` still writes): a record count, the records,
  a jump count, the jumps.
- **Version 3, streamed** (`TIDE_RECORDING_STREAMED`, new): records uncounted, each `u32 size` + bytes, to a size
  of 0 (closed) or the end of the bytes (the host stopped). A record cut short at the end is left out, and the load
  says `about.unfinished`.

**Why a version and not a second format.** A file written as the match runs can't say its record count up front
without seeking back, and a host that crashes never gets to. Everything else is the same bytes, so the head writer is
shared (`tide_recording_write_head`, which `tide_timeline_save` now goes through) and the loader takes versions 1 to
3. A version 2 file with no jumps is a version 3 file with its version patched and its 4-byte record count removed:
its jump count of 0 is the end marker (`travel_shows_a_recording_written_as_the_match_ran` makes one that way).

Also new in the timeline: `tide_timeline_record(t, tick, &size)` (a tick's record, for the replay's callback),
`tide_timeline_about.unfinished`.

A recording whose simulation ID differs but whose layout hash matches loads and replays (`about.other_build`): that
is the dev menu's contract (a code change shows as the first tick it changes), kept. One of another layout loads
only when both sides have a layout to carry the world over by name, as before.

## Where it turns on

| Host | How | Files |
|---|---|---|
| Standard host (`tide run`, a built game), desktop | `--record-match <file>` | `<file>`; a match begun again is `name.2.recording`; each of `--players` gets its number (`name-2.recording`) |
| `tide_serve` (`tide run --server`) | `--record-matches <folder>` | `<run 16 hex>-<match id>.recording` per match. Refused for a sharded game |
| A custom native host | `tide_hosting_desc.record_begin/record_tick/record_end` | The host's own; `tide/recording.h` writes files |
| Managed reactor | `tide_managed_recording(1)` before `tide_managed_init`, then `tide_managed_recorded()` after updates | The service's: the bytes taken, end to end, are a version 3 file |

- `--record` was the GIF flag, so the match flags say `-match`. `--record-match` and `--replay-match` are refused on
  the web and Android (they read and write files); the CLI refuses `--record-match` with `--server`, naming
  `--record-matches`.
- The standard host has one session recorder (`tide_session_record`), shared by the file and the dev timeline
  (`tide_run_record`). A client of another machine's match records too where the game hides nothing from its
  players; where it hides state, only the machine that runs the match does, and a run that recorded nothing says so.
- A file is ended and the next begun where the match's ticks stop being one run of one build: another match starts,
  a hot reload swaps the build (`tide_recording_set_game`), this machine takes a match over. `tide_recording_begin`
  told the world the file is already at (same tick, same hash) goes on in the same file.
- Each record is written and `fflush`ed as its tick ends: a process that crashes loses the tick it was in; a machine
  that loses power loses what the system hadn't written. No size cap. `server_pack.mjs` kills a server and replays
  its file: "SAME: 20 ticks (0 to 20), never closed".
- Hosting: `record_begin` returns the match's recording (NULL: not recorded); `record_end` is called once, from
  `tide_hosting_stop` (which idle expiry goes through) and `tide_hosting_destroy`. A match whose description has a
  journal of its own (a shard) is not told. On the thread that updates the host.
- Managed: `tide_managed_recording_part()` goes up where `tide_managed_restore` begins the match again from a
  checkpoint (a recording of its own, from that world; what the host hadn't taken of the part before is dropped, so
  it takes before it restores). `tide_managed_recording_end()` writes the end marker. A host that never calls them
  runs the module as before. A sharded module answers 0.

## Replay

`tide_recording_replay` / `_replay_file`: loads through the timeline, runs each record with `tide_replay_check`, and
reports `SAME`, the first tick that is `DIFFERENT` (both hashes), or `UNREADABLE`. `desc.world` gets every world in
order, the starting one first, with the record that made it; false stops there. `--replay-match` wires that to the
game's C: `bool tide_replayed(const tide_replayed_tick *tick)`, a weak symbol in `tide/run.h` (a weak default
definition on Apple). Exit codes: 0 same, 1 different or unreadable, 2 not loaded. `tide_serve --replay-match` does
the same with no server.

What a consumer has at each tick: the whole match world (`tick->world`, the generated `tide_world`), in which
`inputs[]` is each player's input as that tick read it, and the record (commands, joins, leaves).

Limits:

- The whole file and every record are in memory during a replay (the loader is the timeline's). At the sizes below
  an hour is under 9 MB, so this is a limit for day-long server matches, not for a game's rounds.
- `--replay-match` draws nothing. Frames from a recording come through the timeline instead: `tide_embed_replay`
  shows a streamed recording (tested), and the dev menu's Recordings list loads `checkpoints/<name>.recording`
  through the same loader (not exercised through the menu with a version 3 file). Both show the side of the player
  in the head, with this machine's local state as it is now: see the proposals.
- The replay runs on the host's pool. See the open bug below.

## Tests

| Test | What it pins |
|---|---|
| `tide_platform_recording` (`platform/tests/recording.c`, on `hosting.tide`) | A lossy two-player match recorded to a file; read while open; last record cut by 1, 5, 9 bytes; closed; the callback's worlds in order; stopping; a flipped hash byte is `DIFFERENT at tick 121`; another build of the layout; not a recording; a second beginning is `name.2.recording`; a path that can't be written says why |
| `tidec_e2e_hosting`: `hosting_records_each_match_from_its_start_to_its_end` | The hooks: shadow worlds made from them equal the matches', end told once on stop and on destroy |
| `tidec_e2e_managed_store`: `managed_recording_is_taken_as_the_match_runs_and_makes_its_worlds_again` | The reactor's bytes replay, store answers and all; a restore is part 2; a host that never offers gets nothing |
| `tide_platform_travel`: `travel_shows_a_recording_written_as_the_match_ran` | A version 3 recording shown through `tide_embed_replay`: closed, never closed, cut short |
| `tide_server_pack` (`platform/tests/server_pack.mjs`) | `--record-matches` on a real server process, killed; `--replay-match` exit 0 and its line; a missing file is exit 2 |
| `tide_cli_help`, `tide_cli_hidden` | The flags' help and refusals |
| `bench_recording_duel --quick`, `bench_recording_sumo --quick --threads 1` | Record then replay 720 ticks of each game; the final hash pinned (`--expect`), which web and native agree on |

Run native (release and ASan) and under Node's WASI on `web-debug` (`tide_platform_recording`,
`tidec_e2e_managed_store`, `tidec_e2e_hosting`, `bench_recording_duel --quick`).

Not validated here: a real `tide run --record-match` from an installed tree (the build tree's `tide` has no engine
files beside it; the flags were run on `duel.exe` directly and through the CLI's flag tests); the weak
`tide_replayed` on macOS and MinGW; Linux, macOS, Android, iOS (CI).

## Measurements (2026-12-02, release, Windows, this machine)

`bench/recording/main.c`, built per game (`bench_recording_duel`, `bench_recording_sumo`): a loopback match (30 ms
latency, 10 ms jitter, 2% loss), players that play (Sumo: the test's; Duel: aim, keep distance, fire, jump, block,
and the menus' commands). 18,000 ticks (5 minutes at 60) each; per hour is per tick times 216,000.

Duel's `maxPlayers` is 2, so it was measured with 1 (practice against its bot) and 2, not 2 and 4.

| Match | File bytes | Head + starting world | Bytes/tick | MB/hour | zlib -6 | xz -6 | zstd -3 | zstd -19 |
|---|---|---|---|---|---|---|---|---|
| Duel, 1 player | 560,336 | 935 | 31.1 | 6.71 | 3.85 MB/h | 3.30 | 3.67 | 3.47 |
| Duel, 2 players | 736,697 | 935 | 40.9 | 8.83 | 4.89 | 4.12 | 4.75 | 4.33 |
| Sumo, 2 players | 461,722 | 1,117 | 25.6 | 5.53 | 2.66 | 2.24 | 2.47 | 2.37 |
| Sumo, 4 players | 472,421 | 1,117 | 26.2 | 5.66 | 2.73 | 2.33 | 2.57 | 2.46 |

Compression is about 2 times because each record carries its tick's 8-byte world hash (1.73 MB an hour that doesn't
compress). The world packed whole at the end is 2,153 / 2,249 bytes (Duel) and 5,123,780 /
5,381,183 bytes (Sumo, whose ring is raised after the start): a recording is thousands of times smaller than
snapshots would be.

Replay, ticks a second (times real time):

| Recording | Native, pool | Native, one thread |
|---|---|---|
| Duel, 1 player | 150,971, SAME | 161,510, SAME |
| Duel, 2 players | 197,719, SAME (3,295x) | 220,169, SAME |
| Sumo, 2 players | 1,599, **DIFFERENT at 641** | 1,459, SAME (24x) |
| Sumo, 4 players | 1,344, **DIFFERENT at 588** | 1,355, SAME (23x) |

On the web only the unoptimized `web-debug` build was run, under Node's WASI: Duel 17,618 ticks a second, Sumo 295
on one thread, both SAME. Those say nothing of a release build's speed; none was built.

Native and web: a native recording replays SAME on the web build and a web recording SAME natively, for Duel (1,800
ticks, pool) and for Sumo on one thread (1,200 and 720 ticks), with equal final hashes.

Cost on the server's update, per tick, one thread, least of three rounds after one nobody counts, the three cases
in another order each round (`bench_recording_* cost`):

| | No recording | Records made and let go | Recorded in a file | Of which the write |
|---|---|---|---|---|
| Duel, 2 players, 7,200 ticks | 7.5 us | 7.5 us | 9.9 us | 2.23 us |
| Sumo, 2 players, 1,200 ticks | 1,764.4 us | 1,774.5 us | 1,771.3 us | 14.95 us |
| Sumo, again | 1,729.2 us | 1,723.7 us | 1,723.5 us | 15.02 us |

Recording off costs nothing: `engine/src/session.c` is unchanged, the hosting path adds one branch as a match
starts, and the standard host sets a recorder only with the flag or a live dev timeline. Snapshot and pack code is
unchanged. An earlier run of this table showed 200 us more for Sumo with a journal set; that was the order of the
runs (a process's first Sumo match is quicker than its later ones), which is why the rounds now rotate.

## Open: a heap's places on threads (Sumo's hash is not the same twice)

Found while measuring; **not caused by recording and not fixed here**. Sumo's world hash depends on whether its
ticks run on one thread or on the pool, and on the pool it varies from run to run.

- One thread: reproducible, replays SAME, native and web agree.
- Pool: the server's final hash varies run to run; its clients (one thread each) were sent their world again 8
  times in 20 seconds; a replay says DIFFERENT at a tick that varies (531 to 641), starting when the ring collapses.
- A one-thread world and a pool world made from the same records, compared part by part (`bench_recording_sumo
  threads <file>`): every component, the Ring, Time and Physics singletons (Box3D's resident stamp and digest
  included), entities, commands and inputs are identical, still so 300 ticks later. Only heap 0 differs: its
  `place` table, and in some runs the bytes handed out differ by 128. Turning Box3D's shared step off
  (`b3t_share_from(1000000)`) doesn't remove it.

So the simulation is the same and the heap's layout isn't, and the world hash covers the layout
(notes/runtime-ownership.md, A heap's places; notes/ecs.md, A heap in runs). Duel is the same on one thread and the
pool.

Reproduce: `bench_recording_sumo record f.recording --players 4 --seconds 20 --threads 1`, then
`bench_recording_sumo threads f.recording`.

Consequence today: a Sumo match recorded by a host on the pool (`tide run`, `tide_serve`) doesn't replay SAME, and
`--replay-match`, which runs on the pool, says DIFFERENT for a Sumo recording made on one thread. Managed hosting is
single-threaded, so its recordings are sound, and replay on one thread (`tide_recording_replay_desc.jobs = NULL`).
The Sumo quick test runs `--threads 1` for this reason; drop that flag when the heap is fixed.

## Where the briefing differed from the tree

- The timeline format was already version 2 with layouts; the dev menu already recorded in memory and saved
  `.recording` files; `tide_checkpoint_*` with `.recording` has callers. The work extends that instead of adding a
  format.
- Duel has two players at most.
- Sumo doesn't replay SAME on the pool (above).

## Proposal: what a training pipeline still lacks

For "what did this player see and do", a recording gives the whole world at every tick and each player's input as
its tick read it. What it doesn't give, with the smallest change that would:

1. **The player's camera and other local state.** Local state is not in the match and not in the file. Where a
   camera follows match state alone it can be made again by running the game's views for that player on the replayed
   world; where it has state of its own (free look, zoom, smoothing) it can't. Proposal: an optional local track
   beside the recording, written by the recording machine: per tick, the bytes of the local singletons the game
   names. Which state and how it's named is a language decision (an attribute on a local singleton, or a host-side
   C hook first). Not built.
2. **A chosen player's view.** The timeline shows the side of the player in the head. `--replay-match` exits before
   any window. Missing for frames from player N's side: a replay mode of the standard host that steps the timeline
   under `--frames`/`--capture` with the views' player set to N (`--replay-player N`), and local state begun fresh
   for N. The pieces exist (`tide_run_travel_replay`, headless capture); joining them is host work not done here, with
   the caveat of item 1.
3. **What the player was allowed to see.** In a game that hides state, the replayed world is the server's whole
   world. The per-recipient projection exists for the network; `tide_replayed_tick` doesn't offer "is this entity or
   component shown to player N". A function over the replayed world would do.
4. **When the player saw it.** A player acts on a predicted view some ticks ahead of what the server has verified.
   The record has the tick the input was applied at, not the lead it arrived with. The server measures that lead
   (notes/netcode.md); it isn't recorded. Proposal: per player, per tick, one byte in a sidecar, not in the match's
   record (it would change every journal consumer).
5. **Device input the match doesn't read.** Only the fields match code reads are sent and recorded, sampled per
   tick. Mouse position used for a local camera, menu clicks and text are absent by design.
6. **Events.** `tide_timeline_heard` gives a tick's events; the replay callback doesn't pass them on. Small.
7. **Long matches.** The replay holds the file and its records in memory. A streaming reader (a record at a time
   from a `FILE*`) is small and only matters past hours.
8. **Sumo on the pool** (above) has to be fixed before pool hosts' Sumo recordings are usable.

Small and clearly right, if wanted next: 6 and 7. The rest need the owner's word on the language or the host.

## Proposal: the service side (for the owner to decide)

Read against `Tide-Engine/tide-services` as a local checkout had it (its `notes/managed-hosting.md`); that checkout
may be behind. Nothing here is deployed, and no live service was changed.

**1. Storage, keyed by simulation ID next to the builds.** *tide-services, `hosting/`.* A release is already the
SHA-256 of its bundle (`server.wasm`, `server.pack`, `client.html`), and a match keeps its release. The Worker calls
`tide_managed_recording(1)` before init where the project has recording on, takes `tide_managed_recorded()` after
each update and appends to a file per (match, part); `tide_managed_recording_end()` as the match ends. Stored like
saves (content-addressed once closed), with a row: project, release, simulation ID and layout hash (read from the
head), match, part, first tick, ticks, bytes, closed, times, replay verdict. A recording replays with any build of
that simulation ID: the developer's native build today (`--replay-match`), or the release's own `server.wasm` if the
reactor gets a replay export (*engine, small*: `tide_managed_replay(bytes)` over `tide_recording_replay`), which
lets the service verify and serve worlds without the developer's machine. To decide: retention, quota and whether
storage is billed.

**2. Upload from player-hosted rooms at match end.** *engine: the host; tide-services: the endpoint.* A desktop
host has the file. A web host has none: recording to memory or the browser's private files isn't built
(`--record-match` is refused on the web). A player's machine can't hold a developer credential, so the endpoint
gives a one-use, size-bounded upload grant per match to a build that names its project, rate-limited per project.
An upload is untrusted: the service can check that it replays SAME with the release's build, which proves the file
is a consistent match of that build, not that anyone played it. To decide: whether games get this from a setting
(`recordMatches`, off) or only from the developer's own C, and whether unverifiable uploads are wanted at all.

**3. Stitching across host migration.** *No format change; tide-services matches the parts.* Every part is whole by
itself: it starts from a world at a tick. The machine that takes a match over begins a new part from the world it
took. Part B continues part A when A, replayed to B's first tick, has the world hash of B's starting world; ticks A
ran past that point were not the match's (migration went on from B's world) and are dropped. What's missing is an
ID that survives migration: the head has none (a server names files by its run and match ID; the managed service
keys by match ID). Proposal: the service keys parts by project and room, and the continuity check decides; add a
match-wide ID to the head only if that proves ambiguous.

**4. Consent and the developer's switch.** *tide-services: the project's switch and the players' consent record;
engine: a read-only way for a game to show that a match is recorded.* Default off at every level, as built. A
recording is every player's input: one player's can't be left out, because the replay needs every input. So consent
is all or nothing per match. Proposal: a per-project switch the developer turns on; a consent flag each client sends
at admission (the game asks its player, the service stores when and which wording); a match is recorded only while
every admitted player has it, and a join without it closes the file at that tick. A game gets `Session.recorded` to
show an indicator. To decide: whether the engine enforces the flag or leaves it to the developer's terms, minors,
regions, retention and deletion on request.

**5. Identity apart from the world.** *tide-services.* The file has player indexes only, and join and leave ticks
come out of its records. The service keeps a separate table: recording, player index, the verified identity
`authorize` granted (or anonymous), consent. Its access and deletion are separate from the recordings': deleting a
player's rows leaves an anonymous match. A caveat for developers: a recording carries whatever the match world
holds, so a game that puts a name or an account ID in a component has put it in the recording. Native hosts have
`tide_hosting_player_identity` for the same sidecar; `tide_serve` writes none.
