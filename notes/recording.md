# Match recordings: a match kept in a file, and run again

`platform/include/tide/recording.h`, `platform/src/recording.c`, `platform/src/timeline.c`, the standard host's
`--record-match` / `--replay-match` / `--replay-player` / `--replay-side`, `tide_serve`'s `--record-matches`,
`tide_hosting_desc.record_*`, the managed reactor's `tide_managed_recording*`, `bench/recording/`. Built 2026-12-02
(Claude). Off everywhere unless asked.

The last two sections are **proposals for the owner**, not decisions: what a training pipeline still lacks, and the
service side (storage, upload, stitching, consent, identity). Of the service side, hosted matches' recordings and the
endpoint players' machines send their sides to are built in `Tide-Engine/tide-services` (2026-12-02, its
`notes/managed-hosting.md`, Match recordings and players' sides; merged there, not deployed); the rest is not built
or agreed.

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
- `--replay-match` alone draws nothing. Frames come from the shown replay (next section), from `tide_embed_replay`
  (a streamed recording, tested) and from the dev menu's Recordings list, which loads `checkpoints/<name>.recording`
  through the same loader (not exercised through the menu with a version 3 file). The last two show the side of the
  player in the head, with this machine's local state as it is now.
- The replay runs on the host's pool. See the open bug below.

## Shown from a player's side, and a player's own part: the side (2026-12-02, later the same day)

The owner's direction after the first merge: player views are needed; replay "acting as player X" with their events
replayed; local state won't match by itself, so each client keeps its part and the parts are merged, which also
takes work off the host. Consent and the legal side are the owner's, after this is shown to work. Built here: the
replay through the views, and each machine's part as a file. The service takes a side for a hosted match it
recorded (`POST /api/recordings/sides`, tide-services); nothing in the engine sends one yet (Not built, below).

### `--replay-match` shown

`tide_run_match_replay_shown`: `--replay-match` with any of `--replay-player <n>`, `--replay-side <file>`,
`--frames`, `--script`, `--capture`, `--record`. Without them it is the check as before (no platform, exits in
`tide_run_begin`).

- The platform opens headless with `tide_headless_desc.ends` (new: the host ends the run itself, so neither
  `--frames` nor a script's quit is needed, and a `TIDE_HIDDEN` run is accepted). Local state and a session are made
  as usual, but no match starts: `tide_run_replay_show` loads the file into the dev timeline's replay slot
  (`tide_run_travel.replay`), playing.
- Whose side: `about.player` is the head's (the recording machine's), overridden by a side's player, then by
  `--replay-player`. `set_session` gets that player each frame. A server's recording has player 0: the line says so
  and names `--replay-player`.
- A tick a frame without a side (`tide_run_travel_seconds` advances by the run's fixed frame length at the match's
  rate), to the last tick, then `tide_platform_quit`. `--frames` ends it sooner ("stopped there").
- **Events.** `tide_run_travel_gather`: before a frame's world is asked for, the events of every tick passed since
  the last frame (`tide_timeline_heard`, at most `TIDE_RUN_TRAVEL_HEARD_MOST` 64 ticks, a longer jump hears the tick
  it lands on alone) go into a log that `game->events` gets that frame. This is in the shared replay path, so the
  dev menu's replay of a recording now hears its events too (it heard none before). What the frame's own views
  send still goes nowhere (`tide_run_travel_discard`).
- The verdict is `tide_timeline_check_of` for the ticks the frames came to, printed by `tide_run_replay_said` from
  `tide_run_close` (before the session and its replay go) and the headless finish; `tide_run_said_failed` carries
  DIFFERENT to exit code 1. Not loaded is exit 2 before any frame.

### The side: format

A file of its own, not a track in the recording, so that every machine's recording of one match stays the same
ticks (parts can be told apart from the match and the match stored once), and so that a part is only ever one
player's. `TIDE_SIDE_VERSION` 1:

| At | What |
|---|---|
| 0 | `TIDESIDE` |
| 8 | version, u32 |
| 12 | layout hash, u64 |
| 20 | simulation ID, 32 bytes |
| 52 | ticks a second |
| 56 | the player (`tide_player_id.id`) |
| 60 | `sizeof(tide_devices)` |
| 64 | frames: `u32 size` + bytes, to a size of 0 (closed) or the end of the bytes |

A frame (36 fixed bytes, `SIDE_FIXED`): tick shown (`status.client.predicted_tick`), verified tick, seconds f32,
blend f32, ping ms, screen width and height f32, scale f32, flags u32 (bit 0 `Session.server`, bit 1 `Session.open`,
bit 2 the room follows: u8 length and bytes, written only when it changed); then the devices as runs against the
frame before's (zeros before the first): u16 bytes the same, u16 bytes changed, those bytes. A frame in which nothing
changed is 40 bytes. `tide_devices` is plain data with no padding the compiler adds, the same size everywhere.

- Written by `tide_run_side_frame`, right after `tide_session_view`, whenever `--record-match` is set, the frame has
  a world to show and this machine has a player id; a frame outside a match ends the file and the next match is
  `name.2.side`. `fflush` per frame, so a crash leaves every frame before it. The devices are the frame's as polled
  (`tide_run_side_devices`: a script's input and the host's `tide_run_input` included), before the dev drawer or
  the frame's code changes any of it.
- Named from the recording's path: `match.recording` gives `match.side`, each of `--players` its number
  (`match-2.side`).
- Read by `tide_side_load` / `tide_side_next`. Refused: wrong magic, another version, another layout hash, another
  devices size. Another simulation ID of the same layout loads (`about.other_build`), as recordings do. A side is a
  file from a player's machine, so reading is bounded: sizes are checked, seconds and blend are clamped to 0..1,
  non-finite floats read 0, typed text's count is clamped to `TIDE_TEXT_MAX`, the room is always terminated. Bools
  and other floats are taken as written: the views get what game code would get from a script's devices.
- What it does not hold: the player's local state, the events their machine heard and when, their predicted world,
  audio, the microphone. It holds typed text (`keyboard.text`), which is why it is personal data in a way the
  recording is not: see the service proposal, 4 and 6.

### Shown with a side

`--replay-side <file>`, or the side beside the recording where there is one (a file beside it that is another
player's than `--replay-player` is passed over; one named that is another's is refused, exit 2).

- `tide_run_replay_side_step`, first thing in `tide_run_frame`: the side's next frame gives the frame its length
  and the tick shown (clamped to the recording's ticks: a client runs ahead of its server, so its last ticks may be
  past the host's last), one frame read ahead so the side's last frame is the run's last.
- After the platform's poll, the devices are the side's. `set_session` gets the side's ping, server, open and room.
  The views blend as the player's did: previous is the world a tick before, blend is the side's, verified is the
  world at the side's verified tick. The stats line's ping and `remote` are the side's.
- A run whose screen isn't the side's says so once, with the `--size` to use.

### How close it comes (Duel, 640x360, two scripted players, release)

Pictures of the live run's frames against the replay's, every 10th frame, pixels differing of 230,400:

| | Quiet frames | Around hits and jumps | First frames |
|---|---|---|---|
| Player 1 with its side | 0 to 101 (one frame identical) | 1,446 to 77,518 | 22,113 at frame 10, 1,850 at 20, 18 at 30 |
| Player 2 with its side | 38 to 230 | 2,643 to 230,176 (one whole-screen flash a frame apart) | 32,058, 3,442, 1,248, 38 |

Sumo (640x360): 12,327 to 23,073 for player 1 and 48,795 to 78,455 for player 2, the same picture slightly
shifted. Without a side the match and the HUD's side are right and everything device-driven is not (cursor, what
depends on `Session.server`, ping, room).

Why it isn't exact, in order of size:

1. **The world shown is the server's, the player's machine showed its prediction.** A hit the client hadn't heard
   of yet lands a few frames later there. Fixing this means running a client against the recording (its own input
   ahead, others' guessed, corrections arriving when they did), which needs the arrival time of each tick at that
   client: not recorded.
2. **Events are heard at their tick**, the client heard them when the correction came. Recording the client's
   heard-event log per frame in its side would fix this one; not built.
3. **Local state starts fresh at the side's first frame.** A recording's first tick sends no events, and what the
   player did before the match (a menu) isn't in the side. Recording from the program's start, or a snapshot of
   local state at the side's first frame, would; local state's bytes are the game's own, so the second is a
   language question (proposal 1 below).
4. **Hidden state**: the views get the recording's whole world. A host's recording shown as player N shows what N
   was not sent. No per-recipient projection over a replayed world exists (proposal 3 below).

For the training use: positions, what the player did and each frame's timing are exact; the picture is close but
not the player's pixels. If pixels matter, 1 and 2 are the work.

### Size of a side

| Run | Frames | Bytes | A frame | An hour at 60 | zlib -6 | xz -6 |
|---|---|---|---|---|---|---|
| Duel, scripted, a few inputs | 309 | 12,736 | 41 | 8.9 MB | | |
| Duel, the mouse moving every frame, keys and clicks (60 s) | 3,631 | 338,969 | 93 | 20.2 MB | 5.4 MB | 3.5 MB |
| Sumo, scripted | 369 | 14,904 | 40 | 8.7 MB | | |

The same minute's recording is 197,317 bytes (11.7 MB an hour raw, 5.2 xz). A side is per frame, so a 144 Hz
player's is 2.4 times these. The 36 fixed bytes are most of a quiet frame; they could be deltas too if size comes
to matter.

### Not built

- A side on the web or Android (`--record-match` is refused there), or in memory for an upload.
- Sending a side to the hosting service, which takes one for a hosted match it recorded. The engine still needs:
  the side kept in memory and sent in pieces (the service replaces a player's shorter side with a longer one from
  the same first tick), the hosted match's ID on the client (one joining target `0` is not told it), and
  `tide deploy` carrying the project's `"recordings"` key into the game as it does `"reports"`. This is also
  where the players' consent is asked, which the owner designs first.
- Upload from player-hosted rooms, and merging parts across host migration (the service proposal, 2 and 3).
- A side for more than one local player of one machine outside `--players` (each `--players` player has its own).
- Reading a side from the game's C during the plain check (`tide_replayed` gets worlds, not frames).

## Tests

| Test | What it pins |
|---|---|
| `tide_platform_recording`: `recording_a_players_side_is_read_back_frame_by_frame` | 120 made-up frames written and read back the same; a quiet frame is 40 bytes; a second beginning is `name.2.side`; read while open, cut by 1, 5, 9 bytes, closed; another build; another layout, version and magic refused; out-of-range seconds and blend clamped; every third byte flipped reads in range (ASan) ; a path that can't be written says why |
| `duel_replay` (`examples/duel/replay_test.cmake`, a GPU test) | Two scripted players recorded with their sides; the host's recording shown as player 2, with player 2's side, a player's own finding its side, `--frames` stopping it; another player's side, a missing one, a file that isn't one and `--replay-side` alone refused; the plain check still checks |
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

Sides are measured in their own section above.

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

1. **The player's camera and other local state.** *Partly built: the side.* Local state is not in the match and not
   in the recording. With the player's side, their local code runs again on what it read, so state that follows
   devices and the match (free look, zoom, smoothing, menus opened during the match) comes back; what it was at the
   side's first frame does not. Still open: a snapshot of the local singletons at that frame. Which state and how
   it's named is a language decision (an attribute on a local singleton, or a host-side C hook first).
2. **A chosen player's view.** *Built:* `--replay-player`, `--replay-side` (the section above).
3. **What the player was allowed to see.** In a game that hides state, the replayed world is the server's whole
   world. The per-recipient projection exists for the network; `tide_replayed_tick` doesn't offer "is this entity or
   component shown to player N". A function over the replayed world would do.
4. **When the player saw it.** A player acts on a predicted view some ticks ahead of what the server has verified.
   The record has the tick the input was applied at, not the lead it arrived with. The server measures that lead
   (notes/netcode.md); it isn't recorded. Proposal: per player, per tick, one byte in a sidecar, not in the match's
   record (it would change every journal consumer).
5. **Device input the match doesn't read.** *Built: the side*, per frame, the whole of `tide_devices`. The
   recording itself still has only the fields match code reads, per tick.
6. **Events.** *Half built:* a shown replay's local handlers hear each tick's events. The plain check's callback
   (`tide_replayed`) still doesn't pass them on. Small.
7. **Long matches.** The replay holds the file and its records in memory. A streaming reader (a record at a time
   from a `FILE*`) is small and only matters past hours.
8. **Sumo on the pool** (above) has to be fixed before pool hosts' Sumo recordings are usable.

Small and clearly right, if wanted next: 6 and 7, and the client's heard events in its side (How close it comes,
2). The rest need the owner's word on the language or the host.

## Proposal: the service side (for the owner to decide)

Read against `Tide-Engine/tide-services` as a local checkout had it (its `notes/managed-hosting.md`); that checkout
may be behind. Nothing here is deployed, and no live service was changed.

**Built since, in tide-services (2026-12-02, on the owner's "i want to get the services side released"):** item 1
for hosted matches (the service keeps what the managed reactor records, in parts, per project switch, counted in
storage, kept 30 days, downloaded from the console; keyed by match and release rather than stored beside the
build), the developer's switch of item 4 (no players' consent record yet), and item 6's endpoint for a player's
side of a hosted match. A recording made by the hosted WebAssembly server replays `SAME` on the native build
(Duel, 600 ticks). Items 2, 3 and 5, the consent record and the engine's sending of sides are not built.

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

**6. Each client's part, merged.** *The owner's direction (2026-12-02); engine: the files, built; tide-services:
upload and merge, not built.* A match's whole is one recording and one side per player. Every machine that plays
in a match that hides nothing writes the same ticks, so the service needs the recording from one of them (the host,
or the managed reactor, which already has it) and only the side from the others: a side is 9 to 20 MB an hour raw,
under 4 compressed, and the host carries nothing for it.

- **Matching a side to a match.** A side has the layout hash, the simulation ID, its player and the ticks it
  showed, not which match. Proposal: the upload grant (item 2) is per match and player, so the service names the
  match; the check is that the side's player was in the match for the side's ticks (joins and leaves are in the
  records). A match-wide ID in both heads only if that proves weak.
- **A side can't be verified.** A recording replays SAME or it doesn't; a side is whatever the client says its
  player did locally. The devices the match read can be checked against the recording's inputs (the fields match
  code reads, at the ticks they were applied), which catches a side from another match or a made-up one, not a
  doctored mouse path. Good enough for training data; say so to whoever consumes it.
- **Hidden state.** A client of a game that hides state has no recording to send, only its side, and a host's
  recording shown as that player shows too much until item 3 of the training list exists.
- **Web clients** need a side kept in memory and sent, as recordings do (item 2).
- **Personal data.** A recording has player indexes and whatever the match world holds. A side has every key,
  click and touch a player made in the game during the match, typed text included (chat, a name typed into a
  field, anything a game's own login box reads). Index-only naming makes both pseudonymous, not plainly anonymous:
  input timing and typed text can identify a person. The owner has said the legal reading is theirs and comes after
  validation; the engineering facts for it are these, and two cheap options if wanted: drop `keyboard.text` from
  sides by default, and never write a side while a text field has focus.
