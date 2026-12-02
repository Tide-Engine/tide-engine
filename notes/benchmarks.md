# Benchmarks

## Recordings: size, replay speed and what recording costs (2026-12-02)

`bench/recording/main.c`, built once per game as `bench_recording_duel` and `bench_recording_sumo`: `record <file>
[--players n] [--seconds s]`, `replay <file>`, `cost` (a server's update with no recording, with records made and
let go, and with a file, the cases in another order each round after a round nobody counts), `threads <file>` (a
one-thread world and a pool world from the same records, and which hashed part first differs), and `--quick
[--expect 0x<hash>]`, which is the test (record 720 ticks, replay them, pin the final hash). `--threads 1` runs the
server's ticks and the replay on one thread. The saved figures, and the Sumo result that differs on the pool, are in
notes/recording.md.

## An outage for every session bench (2026-11-20)

`--outage <s>` and `--outage-bots <n>` (bench/bench.c, bench/README.md): 3 s after the last bot caught up, nothing
goes to or from the bots (or the first n of them) for that long; the wire drops their datagrams both ways
(`port.cut`, `wire.cut_from`, `cut_until`). A bot cut off isn't held to the lag limit until it's back (a verified
world within `CAUGHT_UP` ticks of the server's, after the outage's end), the worlds it's sent again meanwhile are
counted as the outage's and not as worlds gone wrong, and one that never is back fails the run. The server's
updates from the outage's start until every such bot is back are a row of their own, so the `server` row stays the
steady state's. Past 4 s (the ticks a server keeps) and under 5 (a connection's timeout) it's every bot's world
again at once: what notes/netcode.md's top section measures. `bench_voxels_outage_1` and `_12` pin a small one.

## A view arriving, the sweep again, and what a server's worst update is made of (2026-11-16, last)

`bench_voxels` with a whole view arriving faster (notes/voxels.md, A whole view arriving) and every "At scale" table
measured again on that build, with players spread over the world, a dimension each, a ten-minute run and the version
to play paced at 60 Hz (the same note, The sweep again). The bench's side (bench/README.md, Voxels): `--worst <n>`
lists the server's longest updates with what each spent where, down to its longest systems, which is how the worst
update turned out to be `Generate` making a tick's 64 new chunks on one thread whatever the pool's size, and not
the tick a box is spawned in; `--every <s>` says what the run holds as it goes; every report ends with the most the
process held; `bench_desc.watch_server` looks at the server's world each frame, and voxels times a hop's stages on
the server with it. `bench_gallery`'s pin moved: its joins are shorter (notes/netcode.md, top section).

## Voxels at scale, and what the session benches report (2026-11-16)

`bench_voxels` at two and three times its view, with 16, 32 and 64 bots, on one and two threads and two cores, and
the version to play at 1920 by 1080: the tables, what breaks first on each axis and what was fixed are in
notes/voxels.md, At scale. The bench's side of it (bench/README.md, Voxels): repairs by what changed are timed into
`pack` and `unpack`; a line gives each side's updates in all and what the columns leave; what each bot is sent is
split by kind of datagram; `bench_desc.watch` lets a game look at each bot's world after every frame (voxels counts
the chunks that come and times a hop's box; `--watch 0` for a profiler); `--look` makes voxels' bots turn every
tick. Profiling a whole run with `tide_sample` sees the counting unless it's switched off: a first profile had
`watch` and the entity lookups under it as a tenth of the samples.

## What the process holds, by who asked for it (2026-11-16)

For finding what grows in a long run (notes/voxels.md, The process's growth, is what it found). Two things, in
`bench/bench.c` for every session benchmark:

- **A run whose updates leave anything in their thread's scratch area fails** (`results.scratch_left`, said under
  the hash: the bots' machines' updates' bytes and the server's). The scratch mark is read around the bots' updates
  and around the server's each frame; a handler, a system and a view go back to their own marks, so what an update
  leaves is never given back. In every build, at the cost of two reads a frame.
- **A counting build**: `bench/alloc_count.h` in front of every C file of a tree of its own
  (`cmake --preset release -B build/count "-DCMAKE_C_FLAGS=-include <checkout>/bench/alloc_count.h"`, then the
  benchmark's target). It makes `malloc`, `calloc`, `realloc` and `free` macros that keep every block in a table
  by its address (16 M slots, one lock: a counting run's timings aren't a run's), with its size and its caller: the
  file and line, ten return addresses (`RtlCaptureStackBackTrace`) and whose work it was (`tide_alloc_tag`, which
  the bench sets to the bots' or the server's around their updates; a worker's blocks are whoever's update is
  running). After each `--every` line the bench prints what malloc holds in all and for each side, the sixteen
  callers holding the most and the sixteen that grew the most since the line before, each with its functions by
  name (dbghelp, from the program's own symbols); `TIDE_ALLOC_ALL=1` in the environment prints every caller, to
  take two lines apart afterwards. Pages aren't kept spare in such a build (`spare_size` in `engine/src/page.c`
  says none: notes/runtime-ownership.md), so a page is counted as whoever took it last and not as whoever first
  asked the system for one that has been through a thread's spares since. A block freed by code the header isn't
  in front of is freed uncounted and said (none in `bench_voxels`). Windows and clang only. Limits: "the process
  has ... of its own" in its line includes the table (256 MB of address space, touched as blocks come and go), so
  the process's own size is an ordinary build's to say; a page shared by several worlds is its taker's alone.

## What a server's projection checks read again (2026-11-15)

`bench_voxels_counts` is `bench_voxels` built with `TIDE_CLIENT_COUNTS`: at the program's end it prints what the
server's checks read again and why (pieces by their reason and how many kept their arrays, rows, grids encoded, blocks
hashed again and their bytes, pages looked at, big containers' chunks read again and kept) and how long each part of
a check took, over the whole run (2026-11-16: also, inside the rows read, the rows read from the heap again and the
grids, maps and lists encoded for them: `TIDE_CLIENT_FROM`/`TIDE_CLIENT_TO`). The `bench_voxels_counts` test runs it
quick with `bench_voxels`' pin (the counting changes no hash), so a counting build that breaks or crashes fails where
it's built. The counting makes its timings no measure of the build without it: time with `bench_voxels`. The numbers it gave are in notes/netcode.md,
top section.

## The server's store as files (2026-11-15)

A benchmark of a game that uses the store (`bench_voxels`) takes `--files <folder>`: the server's store is the
platform's own files in the folder's `Tide/store/` (`tide_platform_io_init("dev.tide.bench", folder)`, emptied as the run
starts), carried out on the provider's own thread as the standard hosts do. `--files-here <folder>` is the same with
the provider's `post` and `settle` taken out, so each tick's requests are carried out as the tick ends, as they were
before 2026-11-15. Without either, the game's own (`bench_desc.io`: voxels' in memory, whose counts the report
prints; with files they're 0). The numbers they gave are in notes/voxels.md, section 3a. What a game's start asks of the
store as `make_world` runs it is bound to a `tide_storage` of the bench's and handed to the server
(`tide_server_desc.asked`, 2026-11-15): voxels' start asks nothing, and its pin is the same. Native only: on the web the platform's files are the page's (`tide.js` gives `io_init`), which the WASI runner the benches run under has none of, so a web bench refuses both and doesn't link the provider (CI's web jobs failed every bench at instantiation before, 2026-11-15).

## Grids in runs, and runs by identity (2026-11-14)

What a per-entity system that changes its rows' grids, or text and lists while queueing nothing, gains on threads:
schedule-and-threads.md, top section (a streaming-chunks game's `Generate` 2.85-3.08 ms a tick on the pool before,
0.58-0.63 after; `tidec_e2e_row_grids` with `TIDE_ROW_GRIDS_TIME`). The gallery's quick pin moved, its canvases'
system now putting each canvas's blocks in its own run's heap: tick 272 `c8e6ab383a684a0a`, the same on 1, 4 and 12
threads.

## A flock with `previous` (2026-11-13, evening)

`bench/flock` (`bench_flock`, `bench_flock_now`; each test runs `--quick --expect <hash>`): one component and one
system, each bird steering by the birds within 2 and moving. With the word the others are read as the tick
started: across threads, through an index made once a tick. 10,000 birds: 886 ms a tick unmarked, 9.3 on one
thread with the word, 1.5 on twelve. The table, the two-component workaround's numbers and Mount & Rifle's crowd
gathered from `previous` rows (its chain of waits 3.38 ms to 3.01, its tick unchanged) are in
schedule-and-threads.md, top section, Measured.

## A heap in runs (2026-11-13, later)

schedule-and-threads.md, top section: a per-entity system that changes its own rows' text and lists goes through
its entities in runs on threads, each run's blocks in a heap of its own. Release, Windows, 7900X, 12 threads, a
shared machine (other sessions building); "before" is `dev` at 86c8daae9 built in a scratch worktree, runs
alternating with this build's.

The fixture `compiler/tests/e2e/row_heaps.tide` (900 entities whose system changes a list, text, a list of text,
a map, a set and a long list, 400 `Math.Sin` and `Math.Cos` a row; a second in runs that spawns and sends; three
systems on one thread). Its test times it from a release build with `TIDE_ROW_HEAPS_TIME` set
(`row_heaps_time`): 200 ticks after 20, a snapshot and a hash every tick, mean ms a tick, three rounds:

| | One thread | The pool's 12 |
|---|---|---|
| Before | 7.49, 7.74, 7.61 | 7.69, 8.22, 8.27 |
| In runs | 7.90, 7.94, 8.05 | 1.93, 2.07, 2.26 |

What's left on the pool is the three systems on one thread, the snapshot and the hash. One thread pays about 5%:
the runs' heaps spread the same blocks over more pages, and a block let go in another run's heap goes back
through the join.

Mount & Rifle (its working tree at a145828, `BATTLE_TEST` and `ARMY`, built through a scratch
`TIDE_EXTERNAL_DIRS` folder, hidden, `--host --seed 42 --frames 2400 --profile-warmup 1500`, read with
`tidec --schedule --measured`), two runs each, mean ms a tick:

| | Before | In runs |
|---|---|---|
| `Campaign.Roam` | 0.332, 0.357 (one thread) | 0.202, 0.181 (across threads) |
| `Campaign.Upkeep` | 0.083, 0.081 (one thread) | 0.036, 0.030 (across threads) |
| `Campaign.Travel` | 0.219, 0.227 | 0.268, 0.234 (one thread: it sets `Place` through its World) |
| `Campaign.Outfit` | 0.088, 0.089 | 0.109, 0.095 (one thread: it sets `Inventory` through its World) |
| `Infantry.FallOnField` | 0.088, 0.082 | 0.088, 0.082 (one thread: it sets `Soldier` through its World) |
| The systems one after another | 3.477, 3.352 | 3.543, 3.274 |
| The longest chain of waits | 3.207, 3.104 | 3.261, 3.019 |
| `match` phase | 3.69, 3.53 | 3.82, 3.48 |

Two of the five systems the heap was said to keep on one thread were kept by it alone; the other three also `Set`
through their World. The tick as a whole moved less than one run differs from the next on this machine (the
morning's figures for the same build were 2.865 and 2.647: other sessions were building during these).

The list benchmarks (`bench/versus`, `--threads 1`, the Tide way's median ms a tick, four or five alternating
runs; none of their systems is in runs, so this is what every heap lookup pays for the run in a handle):

| | Before | After |
|---|---|---|
| `versus_buckets` (a list of lists) | 0.0637-0.0653 | 0.0647-0.0655 (and two runs at 0.069 and 0.073 while a build ran) |
| `versus_lookup` (maps) | 1.185-1.212 | 1.218-1.248 |
| `versus_churn` | 31.9, 48.3 | 32.1, 55.6 (its two runs differ by more than the builds do) |

Maps came out about 2% slower. The first version was 5-6% slower on both: `tide_heaps_of` had the making of a
run's heaps inline in every lookup. That's a call now, taken only for a run past the first, and a flush's three
fields are side by side.

## A heap for each owner (2026-11-13)

schedule-and-threads.md, top section: each component's, singleton's and event's text and lists in a heap of its
own, so only systems that change the same owner's wait for each other.

The fixture `compiler/tests/e2e/heaps.tide` (three once-a-tick systems that change a singleton's list, text, map
or grid each, two per-entity systems that change their rows' list and text over 400 and 300 entities, two
spawners of a component holding text, 1,500 `Math.Sin` and `Math.Cos` a row), release, Windows, 7900X, 12
threads, 200 ticks after 20, mean ms a tick, three rounds each of two runs. "One heap" is the same engine with
every owner given the match's own heap, which is the schedule there was before (a line in `assign_heaps`, for
the measurement only, not kept):

| | One thread | The pool's 12 |
|---|---|---|
| One heap, as before | 20.0-20.8 | 20.5-20.7 |
| A heap for each owner | 20.0-20.7 | 10.7-10.9 |

With one heap every one of its systems changes the heap, so they ran one after another on whatever threads; with
its own the tick is as long as its longest system, the per-entity one that changes its rows' text, which keeps one
thread (a gap in the note). One thread's time is the same either way: the table and pointer `tide_heap_of` reads
more don't show where rows do arithmetic. Not measured: the list benchmarks (`bench/versus`) against `dev`, and
Mount & Rifle's battle, whose schedule went from 2,925 waits to 1,907.

The quick benchmarks' world-hash pins moved with the handles' bits (`bench/CMakeLists.txt`): sand tick 181
`dd941e999e8fd01d`, gallery tick 272 `15fd48b33afb54c3`, earth and its divergence run tick 273
`80ad260345c4efad`, earth in two shards tick 273 `cef083e5c74ba687`.

The stable-identity change intentionally updates the quick benchmark world-hash
pins, independently matching fresh Windows ASan and WASI runs: sand tick181
`8aef90b836a56b9e`, gallery tick272 `017398d3dd004471`, earth and deliberate
client-divergence tick273 `85668de38fe81a0e`, earth two-shard tick273
`8d08d2811257262c`. Other convergence/transport checks passed. The deliberate
divergence variant reports mismatches by design and finishes at the same server
hash as ordinary earth; no measured timings or old saved results were repinned.
After the deliberate identity-pin update, all five quick cases pass on native
ASan and WASI.


## Ticks beside the frame (2026-11-12)

For notes/schedule-and-threads.md, A tick beside the frame. Mount & Rifle unmodified (its dev 95fec0e), the
1,000-man battle, built with this checkout through a scratch `TIDE_EXTERNAL_DIRS` folder (`DEFINES BATTLE_TEST
ARMY`), release, 12 threads, hidden, Vulkan: `--host --seed 42 --frames 5760 --size 1920 1080 --frame-rate 144
--profile x.json --profile-warmup 3600` (the battle's seconds 25 to 40, 2,160 frames of which 900 have a tick),
alone and with `--ticks-alongside`, two runs each, alternating, another session building on the machine.
A frame's CPU work on the frame's thread, ms:

| | Ticks in the update | Ticks alongside |
|---|---|---|
| mean | 5.61, 5.88 | 3.64, 4.62 |
| p50 | 4.44, 4.85 | 3.56, 4.43 |
| p95 (the frames with a tick) | 8.88, 9.34 | 5.33, 5.90 |
| longest | 17.97, 16.43 | 7.95, 10.43 |
| `match` phase, mean | 1.45, 1.40 | 0.04, 0.04 |
| `views` phase, mean | 3.22, 3.50 | 2.81, 3.59 |
| `render` phase, mean | 0.92, 0.97 | 0.76, 0.98 |
| a tick beside a frame, mean / p95 | | 3.45 / 4.12, 3.52 / 4.18 |

So a frame with a tick costs what one without does, and at 144 Hz (6.94 ms) the 95th percentile fits where it
was 2 ms over. The views aren't slower for sharing the machine with the tick's twelve threads. The longest
frames are the ones that wait for a tick that took more than a frame (ticks of 9 to 12.6 ms happen: `match`
longest 4.9, 6.1 ms). GPU time isn't quoted: another program had the GPU. The game's own log differs between
two identical runs with or without this (as noted before for this game), so it says nothing of the match
being the same: `tide_platform_alongside` does, bit for bit, for a match that repeats.

The game's own figures on nightly.37 with the setting on (its thread, the same run, a quiet machine: CPU 2-5%
busy, GPU idle otherwise; two runs each way): mean 5.72, 5.59 to 4.77, 4.66 ms; p50 4.65, 4.29 to 4.81, 4.58;
p95 9.10, 8.83 to 6.06, 5.92; longest 12.24, 12.44 to 8.95, 7.69; a tick on its threads mean 3.7, p95 4.5,
longest 11.6, 9.5. Two things in them aren't explained:
- **Views cost more beside a tick**: p50 3.10, 3.02 to 3.77, 3.57 ms, which is why p50 doesn't fall. Not seen in
  the busier runs above. A hidden run's frames come back to back, so a 3.7 ms tick overlaps most of two
  frames where a window's frames have idle time between them; and the leader, eleven workers and the frame's
  thread are thirteen threads on twelve cores. Untried: a led round taking one worker fewer.
- **GPU time 0.3 ms higher** with it on (p50 6.52 to 6.86, p95 6.70 to 7.04), with the render phase 0.87 to
  0.92 ms. Not looked into.

## The tick before, for a whole row (2026-11-12, night)

For notes/ecs.md (The tick before, for a whole row; Tried and taken out). `bench_views` gained `Mixed`, a
component as a soldier's is (80 lanes: 16 of floats that blend, 60 ints, 4 bools; 5,000 rows) and two views
that read every field of it through a function (`Mass`, so no C compiler drops the copy): `MixedWhole`, the
first to touch the rows' memory in the frame, and `MixedWarm` after it. Release, Windows, 7900X, hidden,
`bench_views 300 0.5`, alternating with `dev` 813a756b4's build of the same game, three runs, ms a frame:

| View | Before | After |
|---|---|---|
| MixedWhole (memory not read yet this frame) | 0.93 / 1.01 / 0.98 | 0.85 / 0.87 / 0.85 |
| MixedWarm | 0.42 / 0.41 / 0.40 | 0.33 / 0.31 / 0.30 |

So 82 ns a row to 62 warm: the 64 lanes of the tick before that no longer load. On Mount & Rifle's battle the
whole-row view (`OthersOnFoot`) didn't move measurably (five alternating pairs: 0.62 to 0.61 ms, runs from 0.45
to 0.87): its rows are far entities', loaded from the confirmed world whole, and most of it is its own work.

The guard on blended fields that was tried with it and taken out, on the same benchmark (two more views, not
kept: a test of `m.position` through a small function, one row in ten passing and nineteen in twenty): 0.29-0.32
and 0.32-0.34 ms, against `MixedWarm`'s 0.31-0.33 for every row whole.

## Rows a loop turns away, borrowed queries and far entities' lanes (2026-11-12, night)

For notes/ecs.md (A view's rows, guarded; A far entity's lanes; A query handed to a function; Guards read the
match's fields that don't blend) and notes/schedule-and-threads.md (a frame's loops are timed).

Mount & Rifle unmodified (its dev a145828), the 1,000-man battle (`--host --seed 42 --frames 2400 --size 1920
1080 --profile x.json --profile-warmup 1500`, `DEFINES BATTLE_TEST ARMY`), built with `dev` b90ffaa43 and with
this checkout through the same scratch `TIDE_EXTERNAL_DIRS` folder; four runs each, alternating, the machine
quiet. Medians of each view's mean, ms a frame (and the least of the four):

| View | Before | After |
|---|---|---|
| Infantry.Traces (hands `query (Trooper t)` to a function whose loop tests two bools first) | 0.304 (0.265) | 0.050 (0.042) |
| Campaign.DrawCampaign (a rows' guard; partial rows of far entities) | 0.442 (0.387) | 0.236 (0.210) |
| Campaign.CampaignHud | 0.253 (0.229) | 0.135 (0.126) |
| Infantry.OthersOnFoot (per entity, reads `Trooper` whole) | 0.783 (0.631) | 0.636 (0.526) |
| Present, DrawFlora, DrawCompoundKits, HeldWeapon, DrawLand, Bloodshed (nothing of theirs changed) | | -2 to -4% |
| Every view, summed, per run | 5.86, 6.94, 5.32, 6.05 | 6.63, 4.94, 5.11, 4.89 |

`tide schedule` on the game: `Infantry.Traces` and `Infantry.TracesInScope`, "the rows of its loop at line 214:
2 tests"; `Campaign.DrawCampaign` and `Infantry.BattleOver` rows; `Infantry.OthersOnFoot`, `GearKeys`,
`HurtOverlay` and `Hud` as per-entity guards.

With the game's pose-on-threads patch (its dev 7683573), earlier the same night, the machine busy: once the
rows of `PoseWholeMen`'s loop were guarded and the loop timed, `PoseWholeMen` 0.19 ms to 0.12-0.17 and
`DrawWholeMen` 0.12 to 0.09-0.15; its three views about 0.6 ms in all against the 0.79 of the one they replace.

## A view's guard (2026-11-12, evening)

For notes/ecs.md (A view's guard, and lookups that guess by the key). Release, Windows, Ryzen 9 7900X, hidden.

`bench_views` (20,000 rows of a 75-lane component, blended; ms a frame, machine quiet). `Pick` marks one row in
400 in a local field; `FewGuarded` starts with `if (!w.picked) return;` and hands the row whole to a function,
and `FewPlain` is the same with the test behind a call, which is no guard:

| View | ms |
|---|---|
| FewPlain (every row copied and blended, then tested) | 1.65 (before the lookups below), 0.97 after |
| FewGuarded, the cell found by the index | 0.43 |
| FewGuarded, the cell found by a guess | 0.08 |

Entity lookups by the key's guess, `bench_views` with COUNT at 1,000 (the size of the game's battle; ns a row,
3,000 frames): a blended per-entity row 52 without the guess, 20 with; a query's row 47 and 13. At 20,000 of each
of two kinds (40,000 keys in 65,536 places, and slots read out of order) a per-entity row is 42 against 58.

Mount & Rifle with its pose-on-threads patch (its dev 7683573, the 1,000-man battle as above), built with `dev`
before this and with this checkout, the machine busy both times (three runs each, lowest two):
`Infantry.DrawWholeMen`, the per-entity view that returns on a local bool for 994 of 1,000 men, 0.23-0.28 ms to
0.12; what's left is the six men it draws. `PoseWholeMen` 0.23-0.29 to 0.19. `tide schedule` on the game lists
four views with a guard (`GearKeys`, `Infantry.DrawWholeMen`, `Infantry.HurtOverlay`, `Infantry.Hud`) and its
rows loop as "a step reckoned at 45944: on the threads from 44 steps a frame".

## Views' rows and loops on threads (2026-11-12)

For notes/ecs.md (A view's rows: the slot guessed) and notes/schedule-and-threads.md (A frame's parallel loops on
the pool). Release, Windows, Ryzen 9 7900X (12 threads), hidden.

`bench_views` (20,000 rows, frames blended halfway between two ticks, 200 frames; `bench_views <frames> <alpha>
threads` hands the frame's loops the platform's pool). Before is `dev` 7fa88319a; both taken with the machine
quiet. ms a frame, and ns a row:

| View | Before | After |
|---|---|---|
| PitchWide (per entity, reads one field of 75 lanes) | 1.15 (58) | 0.42 (21) |
| PitchSmall (per entity, small component) | 1.16 (58) | 0.42 (21) |
| QueryWide (a query's rows, wide) | 1.06 (53) | 0.29 (14) |
| QuerySmall (a query's rows, small) | 1.05 (53) | 0.25 (13) |
| The same four with no blending (alpha 1) | 0.18 / 0.18 / 0.03 / 0.03 | as before |

So the blend's lookups were 49 of a per-entity row's 58 ns; the benchmark spawns its two kinds in turn, so a
kind's slots are two apart (the stride). New in the benchmark: `PlaceEach` and `PlaceAtOnce` work a matrix out
for every row of `query (mut Wide w)` (six `Math.Sin`, a `quaternion.Euler`, a `float4x4.TRS`) into a local field,
in a `foreach` and in a `parallel` loop: 2.3 ms in order; at once 2.9 on one thread (the cells are looked up
twice a row, once to make them ready and once in the step) and 1.4 on twelve, of which the steps' round is 0.47
and the rest is making the rows and readying the cells in order. Before, the parallel form was a compile error.

Mount & Rifle (its `dev` 14737bb, built with each checkout through a scratch `TIDE_EXTERNAL_DIRS` folder with
`DEFINES BATTLE_TEST ARMY`; `--host --seed 42 --frames 2400 --size 1920 1080 --profile x.json --profile-warmup
1500`, the 1,000-man battle, frames 1501-2400). Nine runs before and eight after, alternating, on a machine other
sessions were building on (the whole frame drifted 11 to 18 ms between runs, so only differences well past the
views that didn't change count; those moved -2 to -10%). Medians of each view's mean, ms a frame:

| View | Before | After |
|---|---|---|
| Campaign.DrawCampaign (`foreach` over Places, 346 `mut Party` rows, Encounters) | 0.465 | 0.322 |
| Infantry.Traces (`foreach` over Bullets and ~1,000 Troopers) | 0.326 | 0.217 |
| Campaign.CampaignHud | 0.229 | 0.195 |
| Infantry.OthersOnFoot (per entity, ~1,000 `mut Trooper`) | 0.729 | 0.639 |
| DrawFlora (its own `parallel` loops, on threads for the first time) | 0.546 | 0.523 |
| Every view, summed | 5.73 | 5.00 |

About 0.3 ms of the difference is the rows' (the two walks a third less each); the rest is within the drift.
`DrawFlora` didn't change: its loops are short or rare in this battle. `OthersOnFoot` is its own work (posing
near men, pushing far ones): the game can now put that in a parallel loop over its rows. All 17 runs of the
after build finished, 2,400 frames each with the views' loops on the pool. One after-run had every tick at ~52 ms
(the match phase; its systems' own times summed as usual) while other sessions compiled: the pool's threads
weren't getting cores. It didn't happen in the eight others, and the before build wasn't run under the same load
at that moment, so it's put down to the machine, unproven.

## What a row costs in entity order (2026-11-12)

For notes/ecs.md (What a row costs in entity order) and notes/indexed-loops.md (When most rows pass). A probe
game, not kept in the repository: 1,000 `Slim` rows (6 lanes, one archetype) and 1,000 `Fat` rows (128 lanes of
match state, a 2.6 KB `local` struct, two archetypes interleaved one row in three), each system named for what
it does. Release, Windows, Ryzen 9 7900X, hidden, 300 ticks after 100 of warm-up, mean ms a tick from
`--profile`'s `systems` (three runs each, within 5%). A thousand rows, so µs a tick is ns a row.

| System | Before | After |
|---|---|---|
| `foreach` with `if (row.s.down) continue;`, 3 fields read, `Slim` (through an index) | 75 | 10 |
| The same over `Fat` | 330 | 11 |
| `foreach` with no guard, `Fat` (the plain loop) | 37 | 11 |
| Per-entity, reads one field, may `Destroy` (`Fat`) | 65 | 16 |
| Per-entity, writes a singleton (`Fat`) | 55 | 15 |
| The same (`Slim`) | 50 | 12 |
| Per-entity, writes its own component (`Slim` / `Fat`: by chunks, unchanged) | 5.7 / 18 | 5.8 / 19 |
| Per-entity view, nothing in its body (`Slim`), a frame | 103 | 50 |
| Per-entity view writing a `local` field (`Fat`), a frame | 142 | 89 |

Where an index still pays, 1,000 `Fat` rows, the guard `row.f.beat >= N` (the key never changes, so the index
is kept): one row in eight found, 6.6 against the plain loop's 10; one in four, 12 against 10 (now plain: more
than one in six); one in two, 10 either way (plain).

Mount & Rifle on nightly.24 (its thread's numbers, the 1,000-man battle, mean ms a tick, nightly.13 before):
Measure 0.127 to 0.032, LeaveField 0.072 to 0.032, Roam 0.69 to 0.35, Muster 0.059 to 0.024; the match's p50
8.49 to 7.62 ms and its views' 4.55 to 4.22. Still 77 to 130 ns a row there: FallOnField, Fall and Routed,
which is what finding a chunk's lanes once for the chunk is for. In the probe, a system shaped like FallOnField
(`mut Fat f, mut World world`, returning on its first line, 7 of 134 lanes used, runs of one or two rows):
46 ns a row on nightly.24, 28 without the NULL stores, 22 with the lanes kept for the chunk.

The game on nightly.25 (its thread): Fall 0.099 to 0.067, KeepInside 0.053 to 0.033, Upkeep 0.113 to 0.092; no
better, FallOnField 0.123, Routed 0.079, Enlist 0.178. Those return on their first line for every row and were
still walked in the entities' order. With the rows a guard lets through marked first (notes/ecs.md), the probe's
systems of those shapes, ns a row, nightly.25 to now: FallOnField's 22 to 0.6; Routed's (333 rows) 9 to 0.6;
Fall's, which also writes one element of a `float[120]` (120 lanes copied and compared every tick, now one),
255 to 0.5. Systems every row gets past are as they were (a system that writes a singleton behind a test all
rows pass: 16 before and after, the marking pass within the noise). The game isn't measured on this yet.

With a spawn site's entities in the order they're made (the probe's rows are spawned by one loop, three
statements), ns a row, nightly.29 to now: a per-entity system that writes a singleton, 12 to 7.4 (`Slim`) and
16 to 7.5 (`Fat`); one that may Destroy, 16 to 7.6; a query's `foreach`, 10 to 7; an empty per-entity view,
50 to 17 (`Slim`) and 89 to 62 (`Fat`): a view's blend finds each row's entity in last tick's world, and
those lookups now go through the entity table in sequence too.

## A wide component's rows (2026-11-10)

Mount & Rifle (branch `t3/visual-overhaul-144hz`, its workarounds in: `with Owner`, the `Hauler` and `Hired` tags),
release, native, this machine, hidden, `--host --seed 42 --frames 520 --size 960 540 --profile-warmup 300` with the
script of its notes/gaps.md (210 frames measured, a tick each). The compiler before this work and after, the same
runtime, in blocks of three runs alternated twice; medians of six, ms a frame. What changed is in notes/ecs.md
(A wide component's rows).

Probes added beside the game's code (`Party` is 186 lanes, 346 rows):

| Probe | Before | After |
|---|---|---|
| `mut Party`, one field read and written | 0.034 | 0.013 |
| `mut Party`, returns for all but one row, then `party.bonus = Reckon(party.character, book)` | 0.158 | 0.071 |
| `mut Party`, returns on an entity field, then `party.path.Clear()` | 0.144 | 0.050 |
| `Party` read-only, returns for all but one row | 0.093 | 0.024 |
| ...the same over `Spot`, a small component of the same entities | 0.034 | 0.028 |
| View walking `query (Party p)`, one field | 0.141 | 0.055 |
| View with one `world.TryGet<Party>` | 0.0014 | 0.0012 |
| 60 `world.Get<Party>` then `world.Set<Party>`, nothing changed | 0.114 | 0.115 |
| ...one float changed | 0.075 | 0.079 |
| ...44 rows with paths (13,400 points between them) | 0.114 | 0.104 |
| 60 calls of a helper handed `mut Party`, `mut World` and `Ground` between a Get and a Set | 6.03 | 0.080 |
| 17 times through `query (Spot s)` in a system (5,900 rows) | 0.39 | 0.43 |

The last two are what the report's third cost was (the helper's copy of `Ground`'s lists, 100 µs a call, not the
Get and Set at 2 µs a pair) and what's left of Roam (a query's rows in entity order, 70 ns each). The last row's
function is the same C in both; its 8% is what the code around it does to the optimizer's choices.

The game without the probes:

| | Before | After |
|---|---|---|
| `cpu_phases.match` p50 | 2.48 | 1.66 |
| `cpu_phases.views` p50 | 3.41 | 2.94 |
| `Campaign.*` systems | 2.96 | 2.10 |
| `Campaign.*` views | 1.41 | 1.07 |
| Roam | 1.42 | 1.26 (1.08 to 1.45) |
| Travel | 0.296 | 0.172 |
| Outfit | 0.269 | 0.105 |
| Pursue | 0.209 | 0.054 |
| Upkeep | 0.167 | 0.127 |
| SightParties | 0.113 | 0.030 |
| Muster | 0.098 | 0.068 |
| Haul (its 60 rows, by its tag) | 0.046 | 0.019 |
| PayService | 0.036 | 0.011 |
| Publish | 0.030 | 0.008 |
| MarketPopups (view) | 0.162 | 0.0002 |
| Visiting (view) | 0.048 | 0.001 |
| DrawCampaign (view) | 0.223 | 0.132 |
| CampaignHud (view) | 0.232 | 0.214 |

Party's lanes a system's rows take, of 186: Haul 51, Outfit 50, Pursue 44, Travel 95, Roam 85, Upkeep 67,
ReckonBonuses 39, Steer 11, CalledBack 8, Muster 6, PayService 5, SightParties 4, StaleContracts 2 (before: all
186 for each). CampaignHud's query is handed to helpers that copy each row's Party to a local, so it still copies
all of it.

## Logical Entity diagnostic and accounting migration (2026-11-06)

Earth's divergence report now compares complete logical keys, looking up each
server key in the client rather than pairing private slot numbers. A second
walk reports client-only keys too, with the same diagnostic limit and component/
field comparisons. Displayed identities include both 64-bit words. The correction
benchmark's requested allocation count follows the attached table's single
full-key hash index; the removed auxiliary generation index is no longer counted.
Its three row columns and page allocations remain included. These are correctness
and bookkeeping changes for Entity's approved ABI change; saved measurements and
workloads are unchanged, and no performance comparison is claimed. Validation
accompanies the full native/web logical-identity integration.


## A depth pre-pass: bench_prepass (2026-11-06)

`bench/prepass` (native only; its CTest, `--quick`, checks the picture alone): N full-screen cards, each cut out in
its own sine pattern (about half covered, `this.Cutout`), farthest first, into a 1920x1036 target of 4 samples of
Rgba16f, lit by a frag of `work` loop turns. Mode 0 lights and cuts in one frag; mode 1 is `Depth.Only` through a
frag that only cuts, then `Depth.Equal` through the lit frag. Alternating modes, 3 rounds of 120 timed frames after
20 warmup, GPU time (`tide_platform_gpu_ms`); every run also compares the two pictures (0 pixels differed by more
than 2 of 255 in all of them). Release, Vulkan, RTX 4080 SUPER, 2026-11-06, medians:

| Cards, work | One pass | Pre-pass + Equal | |
|---|---|---|---|
| 16, 48 (default) | 1.460 ms | 0.370 ms | -74.7% |
| 8, 16 | 0.313 ms | 0.201 ms | -35.8% |
| 16, 0 | 0.305 ms | 0.328 ms | +7.6% |
| 4, 4 | 0.127 ms | 0.147 ms | +16.3% |

The pre-pass pays where hidden lit fragments are expensive, and costs a little where lighting is cheap or little is
hidden, as the docs say (3d.md, A depth pre-pass). Contracts: drawing.md, A depth pre-pass.

## Generated C partition experiment (2026-11-05)

`bench/results/generated-c-partitions-2026-11-05.json` retains the exploratory compilation/link samples and source
identities for the four-part ThinLTO implementation. `generated-c-runtime-2026-11-05.json` keeps three alternating
whole/split release particles runs, full stdout and executable identities. Scope, load limitations, rejected
shader-data-only split and validation are in cli-and-packages.md, Parallel generated C with ThinLTO. No old
benchmark records or expected simulation hashes changed.

OpenGL 3.3, OpenGL ES 3 and WebGL 2 were removed 2026-11-05 (`notes/rendering.md`, GL backends removed): what this file says of OpenGL, WebGL, GLSL, `gpu_gl.c`, `gl.h`, `*_opengl` tests or `_d3d11`/WebGL runs is history; Vulkan and WebGPU are the backends, and every web test runs on WebGPU.

## GPU lists in pools (2026-11-05)

The extra add in every GPU list access (each list a range of a pool, notes/compute.md, GPU lists in pools), against
`dev` before it, each built in a worktree of its own with one scratch `TIDE_EXTERNAL_DIRS` folder (Mount & Rifle's
game folder copied, a read-heavy measure, the kernels test as it was), release, Vulkan, RTX 4080 SUPER, alternating:
the read-heavy kernel and frag 1.70 -> 1.63 ms a frame, `bench_occlusion` with occlusion 0.330 -> 0.322 ms, without it
the same, Mount & Rifle's menu GPU p50 5.05 -> 5.03 ms, the old kernels test the same. Numbers and method:
compute.md, GPU lists in pools, Measured.

## Occlusion culling: bench_occlusion and Mount & Rifle's menu (2026-11-05)

`bench_occlusion` (bench/occlusion: a town at street level, 256 lists of props behind houses, alternating blocks of
frames with `Draw.Occlusion` off and on, GPU time, what it hid; `--quick` is its test). Numbers and Mount & Rifle's
(the same scratch-folder build as below, two variants by a define): drawing.md, Occlusion culling from a depth pyramid.
In short: the town 3.6-3.9 -> 0.35 ms of GPU a frame; Mount & Rifle's menu scene no gain (+0.35-0.45 ms, its
multisampled scene target's split and depth resolve, for 5.5% fewer flora indices).

## Indexed loops in games (2026-11-05)

`bench_loops` and `bench_loops_plain` (`bench/loops`, the same game, the second built `NO_LOOP_INDEXES`): boids
that each count the boids within 2 through a query (every boid moves every tick, so the index is made again each
tick) and agents that each look for obstacles within 2 in a singleton's list that never changes, about ten boids
and three obstacles near each. `bench_loops --n <count> [--boids n] [--agents n] [--ticks n] [--threads n]`;
both print the world's hash, the same for the same options. Release, Windows, Ryzen 9 7900X, one thread, ms a
tick:

| | Plain | Indexed |
|---|---|---|
| 10,000 boids and 10,000 agents | 341 | 9.3 |
| 10,000 boids | 86 | 7.6 |
| 10,000 agents | 273 | 1.8 |
| 1,000 of each | 2.95 | 0.72 |
| 200 of each | 0.129 | 0.028 |
| 50 of each | 0.0091 | 0.0064 |
| 20 of each | 0.00148 | 0.00142 |

Below 32 rows a loop runs the plain loop (its body is written twice): 20 of each cost 5.4 µs a tick before that,
listing the rows and gathering each. The boids and agents alone are from before it.
More threads change nothing here: the tick's estimate of a system's work counts a loop over a query as one step,
so neither build's tick goes on threads at these sizes. Before a system's own loop searched its index with no lock
once it was found to hold that tick, checking the index's facts under the lock for every entity made the indexed
build 22 ms a tick at 10,000. Details: notes/indexed-loops.md, Code generation.

Since 2026-11-14 it also has chunks found by their place (`--chunks n --lookers n [--ways 1|2|3]`, none unless
asked; `--quick` takes 400 and 50): each looker finds one chunk a tick by an `int3` and an `int` (ways 1), by a
`long` packed from them (2) or both (3), and the run fails unless every lookup found its one chunk both ways. Before
and after exact keys: indexed-loops.md, Exact keys (10,000 chunks, 1,000 lookups a tick: 6.4-7.1 ms to 0.061 by
place, 74.5 to 0.055 by the long, which wasn't indexed). `bench_index` times the same at the runtime's level
(`run_chunks`).

## Listed runs culled on the GPU, Mount & Rifle's menu (2026-11-05)

Numbers, method and why the route couldn't run: drawing.md, Listed runs culled on the GPU. In short, the menu's
field scene at 1080p, three alternating pairs: views 1.68-2.10 -> 0.99-1.07 ms, DrawFlora's mesh recording
0.49-0.60 -> 0.045 ms, GPU 4.26-4.43 -> 4.16-4.22 ms with the culling's compute, draw calls 772 -> 938. The scratch
folder's CMakeLists.txt was `tide_add_game(mount_and_rifle SOURCES <every .tide under game/ but .tide/> <game/*.c>
packages/box3d/bridge.c PACKAGES Box3D ... Rooms ... DEFINES PERFORMANCE_TRACE)` linking `tide_box3d`.

## Mount & Rifle's views, for parallel views (2026-11-04)

Before building parallel views (agreed 2026-11-04: automatic, draws kept in source order; planned in three
stages: independent views at once, then gathering per-entity views, then read-only per-entity views), the
owner asked to measure them on Mount & Rifle. Its sources (D:/Projects/mount-and-rifle at f2176c1) were
built with this checkout through a scratch `TIDE_EXTERNAL_DIRS` folder (`tide_add_game` over its `.tide`
and `.c` files with Box3D and Rooms, `DEFINES PERFORMANCE_TRACE`), release, its route
`tools/performance-route.txt` without the capture lines, seed 42, 1280x720, hidden, Vulkan, 3,230 frames,
frames past 200 averaged. Its `PerfProbeMark` views bracket the views, Camera to Present.

- **Without `--profile`**, two runs: views 1.46 / 1.34 ms a frame (DrawLand 0.39 / 0.35, DrawFlora and
  what's between it and DrawLand 0.71 / 0.65, the rest 0.36 / 0.33), whole frame 3.83 / 3.74 ms.
- **With `--profile`**: views 4.05 ms by the same probes (the profile's own views phase 4.83, DrawFlora
  2.50 of it), whole frame 9.87. The profile's draw diagnostics (per-draw scopes, geometry rows, mesh
  names) triple the views' time, so view and mesh-recording times from `--profile` overstate what a game
  without it spends. The GPU's mean was 7.09 ms (p50 8.64). Fixed 2026-11-05 (standard-host.md, Cheaper
  draw diagnostics): with `--profile` the views took 1.50 / 1.68 ms, without it 1.44.
- **Overlapping views** (stage 1) gains little there: the heavy views run in a chain through what they
  share (Camera writes Stage; DrawLand writes Land; DrawCompoundKits reads Land; DrawMenuMan writes Stage;
  DrawFlora reads Land and Stage; Present writes Stage and reads Flora). Only DrawWaterSurfaces could
  run beside DrawFlora.
- **Culling inside one draw**: a temporary timer around `shaded_placed` (culling and recording) by the
  call's instance count, over the run: 1-15 instances 1.15M calls 209 ms; 16-63 271K, 224 ms; 64-255 197K,
  354 ms; 256-1,023 49K, 280 ms; 1,024-4,095 9.5K, 272 ms; none bigger. About 0.42 ms a frame in all, and
  0.08 for draws of 1,024 instances or more: too little to share a draw's culling between threads.
- `tide_sample --stacks` (2026-11-13) walks each sample's stack (dbghelp, through the unwind tables) and prints who
  called what: the sampled function and its caller, and chains of the program's own four deep. A walk costs far
  more than a sample: with `--main --hz 2000`. It found the per-run loop indexes (indexed-loops.md, No index for one
  run alone). Frames it can't name show as `?`.
- `tide_sample --under <function>` (2026-11-17) keeps only the samples whose stack has the function in it, and
  prints each function's inclusive share (anywhere in the nearest 16 of the program's frames): with `--main` and a
  session bench's `--threads 1`, `--under tide_server_update` is the server's own work without its bots' (they run
  on the same thread). A walk costs about what a sample does in a busy program, so `--hz 500`; the program slows,
  and the system's heap more than the rest under it (notes/ecs.md, Spare pages of every size: four fifths of the
  server's samples there with the walks at 1,500 Hz, a fifth of its time without them).
- `tide_sample --after <seconds>` (2026-11-13) starts sampling that long after the program starts, to leave its
  loading out; used with `--main` and `--ticks-alongside` to see a frame thread's views by file
  (schedule-and-threads.md, How much of the views is recording draws).
- `tide_sample --main` (`bench/profile/sample.c`) samples the program's first thread alone. Suspending
  every thread at 1,000 Hz slowed Mount & Rifle's frames to hundreds of milliseconds; the main thread
  alone at 2,000 Hz left it near its pace. Main-thread samples in the program's own code: `shaded_placed`
  with its culling 19%, `shaded_instances` 5%. (`tide_heap_block` and `tide_block_next`, which first looked
  like lists' versions being hashed, are every list access; see the next point.)
- **Lists' versions** (2026-11-05, temporary counters over the run): 3,526 page hashes asked for a frame
  (`tide_heap_block_hash`), of which 1.9 were worked out again (31 KB a frame): the rest were the page's kept
  hash. `tide_heap_block_hash` as the outermost function was 3.4% of the program's main-thread samples, about
  0.05 ms a frame. Each ask bumps `tide_heap.moves`, so tried: a separate `asked` counter that only writing
  caches (the writable list cache, `CACHE_OWNS`, a grid cache's writes) check. List cache fills went from
  60.7M to 59.6M over the run (half are scratch lists, never cached; the rest are code reading lists), and
  three alternating old/new runs had the views at 1.18 / 1.23 / 1.24 against 1.21 / 1.34 / 1.25 ms: no gain,
  so it was left out. Nothing in lists' versions is worth cutting on this route.

## Singleton list parallel loops (2026-11-04)

A scratch game (not kept), release build, Windows, 12 threads, timed with
`--profile`: a 361,201-element `List<float>` resized and filled by a
`parallel` loop whose step calls a 400-iteration Sin/Cos function, the same
serially, and the same over a 601x601 grid. One-off ticks: list 2,494 to
450-483 ms, grid 2,490 to 228-249 ms, serial 2,458-2,662 either way.
Persistent lists of the same steps, mean per tick: 80 elements 0.574 to 0.088
ms, 1,500 elements 10.3 to 1.04 ms. Cause, fix and tests:
`notes/schedule-and-threads.md`, 2026-11-04.

## Separate correction aging calls (2026-11-03)

The correction and native lag harnesses follow the generated-host timing split:
`tide_local_age_views` ages presentation errors, while `tide_local_frame_time`
sets rendered-frame time and local randomness. The native lag harness ages
before updating its session. The correction benchmark's timed decay interval
still includes both frame setup and correction aging, preserving the previous
workload and phase boundaries; its half-life check calls aging directly. Saved
measurements are unchanged, and this migration makes no performance claim.
Validation accompanies the compiler/host timing change in
`notes/standard-host.md`.

## Renderer overhead investigation (2026-11-02)

Follow-up sampling and a generated-C-only inlining experiment identify a
promising material-helper opportunity. Three alternating pairs force Maps,
DrawMaterial and DrawMaterialGeometry inline: recording improves in every
10,000-cube pair, with median paired reductions of 12.5% unshadowed and 16.8%
mixed shadows, but substantial baseline spread. All 24 rows/2,400 GPU samples
retain matching work/hashes; six final captures are byte-identical. Smaller
cases include adverse pairs. No production compiler policy is changed and
ordinary generated output is restored. Method, limits and raw results:
[inlining experiment](../bench/results/renderer-20261102/inline-probe/README.md).

The Render3D runner now waits up to five seconds for exclusive access before
hashing artifacts: PowerShell's redirected writer can outlive process exit.
Length and digest come from the same read handle; persistent locks still fail.
After two retained failed attempts, six processes complete with 24 rows and
2,400 GPU samples, exact package/direct pixels and work counts. Scene recording
dominates the CPU cost at 10,000 cubes; warmed texture uploads are zero and
submission remains much smaller. This does not isolate a recording bottleneck.

A renderer non-aliasing annotation probe across 180 draw rows on Vulkan/OpenGL
shows no reliable gain and is reverted. No renderer speedup is claimed. Raw
attempts, identities, limitations and results are in
[the renderer report](../bench/results/renderer-20261102/README.md).

## Quiet forest comparison and foliage-first submission (2026-11-02)

After GI released the shared host, the unchanged foliage binary completed the
twelve-process/1200-sample cohort at 06:50:05 UTC without recognized contenders.
All common settings match and each case/mode repeats its own world hash. CPU
view-recording medians improved with impostors, while ground GPU intervals
regressed; canopy and wide behaved differently. This is a representation tradeoff,
not pixel-equivalent work, shipping FPS or a universal GPU speedup.

The follow-up changes only the benchmark's planting part order so near cutout
foliage writes depth before the bark rows that carry primary atlas cards. It
adds no renderer scan or runtime API. Five native and seven web focused forest
checks pass. Three captures retain identical work counts, changing 4/18/0 pixels
for ground/canopy/wide. Initial raw rows, per-pair summaries, image comparison
and the subsequent candidate cohort are recorded in
[the foliage report](../bench/results/foliage-quality-20261102/README.md).
The candidate also passes twelve processes/1200 GPU samples without recognized
contention. Atlas CPU view-recording medians are 18–33% lower; GPU canopy improves,
ground is mixed and wide is effectively neutral. This is not a general GPU/FPS
win or a directly interleaved before/after source comparison. The final gate
released/disposed at 07:10:53.332 UTC. Merging dev 8dfacea84 passes six native and
eight web affected checks with exact candidate capture/program equality;
post-merge CPU timings were not rerun. No forest measurement remains queued.

## Forest foliage quality and moving representations (2026-11-02)

The owner requested applying established foliage rendering techniques. The
forest now selects detailed/medium/coarse mesh references each frame, with
complementary dither crossfades at 80–100 m and 250–310 m, then a source-mesh
impostor at 430–510 m. The offline baker rasterizes the actual detailed bark
and leaf meshes into 24 hemisphere views with albedo, raw normal/depth and
material-mask data. Coverage-preserving authored DDS mips use the same 0.32
cutoff as the material. Shared wind includes explicit branch/leaf response;
scene fog applies to terrain and every tree representation. All frame work
uses ordinary Render3D collection/draw paths and preserves match state.

`bench/forest/README.md` describes the regenerated original assets, current
mesh counts, travel/orbit/radius/height controls, bounded motion smoke and
JSONL counters. Crossfades submit extra instances; primary level counts cover
all planted trees, while submitted main-target counts reflect drawing/culling.
The rest-pose atlas retains one nearest layer, approximate card sway and proxy
geometry for depth/lighting/fog. Unity authored-mip preservation remains absent.
Contracts are in render3d.md and textures.md. Historical forest measurements
below remain tied to their frozen older assets/workloads.

Final scoped integration passes 115 native ASan and 120 web-release checks,
including all moving-camera representations and transitions. Native/web/release
and documentation builds pass. The 100000-tree captures, settings, hashes and
bounded quiet-window attempts are retained in
[the foliage report](../bench/results/foliage-quality-20261102/README.md).
This entry makes no timing, FPS or speedup claim. CPU/GPU intervals overlap, native readback
synchronizes, and software browser correctness is not hardware timing evidence.

## Shared shader binding preparation (2026-11-02)

The compiler reuses compatible completed numeric-list/texture bindings within a
proven read-only view invocation, preserving per-instance capture and fallback
for effects/host callbacks. Contracts and eighteen fallback scenarios are in
language.md.

Frozen release/Vulkan runs on the Ryzen 9 7900X / RTX 4080 SUPER retain all 18
processes and 1,800 measured frames/completed GPU queries: three alternating
pairs per case, 1920x1080, 20 warmup/100 measured frames, identical quality.
Canopy consistently observes 9–15% lower elapsed recording. Large-count spread,
ground's second-pair regression and GPU/readback variation prevent a dependable
100k-tree speedup claim.

The shared mutex/five-second initial quiet guard did not monitor the cohort.
Surviving cmake/ninja lifetimes overlap later runs; frame-level load and causality
were not measured. This is not an isolated CPU-work comparison. Clocks and
desktop activity remained uncontrolled; no GPU/FPS claim is made or overlapping
intervals added.

World hashes, counts, submitted work and zero warmed uploads match. Three
1920x1080 RGBA captures have zero changed pixels; 28 GLSL, 14 WGSL, 14 SPIR-V and
14 shader metadata/layout blocks are byte-identical.

Full Windows ASan/web-release suites pass 2,911/2,797 tests, plus three final
focused checks each. The optional whole-process CPU control never started;
only its owned queued gate was stopped after approximately 21 minutes. Its
unexecuted plan supplies no CPU-consumption result.

Incoming generated-mesh LOD integration passes four focused probes per platform
and 61 affected native ASan / 65 web-release tests. The rebuilt release's three
verification captures and all shader blocks still match the frozen baseline.
No post-merge paired timings were run; validation-merge.json pins the separate
executable and evidence without changing the original timing cohort.

The later generic-function/skinned-LOD integration passes 26 focused native and
26 web checks; final rebuilt release captures/programs again match the baseline.
validation-finaldev.json pins that separate correctness-only verification.

[All pairs, identities, fidelity/validation evidence and control status](../bench/results/forest-batch-20261102/README.md)
remain recorded without exclusions or replacement runs.

## Forest submission preparation (2026-11-02)

The owner requested optimizing the forest without reducing visual fidelity.
The measured change combines frame-local memoization of repeated flat numeric
list captures, partial component-lane gathers in views without drawing, and
shared callback factories for the forest's wind and leaf materials. Contracts
and regression coverage are in drawing.md, language.md and runtime-ownership.md.
The combined result does not attribute a measured percentage to each change.

Windows release O2, Clang 23.1.2, Ryzen 9 7900X / RTX 4080 SUPER driver 617.42,
Vulkan at 1920x1080. Against frozen `1f825bbe532cdfdef1318aad990b633ea480841a`,
three alternating before/after pairs per case use the same 20 warmup and 100
measured frames, shadows, wind, geometry representations, cameras and timesteps.
CPU recording milliseconds, medians of three process medians (process-median
ranges in parentheses):

| Trees / camera | Before | After | Median paired reduction |
| --- | ---: | ---: | ---: |
| 10,000 / canopy | 16.16 (16.10–16.62) | 14.82 (14.64–15.41) | 9.4% |
| 100,000 / wide | 151.09 (144.09–159.16) | 118.72 (114.56–128.24) | 17.6% |
| 100,000 / ground | 148.35 (134.50–164.94) | 129.58 (112.74–145.60) | 16.2% |

The reductions are the medians of the three paired relative changes, rather
than ratios of the displayed medians. All 18 processes, 1,800 measured frames
and 1,800 completed GPU queries are retained. Each pair matches world hashes,
submitted indices, draw calls, zero warmed texture uploads and main-target
bark/foliage counts: canopy 8,262 of each kind in 24 calls; wide 96,479 in six;
ground 78,286 in 24. Separate 1920x1080 before/after RGBA captures of all three
cases are byte-identical. The wide case remains a distant-canopy workload
without tree shadow casters; canopy and ground retain nearby moving shadows.

The shared benchmark mutex and five-second initial quiet guard separate the
batch from task builds/tests. No task build or test ran during measurements;
there was no per-run clock or contention monitor, and other desktop activity
remained uncontrolled. CPU submission medians remain approximately 0.28/1.5/1.45
ms for canopy/wide/ground. GPU observations vary between runs, including adverse
canopy results; no GPU speedup is claimed. CPU/GPU intervals overlap and are not
added. Native completion/readback is separate synchronization work, and these
results establish neither shipping FPS nor playable 100,000-tree performance.

The full enabled native and web correctness suites pass 2,908 and 2,794 tests,
respectively, with zero failures. Performance uses the ordinary optimized
native build, separately from correctness validation; no web timing claim is
made. [Saved runs, exact ranges, identities, pixel checks, validation and reproduction](../bench/results/forest-opt-20261102/README.md)
retain the combined result and the diagnostic view profiles.

## Forest scale stress (2026-11-01)

The owner requested Render3D foliage and a large forest stress test. `bench_forest`
uses the production ECS/material path with shared wind and thin-leaf lighting,
three fixed cameras and setup-selected detailed/medium/coarse tree meshes.
100,000 planted trees cover 1.74 km, with two mesh entities per tree. The fixture
and controls are documented in bench/forest/README.md; implementation/validation
contracts are in render3d.md.

Windows release O2, Clang 23.1.2, Ryzen 9 7900X / RTX 4080 SUPER driver 617.42,
Vulkan 1920x1080. Three processes per case, 20 warmup/100 measured frames each.
Medians of process medians, CPU recording / GPU ms: wide 1,000 2.55/5.04,
10,000 11.15/6.36, 50,000 48.51/22.73, 100,000 113.70/36.67; canopy 10,000 16.05/9.49;
ground 100,000 164.02/31.96. Full-detail canopy 10,000 is 16.69/12.61. Ground/wide
100,000 main-target foliage counts are 78,286/96,479, with 24/6 total calls.
The overview's 50,000/100,000 camera is beyond caster range: these rows contain no
tree shadow casters. Canopy/ground supplement exercises actual nearby shadows.

All 21 rows verify 2,100 measured frames/completed GPU queries, unchanged hashes,
positive independent main-target bark/foliage counts and zero warmed texture
uploads. At 10,000 canopy, geometry levels reduce submitted indices from 11.94M to
4.08M with 8,262 main instances of each kind. Representations differ visually.
CPU recording is the major large-count limit despite GPU batching. Source
inspection suggests full entity/query/material traversals and per-mesh capture
work, without measured attribution or a handwritten equivalent. This is not a
claim of playable 100,000 performance, dynamic LOD/impostors or shipping FPS.

The shared benchmark mutex and 5-second initial quiet guard separate both batches
from task builds/tests. No clock or per-run contention monitoring was used;
other desktop activity is uncontrolled. All runs/spreads are retained, including
large GPU variation. CPU/GPU intervals overlap and are not added; native readback
is a separate synchronization interval. No software-web timing claim is made.

[Evidence, ranges, source/binary identities, verifier and reproduction](../bench/results/forest-20261101/README.md).
24 focused native ASan and 32 web correctness CTests pass across initial/corrected
selections, plus the docs build; limitations are recorded in render3d.md.


## Baked poses (2026-10-31)

### OpenGL investigation

Release build of `4facf2ea0`, Windows/Ryzen 9 7900X/RTX 4080 SUPER,
NVIDIA 617.42, TIDE_HIDDEN=1. Static was compared first. Baseline reproduction:

```
bench_skinned --counts 10000 --modes static,gpu,baked --frames 100 --warmup 30 --repeat 1
```

Run OpenGL (`TIDE_BACKEND=opengl`), Vulkan (`TIDE_BACKEND=vulkan`), repeated
three times sequentially. No builds or other agent GPU runs overlapped these
measurements; other desktop activity was uncontrolled. Saved rows in
`bench/results/skinned.jsonl` have labels
`opengl-investigation-20261031-final-{opengl,vulkan}-r{1,2,3}`.
Before the fix, range of three process medians, GPU milliseconds:

| 10,000 characters | OpenGL | Vulkan | GL overhead, medians of the three runs |
|---|---:|---:|---:|
| static | 4.404-4.418 | 4.293-4.314 | 2.4% |
| gpu_clip | 7.149-7.227 | 4.664-4.674 | 53.7% |
| baked_clip | 7.053-7.086 | 4.418-4.433 | 59.3% |

Every row has 100 completed samples, one instanced mesh draw plus the clear,
and zero texture-upload bytes per measured frame. This fixture submits 18,144
indices per character, not just its 3,072 unique vertices. Temporary hardware
invocation queries give about 65.144 million VS invocations per draw on both
backends. A matched baked capture is byte-identical between APIs.

The first three alternating pairs, before diagnostic edits and not saved to
JSONL, gave GL static 4.414-4.710, gpu 7.416-7.510, baked 7.361-7.883; Vulkan
4.285-4.851, 4.668-4.673, 4.434-4.691 respectively. A separate 500-frame pair
with clock sampling gave GL 7.111/7.048 against Vulkan 4.670/4.432 for
gpu/baked, both at comparable warm clocks. The additional saved block with
labels lacking `final-` had larger variability (GL gpu 7.740-10.618, Vulkan
4.684-6.418); those observations are retained, not pooled with the final block.

The initial texture-heavy-shader diagnosis was corrected by a control keeping
all attributes live with cheap ALU and no texture reads: GPU/baked still cost
7.088/7.035 ms. Removing skinning had let the driver discard the joint/weight
attributes. The cause is the legacy GL attribute setup's separate binding per
attribute; sharing the existing buffer slots closes the gap without changing
the shaders or geometry. Details and excluded hypotheses: rendering.md,
Shared desktop OpenGL vertex bindings.

Three further rounds alternate legacy GL, shared-binding GL, then Vulkan in
one release build, same command above. Rows
`opengl-binding-20261031-{legacy,shared,vulkan}-r{1,2,3}` label the temporary
binding-only toggle honestly with `+vertex-binding-probe` in the revision.
GPU ms, ranges of the three process medians:

| Mode | GL before | GL shared bindings | Vulkan control |
|---|---:|---:|---:|
| static | 4.392-4.429 | 4.295-4.309 | 4.293-4.307 |
| gpu_clip | 7.114-7.200 | 4.623-4.645 | 4.659-4.673 |
| baked_clip | 7.053-7.117 | 4.345-4.358 | 4.425-4.430 |

Medians of run medians: gpu_clip 7.150 -> 4.645 ms (35.0% less GPU time),
baked_clip 7.054 -> 4.350 ms (38.3% less). OpenGL is now comparable to Vulkan.
All 27 rows retain 100 samples, two draws and zero texture uploads. The final
implementation configures formats at pipeline creation and binds only each
stream at drawing; the probe configured both each draw. Both use the same
shared attribute bindings. Earlier raw results remain for the investigation
history, not as evidence that an inherent OpenGL penalty remains.
The finished implementation's `opengl-binding-20261031-production` rows give
4.272/4.611/4.336 ms for static/gpu/baked. Matched OpenGL before/after captures
of all three modes (10,000 characters, 30 warmup + 5 frames, 1024x576) are
byte-identical.

`bench_skinned --modes baked` draws the fixture's 64-bone, 3,072-vertex
character through `BakedPoses` (its Move clip at 60 rows a second, looping),
each character's frame worked out on the CPU and all of them one
`Draw.Instanced`. Release, Ryzen 9 7900X / RTX 4080 SUPER, Vulkan, rows
`baked-poses-20261031` in `bench/results/skinned.jsonl` (3 repeats, medians
of 100 frames). 10,000 characters:

| Mode | View ms | GPU ms | Uploaded a frame |
|---|---|---|---|
| `gpu_clip` (hand-written resident palettes, phase on the GPU) | 2.33 | 4.97 | 0 |
| `baked_clip` | 0.39 | 5.65 to 5.81 | 0 |
| `independent_poses` (a sampled Pose each) | 10.3 to 10.5 | 7.7 to 7.85 | 41 MB |

At 1,000: view 0.04 ms against 0.23, GPU 0.57 against 0.53. The baked vert
is ~13% more GPU than the hand-written one, which derives its phase on the
GPU and has no fade, socket or heaviest-bone path; run alternately the gap
held between 11% and 17% (the GPU's clocks moved between sessions, so only
alternating runs compare). Neither the mesh (the same vertex lists gave the
same gap) nor per-vertex weight branches (removed) explain it, and reading a
bone's three float4s as one element instead of three reads changed nothing
measurable.

### Second round, the same day: as cheap as no skinning

The owner: "we need to ensure its as performant as we can make it since that
is the reason it exists". Variant verts in one build, switched by the host and
run alternately, found the cost (10,000 characters, GPU ms): the prelude's
`Skin` 5.72; a flat vert with no per-bone range check, no "is there a next
row" branch and the four bones summed directly 4.64; the same with the fade
and heaviest-bone paths kept as per-instance branches, written with
`BakedBone` methods, 4.70; that with a branch skipping zero weights 4.75 to
4.85 here (every corner of this model has four bones) and no better on the
Synty character bannerlord-duel draws (11.76 against 11.85: its tiny far
triangles are bound by rasterizing). So the per-bone check and branches,
repeated four times a corner, were the cost; struct-returning helpers and a
matrix against dot products cost nothing measurable. `SkinRows` is now that
shape, and `HeaviestBone` a real one-bone path. On OpenGL the old gap was
mostly noise (0-11%); Vulkan's was steady.

Rows `baked-poses-20261031b` (3 repeats; one round's GPU spiked for both GPU
modes alike):

| 10,000 characters | View ms | GPU ms |
|---|---|---|
| `static` (the mesh unskinned) | 0.64 | 4.28-4.29 |
| `baked_clip` | 0.37-0.39 | 4.42-4.71 |
| `gpu_clip` (hand-written) | 2.38-2.44 | 4.94-4.96 |
| `independent_poses` | 10.5 | 7.65-7.80 |

At 1,000 the baked draw is the unskinned one's 0.476 ms. Here the frame is
bound by rasterizing thousands of small characters, so skinning is close to
free; a mesh with many more vertices a character would show it again.
Baking 3,000 rows of this 64-deep chain took ~134 ms at load (`pose.Model`
walked each bone's ancestors); with `pose.Models()`, one pass a row, 19 ms
(three runs 18.97-19.15, the setup frame timed around the bake). Web performance wasn't measured: a debug browser run of 10,000 was too
slow to finish.

## 64-bit handles, before and after (2026-10-30)

What widening handles to 64 bits (notes/ecs.md, 64-bit handles) cost, in
release on the Ryzen 9 7900X (Windows 11, Clang 23): `run.ps1 -Label
handles64 -Rounds 3 -Before <cc77c23a0's binaries>`, each program from both
builds in turn, no competing work in any run (rows `handles64-before-r*` and
`handles64-after-r*` in `bench/results/versus.jsonl`, `sand.jsonl`,
`gallery.jsonl`); `bench_views 60` five rounds alternating. Medians, ms a tick
(a period for rollback, a frame for views), one thread:

| | Before | After | |
| --- | ---: | ---: | ---: |
| versus_buckets (lists of lists, 4,096) | 0.0568 | 0.0571 | +0.5% |
| versus_lookup, 16,384 keys, 1,024 changes | 1.106 | 1.103 | -0.3% |
| versus_lookup, steady | 1.120 | 1.102 | -1.6% |
| versus_rollback (100,000 movers, a list of notes) | 1.476 | 1.488 | +0.8% |
| versus_sand / life (grids, 1024²) | 0.951 / 0.416 | 0.950 / 0.417 | 0% |
| versus_wide / particles / systems | 1.194 / 0.435 / 0.0635 | 1.159 / 0.438 / 0.0638 | -3% / +0.7% / +0.5% |
| versus_churn / events | 0.338 / 0.437 | 0.329 / 0.438 | -3% / 0% |
| bench_views PitchWide / PitchSmall / QueryWide / QuerySmall / Far | 0.202 / 0.196 / 0.168 / 0.163 / 1.543 | 0.205 / 0.199 / 0.169 / 0.163 / 1.557 | +0 to +2% |
| bench_sand client update, simulate (ms a second) | 0.238, 13.5 | 0.239, 13.5 | 0% |
| bench_gallery client update, simulate, snapshot | 0.0617, 1.496, 0.623 | 0.0638, 1.530, 0.643 | +2 to +3% |

All within the runs' spread but Gallery's client, whose snapshots and ticks
copy pages of canvases' lists and whose handles are now twice as wide; its
world is 9.06 MB in memory where it was 9.05, and Sand's 75.1 KB where it was
74.9. What goes on the wire didn't change: Sand's world 11.1 KB as sent either
way and its server 168.6 KB a second before, 169.3 after; Gallery's world
4.41 MB as sent either way. Twelve threads show the same.

## Retargeted playback temporary costs (2026-10-30)

The owner's request to reduce all three animation paths keeps the retarget
solver, baker and sampling arithmetic unchanged. Retained immutable sample
plans fold unique single-key channels into their initial pose with the same
rotation normalization; duplicate writers retain their ordering. Flat scratch
sampling releases its temporary arrays. Generated code recognizes fresh
default poses and conditionals with two fresh branches, and avoids a duration
lookup for non-looping playback. Contracts are in assets-and-files.md and
language.md.

Windows/Ryzen 9 7900X, release O2, the same private UE4 Kubold idle clip and
Synty character (89 source/55 target nodes): three adjacent alternating pairs
against frozen `e7b32f297` use unchanged agent-written C/Tide harnesses. All
task builds/tests ended before timing; no CPU quiet guard or clock monitoring
was used, and other desktop activity remained uncontrolled. Each process takes
nine round means, each Tide round averaging ten frames. These are medians of
three process statistics, not pooled frame medians:

| Public Tide path | 100 calls, before / after (us per pose) | 1,000 calls, before / after (ms per batch) | Median paired reduction at 1,000 |
| --- | ---: | ---: | ---: |
| Build-time baked | 0.688900 / 0.435400 | 1.676230 / 0.868360 | 47.98% |
| Live sample and retarget | 4.552600 / 4.185800 | 7.163840 / 5.268320 | 26.46% |
| Stored runtime Bake | 0.718900 / 0.453100 | 1.699460 / 0.886390 | 47.78% |

The live path improves less with few calls sharing a view: 3.55% paired at one
and 8.49% at 100. Its source-sampling scratch falls 8,624 to 5,136 bytes per C
call; combined sampling/retargeting falls 11,200 to 7,712. The C baked-sampling
control improves 26.74%, but raw sampling, retarget-only, combined sampling,
Auto/Create and the older offline bake have small adverse paired medians with
overlapping ranges. This is not a retarget solver arithmetic speedup.

The first generated frame (map creation, Bake and first sample, after asset
loading and C controls) is 30.4332 / 29.7465 ms with overlapping ranges; no
cold-load gain is claimed. The timed work excludes drawing, skinning, IK and
gameplay. All six processes exit zero with zero harness failures; the harness
checks API success and baked/stored-bake hips sums, while separate correctness
tests cover full pose bits and ownership. Complete native/web suites pass
2,906/2,794 enabled tests with the same preexisting disabled MicroDuck test.

[Saved evidence](../bench/results/retarget-playback-20261030/README.md) includes
every final and intermediate log, the adverse raw-sampling/inlining investigation,
process ranges and paired ratios, immutable baseline/candidate identities, the
exact measured production diff and the asset-free harness. Licensed inputs,
packs and generated asset data stay private. Baseline generated C/library
identities were not preserved and are not claimed. No web timing, full-game
FPS or universal animation speedup follows from this workload.


## Pose.Sample, indexing and Model a call at a time (2026-10-30)

bannerlord-duel found sampling a clip into a pose its biggest per-fighter
cost: 12 µs a `Sampled(clip, t)` (`mut var pose = dummy.defaultPose;
pose.Sample(clip, t); return pose;`) on its Synty character, an FBX clip on
the character's rig by name. Release, this machine, µs a call; before is `dev`
19dd3fe23. The machine was busy during the final runs (the first quiet run of
the same before binary measured 7.4 µs where these show 8.7-10.2), so ranges
are of three alternating runs:

| Work | Before | After |
|---|---|---|
| Synty (55 nodes), FBX idle (54 nodes, 156 bound channels of 107 keys): rest + `sample_into` from C | 8.7-10.2 | 1.36-1.45 |
| The same, `Sampled()` 1,000 times in a view, with a `pose[bone]` read | 11.5-11.9 | 2.46-2.58 |
| `bench_pose`: `Pose.Sample` (rest + separate clip, 192 channels of 61 keys) | 11.8-12.9 | 1.39-1.62 |
| `bench_pose`: `Animation.Sample` on the clip's own skeleton | 8.2-9.1 | 1.44-1.51 |
| `bench_pose`: `Sampled()` 1,000 times in a view | 16.3-16.7 | 2.92-3.08 |
| `bench_pose`: owned copies of the bytes, planned each call | 12.2-13.9 | 11.9-12.3 |

Every pose's bits are unchanged (the Synty run hashes 20,000 poses, from
before the clip to past it, `35d1816faa96b86d` both sides). The Synty case was
measured with a scratch game outside the repo over the duel's own FBX files,
which aren't the engine's to commit; `bench_pose` stands in for it.

Where a call's time went before, on a quiet run of the Synty case: opening and
checking both node tables 0.5 µs; checking every key time and value of the
clip's 157 channels 2.8 (an ordinary packed `Animation` has no load-time
proof); binding by name (two name tables, parent chains) 1.6; rest and source
defaults 0.25; sampling 2.3. Now the first three are done once (kept sample
plans: notes/assets-and-files.md), and sampling lost the per-channel `memset`
and `memcpy` calls that variable-width key decoding compiled to, a division
per channel (channels with the same key times share one search and one `t`:
the FBX clip's 156 channels have 6 time tracks) and some of the latency of
normalizing each rotation twice (values first, then the normalizing in a
loop of its own). What's left of a separate-clip call: about 0.17 µs of
opening, the plan's lookup and the pose's copy; 0.12 for six searches;
0.4 for 104 translations and scales; 0.5 for 52 rotations.

Left for the view's `Sampled()`, outside `Pose.Sample`:

- The view makes three 2.2 KB pose lists a call (the rest, the `mut var`
  copy of it and the returned copy), so 1,000 calls grow the scratch area by
  about 6.6 MB. When the view's scratch is let go, every piece but the first
  slot's is freed but one spare (engine/src/text.c), so the next frame's
  pages are new: rest + copy + sample + copy measures 1.45 µs a call with a
  scratch reset each call and 2.9 without. A view sampling a few poses for
  each entity, reset per entity, doesn't see this; 1,000 in one run does.
  Copying a fresh value (`mut var pose = model.defaultPose`) and returning a
  local could also skip their copies in generated code. Neither is changed.
- `pose[dummy.skeleton.bones.hips]` looks the bone up by name every time
  (`tide_skin_bone_member`); that's now kept too (below), 32 ns a use.

### Pose indexing and Model, the same day

bannerlord-duel again, 1,000 calls a frame each on the Synty character:
`pose.Model(head)` 1.5-2 µs, its `TurnBone` (one `Model`, a few quaternion
operations) 2 µs, copying 40 bones with `pose[bone] = other[bone]` 5.9 µs.
Each `pose[bone]`, get or set, and each `Model` checks the bone belongs to
the pose's model (`tide_skin_pose_has`: `tide_skinned_fingerprint` and
`tide_skinned_bone_count`), each of which opened and parsed the model's
header again; a rig member (`bones.head`) also searched every name of the
model (`tide_skinned_find_bone`, the whole table, to refuse duplicates);
and `Model` checked every node and made all 55 model matrices to return one.
Now a thread keeps each keyed model's facts and the names it was asked for
(notes/assets-and-files.md, Kept sample plans and model facts), and `Model` multiplies only
the bone's ancestors.

Release, quiet, µs a call, three alternating runs (ranges overlap to the
last digit unless shown); before is `v0.6.0-nightly.1`'s `skinned.c`:

| Work | Before | After |
|---|---|---|
| Synty: `rest.Model(bones.head)` (6 deep, Bone by name) | 1.28-1.29 | 0.18-0.19 |
| Synty: `rest.Model(head)`, the Bone in a local | 0.99-1.00 | 0.16 |
| Synty: `rest[bones.head]` read | 0.32 | 0.03 |
| Synty: `rest[head]` read, the Bone in a local | 0.035 | 0.009 |
| Synty: `copy[bones.head] = rest[bones.hips]` | 0.64 | 0.06 |
| Synty: `Sampled()` and a `pose[bones.hips]` read | 10.3-10.4 | 1.89-1.91 |
| `bench_pose`: 40 bones `copy[bone] = rest[bone]` (`TryGetAt`) | 3.82-4.06 | 0.84-0.87 |
| `bench_pose`: `rest.Model(bones.middle)`, 33 deep | 1.60-1.97 | 0.59-0.62 |
| `bench_pose`: `Pose.Sample` (rest + separate clip) | 10.4-10.8 | 1.31-1.32 |
| `bench_pose`: `Sampled()` in a view | 14.1-14.2 | 2.61-2.63 |

Every checksum is the same before and after. What's left of a read through
a held Bone (9 ns) is the two identity checks, each a thread-local lookup;
`Model` 6 deep is seven TRS matrices and six 4×4 products.

## Views over wide components (2026-10-30)

`bench_views` (`bench/views/`, `bench_views [frames]`) times each view of a
frame blended halfway between two ticks, 20,000 entities: a per-entity view
and a view's query reading one field of a 75-lane component (`Wide`) and of a
small one, and `Far`, which hands a helper a local singleton's lists to read
while it adds to another's (bannerlord-duel's far crowd: 25,905 matrices and
three lists of 471). Release, this machine, quiet, ms a frame:

| View | Before | After |
|---|---|---|
| PitchWide (per entity, wide) | 1.84-1.91 | 0.20 |
| PitchSmall (per entity, small) | 0.24-0.25 | 0.20 |
| QueryWide (query rows, wide) | 1.63-1.67 | 0.17 |
| QuerySmall (query rows, small) | 0.23-0.25 | 0.16 |
| Far (helper handed lists) | 609-625 | 1.55 |

Before is the same harness with `dev` 5245298d6's tidec. What changed and why:
notes/ecs.md, Views copy and blend only the lanes they read.

## Bound Render3D correctness-smoke pixel work (2026-10-29)

Nightly run `40960903022` reached the Linux WebGL browser's 120-second guard
in `bench_render3d`, without a page result or shader diagnostic. Its previous
run `40952236439`, already containing the shadow and height changes, passed in
63.39 seconds. The quick workload overrides shadow resolution to 32 and selects
zero cascades, so the new default 2048 cells/four cascades do not increase it.
These hosted observations do not establish the cause of the individual stall.

Quick mode had reduced geometry and frames while still shading 1920x1080.
It now uses 640x360, retaining the 16:9 camera and scaling all nine sample
coordinates to the output. All four light cases, both submission paths,
warmup/checked frames, full native pixel equality, expanded-command equality,
match hashes and per-frame draw/vertex/upload checks remain. Color pixel work
is one ninth; shader, shadow cells and browser deadlines are unchanged.
Measurement mode stays at 1920x1080, including its capture and JSON dimensions.
Historical sources, measurement artifacts and paired-run source gates stay intact.

Scoped builds pass with Clang 23.1.2 and Node 24.22.1. Both native Windows ASan
Vulkan/OpenGL quick CTests pass with Vulkan validation enabled, as do WebGL and
WebGPU. The local WebGL check takes 34.08 seconds before and 5.74 after; WebGPU
takes 5.05 after. These are smoke durations, not renderer performance results.
A bounded non-quick ASan run covers all four cases/both paths at 1920x1080,
verifies eight JSON rows and a full-size capture, and retains exact command and
pixel equality; its instrumented timing fields are not performance evidence.
Other OS/browser combinations await ordinary push-triggered CI validation.

## Render3D keeps its fixed shadow workload (2026-10-29)

`bench/render3d/game.tide` explicitly selects `shadowCascades = 0` as Render3D
adopts camera-fitted cascades by default. The harness keeps its fixed
orthographic color camera, directional shadow volume and one/six/eight-view
cases, rather than changing the amount of shadow geometry submitted with the
package default. It still uses the current production shaders. Frozen sources
and measurements in `bench/results/` remain unchanged; no new timing or
cross-version pixel-equivalence result is claimed. Native Vulkan/OpenGL and web
WebGL/WebGPU benchmark quick checks pass (two CTests per configuration). The
historical paired runner's exact source gate remains unchanged and rejects the
new source line; it is not evidence for comparing these shader versions.

## Churn's costs, and a fill rule that lost (2026-10-29)

A profile of `versus_churn` (2,000 bullets a tick, ~200k alive, one thread)
splits Tide's time roughly: the Fly row loop and its runs about a third,
entity-table location writes and lookups about a sixth, hole settling and
table bookkeeping about a sixth, and the spawn path itself (queue push, row
writes, entity creation) about a tenth. Batching spawns as events are batched
would save at most that tenth, so it wasn't built. Tide's churn tick is
0.33-0.40 ms against hand-written C's 0.20; Bevy's measured 0.25-0.58 across the
day's batches.

Rejected, reverted: filling arrivals into holes of chunks a system wrote this
tick (deterministic: flagged as a system begins a chunk's lanes, cleared at
settle) before the last chunk. Five alternating rounds against `dev` at
c3cee6b49: churn +8.8%/+8.9% on 1/4 threads, +23.9% with a kept snapshot;
`versus_sleep` with a moving tag +3.3%/+1.7%/+5.5% at 10/100/1,000 toggles.
Spawns scattered across chunks cost more in random writes than the row moves
they saved, and this tick's destroys still leave the Fly loop fragmented.

## The day's changes against Bevy and this morning (2026-10-29)

After tags became moving by default (notes/ecs.md, Tags move entities by
default), with holes and lane writes: the Bevy runner against SparseSet Bevy,
three rounds (`bench/results/bevy-now-20261029/sparseset`). Tide with a moving
tag, 1M entities, one thread: 1.186/1.054/0.405/0.0587/0.0293/0.0058 ms at
1/10/50/90/95/99% filtered, against SparseSet Bevy's 2.942/2.672/2.328/0.510/
0.207/0.0472. Two retries of the table-storage batch were stopped by other
sessions' builds (the runner refuses contended processes), so table Bevy's
figures are the afternoon's (`bevy-holes-20261029/table`), whose Bevy binary is
unchanged: Tide leads it 2.74x at 50% and 3.47x at 99% on one thread, 1.28x at
50% on four (both at the memory-bandwidth wall). Particles and wide lead 1.8-3.4x.
Churn trails this batch's Bevy 0.89x/0.74x (Tide 0.352/0.338 ms); Bevy's churn
measured 0.25-0.58 ms across the day's batches, Tide's 0.33-0.40.

This morning's `dev` (2bee50f69 binaries, sparse tags) against now, three
alternating rounds without the quiet guard (`client-morning-vs-now.txt`):
the sleep client with the default tag -97%/-88%/-81%/-59%/-27% at
0/10/30/100/300 toggles a tick and +17% at 1,000; with `[Sparse]` -21% to -34%
throughout; wide client -32%, churn client -15%, rollback -3%, particles client
-1%, churn on a server +6%.

## Lanes a system can't write (2026-10-29)

Against `dev` at 1b2deaf8c (holes), five alternating rounds, release (notes/ecs.md,
Lanes a system can't write). With a kept snapshot each tick (a client):
`[Lasting]` wide at 1M/50% frozen -39.9% on one thread (2.40 to 1.38 ms) and
-35.9% on four; dense wide 1M -28.3% / -9.0%; `versus_sleep` sparse tag
-36.8%/-33.2%/-29.6% at 0/10/100 toggles and moving tag -34.5%/-15.5%/-5.4%;
churn -7.0%, particles -3.9%, rollback -2.3%. Without snapshots the in-place
loops are unchanged code and measured -6.4% to +4.5% with overlapping ranges.
Thread scaling for those loops is bound by memory bandwidth (hand-written C and
Bevy's table storage stop at the same wall), not by task splitting. Raw rows:
`bench/results/lane-writes-20261029/paired-runs.txt`. The Bevy comparison
before this change, with charts' data: `bench/results/bevy-holes-20261029/`.

## Holes under a client's rollback (2026-10-29)

Rows entities leave stay as holes (notes/ecs.md, Holes). Against `dev` before
it, five alternating rounds, release, one thread, `versus_sleep` with 100k
bodies 90% asleep and balanced toggles (ms per 12-tick client period): a
`[Lasting]` tag goes 1.119 to 0.557 at 10 toggles a tick (-49.7%), 2.866 to
0.959 at 30 (-66.4%), 5.762 to 2.163 at 100 (-62.5%), 8.517 to 4.133 at 300
(-51.2%), 10.816 to 8.306 at 1,000 (-23.4%). A sparse tag takes 3.90-6.50 there
and is unchanged. Moving now beats sparse up to roughly 500 toggles a tick per
100k bodies, where it was about 30; at 1M bodies a sparse tag costs 64 ms a
period against a moving one's 3.7-11. Particles, wide, filtered wide and
rollback are within 2.5%. Churn without snapshots is +1% to +13% across
batches (fragmented loops until settling, about 5% of samples in
`tide_table_run`), with a kept snapshot -6% to -10%. Rejected policies and every
row: `bench/results/table-holes-20261029/README.md`.

## Moving tags under a client's rollback (2026-10-29)

The owner asked whether toggled tags should move entities by default (as
`[Lasting]` does) and what that costs a whole client, not just the ECS loop.

Archetype check: a local tidec with the flipped default compiled all 420 source
lists (engine games, samples, benchmarks, tests and `tide-prototypes` via
`TIDE_EXTERNAL_DIRS`). Only Foldline changes: `Glimpse`, `LastWitness` and
`WellFall` are added to entities read from variables, so with Box3D it passes
1,024 archetypes and fails to compile. Every other game keeps its archetypes;
only compiler fixtures change.

`versus_sleep` / `versus_sleep_lasting` (Tide only, `bench/versus/sleep`) run a
predicting client's period like `versus_rollback`: 12 ticks each kept in a ring
of 16 and hashed, with a rollback of 8. Bodies of 12 floats are asleep or awake,
and `--toggles` bodies, picked by hash, wake or fall asleep each tick. Single
quick runs, release, one thread, 100k bodies with 90% asleep, ms a period:
sparse/moving 6.68/0.45 with no toggles, 7.39/3.77 at 10, 7.84/7.45 at 30,
9.10/13.19 at 100. Break-even is about 0.03-0.05% of entities toggling a tick at
10k, 100k and 1M bodies and 50/90/99% asleep. Sparse is slow even without
toggles, because scattered awake rows change nearly every page, which each
snapshot then copies and each hash rereads.

Each move costs about 15-25 us a tick under snapshots: filling the hole and
appending to the destination's last chunk both copy a page per column (about
13 cold 8 KiB pages), and the kept snapshots hold those copies, pushing the
working set out of cache. A wakes-only variant (holes in the cold sleeping
table) costs about 0.3 ms a period per move per tick; profiles show page
copies, cache misses in the awake loop and rehashing. Rejected experiments,
both reverted: 512/256-row chunks halve move cost but slow dense ticks up to
2x; hashing 1 KiB blocks of a page with cached block hashes (only the written
row's block rehashed) measured +13%/-6%/+1% for moving at 0/10/100 toggles and
+7%/+6% for sparse in five alternating rounds, so rehashing isn't the
bottleneck. The default stays sparse; `[Lasting]` remains opt-in.

## `[Lasting]` tags against Bevy (2026-10-29)

The owner chose to keep toggled tags sparse by default and let a tag opt out
with `[Lasting]`: its Add and Remove move the entity between archetypes (spec,
Lasting tags; ecs.md). `versus_wide_lasting` builds `wide.tide` with `LASTING`:
Frozen becomes `[Lasting]`, and a `Thaw` system that never runs during timing
makes it removable. `main.c` reads both crate archetypes under `WIDE_LASTING`.

Windows/Ryzen 9 7900X, release O2, Rust 1.95.0/Bevy 0.20.0. Each batch has 3
alternating before (`[Sparse]`)/`[Lasting]`/Bevy rounds, 200 warmup/400 measured
ticks and 81 processes. One batch uses ordinary Bevy (SparseSet Frozen), the other
Bevy with Frozen in table storage. Before/`[Lasting]` medians at 1M serial:
50% frozen 2.316/0.457 ms, 90% 1.307/0.060, 95% 1.036/0.030, 99% 0.097/0.0058.
`[Lasting]` leads Bevy table storage in every case: 3.47-3.78x at 90-99% frozen,
2.66x at 50% serial, 1.13x at 50% with four threads. It leads SparseSet Bevy 5.6-11.3x
at 90-99%. With four threads, 50% frozen doesn't scale (0.475 against 0.457 serial),
and that wasn't investigated. Toggle cost (row copies) and archetype growth are
unmeasured because `Thaw` never runs. All digests match, and the e2e and quick
tests pass on native and WASI. Tables, staging and limits:
`bench/results/bevy-lasting-20261029/README.md`.

## Packed storage abandoned and cleaned up (2026-10-29)

The owner abandoned this route after the integrated transient pack/restore
experiment passed correctness checks but lost every full-cost comparison.
At 1M/95% frozen, ordinary/transient tick+hash medians were 6.08790/128.29755 ms;
with a retained snapshot, 8.79705/149.76765 ms. All six cases lost, with median
paired ratios of 16.51x--40.74x, and every paired tick hash matched.

Native/WASI runtime and compiler checks passed. The real Entities replay
performed 348 partitions across 360 ticks with matching commands, IDs,
snapshots, serialization and view payloads. Docs/sample/prototype builds and
bounded native starts passed; the six simulation test targets selected no
partitions, so those were fallback compatibility checks only.

The earlier resident probe and transient implementation, harnesses and archived
sources were removed from the tracked tree. Dedicated builds were quarantined
locally under ignored `build/_cleanup/`; staged docs pages were restored from
the ordinary build and the editor's game manifest regenerated. The proposal
is closed; no further packed-storage integration is planned. Source, raw
measurements and limitations remain in Git history at commit 57df9c937. The
results reject full-copy transient conversion, not every possible resident
layout, and establish no new Bevy comparison. Shipping compiler/runtime code,
hash pins and the existing successful ECS optimizations are unchanged.

## Aggressive wide storage experiments (2026-10-29)

The owner's request to push beyond loop changes adds isolated, handwritten
canonical-layout prototypes using Tide's scheduler: contiguous component records,
four-row field blocks, packed active field arrays, packed arrays with six-field
write-back, and repacking from the original-order mirror every tick. They retain
all frozen values and use logical ID maps. No production/compiler/runtime/game
source, canonical format, language behavior or expected hash changes.

On Windows/Ryzen 9 7900X with unchanged strict O2 floats, 1M rows/95% frozen/
one thread, packed active arrays take 0.02870 ms versus current Tide 0.86350
and ordinary Bevy SparseSet 0.24170. Six-field write-back costs 0.44450 ms;
repack/update/write-back costs 1.88855. AoS roughly reaches ordinary Bevy on
sparse updates but regresses dense throughput; AoSoA4 is adverse. A stronger
Bevy build changes only Frozen to default Table storage, partitioning both
sides: paired Bevy/prototype ratios are 3.52x at 95%, 3.67x at 99%, and 4.02x
at 99% with four offered threads. This is a workload-specific storage path
against full Bevy queries, not a shipping Tide win or a Bevy throughput ceiling.

Packed storage uses about 48 MB of data and 12 MB of index arrays. A separate
diagnostic's update-plus-1,000-membership-toggles takes 0.043892 ms, and 10,000
toggles 0.196777; these are medians of process means with changing active work,
not isolated mutation costs or paired Bevy results. A retained previous-state
comparison at 95% takes prototype 1.65640 ms versus Tide 4.12580; the prototype
deep-copies its data and has static membership, not a general COW/rollback path.

There are 135 valid measured/diagnostic processes, three alternating rounds,
200 warmup/400 measured ticks in the paired comparisons. Six initial snapshot
attempts launched the wrong executable due to a one-element PowerShell array
being unwrapped; all are retained and excluded, with the corrected runner and
batch preserved. Native/WASI agree in 240 collected layout checks, and each
passes 3,742,200 exact field comparisons under membership changes by stable ID.
The prototype groups selected rows into fewer tasks and lacks general table/COW,
generational lifetime, arbitrary query/event order, multiple filters, dynamic
snapshot restore, hash/pack and reload integration. No whole-engine improvement
or automatic production layout decision follows. Sources, all adverse controls,
stronger Bevy comparator, raw output, identities and audit:
`bench/results/bevy-layout-20261029/README.md`.

## Sparse wide locality probes (2026-10-29)

Five manually edited generated-C kernels test field traversal and explicit SIMD
against d65b66ed4 without changing canonical storage, compiler/runtime/game
sources or hash pins. Three axis passes, tiled at 16/64 selected rows or a whole
chunk, do not establish a win. At 95% frozen the tiled forms regress 6.93%/7.37%
and four gathered rows with SIMD regress 5.47% in median adjacent paired time.
Four contiguous physical rows with masked preservation of frozen neighbors
regress 23.02% at 95% frozen, 37.42% at 99%, and 22.18% at 99% with four threads.
No candidate is promoted; Bevy remains faster on these sparse workloads.

Windows/Ryzen 9 7900X, unchanged O2 and deterministic float flags: six batches
(including unchanged relink control), three alternating before/probe/Bevy rounds,
200 warmup/400 measured ticks, 144 successful processes. The unchanged relink
control moves by about 1-2%; dense/90%-frozen/identical-particle controls also
vary, including -8.18% at 90% despite retaining the original row path. These
observations do not establish an isolated storage/cache-miss cause. An earlier
nine-process control attempt interrupted by external build/test work is kept
separately and excluded; completed batches have no detected contention.

All timed logical digests agree. Native and ordinary WASM SIMD each pass 179,200
exact twelve-lane byte comparisons against the original helper across five
variants, 14 sizes, 32 patterns, four selected-index pieces and 20 ticks. This
covers frozen neighbors, tails, piece boundaries and signed zeros, not general
compiler transformation correctness or snapshot/changing-membership performance.
Timing excludes setup/digest, per-tick hashes, snapshots, networking and rendering.
Sources, commands, identities, adverse results, controls, validation and raw rows:
`bench/results/bevy-locality-20261029/README.md`. No production change, full suite
or manual CI dispatch accompanies these experimental records.

## Smaller cached sparse tasks (2026-10-29)

A bounded compiler-private wrapper shortcuts whole, rare cached chunks whose
changed pages are all private. It validates the original exact cache key and
checks every changed lane before invalidating any page hash, then calls the
unchanged cached row helper without begin/end bookkeeping. Readonly pages may
remain shared. The original task is a non-inlined fallback for shared pages,
pieces, dense/stale caches and unsupported archetypes. Eligibility is restricted
to the existing 32-128 accessed-byte range; no math, ordering, scheduling,
component/world/cache layout, runtime API or packed byte changes. Contracts:
language.md, Whole cached-chunk task shortcut.

Windows/Ryzen 9 7900X, Clang 23.1.2, Rust 1.95.0/Bevy ECS 0.20.0, unchanged
O2 flags/game sources/Bevy executable: five alternating adjacent triples against
frozen `c30a131da`, 16 cases, 240 successful processes, 200 warmup/400 measured
ticks each. Source SHA-256 codegen.c is
`23ef9022a97ceaddb9294dd4af4ad5090d21a84dba13d8b38a70d01241eca645`;
rows_cache_codegen.inc remains unchanged. At 99% frozen, before/current/Bevy
median tick costs are 0.11190/0.09770/0.04730 ms serial and
0.04540/0.04090/0.03220 ms with four offered threads. Paired Tide time falls
12.69%/10.74%; 95%-frozen serial falls 4.79%. Bevy still leads those cases.

Eight control paired medians are adverse, including 90% frozen at +5.33%.
A separate five-round/15-process density check is adverse at +10.16%, with
overlapping ranges and substantial unchanged C-reference variation. The old
slow task's machine body is unchanged; attribution remains unresolved. This
does not establish a universal speedup. The 90-process prototype/control report
retains six variants, including noisy/adverse results; division specialization
and loop versioning were not promoted. No batch is pooled or C-normalized.

Eighteen scoped CTests pass per platform on native/WASI, 78 cross-engine checks
pass including 95%/99% frozen, and 75 complete native raw packs/world hashes
match the baseline byte for byte. Expanded fixtures cover multiple archetypes,
tails, mixed references across changed components, shared readonly pages,
stale/empty cache entries, scratch arguments, snapshots and original split paths.
The final 23:57:51-00:02:51 UTC batch has no quiet reset or contention event.
Timings exclude setup, final digest, per-tick hashing, retained snapshots,
rollback, networking and rendering. Full evidence, ranges, adverse controls,
source/binary identities, validation logs and reproduction:
`bench/results/bevy-next-20261028-final/README.md`. Hosted validation remains
the ordinary push-to-dev run; no extra CI dispatch was made.

## Retained sparse selection (2026-10-28)

The follow-up retains derived selection plans per world, keyed by exact
archetype/chunk/filter shape, row count and retained presence-page identities.
Holding the pages makes membership writes detach through COW; stale plans
cannot validate by pointer reuse or a system ordinal alone. Plans are prepared
serially before worker dispatch and read immutably during execution. Matching
indices are reused when `pass < ceil(rows / 16)`; cached whole-chunk counts
also avoid repeated scans at other densities. Existing alias/scene/ownership
fallbacks remain. Native hints warm four selected rows and look four ahead
only below `ceil(rows / 64)` matches, for 32-128 bytes of accessed component
lanes with a changed component; WASM omits hints. No new runtime API is required;
math, component layouts, entity IDs, deferred order and scheduling contracts
remain unchanged.

The private cache pointer adds eight zeroed bytes to the native wide world's
raw packed header (160 to 168), so raw packs are not unchanged byte for byte.
Cache ownership is separate across worlds and excluded from logical state,
hashes and delta values. Unpack discards received cache pointers before failure
cleanup. Seventy-five final baseline/current native comparisons match world
hashes and normalized raw packs after removing that added zero header slot.
Snapshot, membership and reload-key correctness does not establish cold cache
construction, changing-membership or snapshot/reload performance.

Windows/Ryzen 9 7900X, Clang 23.1.2, Rust 1.95.0/Bevy ECS 0.20.0, unchanged O2
flags, game sources and Bevy executable: five adjacent alternating
before/current/Bevy rounds, frozen baseline `66b8ddb8f`, 16 cases and 240
successful processes with 200 warmup/400 measured ticks. This is 96,000 measured
ECS ticks, 48,000 ECS warmup ticks and 64,000 additional measured C-reference
ticks. Measured source SHA-256s are codegen.c
`0342cfe8fafde011bf038d492c4705e91f934b8548f2dedefd5dd4f52f295e30`
and rows_cache_codegen.inc
`485acd89238f99fd406e1fe0bcc9674b4903ab3dc00825a4f45e5fb5a8db8a7d`.
All final logical digests agree across implementations, rounds and thread budgets.

At 99% frozen, before/current/Bevy median-of-process-medians is
0.27005/0.11000/0.04865 ms serial and 0.08660/0.04525/0.03760 with four offered
execution threads. Median paired Tide time reductions are 58.33%/45.35%.
At 95% frozen, serial costs are 1.47770/1.14145/0.24145 ms, a 21.74% paired
reduction; at 90% they are 1.52940/1.39450/0.91955, a 10.09% reduction.
The 1%/10%-frozen serial observations improve by 5.62%/7.38% paired. Bevy still
leads the selective cases. Four-thread particle and churn controls are adverse
at +2.20%/+3.12%, with overlapping ranges. These mixed results establish no
universal speedup or improvement at every density.

Sixteen scratch variants (seven initial, nine with cached selection; 144
processes) retain their generated sources, patches and adverse observations;
none beats Bevy, and staging was rejected. The separate 27-process cache-only,
27-process broad-prefetch and 27-process guarded-prefetch probes remain intact.
Broad hints regressed 95%-frozen work, motivating the narrower hint guard.
Their individual READMEs retain quiet resets and measurement limits; batches
are not pooled. The final 23:11:56-23:18:01 UTC batch records no quiet reset or
contention under the shared mutex, 15-second quiet guard and 250 ms polling.
Desktop activity, placement, clocks and temperature remain uncontrolled.

Thirty-three unique scoped optimized CTests pass per platform on native and
WASI; all 18 affected checks pass again after the hint guard. Sixty-six final
cross-engine checks pass. Independent fixtures cover row/math order, dynamic
membership, copies/COW, packed restore, hostile raw headers, retained-page
ownership and exact private cache keys. A same-layout filter reversal is tested
through private helpers; an actual DLL filter-changing reload was not run.
The standard migration test passes. The analyzer verifies complete triples,
options, executable identities, Bevy samples/statistics and raw stdout hashes.
Raw evidence, normalized-pack proof, retained probes, ranges and reproduction:
`bench/results/bevy-cache-20261028-final/README.md`. Timings exclude setup,
final digest, per-tick hashing, retained snapshots, rollback, networking and
rendering. No full suites, browser/GPU, Bevy web, other OS/mobile/sanitizers or
extra CI dispatch were run.

## Rare sparse traversal (2026-10-28)

The selective-query follow-up adds an in-place sparse-only loop when the
existing pass count is below one match per sixteen rows. Bounded 16-byte
presence comparisons form matching bits, consumed in ascending row order;
short tails read only actual rows. SSE2 and ordinary WASM SIMD extract the
bits directly, with scalar lane extraction elsewhere. The count scan remains;
COW/apart, scene, Owner, C and World-alias fallbacks retain their existing
paths. No runtime API, world layout, math, deferred order or scheduling changes.
Contracts and independent fixture: language.md, Rare sparse row masks.

Windows/Ryzen 9 7900X, Clang 23.1.2, Rust 1.95.0/Bevy ECS 0.20.0, unchanged
O2 flags/game sources/Bevy executable: frozen baseline `a2564c773` against
compiler source SHA-256
`fcfc03c95da80f321c3e872d983b450b32889d60a8210a22c07040fdb81e4a03`.
Five alternating adjacent before/current/Bevy rounds cover 16 cases and 240
successful processes, each with 200 warmup/400 measured ticks: 96,000 measured
ECS ticks, 48,000 ECS warmup ticks and 64,000 additional measured C-reference
ticks. All logical digests agree across implementations, rounds and thread
budgets. Timings still exclude setup, final digest, per-tick hashing, retained
snapshots, rollback, networking and rendering.

For 1M rows with 99% frozen, before/current/Bevy median-of-process-medians is
0.46430/0.27090/0.04880 ms serial and 0.12660/0.08510/0.03450 ms with four
offered execution threads. Median paired Tide time reductions are 39.50% and
33.16%; current process medians span 0.26440-0.29630 and 0.08220-0.08690 ms.
At 95% frozen, serial times are 1.46480/1.41225/0.22585 ms, a 4.80% paired
reduction. Bevy remains faster in these selective cases. The 90%-frozen
ordinary-loop control is adverse at +2.77% paired, with overlapping ranges;
this does not establish improvement at every density.

The retained 18-process probe used a broader quarter-density mask guard and
regressed at 90% frozen by 4.22% paired, motivating the narrower threshold.
Sampling includes C-reference work and perturbs timing; it identifies remaining
row arithmetic and task preparation/counting without establishing cache-miss,
bandwidth or storage-layout causes. The shared mutex, 15-second quiet guard and
250 ms polling detect no competing work or quiet reset in the final batch.
Desktop activity, placement, clocks and temperature remain uncontrolled.

All 18 affected optimized CTests per platform pass on native and WASI. Initially
17 passed on each; the stale four-variant parameter assertion was updated to
check all six variants, then only that check reran. Sixty-six cross-engine
checks pass. The new independent sparse-mask fixture covers intersecting
presence columns, short allocations/tails, row order, deferred changes,
serial/pieced execution, snapshots and packed restore. A standalone native
kernel checks all 65,536 presence patterns; ARM coverage is assembly-only,
not execution. Raw evidence, probe, ranges, diagnostics and reproduction:
`bench/results/bevy-selective-20261028/README.md`. No full suites, browser/GPU,
other OS/mobile/sanitizers or extra CI dispatch were run.

## Sparse filtering and churn optimization (2026-10-28)

Following the owner's request to optimize the Bevy comparison's weak areas,
profiles attribute most wide work to mixed sparse-row traversal and over half
of Tide churn work to its scalar update/destroy loop. The compiler now selects
matching indices in bounded 128-row blocks for eligible in-place filtered rows,
only when the existing pass count says at least a quarter pass and a quarter
skip. Other densities retain their ordinary loop. Strictly proven numeric
update/final-self-destroy bodies use SIMD-friendly updates/predicates followed
by ordered destroy recording from 128 stack flags. Plain destroy reuses its
already-checked location. No runtime entry point, world layout, math, entity ID,
deferred order or scheduling rule changes. Contracts: language.md, Mixed sparse
row selection; ecs.md, Pure row updates before conditional destruction.

Windows/Ryzen 9 7900X, Clang 23.1.2, Rust 1.95.0/Bevy ECS 0.20.0, unchanged O2
flags/game sources/Bevy executable: five adjacent alternating before/current/Bevy
triples, frozen baseline aac950038, 200 warmup/400 measured ticks, 210 successful
processes. Half-frozen 1M rows take before/current/Bevy 4.01150/2.29915/2.66665 ms
serial and 1.17425/0.77645/1.43990 with four offered execution threads. Median
paired Tide tick-time reductions are 42.37%/33.14%. Churn at 2,000 bullets/tick
takes 0.57090/0.40030/0.53390 and 0.54610/0.42030/0.62120 ms, reductions
27.22%/21.51%. All logical digests agree across implementations, rounds and
thread budgets. CPU-only tick scope still excludes hashing, retained snapshots,
rollback, networking and rendering.

An always-compact intermediate improves half-frozen traversal but regresses
biased masks; its 150-process batch, preliminary pairs and density diagnostics
remain intact. The final 1/10/90/99%-frozen serial sweep retains ordinary loops
and has paired time changes -0.07%/+0.85%/-3.67%/+10.76%. The last remains adverse
with overlapping ranges, and Bevy is about ten times faster there. Ordinary
filtered-loop instruction text matches the frozen baseline after debug/label
normalization; whole-program placement/runtime costs remain uncontrolled.
Unchanged controls also vary (serial 1M particles +7.30% paired). This is no
universal no-regression or whole-engine speed claim.

Thirty scoped native/WASI optimized CTests pass during implementation, including
two new independent row/order/math/slot-generation/COW/pack fixtures; all 18
affected checks per platform pass again after the density guard. Sixty-six
cross-engine checks pass; the final analyzer verifies raw hashes, exact options,
binary identities, Bevy samples and complete triples. The shared mutex,
15-second quiet guard and 250 ms polling detect no competing work or quiet
reset. Desktop activity, placement, clocks and temperature remain uncontrolled.
Raw evidence, ranges, adverse attempts and reproduction:
`bench/results/bevy-optimized-20261028-final/README.md`. No full suites,
browser/GPU, other OS/mobile/sanitizers or extra CI dispatch were run.

## Bevy ECS comparison (2026-10-28)

The owner's request to compare Tide with Bevy adds the opt-in `bench/bevy`
Rust comparator, pinned to Bevy ECS 0.20.0 and Cargo.lock. It ports the existing
particles, wide-component, sparse Frozen filtering and bullet-churn workloads
without changing game/compiler/runtime behavior. The versus harness gains
`--json` to print its existing result format without appending to the ledger.
Setup, final digest, snapshots, per-tick hashes, networking and rendering are
outside the scheduled tick timing. Normal Bevy change detection remains enabled;
its contiguous-query/bypass alternatives and whole-engine equivalence are not
claimed. The README pins APIs, arithmetic, deferred changes and thread budgets.

Windows 11 / Ryzen 9 7900X, Clang 23.1.2 and Rust 1.95.0 (LLVM 22.1.2), both O2,
baseline x86-64 and no FMA/fast math: five alternating process rounds with 200
warmup/400 measured ticks preserve 100 successful processes. At 1M particles,
Tide/Bevy median-of-process-medians is 0.47430/1.16390 ms on one thread and
0.12935/0.43320 with a four-thread execution budget; median paired Bevy/Tide
ratios are 2.448/3.349. At 1M twelve-float components the corresponding costs
are 1.35745/2.48685 and 0.63360/1.20025 ms. With 499,674 sparse Frozen tags,
serial Tide is slower (4.00665/2.46325 ms), while four-thread costs are
1.08240/1.26125. Spawning 2,000 bullets/tick, with about 199k live, favors Bevy:
0.46690/0.35955 ms serial and 0.45600/0.39410 with four offered execution
threads. No optimization or causal profile follows from this scoped comparison.

Every timed pair and all thread budgets agree on logical-state digests. Five
native and five WASI release CTests pass; 66 independent Bevy checks also match
native Tide/C and WASI Tide/C across early/steady ticks and empty/full filters.
The offline analyzer checks complete alternating pairs, options, successful exits,
raw stdout hashes, invariant digests and contention. The shared mutex, explicit
15-second initial quiet guard and 250 ms inventory polling detect no reset or
competing work; desktop activity, placement, clocks and temperature are uncontrolled.
Raw rows, ranges, paired ratios, identities, limitations and reproduction are in
`bench/results/bevy-20261028/README.md`. No browser/GPU, Bevy web, other OS/mobile,
sanitizer or whole-engine performance result is claimed; no CI dispatch was made.

## Earth pins after projected repair delivery (2026-10-27)

Run `40419145201` at `eaf260488` fails only the three Earth benchmark pins
in all nine underlying failed jobs. Native Windows/Linux/macOS, MinGW,
all three WASI builds, Linux sanitizers and Android agree on
`8d679303b6836f22` (ordinary/diverge) and `1019cc68d13cf499` (split).
The previous `e16a82074` run passed; the change starts with `d0ead429a`'s
intentional projected repair delivery correction (notes/netcode.md).

A controlled native debug link uses the current generated game, benchmark,
compiler and other runtime objects, replacing only session.c with
`e16a82074`'s implementation in an ignored scratch executable. It reproduces
the old ordinary pin `2d4f30cae27728fa` at tick 273 and split pin
`77140ad82e885ede` at tick 287. The current implementation completes joins
sooner (maximum 0.28/0.30 s versus 0.48/0.52 s) and ends both cases at tick
273, with no late inputs or resyncs. These are different deterministic network
timelines, not a cross-platform math discrepancy. Historical performance
measurements remain tied to their original implementations.

Only the three expected hashes in bench/CMakeLists.txt change. The workloads,
inputs, join/lag/resync checks, thread settings and divergence diagnostics
retain their existing behavior. The workflow and publication gates are unchanged.

Validation: warning-free native and WASI debug builds of bench_earth and
earth_tests; all four selected CTests pass on each (63.67/67.14 seconds),
using Clang 23.1.2 and Node 24.22.1. Native ordinary/split runs also agree
with one thread versus the default twelve. The original run establishes
optimized cross-platform hash agreement; the next dev run must confirm all
corrected checks and publication. No browser or GPU coverage is needed for
these CPU-only expected-value changes.

## Earth relief changes the simulation pins (2026-10-25)

The owner requested gentle hills alongside the game-side performance pass.
Earth walkers, jumps and traffic now sample the shared terrain surface.
The ordinary/diverge pin changes `642d3bbe3c5fb58c` -> `2d4f30cae27728fa`;
split changes `db65d449fe39c077` -> `77140ad82e885ede`. Native and WASI debug and
optimized builds agree on both values. No verification, replay, traffic,
lag, input or benchmark flag was relaxed. Terrain/plants sources join the
benchmark's existing Earth source list. Game contracts and exploratory GPU
data are in `docs-site.md` and `earth-terrain-measurements.json`.


## Transform correction smoothing cost (2026-10-25)

The owner's request to benchmark proposed Transform defaults adds
`bench/corrections`: actual untagged Transform plus three separate generated
games whose Pose has its exact 40-byte field layout, without tags, with Position,
and with Position/Rotation. No compiler/runtime/default/semantic change is made.
One minimal view consumes all ten fields into double accumulators; both tick
endpoints are present. At 100/1,000/10,000 entities, scenarios have no correction
callback, an unchanged callback, or 1%/100% evenly spread errors renewed every
frame. Timings separate the first empty-table correction, recurring callback,
frame-time/decay, view and actual combined interval. Correction-table requested
allocations are counted separately; simulation/spawn, hierarchy, replay,
networking, GPU/browser and birth-metadata costs are outside the measurement.
Contracts, checks and reproduction: `bench/corrections/README.md`.

Windows/Ryzen 9 7900X, Clang 23.1.2, native optimized and WASI under Node
24.22.1; shared gate, logical CPU mask 0x100, explicitly shortened 15-second
quiet guard and 250 ms contention polling. Three alternating rounds preserve
24 successful processes/288 rows. Three overlapped builds and are retained but
excluded, leaving two native and three WASI clean pairs for both tags. Median
paired extra combined cost over plain at 1,000 is 0.00263/0.00478 ms with no
correction, 0.06173/0.09001 with 1% renewed every frame, and 0.14726/0.18678
with all renewed (native/WASI). At 10,000 the corresponding extras are
0.04190/0.03866, 0.65278/0.93673 and 1.60387/2.39659 ms. Dense tagged totals
are 1.76001/2.61465 ms; unchanged-value correction scans alone cost
0.59966/0.85918 ms at that count. Small steady deltas approach run variation.
These support considering defaults at modest counts, while broad correction
scans and rotation decay remain meaningful costs. They are not shipping FPS,
phone/browser timings or evidence for hierarchy/reparenting behavior.

At 10,000 active errors the requested correction-table allocation is
750,112/737,824 bytes; fresh no-error tables allocate none dynamically. Each
active row keeps the full Pose, even when only position is tagged. World birth
metadata, allocator overhead/pools and fixed local state are excluded. All
32 scoped correctness CTests pass across native/web debug and optimized builds,
including 10,000-entity cases; timed workloads and the analyzer check continuity,
position half-life, counts and identical native/WASI match hashes across tags.
Full production suites, browser/GPU, other OS/mobile/sanitizers and manual CI
were not run for this benchmark-only change. The earlier process-inventory race
and float-checksum precision failure remain as excluded partial attempts.
Raw rows, identities, paired ranges, phase costs, contention/limits and analysis
hash are in `bench/results/transform-corrections-20261025-c/README.md`.

## Render3D before/current package runner (2026-10-25)

`bench/render3d/run-paired.ps1` readies the CPU-performance comparison against
the frozen `a1d962c9` executable (SHA-256
`9d3ab3ba54b734334b87e9276c331fc1bf97177583ae71802e19ae4d424d1ce9`).
Unlike `run.ps1`'s package/cached-direct comparison, both executable inputs use
`--ways package --repeat 1 --frames 100 --warmup 20`. Every selected count/case
gets three adjacent process pairs, alternating before/current, current/before,
before/current, with identical lights, shadows and resolution. Each process
saves its full final 1920x1080 PNG. Both binaries, historical workload evidence,
current relevant source/generated-C/pack/build inputs, logs, rows and captures
are copied/hashed; current source-to-binary correspondence is the caller's duty.
Workload bytes are pinned, including the exact documented `game.tide`
batching-comment correction; no other workload source variation is accepted.

The shared `Local\TideClaudeContinuationBenchmark` gate, known repository Node
WASI/browser-runner detection and 250 ms contention polling remain. Quiet time
defaults to 90 continuous seconds; an explicit override is recorded. Gate/quiet
waits stop at ten minutes and each process at fifteen; only owned children are
stopped. Inventory failures stop the runner. Failed, partial, contended and
adverse attempts stay intact; existing evidence directories are refused.

The offline standard-library `compare-paired.py` verifier checks raw hashes,
three-pair launch/argument identities, world hashes and equal counts/calls/
uploads/lights/shadow views across binaries and rounds. It requires 100 GPU
samples per row and compares all captured RGB pixels, retaining PNG/RGB hashes
(PNG omits alpha; the host's separate in-process check compares native RGBA).
Summaries retain every process median/p95 and paired ratio, mark contention and
do not pool frames or add CPU/GPU intervals. README documents invocation and
the caller's build/validation responsibilities. This runner work adds no
performance result; actual validation and timing remain with the coordinator.
Local checks are limited to PowerShell/Python syntax and isolated synthetic
mocks: known runner/inventory failure detection, CRT quoting, quiet completion
and deadline rejection, six-process evidence verification, adverse/contention
retention and missing/changed arguments, world hashes or full-frame RGB rejection.
No build, engine/compiler/game/browser/GPU execution or timing was performed
for this runner task.

## Local voxel worker controls (2026-10-25)

bench/workers adds a CPU-only 32³ culled-face mesher with a one-cell halo,
exact independent face/checksum validation, optional parallel foreground
simulation and bounded completion. Quick pool, one-slot fallback and contention
checks run in both suites. Its separate flat-grid C timing is only a kernel
reference, not equivalent async work. The paired runner and methodology are
in bench/workers/README.md and bench/results/worker-controls/run.ps1.

Release baseline 807e34b2 and the candidate use identical mesher/driver work
(baseline-only removal of the new host API fields). The first clean 24-row
batch is retained, including small/fallback regressions. Median worst view
turns fall 37.27 to 4.65 ms for 256 chunks, while 64-chunk and fallback burst
completion regress about 12% and 16%. Pure worker statement checks were reduced
in response, preserving loop/body/helper stopping. The second frozen 24-row
comparison passed the unchanged guard after one timeout amid other CTests.
Both binary hashes match the source manifest. For 256 chunks, median burst
time is 60.84 / 44.21 ms and worst view turn 31.01 / 4.06 ms; 64-chunk bursts
remain about 10% slower by medians, with overlapping/noisy duration ranges.
Fallback median completion is 18.58 / 17.53 ms and still stalls for synchronous
compute. Contention's worst-tick median is adverse at 0.78 / 1.05 ms; its turn/
total-tick counts differ, so burst duration is not equal-total-work throughput.
Both raw batches and all caveats are retained in
bench/results/worker-controls/README.md. These unpaced polling observations
are not display FPS or delivery-latency predictions. All 48 rows validate.

## Render3D measured static cubes (2026-10-25)

Measured `a1d962c99d93657d23f79ba54b0c836f635905e8`, native optimized Vulkan,
operator-supplied Ryzen 9 7900X / RTX 4080 SUPER, NVIDIA inventory driver 617.42,
Clang 23.1.2. The release host command uses -O2, -DNDEBUG, strict C17, no
fast-math and no FMA contraction. Six bounded groups run three alternating
package/cached-direct process pairs each: 36 processes, 18 pairs, 78 rows,
7,800 measured frames and 7,800 completed GPU queries. Every process exits 0;
untimed full native pixels/expanded draws agree and per-frame work stays fixed.
The 99.6877061-second batch ends at 2026-10-24T23:29:11.8955676Z.

At fixed 1920x1080 and constant summed projected coverage, one directional
light/one 512-pixel shadow cell gives package CPU recording/GPU medians of
0.04395/0.117440 ms at 100 cubes, 0.31935/0.132432 at 1,000 and
2.92990/0.260016 at 10,000. Each cube has 24 vertices/12 source triangles;
one additional fixed flattened cube receives shadows. At 10,000 without the
map, recording/GPU is 1.82285/0.148672 ms. The corresponding cached static
floor's recording is 0.00585/0.01705/0.11380 ms without shadows and
0.00705/0.01960/0.15775 with the map, excluding recurring ECS/hierarchy/light
collection work. This is not a dynamic-renderer or Tide-versus-C comparison.

All figures are medians of three process medians, not pooled frames. At 10,000
with the map, package recording medians span 2.88545–2.98685 ms, GPU
0.212080–0.299984; cached recording spans 0.11010–0.23365, GPU
0.206432–0.211264. Identical shader work and uncontrolled clocks mean the
package/floor GPU difference establishes no speedup. Median-of-process-p95
recording is 3.6702/0.4179 ms; that statistic is not a pooled p95.

With 1,000 cubes, overlapping 1/8/32 point lights, shadows off, package
recording stays 0.18885/0.18555/0.19270 ms while GPU is
0.103472/0.352864/1.099296. One point with six shadow faces gives
0.75105/0.155936 ms, against its separate same-light unshadowed control's
0.18555/0.104192. One directional/two points/one spot with eight views gives
0.95850/0.333952, versus identical lights without shadows at
0.21355/0.212192. The light1 and point groups retain separate repeated
one-point controls; they are not pooled into six rounds.

Actual batching is one opaque draw for all cubes plus the receiver, including
its different numeric material, and one caster draw per shadow view. Including
two clears and presentation, total calls are 4/5/10/12 for zero/one/six/eight
views. All warmed texture uploads are zero. Active cells remain 512; six/eight
views use a 1536-square atlas. At 1,000 cubes, submitted vertices/indices are
36,048/72,048/252,048/324,048 respectively. CPU submission and completion/full
RGBA readback are separate in the saved rows; readback synchronizes each frame.
CPU and GPU overlap and are never added or presented as shipping FPS.

The explicit coordinated quiet window uses the shared mutex separately per
group with shortened 5-second/1-second quiet guards, not the default 90. No
competition/resets/exclusions were detected; polling does not control all
desktop activity. No clocks/power/temperature were recorded or controlled.
Hardware identity is operator-supplied, not a backend adapter query. These are
limited static-cube results, not real-game/complex-model or hardware-web claims.

[Raw evidence, tables, ranges, verifier and reproduction](../bench/results/render3d-20261025/README.md)
preserve 147 files byte-for-byte, including all process/batch logs, metadata,
JSONL, GPU inventory and measured source snapshots. All six source SHA-256s
match the measured Git tree and all frozen executables match their recorded
identity. Binaries/PDBs are omitted. A later batching comment correction changes
no executable behavior; the measurement identity stays a1d962c9.

Local validation: focused native/web debug benchmark builds and Vulkan/OpenGL/
WebGL/served WebGPU quick checks pass; optimized native Vulkan/OpenGL quick
checks pass (two CTests, 2.22 seconds). Quick checks disable timing. The export
verifier checks raw hashes, completion/identity/round ordering, all rows and
frame/query counts, pixel/expanded flags and work invariants. No full engine
suite rerun, other OS/mobile/sanitizer or hardware-web timing is claimed here.

## Render3D static-scene submission harness (2026-10-25)

The owner's request for benchmarks after the mesh-alias/multiple-light merge
adds `bench_render3d` (`bench/render3d/`, methodology and reproduction in its
README). It uses the production Render3D PBR, shadow-atlas and HDR presentation
shaders, without compiler/runtime/package changes. A fixed 1920x1080, scale-one
orthographic view draws 100/1,000/10,000 fixed-rotation cubes, plus one fixed
flattened-cube receiver. Each mesh has 24 vertices/12 source triangles. Squared
scale sums to 160 for constant summed continuous projected coverage; rasterized
pixels and shadows can differ by count. Lights overlap the whole grid.

The bounded default cases are 1 directional/4 point/4 spot with shadows off;
1 directional/1 map; 1 point/6 faces; and 1 directional/2 point/1 spot with an
8-view budget (one point's atomic six-face request is excluded). Requested
512-pixel cells remain 512 for every default case; active cell size, atlas size,
selected/dropped lights and unshadowed requests are recorded. CLI overrides
allow separate light-count sweeps without a Cartesian workload expansion.

`package` includes generated views, ECS/hierarchy access, collection and pass
setup. `cached_direct` is an explicitly cached static-scene submission floor:
untimed capture keeps the package frame's shaders, geometry, matrices, numeric
light/shadow texture bytes and pass state; C re-records public drawing calls,
using one bulk call per compatible batch. It does not reproduce recurring
collection/hierarchy work, change shaders or bypass the shared renderer, and is
not a dynamic-renderer or Tide-versus-C performance claim. Exact expanded draws,
native full-frame pixels (web: nine pixels), match-state preservation, submitted
vertices, calls and uploads are compared outside timing; measured-frame work
counts must remain fixed. The packet digest includes live resource identities
and is only an in-process check, not a cross-process portable hash.

CPU recording, CPU submission, actual asynchronous GPU queries and native
completion/readback are separate. GPU sample counts are explicit; unavailable
queries/web readback are null. Native queries include shaded on-demand uploads;
WebGPU sums render-pass timestamps, so backend scopes differ. Native full-frame
readback synchronizes each frame and is not shipping FPS; CPU/GPU overlap is
never added. Resources/memory include retained caches. Defaults are 20 warmup,
100 measured frames and three alternating internal repeats; the runner uses
three alternating process pairs under the shared named mutex and 90 continuous
quiet seconds, preserving logs/JSONL/hashes/contention and optional GPU clocks.
Hardware labels come from the operator (unknown when absent), not a backend
adapter query. Software web smoke is correctness coverage only.

Focused native/web debug target builds, native Vulkan/OpenGL quick checks and
the WebGL/served WebGPU smoke pass. Quick mode disables timing and uses four
cubes with 32-pixel shadow cells. The runner parses, detects the known WASI and
browser Node command-line fixtures while excluding an ordinary Node service,
and rejects the quiet-time deadline boundary. Optimized measurements and their
separate validation are recorded above; this harness description adds no
performance claim of its own.

## Earth physics and shard membership pins (2026-10-24)

The town-coordinate inverse correction changes actual movement/collisions;
sharded worlds also gain a match-state membership bitset for replay-safe
player lifecycle delivery. The quick Earth pins intentionally move to
`0x642d3bbe3c5fb58c` (ordinary/divergence, tick 273) and
`0xdb65d449fe39c077` (two regions, tick 287). Native debug/release and web debug
produce these same bits. Historical measurements below remain measurements
of their original game; changed trajectories make them unsuitable as a
before/after speed comparison for this physics correction. The shard audit
and full validation are in `notes/sharding.md`.

The optimized native audit run (64 bots, 15 seconds after staggered joins,
four initial regions, `--busiest 25 --lag 120`, default 50 ms one-way latency,
10 ms jitter and 1% loss) passed while regions merged: 137 home changes,
232 shard joins, no late inputs, at most 75 ticks of verified lag. Mean
per-bot traffic was 13.9 KB/s received and 9.4 KB/s sent, including joins
and repairs; shard update p99 was 1.91 ms. These are workload measurements,
not a fixed bandwidth promise or a before/after physics comparison.

After merging the session-parser and scene/compiler work from dev, the same
run with `--hop 4` passed 259 home changes and 360 shard joins, with no late
inputs and at most 77 ticks of verified lag. More frequent town changes raised
mean traffic to 20.8 KB/s received and 10.3 KB/s sent per bot, including
8.7 KB/s of initial/repair worlds. This is an additional adverse workload,
not a regression comparison against the slower-hopping run.

Scene visibility unification (2026-10-15): removing generated scene audience
fields changes the quick-session world pins to 742cb392be44252d for Sand and
ccd64c3fd8bcbb8b for Gallery, equal on native and WASI. Only the expected hashes
change; workloads, inputs, convergence assertions and saved measurements are
untouched. No performance comparison is claimed. Validation: notes/language.md.

## Earth under load, 2026-10-24

The owner: "can we somehow stress test this? see how many players we can have and their load? server load? sharding? artifacts? bandwidth?" `bench_earth` (`bench/earth/main.c`) plays the home page's planet (`examples/earth`) with bots, built with `maxPlayers = 256` rather than the page's 64 (`bench/CMakeLists.txt` rewrites that line of a copy of `game.tide`; configuring fails if the line changes). Each bot lands in a town (`--towns` spreads them; 1 puts everyone in one), walks a new way every three seconds, waves and hops; `--drivers` of each hundred turn into cars; every `--hop` seconds each goes to another town, as a click on the globe does. Its inputs come from no platform sines: the towns are numbers in the file, as two platforms' `cosf` differ.

The harness (`bench/bench.c`) grew for it, every addition picked by Claude, Provisional:
- **Its own network**: `tide_loopback`'s datagram for datagram (the same seed loses and delays the same ones; each endpoint reads in the same order, so sand's and gallery's pinned hashes didn't move), with a queue per endpoint and no limit on endpoints: the loopback's one queue, scanned on every read, was most of a client's update with hundreds of bots, and its 1,024 endpoints too few for shards.
- **`--split <n>`** runs a sharded game's world split into `n` regions along x through `tide_shards`, each shard's server made by the harness (`host_start`) so each is timed alone (`busy` is its update over a frame, for `--busiest`); bots are `tide_shard_client`s. `--most` and `--busiest` let regions split and merge. The report has a row per shard (region, owned, ghosts, what it holds, its updates, its work, what it sends), the orchestrator's time and the ghosts' bytes.
- **Visibility games' functions are timed too** (`tick_client_events`, `hash_world_on`, `client_state`, `load_client_state`, `client_hash`): before, a game with visibility showed no server simulation at all.
- **What bots' machines hold** (`bench_desc.held`), their late inputs, round trips, worlds received (the first and repairs), the most their verified world fell behind its home's server (each shard counts its own ticks), and `--lag <ticks>` to let a run go on past 60 (the engine's own visibility tests allow 120). A bot whose home ends and that comes back in at the root catches up as on joining (`rejoins`).
- **`--diverge <bot>`**: with visibility, that bot's world is compared, tick by tick, with what the server says it is (the server's `client_state` for it at the tick it hashed, against the bot's `client_hash` at the same `Time.tick`); where they differ, `bench_desc.differ` (Earth's, entity by entity, component by component) says how. It's what found the causes below.

Tests: `bench_earth` (`--quick`, one server), `bench_earth_split` (`--quick --split 2`) and `bench_earth_diverge`, pinned at `0x642d3bbe3c5fb58c` and `0xdb65d449fe39c077` (the split one with `--lag 120`: a town hop changes shard and what the machine sees at once, and its corrections put a bot 61 ticks behind), the same in native debug and release, on one thread and twelve, and as WebAssembly under Node.

What it found, and what changed because of it:
- **Earth's player visibility, as first built, made every machine fall behind.** Clients worked out who's near (the townsfolk's `Seen` audiences, the players' `Sight`) from walkers they didn't have, and a far player's `Beacon` moved with nothing on the machine to move it: every machine's world went otherwise than the server's, the correction stream (`notes/netcode.md`) ran all the time, and a bot's verified world fell over a second behind with 32 players. Earth now keeps `Seen` the server's alone (`visibility.Set<Seen>(Audience.None)`; the townsfolk have no owner, so no input is withheld for it), keeps no audience for players (`visibility.Set<Walker>` each look; its overrides aren't part of what's hashed), looks at everything at one tick every 30 (`LOOK`), and moves beacons at one tick every 3 s (`BEACON`), only those 20 m stale.
- **Interactions across the edge of sight**: even the version on the page (players public) diverged at a walker that a machine had bumping into a townsperson it didn't (positions a centimetre apart). Townsfolk and cars are now on a machine 40 m further than players (`FURTHER`), so what a player it has touches, it has too.
- **What's left is what can't be predicted**: a player joining (its `Walker` is predicted, then hidden), beacons moving, and things coming into and going out of sight. About one corrected tick a second for a bot among 32; its verified world 50 to 90 ticks behind at worst, in bursts.
- **`Audience` has `==`** (the spec's Visibility section): Earth's comparison went through the first 64 players.
- **A shard's entity record lost its Visibility's overrides** (`notes/sharding.md`): found by `earth_tests` first, the same day.
- **A merge sent players offline** (`notes/sharding.md`, the shard client): with `--most` or `--busiest`, regions merging back while few were in stopped a shard that bots still played in.

Measured on the Ryzen 9 7900X, Windows 11, release, 12 threads, 50 ms each way (+10), 1% lost, a join every 0.25 s and 20 s once all are in (`bench/results/earth.jsonl`, `stress-*`). Server times are one update's, a frame being 16.7 ms; bytes are a second's.

| Players, one server, spread over 10 towns | 16 | 32 | 64 | 128 | 256 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Server update, median / p99 (ms) | 0.58 / 1.01 | 1.43 / 2.35 | 3.82 / 6.39 | 11.3 / 18.7 | 38.6 / 57.8 |
| ...of which hashing each player's view (ms a second) | 21 | 47 | 109 | 269 | 739 |
| Server sends, each bot's share (KB) | 6.3 | 6.7 | 8.4 | 13.0 | 22.5 |
| A bot sends (KB) | 4.8 | 5.5 | 6.5 | 7.7 | 8.8 |
| A bot's update, median (ms) / ticks run per tick played | 0.04 / 2.5 | 0.05 / 2.9 | 0.07 / 3.0 | 0.06 / 3.0 | 0.05 / 3.0 |
| Entities a bot's machine holds | 23 | 39 | 71 | 135 | 263 |
| Corrections a bot gets (KB) / its verified world behind at most (ticks) | 0.5 / 50 | 1.2 / 63 | 3.3 / 70 | 8.5 / 76 | 20.0 / 90 |

| Everyone in one town | 16 | 32 | 64 | 128 |
| --- | ---: | ---: | ---: | ---: |
| Server update, median / p99 (ms) | 0.61 / 0.91 | 1.50 / 2.29 | 4.26 / 6.40 | 14.2 / 20.3 |
| Server sends, each bot's share (KB) | 7.0 | 8.7 | 13.4 | 24.8 |
| A bot's simulating (ms a second) / ticks run per tick played | 1.9 / 3.6 | 4.0 / 4.2 | 9.8 / 5.0 | 27.6 / 6.1 |

| Split in 4 along x (the page's shape) | 64 | 128 | 256 |
| --- | ---: | ---: | ---: |
| A shard's update, median / p99 (ms) | 1.01 / 2.80 | 2.85 / 6.72 | 9.71 / 20.4 (busiest 15.5 median) |
| Hashing views, all shards (ms a second) | 123 | 288 | 818 |
| Shards send, each bot's share (KB) / a bot sends | 14.3 / 12.4 | 24.5 / 13.6 | 42.2 / 14.5 |
| Shards a bot follows / ghosts between shards (KB) | 1.45 | 1.51 | 1.50 / 454 |

With `--busiest 25` (a shard splits when its updates take a quarter of a frame), 256 players start in 4 regions, which merge while few are in, then split by load to 19: the busiest shard at 11.3 ms median, each bot following 2.9 shards and getting 126 KB a second, the shards hashing 2.5 s a second together. 38 to 45 times a bot's home ended in a merge before it had moved, and it came back in at the root. With `--most 400` the world merged into one shard and stayed there, 339 entities being under 400, at 41.6 ms an update.

As WebAssembly under Node, one thread (`node cmake/run_wasi.mjs build/web-release/bin/bench_earth.wasm`), as managed hosting runs a match, the one server's update is 2.38 ms median at 32 players, 6.55 at 64 and 20.1 at 128, hashing views 79, 191 and 480 ms a second: about 1.7 times native, sending the same bytes.

What it means:
- **The server's limit is hashing each player's view**, 80 to 90% of its work from 64 players: every player's whole permitted projection is encoded and hashed every tick (`notes/netcode.md` lists it as a gap), and on Earth every machine has every player's entity (its Beacon), so it grows with the square of the players. One server keeps up to about 128 natively and 64 to 90 as WebAssembly on a whole core; managed hosting's machines share theirs.
- **Splitting divides a shard's work but adds to the whole**: four shards at 256 players are each a quarter of one server, but hash more together, and a bot sends and gets more, as it follows more than one. Splitting by load to 19 shards costs each bot 126 KB a second.
- **Clients are cheap**: 0.05 ms an update spread out, 1 ms in a crowd of 128, running about three ticks for each played, as prediction does.
- **Artifacts**: no resyncs anywhere, inputs almost never late (0.02%), but corrections put a bot's verified world up to 1.5 s behind under visibility, in bursts: what was predicted is put right that late.
- Not measured: phones, real networks, more than one process per shard (here every shard and bot shares one machine and thread, timed apart), hosting's own shard machines.

### Every player's frame at once, the same day

The owner: "seems like we should optimize stuff". A profile of 128 bots (`tide_sample`, the whole process) put the projections at about 45% of it, `tide_visibility_audience` the most: each entity's audiences worked out again for every recipient it was checked for. Now each tick's frames are built from what's alike for every player worked out once (`notes/netcode.md`, Per-recipient simulation): the projection hashes (`client_hashes`) and which inputs each may have (`client_input_masks`, each changed slot's delta packed once). What's sent and the match are the same, bit for bit: every run's bytes and end hash are as before. Rows `batched-*` in `bench/results/earth.jsonl`, the same options as `stress-*`.

| One server, spread over 10 towns: update median / p99 (ms) | 16 | 32 | 64 | 128 | 256 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Before | 0.58 / 1.01 | 1.43 / 2.35 | 3.82 / 6.39 | 11.3 / 18.7 | 38.6 / 57.8 |
| After | 0.23 / 0.49 | 0.46 / 1.11 | 0.98 / 2.56 | 2.08 / 7.95 | 5.20 / 22.7 |
| Hashing views, before / after (ms a second) | 21 / 4.0 | 47 / 5.2 | 109 / 7.0 | 269 / 10.3 | 739 / 17.5 |

| Everyone in one town: update median (ms) | 16 | 32 | 64 | 128 |
| --- | ---: | ---: | ---: | ---: |
| Before | 0.61 | 1.50 | 4.26 | 14.2 |
| After | 0.23 | 0.45 | 0.91 | 1.83 |

Split in 4, a shard's update median at 64, 128 and 256 players: 0.36, 0.89 and 2.10 ms (were 1.01, 2.85 and 9.71). Splitting by load (`--busiest 25`) at 256 now ends with 5 shards, not 19, each bot following 1.7 and getting 77 KB a second (was 126).

As WebAssembly under Node, one thread, the one server's update median at 64, 128 and 256 players: 1.57, 3.39 and 8.24 ms (were 6.55 and 20.1 at 64 and 128), the same end hashes as native.

What's left: the p99s (22.7 ms at 256 natively, 42 ms as WebAssembly) are packing projections for corrections and joins (`client_state` of the world and of the client's verified one for a delta, 66 ms a second at 256 natively); and the bots' own machines, whose simulating (Earth's `Walk`, `Bump`, which looks at every walker, and `Clear`, the buildings) is now most of a run's time.

### Walking follow-up and bandwidth, the same day

Recovered baseline `3a51a29e`, same machine/compiler/options as above, one
gated before/after pair each at 64 and 256 players (`followup-before-*` and
`followup-after-*` in `bench/results/earth.jsonl`). A whole-process sample at
256 players puts 15.6% of program samples in Walk's rows, 10.3% in Clear and
9.1% in Bump's rows; it includes all bots, not only the server. Clear and Bump
now reject separated axes before taking a length, retaining the original
collision arithmetic/order for nearby pairs. End hashes, bytes, join times,
repair rates and worst confirmation lag are identical to their before runs.

At 64 players server median/p99 is 0.73/2.21 before and 0.74/2.30 ms after;
server simulation is 5.55 -> 5.23 ms per simulated second. At 256 it is
5.26/23.14 -> 4.97/21.99 ms, simulation 15.67 -> 14.04 ms/s and a bot's
simulation 4.19 -> 3.95 ms/s. This single pair does not establish a general
speedup: packing and hashing, unchanged by these bounds, also moved by a few
percent. Packing corrections/joins remains the server's tail-cost target.

The earlier **77 KB/s is an average per bot for 256 bots with dynamic
splitting**, not a constant connection rate or the homepage's normal load.
The page is capped at 64 players; only the stress build raises it to 256.
The follow-up one-server runs receive 8.4 KB/s per bot at 64, 22.5 at 256,
and send 6.5/8.8 KB/s respectively. A new one-player, 20-second walking run
(`followup-one-player`, `--hop 0`) receives 6.1 KB/s and sends 4.4, with no
resyncs. These are simulated datagram bytes, excluding WebRTC/hosting envelope
overhead; they are not a measurement of the live homepage. More shards,
players, changing visibility and repairs raise traffic. No bandwidth reduction
is claimed from the collision bounds.

The page's actual view also oscillated its settled camera away from 1 every
third frame, repeatedly toggling whole-globe watching. It now stays settled;
its country trees have fixed row/cell coordinates and pending landings keep
globe controls. These presentation fixes are outside the bots' measurements.
The hosted failed world's missing private journal effects were reproduced and
fixed separately (notes/netcode.md). All full native/web debug suites pass;
the final Earth views additionally pass scoped native/web tests and muted
WebGL/WebGPU landing/walking smoke. No benchmark pin changed.

## Drawing: plain records and sprites, 2026-10-21

After the third round (below), the owner's "yes do it" to its two biggest
remaining items: plain shapes kept as GPU-ready records, and a call for
sprites (notes/drawing.md, A sprite in one call and Recording inline and
quads as quads; every frame is the same bytes as the third round's on both
backends, and the new sprites workload's frame is the textured quads' to the
byte). `tide_platform_draw --bench` gained workload 13, "65536 sprites": the
quads of workload 4 through `tide_draw_sprite`, against which C's textured
quads are the comparison.

Gated, five alternating rounds of the third round's binaries (`7ef0e1f8`)
and these, no competing work in any run, then five of `versus_draw` in the
same sitting (`draw4-final-before`/`-after`, `draw4-final-c`); totals in ms:

| Vulkan | before | after | C | Tide/C before → after |
| --- | ---: | ---: | ---: | ---: |
| 65,536 rects | 0.448 | 0.419 | 0.140 | 3.20× → 2.99× |
| 65,536 circles | 0.431 | 0.401 | 0.140 | 3.08× → 2.86× |
| 65,536 round rects | 0.682 | 0.647 | 0.151 | 4.52× → 4.28× |
| 65,536 textured quads | 1.149 | 1.125 | 0.140 | 8.21× → 8.04× |
| 65,536 sprites (C: its quads) | | 0.654 | 0.140 | 4.67× |
| 65,536 cube instances | 1.338 | 1.352 | 0.170 | 7.87× → 7.95× |

| OpenGL 3.3 | before | after | C | Tide/C before → after |
| --- | ---: | ---: | ---: | ---: |
| 65,536 rects | 0.549 | 0.519 | 0.179 | 3.07× → 2.90× |
| 65,536 circles | 0.512 | 0.484 | 0.171 | 2.99× → 2.83× |
| 65,536 round rects | 0.790 | 0.744 | 0.180 | 4.39× → 4.13× |
| 65,536 textured quads | 1.365 | 1.338 | 0.163 | 8.37× → 8.21× |
| 65,536 sprites (C: its quads) | | 0.785 | 0.163 | 4.82× |

Rects' recording is as it was (0.143 → 0.147 ms) and their rendering went
0.305 → 0.272 (Vulkan): the renderer reads 24-byte records and copies their
colors. Round rects gain from the color conversion's packing. The first build
of the records (counted per shape, the inline path checking the last command)
was a loss, rects 0.463 → 0.494, until the open run (drawing.md). A sprite
records in 0.364 ms where the same quad from four corners takes 0.833, and
renders the same. C's sitting ran faster than the third round's (rects 0.140
against 0.171), so the ratios above are this sitting's only.

What's left: recording is still 2.6× C's for rects (C writes the GPU's
instance where it computes it) and the render about 3.3×, much of which is
converting into the run's memory and then copying to the GPU's; sprites'
recording is the 52-byte quad with a float color; cubes are unchanged.

## Drawing, third round, 2026-10-20

The owner asked to close drawing's gap to hand-written C further, noting that
C's render part is its slower one while Tide's recording was: recording was 5
to 37 times C's, rendering 3 to 7. The changes are in notes/drawing.md,
Recording inline and quads as quads, and notes/rendering.md, Recorded quads
and faster conversion; every benchmark frame is the same bytes as round two's
on both backends.

Gated, five alternating rounds of round two's binaries (`ee1fa650`) and
these (`bfceddd6`), then five of `versus_draw` in the same sitting
(`draw3-final-before`/`-after`, `draw3-final-c`); totals in ms, the ratio
against that sitting's C (which ran slower than in round two's, rects 0.171
against 0.147):

| Vulkan | before | after | C | Tide/C before → after |
| --- | ---: | ---: | ---: | ---: |
| nothing | 0.054 | 0.058 | 0.068 | 0.79× → 0.85× |
| 65,536 rects | 0.589 | 0.491 | 0.171 | 3.44× → 2.87× |
| 65,536 circles | 0.547 | 0.460 | 0.171 | 3.20× → 2.69× |
| 65,536 textured quads | 1.499 | 1.231 | 0.172 | 8.72× → 7.16× |
| 65,536 cube instances | 1.699 | 1.437 | 0.209 | 8.13× → 6.88× |
| 65,536 round rects | 1.263 | 0.742 | 0.183 | 6.90× → 4.05× |

| OpenGL 3.3 | before | after | C | Tide/C before → after |
| --- | ---: | ---: | ---: | ---: |
| 65,536 rects | 0.718 | 0.609 | 0.210 | 3.42× → 2.90× |
| 65,536 circles | 0.634 | 0.565 | 0.207 | 3.06× → 2.73× |
| 65,536 textured quads | 1.688 | 1.414 | 0.207 | 8.15× → 6.83× |
| 65,536 cube instances | 1.950 | 1.709 | 0.195 | 10.0× → 8.76× |
| 65,536 round rects | 1.331 | 0.806 | 0.213 | 6.25× → 3.78× |

Recording, before → after (Vulkan): rects 0.268 → 0.145, round rects 0.711
→ 0.219, cubes 1.248 → 0.948, quads 0.909 → 0.832; rendering quads 0.575 →
0.382, round rects 0.547 → 0.519 (the rest as they were, within noise).
Against the pass's start (round one's "before"): rects 7.6× → 2.9×, round
rects 15.0× → 4.1×, quads 22.5× → 7.2×, cubes 12.6× → 6.9×.

Where the time goes now (temporary per-phase timers and the sampler, rects,
µs a frame): recording 146 (C 57); converting 145; the upload 78, a CPU copy
of 1.5 MB into write-combined GPU memory at about 19 GB/s; the GPU and the
read back about 130 (C's whole render 90-115). What's left and why:
- Plain shapes: two passes where C has one. Recording a shape's 44-byte
  command, then converting it to a 24-byte instance. Recording plain shapes
  as instances in the units they're drawn in, converted at the render by a
  few multiply-adds into GPU-visible memory, would take rects to about 2×;
  it changes what a list keeps for them, which about 30 test files read.
  Moving the camera's arithmetic to the GPU instead would change pixels'
  last bits between backends (GPU compilers contract to FMAs), so not that.
  Built since as 24-byte records with colors as bytes (Drawing: plain records
  and sprites, above): about 7%, not 2×, as recording costs what it did.
- Textured quads: the call takes four 32-byte corners and six indices,
  which the caller builds and recording reads back and compares; about 36%
  of their recording is the benchmark's own corners. A call for sprites
  (an API question for the owner) would make a sprite one small record.
  Built since (`Draw.Sprite`, above): 0.65 ms where the corners take 1.13.
- Cubes: 4 MB of matrices a frame (64 bytes each, an affine one could be 48),
  the double-precision frustum test and the side's determinant, per
  instance.
- Converting straight into GPU-visible memory: about 70 µs of a rects frame
  (the conversion overlapping the write), more for quads; it needs Vulkan
  memory kept across a mid-list flush. Not built.

## Where the performance pass ended, 2026-10-20

Both rounds of the pass, measured once against the binaries from before it
(`c43f36f4`), gated and alternating, five rounds (`perf-pass-round2-before`
/ `-after`, built at `ee1fa650`; `perf-pass-round2-only` for the programs
that didn't exist before). The machine was busier than for the first
round's table (other sessions' builds between runs), so absolute times are
higher on both sides; compare ratios within a column. Each round's sections
below have the causes, the changes and what was tried.

| Tide/C (C way) | 1 thread before → after | 12 threads before → after |
| --- | ---: | ---: |
| events | 7.54× → 3.71× | 7.77× → 3.79× |
| life | 7.69× → 5.49× | 2.75× → 1.75× |
| lookup, steady | 10.75× → 6.69× | 10.13× → 6.69× |
| lookup, 1,024 changes | 5.73× → 3.69× | 5.71× → 3.70× |
| buckets, a list of lists | 11.96× → 7.86× | (C's own time varies 4×) |
| sand fixture (C, lookup) | 2.42× → 2.35× | 3.31× → 3.04× |
| churn | 2.86× → 3.02× (noise) | 3.20× → 2.71× |
| wide | 1.42× → 1.31× | 1.13× → 1.08× |
| particles | 1.64× → 1.29× | ms 0.239 → 0.151 |
| n-body (C, SIMD) | 1.71× → 1.72× | 1.79× → 1.71× |
| rollback, 100k movers (C, dirty blocks) | 1.17× (coverage baseline) → 0.96× | 0.95× |
| rollback, movers spread (C) | 1.18× → 0.97× | 0.92× |
| systems, 4,096 / 64 / 0 a kind | 1.12× / 3.13× / 1.50× → 1.10× / 2.60× / 1.67× | |

Sessions: Sand's clients 31.5 → 16.6 ms of simulation per simulated second,
update median 0.564 → 0.288 ms, p99 1.054 → 0.635, snapshots 0.444 → 0.175
ms/s, the server 2.93 → 1.64 ms/s; Gallery's clients 3.00 → 2.77 ms/s,
update 0.119 → 0.109 ms. Replays, bytes and catch-up the same; end hashes
differ only by the page hash (Page hash, measured).

Drawing, totals in ms, Tide before → after against the hand-written C:
Vulkan nothing 0.145 → 0.062 (C 0.048), rects 1.129 → 0.603 (0.147),
circles 1.118 → 0.550 (0.147), textured quads 3.537 → 1.597 (0.148), cubes
2.371 → 1.740 (0.186), round rects 2.486 → 1.289 (0.159); OpenGL nothing
0.351 → 0.257 (0.024), rects 1.160 → 0.736 (0.185), circles 1.091 → 0.634
(0.193), textured quads 3.747 → 1.829 (0.174), cubes 2.538 → 2.508 (0.174;
the second round's own pairing has 2.217 → 1.954), round rects 2.574 → 1.572
(0.196).

Left, each with its cause in the sections below: events at 3.7× (a handle
check, a page-ownership check and a component copy per event, and ordinary
sends' 24-byte items; a queue-reservation runtime function is proposed),
lookups (the probe's hash, slot, entry chain the layout and hash pin), Life
(32-bit compares of a byte-sized count, and its windows), n-body (per-lane
float3s shuffled to lanes), small worlds' per-task cost, and drawing's
recorded commands (a sprite call, a ring-room `gpu.h` call and float frustum
planes would be the next steps). Validation of the merged result: native
debug 2,480/2,480 (Vulkan SDK checks and GPU tests under validation), web
debug 2,386/2,386, native release 2,448/2,448, `cracked_tests` 64/64; no CI.

## Map views and Linux cache groups, 2026-10-20

The pass's second round, after the owner approved list views for generated
code and asked for cache groups on Linux and Android with CI as their check
(notes/ecs.md, Map views across a function; notes/schedule-and-threads.md,
Linux and Android). Gated and alternating as above, five rounds, the first
round's final binaries (`a28fef02`) against `abb04658`
(`perf-pass-views-before`/`-after`):

| ms a tick, 1 thread (C way) | before | after | Tide/C after |
| --- | ---: | ---: | ---: |
| lookup, 16k keys, 1,024 changes (C) | 1.365 | 1.161 | 3.70× |
| lookup, 16k keys, steady (C) | 1.379 | 1.137 | 8.6× |
| buckets, a list of lists (C) | 0.0627 | 0.0575 | 7.9× |

12 threads alike (lookups run on one). Sand's session clients 18.1 → 16.6 ms
of simulation per second (no map in its hot path; within noise), Gallery as it
was; end hashes the same. Every other versus program moved within noise; a
focused eight-round pairing of wide, churn and events
(`perf-pass-views-wide-*`), as wide's first pairing read 1.61 → 1.86 ms
under heavy machine load, has wide at 1.30× and 1.29× its C, events 7.58×
and 7.59×: no change, as their generated code has no map and they call no
changed function.

Taken a step at a time on the lookup benchmark (single gated runs):
holding views per function but calling `tide_list_view_hold` out of line
saved 2% (clang didn't inline it); forcing the hold and element reads inline
saved 7%; setting an existing key's value through the view instead of
`tide_map_insert` (two prepares, a lookup of its own, a fresh block lookup to
write) another 10%. What's left, profiled: the probe's own chain, hash (four
64-bit multiplies) → slot → entry → key compare, about 14 ns a lookup
against C's 2 ns, whose keys sit in a 64 KB array of their own and whose
hash is two 32-bit multiplies. Shortening it would change the hash or the
entry layout, which every snapshot and world hash pins, or the chunk size
(the element-to-chunk division is on the chain).

Linux cache groups have no number here: WSL2 shows one L3 for all 24 CPUs,
so the pool there is as it was. Its parsing and pinning were checked on
made-up trees (notes/schedule-and-threads.md).

Per-row scratch resets and heap flushes inline (notes/ecs.md), paired six
rounds against the first round's binaries (`perf-pass-rows2-*`, which also
counts `tide_list_cache_fill_mut` finding a block once): versus_rollback
1.934 → 1.728 ms a period on one thread, 1.13× → 1.04× its dirty-block C;
with movers spread 2.889 → 2.718 (1.29× → 1.22× C); versus_systems as it was
(1.09-1.11× at 4,096 a kind, 2.6× at 64, 1.67× empty: they make no text or
lists). Against the map views' binaries (`perf-pass-rows-*`) the other
programs and sessions are where they were on one thread; on 12 threads
particles' runs split between about 0.12 and 0.25 ms on both sides, the
pool's choice of cache groups flipping under other agents' load that day.

## Performance pass against handwritten C, 2026-10-20

The owner asked for a performance pass over everything (threading, GPU,
simulation), each pushed to its limits against hand-coded optimal C for the
same case, as a baseline. This section is the pass's summary and its CPU
simulation part. The two below are its rollback, schedule and thread-scaling
part and its drawing part, done on branches of their own and merged with it.

Method: Windows 11, Ryzen 9 7900X (two CCDs of six cores, 32 MiB L3 each),
RTX 4080 SUPER, Clang 23.1.2, release preset. Every run holds the shared
`Local\TideClaudeContinuationBenchmark` mutex after a quiet spell with no
builds, tests or benchmarks, and is marked `competingWork` when one starts
meanwhile (`bench/results/perf-pass/run.ps1`; `bench/README.md` lists the
tools). Before is `c43f36f4`, dev when the pass began, its binaries frozen as
`perf-pass-baseline`; after is this branch with dev merged in, built at
`3396c4b4` (rows say `a28fef02+local`, the runner's own commit).
The numbers come from one run of both in turn, before then after, the next
round after then before, five rounds (`perf-pass-end-before-r*` and
`-after-r*`; one of 150 runs, a Vulkan draw before, had competing work):
medians of each run's median tick, and Tide/C the median of each run's ratio
against the fastest C way in that run (`node
bench/results/perf-pass/summarize.mjs perf-pass-end-before
perf-pass-end-after`). A first attempt, `perf-pass-final-*`, stopped after two
rounds when another session's test suite ran for half an hour; its rows stay
in the ledger, unused (its churn on 12 threads read 0.80 ms under that suite).
Each run's binaries (SHA-256), arguments, times and competing work are in
`bench/results/perf-pass/<label>-metadata.json`.

| ms a tick (C way) | 1 thread before → after | Tide/C | 12 threads before → after | Tide/C |
| --- | ---: | ---: | ---: | ---: |
| particles, 1M (C) | 0.452 → 0.459 | 1.12× | 0.185 → 0.091 | 1.10× |
| particles, 16 snapshots kept | 0.982 → 1.022 | 1.07× | 0.655 → 0.583 | 0.93× |
| wide, 1M (C) | 1.381 → 1.502 | 1.27× | 0.789 → 0.817 | 1.17× |
| sand fixture, 1024² (C, lookup) | 1.011 → 0.969 | 2.35× | 0.217 → 0.215 | 2.90× |
| life, 1024² (C) | 0.580 → 0.421 | 5.45× | 0.199 → 0.118 | 1.53× |
| churn, 2,000 a tick (C) | 0.414 → 0.421 | 2.11× | 0.398 → 0.397 | 1.98× |
| events, 200k turrets (C) | 0.888 → 0.878 | 7.43× | 0.880 → 0.879 | 7.42× |
| n-body, 2,000 (C, SIMD) | 3.413 → 3.418 | 1.73× | 0.385 → 0.412 | 1.75× |
| buckets, 4,096 (C) | 0.0867 → 0.0619 | 8.60× | 0.0869 → 0.0619 | 11.9× |
| lookup, 16k keys, 1,024 changes (C) | 1.776 → 1.338 | 4.23× | 1.777 → 1.347 | 4.20× |
| lookup, 16k keys, steady (C) | 1.875 → 1.368 | 10.1× | 1.879 → 1.371 | 8.40× |

Wide's single thread moves between 1.33 and 1.50 ms from run to run with no
change of its code: the pass's other pairing below has it 1.475 → 1.328.
Buckets' C on 12 threads moves between 0.005 and 0.018 ms, so that ratio says
little. N-body on 12 threads is the desktop pool's choice of cache groups
trying the one group now and then (notes/schedule-and-threads.md).

Sessions (`bench_sand`, `bench_gallery`, medians of five): Sand's client
simulates 30.6 → 14.9 ms per simulated second, its update median 0.546 →
0.260 ms and p99 0.873 → 0.456, its snapshots 0.303 → 0.142 ms per second,
the server's simulation 3.04 → 1.51; Gallery's are as they were (client 1.81
→ 1.86 ms per second, update 0.072 → 0.078 ms). Replays, bytes sent, catch-up
times and end hashes (Sand 0x953b9562d90bd9bb at tick 736, Gallery
0x365586644fdce54f at tick 1733) are the same before and after. Sand's
session ticks are small and memory-bound on twelve threads, which is where
keeping a tick on one CCD pays.

The other measurements, the same day and gated the same way:
`perf-pass-pool-*` pairs the binaries from just after the desktop pool change
(`4466bdf5`, before the other two parts and dev's 24 commits merged) with the
final ones: particles, wide, sand, life, churn and n-body all within noise of
each other, so nothing merged afterwards slowed them. `perf-pass-end-only`
runs the programs with no before: versus_rollback 1.15× its dirty-block C
(1.19× with movers spread), versus_systems 1.10× at 4,096 entities a kind,
2.53× at 64 and 1.67× empty, churn 1.95-2.20× C on 1 to 12 threads, and the
hand-written drawing (Drawing against handwritten OpenGL and Vulkan, below:
Tide's totals are 1.5× C's for an empty Vulkan frame, about 4× for rects and
circles, 9× round rects, 11× cubes, 14× textured quads).

What changed, and where it's described:
- Cached list writes skip preparing a list the cache already holds writable,
  and a grid's windowed parallel loop whose step writes its own cell first
  doesn't copy its window (notes/language.md, Performance pass).
- Maps find their two lists once a lookup, hash keys of up to 16 bytes
  inline, and `tide_list_prepare` returns inline for a world's own lists
  (notes/ecs.md, Performance pass).
- Grid windows plan their row runs once and copy small runs inline, and a
  task's whole-chunk put compares and copies in one pass
  (notes/schedule-and-threads.md, Grid parallel loops, performance pass).
- The desktop pool keeps a tick on one cache group where that's quicker
  (notes/schedule-and-threads.md, Cache groups in the desktop pool): the
  12-thread gains above and Sand's session.
- Lane bookkeeping inline and the tick's threads taking tiny tasks a few at a
  time (Rollback, the schedule and thread scaling, below).
- The renderer: partial readback, shape runs, Vulkan upload memory, recording
  reads (Drawing, below).
- A correctness fix the release suite found: attached local fields were
  `restrict` while query rows wrote them (notes/language.md, Query rows reach
  attached local fields, Correction).

Where Tide stays behind, and why (profiled with `tide_sample`):
- Events, 7.4× (3.7× since: Events, second round, below): every hit resolves
  its target entity to a row (generation, table, chunk, lane) and then follows
  a chain of dependent loads; C indexes its targets directly. A C way that defers its hits as Tide's events are
  (`C, deferred` in versus_events) is 1.6× immediate C, so deferral isn't
  most of it: Tide is about 4.7× deferred C. Record size is about 15%.
  Applying them on threads doesn't help even in C (taking the hits on 4 to 12
  threads, each its own targets, 0.5 ms against 0.2 on one: every thread
  reads every hit).
- Life, 5.5× on one thread: LLVM narrows only part of the kernel (it compares
  at 32 bits where C counts sixteen byte cells at a time), and gathering a
  window and putting cells back is memory traffic C's two flat byte grids
  with a dead border, taking turns, don't have. On 12 threads it's 1.5×.
- Lookup, 4-10×, and buckets: a probe is a chain of dependent loads through a
  chunked list (directory, page, element, for the index and again for the
  entry) on a random pattern.
- Churn, 2×: entity-table cache misses, and structural changes are applied
  serially.
- Wide, 1.2-1.3×: 8 KiB lane pages streamed against C's contiguous arrays;
  stores that change nothing are already gone.
- N-body, 1.7×: C is explicitly 4-wide SIMD across bodies; tidec's 4-lane
  batch of the outer loop does vectorize (packed `sqrtps`/`divps`) but only
  partly, the rest in how the lanes are fed.
- Rollback and systems: the page hash and fixed per-task costs (below).

Proposals that need the owner, none started:
- A per-function view of a list or map (resolve heap, directory and pages
  once for a loop) would take lookups and buckets most of the way to C, but
  it is a new runtime function generated code calls.
- Events: dispatch fused with sending where one handler consumes an event,
  or applied in parallel by target; either changes how events are scheduled.
- Cache groups on Linux and Android (sysfs `shared_cpu_list`,
  `pthread_setaffinity_np`): untestable here, as WSL2 shows one L3.
- N-body: tidec emitting explicit vector code for its lane batches.
- A faster page hash (Rollback, below): changes every pinned hash and the
  protocol version. Measured and done, as the owner asked: Page hash,
  measured, below.
- Drawing: a `gpu.h` call handing out ring room so shapes are built once, and
  a quad/sprite path (Drawing, below). The renderer's quads were built
  internally in a second round (Drawing, second round, below); a sprite call
  or quad command in the list remains an API question.

Validation of the merged branch: warning-free native and web debug builds;
all 2,477 native debug CTests (the Vulkan SDK's SPIR-V checks and 36 GPU tests
under the validation layer included) and all 2,383 web debug CTests pass, run
again after the `restrict` fix; all 2,439 native release CTests pass (no
Vulkan SDK in that build). Linux, macOS, Android, MinGW and sanitizers were
not run; no CI was dispatched.

## Page hash, measured, 2026-10-20

The pass left the page hash as rollback's largest gap (`tide_hash_wide`, four
of `tide_hash`'s chains: 21 GB/s where wyhash ran 37, so 1.76× C, dirty's hash).
The owner's call: "Measure first", natively and as WebAssembly, where wasm32
has no 64 by 64 to 128-bit multiply (ordinary `-msimd128` SIMD allowed,
relaxed SIMD not), and switch only if a candidate beats the hash there was on
both. One did, and is the engine's now (notes/ecs.md, A page's hash by
stripes; notes/netcode.md, Session protocol 17).

**The tool.** `bench_hash` (`bench/hash/hash.c`, `bench/README.md`, Page
hashes) times every candidate on the shapes a world's hash reads: an 8 KiB lane
page and a 16 KiB page in cache, 512 KiB (L2) and 8 MiB (L3) of pages in a
shuffled order, 256 MiB of 16 KiB pages from memory, and 64- and 1,000-byte
runs. 31 rounds take the candidates in turn on each shape, a few milliseconds a
sample; it prints the median and the best, the best being nearest a hash's own
speed on a shared machine. Before timing, every SIMD way is checked against its
plain definition's bits on both builds. Windows 11, Ryzen 9 7900X, Clang
23.1.2; native release (RelWithDebInfo, x86-64's SSE2 baseline) and web release
under Node 24.21.0; each run under the shared gate (`gate.ps1`) with the
process pinned to one logical CPU (`ProcessorAffinity` 0x100, which the
program inherits), as unpinned runs moved by a third between runs.

**Candidates.** `chains4`, the hash there was. `chains8`, eight of its chains.
`wyhash` (final version 4, bench/versus/rollback's copy) with a 64 by 64 to
128-bit multiply, and `wyhash32` with four 32-bit multiplies in its place, as
wasm32 must. `stripes`: XXH3's accumulation (eight 64-bit sums of 32 by 32-bit
products of key-xored words, plus each word into the neighbouring sum, a
scramble every kilobyte) with keys and an end of our own; its ways: plain C
(`stripes_plain`, the definition, vectorizer off), clang's two-word vectors
(`stripes`, `pmuludq`; `_prefetch` asks for the next kilobyte; `_x2` takes two
stripes a turn as well), AVX2's four-word ones (`stripes_avx2`, `_prefetch`),
and on the web WebAssembly SIMD with two shuffles and `extmul_low`/`_high`
(`stripes_wasm`, `_x2`) or with `i64x2.mul` (`stripes_wasm_mul`, and what
clang makes of the generic vectors). `pairs`: the same with each product taken
across two words (`lo(w0) * lo(w2)` and so on), which `extmul` and NEON's
`umull` take as vectors come. `chains4_prefetch`: the hash there was with the
prefetch.

Natively, GB/s, median (best) of 31 rounds, and nanoseconds a hash for short
runs; `stripes` as the engine ships it is `engine` (AVX2, on this CPU) and
`engine_baseline` (SSE2), `chains4` the hash there was:

| | engine | engine_baseline | chains4 | chains8 | wyhash | wyhash32 | pairs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 8 KiB page, hot | 76.7 (80.3) | 39.4 (41.7) | 19.2 (20.5) | 20.1 (20.4) | 35.3 (36.2) | 8.6 (8.8) | 39.5 (41.4) |
| 16 KiB page, hot | 81.9 (83.9) | 41.8 (42.5) | 20.2 (20.5) | 20.1 (20.5) | 35.2 (35.9) | 8.7 (8.8) | 41.7 (42.6) |
| 512 KiB of 8 KiB pages (L2) | 76.8 (78.0) | 40.8 (41.5) | 20.0 (20.2) | 19.9 (20.2) | 34.9 (35.5) | 8.6 (8.8) | 40.2 (41.2) |
| 8 MiB of 8 KiB pages (L3) | 45.7 (57.7) | 37.5 (38.9) | 18.9 (19.6) | 18.8 (19.6) | 32.6 (33.6) | 8.0 (8.6) | 37.0 (39.0) |
| 8 MiB of 16 KiB pages (L3) | 74.0 (76.6) | 39.5 (40.7) | 19.6 (20.0) | 19.3 (20.0) | 33.8 (34.5) | 8.4 (8.7) | 37.8 (40.6) |
| 256 MiB of 16 KiB pages (memory) | 16.3 (18.1) | 12.8 (17.3) | 9.5 (12.0) | 10.0 (12.6) | 11.4 (14.7) | 5.8 (6.8) | 12.8 (14.3) |
| 64 B, ns a hash | 8.4 (8.0) | 8.6 (8.3) | 7.5 (7.2) | 10.1 (9.1) | 2.8 (2.7) | 11.0 (10.7) | 8.5 (8.2) |
| 1,000 B, ns a hash | 26.8 (25.4) | 39.7 (38.0) | 57.3 (55.8) | 58.9 (57.8) | 28.5 (28.0) | 120.9 (117.7) | 42.2 (40.0) |

The other native ways, 8 KiB hot: `stripes` 36.6, `_prefetch` 38.4, `_x2`
40.8 (the shipped baseline's loop), `stripes_avx2` 75.1, `_prefetch` 77.8,
plain C 9.8; from memory the prefetch is worth 12.0 → 13.6 (two-word vectors)
and 15.3 → 15.5 (AVX2), `chains4_prefetch` 10.1 against 9.5 but 17.7 in cache.

Under Node (web release, `-msimd128`), GB/s, median (best); `engine` is the
shuffle/extmul way, `stripes` clang's generic vectors (`i64x2.mul`):

| | engine | chains4 | chains8 | wyhash | wyhash32 | stripes | stripes_wasm_mul | pairs_wasm |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 8 KiB page, hot | 26.4 (27.0) | 17.4 (17.6) | 19.2 (19.6) | 9.2 (9.4) | 6.7 (6.8) | 15.9 (16.5) | 16.3 (16.7) | 28.3 (29.0) |
| 16 KiB page, hot | 26.9 (27.7) | 17.5 (18.1) | 19.6 (20.1) | 8.7 (9.4) | 6.4 (6.8) | 13.3 (17.0) | 16.7 (17.0) | 29.0 (29.9) |
| 512 KiB of 8 KiB pages (L2) | 26.2 (27.2) | 17.7 (18.2) | 19.1 (19.9) | 8.0 (9.5) | 6.5 (6.8) | 16.3 (16.9) | 16.6 (17.0) | 28.5 (29.2) |
| 8 MiB of 8 KiB pages (L3) | 20.4 (23.3) | 15.5 (16.7) | 16.4 (18.4) | 8.7 (9.0) | 6.5 (6.7) | 14.5 (15.8) | 13.6 (16.0) | 23.4 (26.0) |
| 8 MiB of 16 KiB pages (L3) | 23.3 (25.5) | 16.1 (17.2) | 17.3 (19.1) | 8.7 (9.2) | 6.5 (6.7) | 15.2 (16.3) | 15.3 (16.6) | 25.9 (27.7) |
| 256 MiB of 16 KiB pages (memory) | 11.1 (14.4) | 9.0 (11.5) | 9.5 (11.5) | 6.0 (7.1) | 5.4 (6.0) | 9.4 (10.9) | 9.2 (11.2) | 11.8 (14.9) |
| 64 B, ns a hash | 17.5 (16.9) | 23.0 (22.7) | 24.3 (23.4) | 27.0 (26.0) | 23.5 (22.9) | 17.5 (17.0) | 17.6 (17.3) | 16.6 (15.1) |
| 1,000 B, ns a hash | 60.6 (58.9) | 76.0 (74.4) | 72.1 (70.0) | 124.9 (122.7) | 170.0 (166.8) | 85.5 (83.9) | 85.4 (84.1) | 58.3 (56.7) |

Two stripes a turn on the web (`stripes_wasm_x2`) measured the same as one.
These are the last of three pinned runs each way, the same day; the best
figures of the earlier two were within a few percent of these, while unpinned
runs moved by up to a third.

**Quality** (`bench_hash --quality`, native; the bits are the same everywhere).
Avalanche (each input bit flipped for 40,000 random 8- and 16-byte keys down to
2,000 random 16 KiB pages, 512 input bits sampled on the long ones): the
largest distance of any input-bit/output-bit pair's flip rate from a half is
0.009 to 0.046 for stripes, against 0.009 to 0.049 for the hash there was and
for wyhash, which is the noise of that many pairs (about 4σ). Every one-bit and
two-bit change of a 16 KiB page (two bits 1 to 8,192 bytes apart, 2.1 million
runs), of zeros and of random bytes; the same bit (0, 1, 31, 32, 33, 62, 63 of
each word) in every pair of 64 stripes of 4 KiB of zeros (112,897 runs); zeros
of every length to 16 KiB; and a counter at two places in an 8 KiB page (2^20
values; chi-squared of the low byte 273, 255 expected): no two equal, for
stripes, chains4, chains8 and wyhash. Pairs failed: 848 equal pairs among the
one- and two-bit changes of zeros and 324 in the stripes test. Two words share
a product there, and with zeros a top bit flipped twice leaves only
`±2^31 × (the other word's key half)`, which the key's slide makes equal for
word 0 in stripes s, t and word 2 in s + 2, t + 2. XXH3's own construction,
where a word's product is its own halves', has nothing like it.

**Decision: stripes.** It beats the hash there was on every shape under Node
(1.5× in cache, 1.3–1.45× in L3, 1.25× from memory, 64-byte runs in 17.5 ns where
they took 23) and natively on all but the shortest (2× with SSE2 and 4× with
AVX2 in cache, 1.7× from memory, 1,000 bytes in 27 ns where they took 57; a
64-byte run takes 8.4 ns where it took 7.5, as eight accumulators end in nine
steps where four chains end in five). It's the only candidate that wins on
both: wyhash wins natively and runs at half the speed under Node; chains8
gains a tenth on the web and nothing natively; pairs is 5% quicker than
stripes on the web and failed the quality checks. Ways
kept: two-word vectors with the prefetch and two stripes a turn
(`tide_hash_wide_baseline`, natively), AVX2's with the prefetch where `cpuid`
finds it (x86-64; Box3D's dispatch does the same), and the shuffle/extmul way
on the web. Tried and not kept: `i64x2.mul` (a third slower than extmul under
V8, as V8 makes it three `pmuludq`), two stripes a turn on the web (no
quicker), prefetching the old chains (slower in cache, a tenth quicker from
memory), wyhash's 128-bit multiply on wasm32 (a call to compiler-rt's
`__multi3` each; four 32-bit multiplies written out are slower still).

**End to end** (`run.ps1 -Label page-hash -Before`, three alternating rounds,
frozen binaries of `4f80edd4` before and this change after; 30 runs, none with
competing work; ledger rows `page-hash-before-r*`/`-after-r*`, metadata in
`bench/results/perf-pass/page-hash-metadata.json`). Medians of round medians,
ms:

| | Before | After | |
| --- | ---: | ---: | ---: |
| Rollback, 100k movers: hashes (5), 1 thread | 0.229 | 0.120 | 0.52× |
| ...whole period, 1 thread (Tide / C, dirty) | 2.068 (1.17×) | 1.951 (1.08×) | 0.94× |
| ...hashes, 12 threads | 0.212 | 0.129 | 0.61× |
| Rollback, spread movers: hashes, 1 thread | 0.671 | 0.273 | 0.41× |
| ...whole period, 1 thread (Tide / C) | 2.804 (1.27×) | 2.391 (1.12×) | 0.85× |
| Rollback, 1M movers: hashes, 1 thread | 4.66 | 3.22 | 0.69× |
| ...whole period on 1/2/4/8/12 threads | 32.6/22.2/15.3/14.6/11.9 | 31.4/20.8/14.6/13.2/12.0 | |
| Sand: client update median / p99 | 0.291 / 0.637 | 0.259 / 0.461 | |
| ...client simulate, ms per second | 16.8 | 14.8 | |
| Gallery: client update median / p99 | 0.112 / 0.358 | 0.090 / 0.300 | |

C, dirty's own hash at 100k movers was 0.105 and 0.104 ms in the two builds, so
Tide's hashes went from 2.2× it to 1.15×. Ticks, snapshots and restores moved
within noise. Every way's digest of the worlds (computed from their contents,
not by the page hash) is the same before and after, as are the sessions'
replays, bytes sent and catch-up times; only the end hashes differ (Sand
0x953b9562d90bd9bb → 0xfc2b7b098a2836e9 at tick 736, Gallery 0x365586644fdce54f
→ 0xd756ff9c9dc087de at tick 1733).

The same programs as WebAssembly under Node (web release, the frozen `4f80edd4`
builds against this change's, three alternating rounds, each run under
`gate.ps1`; medians of the rounds, ms; `--save` doesn't reach the ledgers from
WASI, so each run's numbers and the binaries' SHA-256 are in
`bench/results/perf-pass/page-hash-web-metadata.json`): rollback at 100k
movers, hashes 0.220 → 0.159 and the period 2.753 → 2.709 (C, dirty's wyhash
0.59, slow on wasm32);
with spread movers, hashes 0.749 → 0.598 and the period 3.423 → 3.405. Sand's
and Gallery's sessions under Node are as they were (clients' update median
0.72 → 0.71 and 0.09 → 0.09 ms; a client simulates about 42 ms a second of
Sand in both), the hash being a smaller part of a slower tick there. Digests
are the same before and after, and the sessions end on the native builds'
new hashes, bit for bit.

**What moved** (the new numbers are the tests' own output, the same natively
and under Node; `PROTOCOL` 16 → 17): `tests/test_hash.c`'s four; the Sand and
Gallery quick sessions (`bench/CMakeLists.txt`: 0x6ac505971b099ca5 at tick 169
and 0xe8641c8f2826ff50 at tick 272); seven decimal pins in
`compiler/tests/CMakeLists.txt` (nested, arrays, FBX, skinned, chars, JSON,
optional fields); in `compiler/tests/e2e`, rows, random, random local order
(two fixtures), rolls, `assets_same.h`, decode, crossplatform text, and the
world hash and whole and delta bytes' digests in `local_fields_same.h` and
`local_events_same.h`; Box2D's stack, course, kit and sleep (nine) and Box3D's
stack, course, sleep and mesh (eleven), every one a world hash or a sum of
each tick's; Towers' and Sumo's servers' worlds (two each); and CRACKED's
scripted match (`prototypes/cracked`, opt-in, built apart with
`TIDE_PRIVATE_PROTOTYPES=ON`: 0x0a216d532fa6445c natively and under Node). 47
world pins in 22 files. CRACKED's pin was already stale before this change: a
build of `4f80edd4`'s page hash ends its match as 0x514280888af9724c, not the
pinned 0x0267de53757af494, with the same bullets, rounds, points and map the
new build prints (notes/cracked.md).
What didn't move, and was checked: every pin of a simulated value (the
physics packages' bodies, Box2D's own image bytes, Box3D's resident digests,
what was answered; `test_crossplatform.c`, `crossplatform.tide`, skinned
pose bits), the raw packed worlds' bytes and sizes and the delta sizes in
the local fields/events fixtures, and their sessions' bytes sent.

**Validation** (this Windows machine): warning-free native debug, web debug
and native release builds. The full native debug suite, 2,478 tests: the 32
that pin a world hash failed on exactly those checks and pass with the new
numbers, and the whole suite passes again (Vulkan SDK's validation layer and
SPIR-V checks included). The full web debug suite, 2,384 tests, passes,
pinned numbers included, so native and WASI agree on all of them. CRACKED's
64 tests pass natively and under Node in builds of their own. Native release:
the 252 tests matching `tide_tests|tidec_e2e|versus|bench` pass. Linux, macOS,
ARM64 (where NEON's way runs: CI's macOS and Android jobs), MinGW and
sanitizers need CI to confirm the pins; none was dispatched.

## Drawing, second round, 2026-10-20

Round 2 of the renderer against the handwritten baseline (`versus_draw`,
Drawing against handwritten OpenGL and Vulkan, below), internal only, as the
owner decided for quads: no Draw API, generated code or runtime function
changed. What was built is in `notes/rendering.md` (Quads, solid shapes and a
fenced flush) and `notes/drawing.md` (Recording sprites and 3D instances):

- 2D meshes' and text's triangles go to the GPU as 40-byte quad instances
  where two of them are an unturned quad of one color (120 bytes of vertices
  before), and a run of solid smooth shapes carries a 4-byte radius a shape in
  place of a 32-byte extra; both fall back exactly when the run gets anything
  else.
- Recording: a run of sprites keeps its texture's slot without hashing, a
  single 3D instance reads its transform once into the list's matrices and
  culls it there, culling's rounding allowance is worked out only for a box
  past a plane, and growing arrays is apart from what records.
- Vulkan's flush waits for a fence where it waited for the queue to go idle,
  and leaves unused command pools alone.

Every benchmark frame of the 13 workloads is the same bytes before and after
on both backends (`tide_platform_draw --bench --dump-frames`, compared byte for
byte; `versus_draw --compare` against the after frames: 0 pixels differ in any
workload, on either API).

Five gated rounds (`bench/results/perf-pass/run.ps1 -Label draw2 -Rounds 5
-Before`, before `4f80edd4`, after `273c3a2a`, each program run from both in
turn; `draw2-before-r3`'s OpenGL run had competing work), and five of the C
baseline straight after (`draw2-c`, the same `versus_draw` binary as round 1);
binaries' SHA-256 and times in `bench/results/perf-pass/draw2-metadata.json`
and `draw2-c-metadata.json`. Medians of the rounds' medians, ms a frame,
record / render + readback / total; Tide/C is total over total:

| Vulkan | before | after | C by hand | Tide/C before | after |
| --- | ---: | ---: | ---: | ---: | ---: |
| nothing | 0.000 / 0.074 / 0.075 | 0.000 / 0.053 / 0.054 | 0.000 / 0.049 / 0.049 | 1.52× | 1.09× |
| 65,536 rects | 0.268 / 0.340 / 0.605 | 0.268 / 0.329 / 0.597 | 0.057 / 0.098 / 0.155 | 3.92× | 3.86× |
| 65,536 circles | 0.253 / 0.307 / 0.561 | 0.253 / 0.289 / 0.543 | 0.057 / 0.096 / 0.154 | 3.64× | 3.52× |
| 65,536 textured quads | 1.117 / 1.025 / 2.206 | 0.915 / 0.587 / 1.518 | 0.057 / 0.095 / 0.152 | 14.49× | 9.97× |
| 65,536 cube instances | 1.529 / 0.448 / 1.982 | 1.218 / 0.425 / 1.645 | 0.034 / 0.158 / 0.192 | 10.31× | 8.56× |
| 65,536 round rects | 0.794 / 0.601 / 1.420 | 0.708 / 0.526 / 1.233 | 0.068 / 0.097 / 0.166 | 8.57× | 7.44× |
| rects, text every 1,024 | 0.255 / 0.396 / 0.651 | 0.255 / 0.386 / 0.639 | - | - | - |
| rects, a round rect every 1,024 | 0.255 / 0.476 / 0.729 | 0.254 / 0.350 / 0.604 | - | - | - |
| cubes, a matrix each (C only) | - | - | 0.183 / 0.159 / 0.343 | - | - |

| OpenGL 3.3 | before | after | C by hand | Tide/C before | after |
| --- | ---: | ---: | ---: | ---: | ---: |
| nothing | 0.000 / 0.262 / 0.262 | 0.000 / 0.254 / 0.254 | 0.000 / 0.018 / 0.018 | 14.84× | 14.41× |
| 65,536 rects | 0.267 / 0.425 / 0.693 | 0.267 / 0.424 / 0.691 | 0.063 / 0.118 / 0.183 | 3.78× | 3.77× |
| 65,536 circles | 0.253 / 0.366 / 0.621 | 0.253 / 0.365 / 0.621 | 0.063 / 0.122 / 0.188 | 3.30× | 3.30× |
| 65,536 textured quads | 1.114 / 1.576 / 2.687 | 0.912 / 0.817 / 1.741 | 0.060 / 0.115 / 0.178 | 15.11× | 9.79× |
| 65,536 cube instances | 1.488 / 0.727 / 2.217 | 1.224 / 0.731 / 1.954 | 0.043 / 0.129 / 0.167 | 13.25× | 11.68× |
| 65,536 round rects | 0.793 / 0.826 / 1.619 | 0.707 / 0.622 / 1.334 | 0.064 / 0.137 / 0.200 | 8.08× | 6.66× |
| rects, text every 1,024 | 0.255 / 0.656 / 0.911 | 0.255 / 0.656 / 0.912 | - | - | - |
| rects, a round rect every 1,024 | 0.254 / 0.608 / 0.864 | 0.254 / 0.427 / 0.682 | - | - | - |
| cubes, a matrix each (C only) | - | - | 0.149 / 0.316 / 0.465 | - | - |

The kept-data workloads, Vulkan totals: grid 0.121 -> 0.098, 65,536 lights
read whole 0.159 -> 0.152, read in part 0.139 -> 0.134, a list made each frame
0.110 -> 0.091, a moving mesh 0.346 -> 0.321 (the fenced flush); OpenGL's are
as they were (0.103-0.360). This round's before is slower than round 1's after
in a few rows (Vulkan's empty frame 0.065 there, 0.075 here) on the same
binaries' code: the machine, with other sessions' GPU work, varied between
the days' runs; compare each table's columns with each other.

Where the time went, from temporary per-phase timers (not committed; means
over 120 frames, Vulkan, before against the build of the gated A/B that
preceded the final one): textured quads' conversion 474 -> 350 µs and upload
376 -> 131 µs (7.8 MB a frame to 2.6); round rects' upload 192 -> 105 µs (3.7
MB to 1.8) while their conversion rose 257 -> 300-325 µs (each shape's extra
is still worked out, to be checked); GPU, submission and readback were about
as they were in both. OpenGL's quads gained most in their upload:
`glBufferSubData` costs more a byte there.

Tried and dropped (numbers in the notes): converting quads through
`mesh_vertex` structs compared a field at a time (slower than the triangles:
conversion 650-760 µs); one barrier call a pass with joined stage masks (no
change beyond noise); a sprite's vertices copied 8 bytes at a time (recording
0.91 -> 0.98 ms).

What remains, and why:
- Rects and circles, about 3.5-3.9 times C: recording a 44-byte command a
  shape (about 4 ns, written to memory past the L2 and read back by the
  renderer) is the floor of the draw list's format, which is public; the
  renderer's conversion (about 2 ns a shape) is close to bound by reading
  those commands; the upload is bound by the bus (1.5 MB at about 20 GB/s).
  Converting straight into the upload memory would save about 0.07 ms
  (`notes/rendering.md`, Not built: it needs a `gpu.h` call whose room lasts
  across a flush).
- Textured quads, about 10 times: recording is 0.91 ms of 1.52, 14 ns a quad,
  most of it 128 bytes of vertices and 24 of indices a quad in the list's own
  format (memory traffic and a `memcpy` call), plus the benchmark's own
  building of them; the renderer then reads them all back (about 0.36 ms).
  C writes 20 bytes once. A sprite call or a quad command in the list would
  close most of it, and is an API question.
- Cube instances, 8.6 times (4.8 times C with a matrix each): about 18.5 ns a
  recorded instance remains, the frustum test in double precision against six
  planes, the side's determinant, the mesh lookup and run merging, and 4 MB of
  transforms uploaded a frame. A float fast path for culling, exact by an
  error bound, would need float planes kept in the list (a layout change) or
  converted per call.
- Round rects, 7.4 times: 104 bytes recorded a shape (command and shape data,
  0.71 ms, memory-bound), 28 uploaded where C uploads 24.
- OpenGL's empty frame, 14 times C: the hidden window's swap, which the next
  readback waits for (round 1). Skipping it needs uploads that don't go
  through `glBufferSubData` first; not built.
- Vulkan's empty frame is 1.09 times C.

Validation: warning-free native, release and web debug builds; all 2,477
native debug CTests pass (36 `gpu` tests with Vulkan under the validation
layer and synchronization checks, OpenGL twins, `tide_spirv_shaders_valid`
with the renderer's ten shaders); release `tide_platform_draw`, `_targets`,
`_shaders`, `_skinned` and their OpenGL twins and `versus_draw` pass under the
validation layer; all 2,383 web debug CTests pass (WebGL, the D3D11 WebGL run
and the 11 WebGPU pages, which run `runs_drawn_alike` too). The draw test
counts 2,975 `ok`s on Vulkan (both devices) and 1,537 on OpenGL. Android,
Linux, macOS, MinGW and sanitizers were not run; no CI was dispatched.

## Events, second round, 2026-10-20

The pass's largest simulation gap: `versus_events` (200,000 turrets each
sending a `Hit` a tick to one of 50,000 targets, one handler taking it) at
7.4× its C. Where the time was, from `tide_sample` and the disassembly of the
release build at `4f80edd4`:

- Taking the events was 79% of Tide's tick and recording them 19%. Each event
  went round `tide_apply_from`: `tide_queue_next`, the chain's depth, a switch
  on the kind and one on the event, then the dispatcher's lookup, which read
  the target table's count, page array and first handle again for every
  event (a handler writes through byte pointers, so the C compiler can't keep
  them), all inlined into one function short of registers: about 60
  instructions an event (C's loop has 6). 32% of all samples were on the line
  after the handle check, the instructions behind it waiting.
- Records of 24 bytes an event (a `tide_command`'s head and the value), each
  head written by the row that sent it; C, deferred keeps 8.
- Memory, less than it looked: the handle check is a random read of a 400 KB
  column, but with 500 targets, all in L1, the tick took 0.40 ms where 50,000
  took 0.52 (at the third step below), and prefetching never helped.

What changed (notes/language.md and notes/ecs.md, Events in runs), each step
timed in alternating gated runs of scratch builds, Tide on one thread:

1. A system whose whole body is one Send records runs (an item of the queue,
   12 bytes an `int` event), taken in a loop of their own: 0.87 → 0.69 ms.
2. That loop reads the table's count, pages and first handle once, and the
   dispatcher is split so it calls only what follows finding the target:
   → 0.52.
3. Two calls, so the one where the target was found knows its archetype (no
   switch, no gone check), and `tide_table_column_mut` doesn't write back an
   unchanged page pointer: → 0.475.
4. The loop `noinline`, with the registers to itself, and the shared page's
   copy marked unlikely: → 0.45, about 31 instructions an event.
5. Ordinary event items back to back in a page through the same kind of loop:
   versus_events with its Send in an `if` (so not one Send alone, a scratch
   build): 1.12 → 0.92 ms.

The pair (gated, five rounds alternating before, `4f80edd4`, and after,
`4ccfc68a`; `events-r2-before-r*` and `-after-r*` in the ledgers; runner
metadata, binaries' SHA-256 and no competing work in
`bench/results/perf-pass/events-r2-metadata.json`):

| ms a tick | Tide before → after | C | C, deferred | Tide/C | Tide/C, deferred |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 thread | 0.882 → 0.439 | 0.119 | 0.187 | 7.42× → 3.68× | 4.72× → 2.36× |
| 12 threads | 0.878 → 0.435 | 0.119 | 0.188 | 7.40× → 3.64× | 4.67× → 2.32× |

On 1, 2, 4, 8 and 12 threads (`versus_events_scaling`, medians of five) Tide
went 0.878, 0.879, 0.886, 0.881, 0.883 → 0.439, 0.445, 0.444, 0.437, 0.431
ms (two of the after runs on 4 threads read 0.62-0.64), C 0.118-0.120 and C,
deferred 0.186-0.188 throughout. Churn 1 thread 0.451 → 0.415 and 12 threads
0.396 → 0.415, its generated C unchanged (12-thread runs 0.38-0.49 on both
sides). Sand's and Gallery's sessions as they were: client simulation 14.6 →
14.6 and 1.64 → 1.64 ms a simulated second, updates 0.257 → 0.256 and 0.068 →
0.069 ms, the same bytes, replays and end hashes (0x953b9562d90bd9bb at tick
736, 0x365586644fdce54f at 1733).

The other versus programs, three rounds of each in turn (`events-r2-others-*`,
metadata beside the first; its revision says `+local` for the ledgers the
first pair had written, the binaries the same): particles 0.448 → 0.447 and
0.088 → 0.089 ms on 1 and 12 threads, wide 1.468 → 1.396 and 0.809 → 0.753,
sand 0.956 → 0.981 (one after run 1.104) and 0.221 → 0.219, life 0.420 → 0.419
and 0.119 → 0.119, n-body 3.42 → 3.40 and 0.410 → 0.382, buckets 0.0619 →
0.0617 and 0.0619 → 0.0624, lookup 1.312 → 1.331 and 1.313 → 1.339, steady
lookup 1.350 → 1.339 and 1.345 → 1.343: within their noise. Of these only
sand's generated C changed, in `PlayerJoined`'s dispatch, which its runs
never reach.

Tried and dropped:

- Prefetching the targets' rows 8, 16 or 32 events ahead: slower every time,
  0.80-1.02 ms against 0.69 in the first loop and 0.52-0.54 against 0.46 in
  the last. The loop is bound by its instructions more than by memory, and
  working out where to prefetch costs half a lookup.
- Taking ordinary items one after another as found, the next one's place from
  `tide_queue_next` each time: 1.25 ms against 1.13 the way it was, on the
  scratch game with its Send in an `if` (each event waited for its place to be
  read); counting them first through `tide_queue_next`: 1.15. Counting them
  from the page's `used` (built): 0.92.
- A per-run cache of each chunk's lane pages a handler writes, written by hand
  into the generated C: 0.45 → 0.425 (6%). Not built: the handlers' columns
  would need a second way of being generated for a few instructions an event.

What's left, 3.7× C and 2.4× C, deferred:

- The loop still takes about 31 instructions an event to C's 6: checking the
  target's handle against its row (a random read C doesn't make, since C
  trusts its index, and a handle can be gone or reused by the event's turn),
  the lane page's ownership for each event (`tide_table_column_mut`: a load, a
  compare and `hashed` written), gathering and putting back the component, and
  the handler. Recording is about 0.08 ms of the 0.44.
- Sends that aren't a system's whole body (in an `if`, a function or a
  handler) still record 24 bytes each through `tide_cmd_push`, whose page's
  `used` and queue's `count` go through memory event by event: about 0.46 ms
  of the 0.92 in the scratch game. Generated code reserving a loop's room in
  the queue ahead would take most of it, which is a new runtime function
  generated code calls: a proposal for the owner, not built.
- The pass's proposals stand: dispatch fused with sending where one handler
  consumes an event, or applied in parallel by target, both changes to how
  events are scheduled.

Validation: warning-free native and web debug and native release builds; all
2,478 native debug CTests (Vulkan SDK checks and 36 GPU tests included), all
2,384 web debug CTests and the 246 native release `tidec_e2e`, `versus` and
`tide_tests` tests pass; cross-platform, random and session pins unchanged.
Linux, macOS, Android, MinGW and sanitizers were not run; no CI was dispatched.

## Rollback, the schedule and thread scaling against C, 2026-10-20

The performance pass asked for what wasn't compared with handwritten C: a
predicting client's snapshots, hashes and rollbacks, the scheduler's fixed and
per-task cost, and how every concept scales from one thread to twelve. Built
and measured on Windows 11, Ryzen 9 7900X (two CCDs of six cores, 32 MiB L3
each), Clang 23.1.2, release preset; `bench/README.md` (Rollback, the schedule
and thread scaling) describes the programs, options and baseline tables.

- **Harness** (`bench/versus/versus.c`): `--threads-list 1,2,4,8,12` runs every
  way on each count; default runs and their output are unchanged, and tables
  print sub-0.1 ms cells to a hundredth of a microsecond. A pool of fewer
  threads now wraps the platform pool's `run_some` and `more` (it used to keep
  every worker awake in every round and had neither), counting the workers in
  a round so no more than the count take part. A concept may name its tick's
  parts (`versus_desc.part_names`, `.parts`, a function per way read after each
  timed tick); their medians print beside the whole tick's with Tide/C ratios,
  and medians and means go into the saved row (`"parts"` under a way). The
  gated runner (`bench/results/perf-pass/run.ps1`) lists the new programs'
  variants and every versus program's scaling, and takes `-Revision` for a
  frozen earlier build.
- **`versus_rollback`**: a period is `--every` ticks, each kept into a ring of
  `--kept` worlds and hashed, then a restore of the world `--back` ticks ago and
  those ticks run again (kept again, not hashed), and a hash of the end checked
  against the first. Tide uses `tide_world_copy`, `tide_world_tick_on` and the
  session's hash (`hash_world_on` with a pool). C copies one block whole with
  `memcpy` and hashes it with wyhash; C, dirty keeps 16 KiB blocks with versions
  its loops bump when they change a bit, copies only blocks whose versions
  differ and rehashes only stale ones. Digests cover the live world, the ring's
  world before the latest tick and the count of mismatched hashes (zero), so
  every way keeps the same ring. Not covered: packing, deltas, inputs and the
  network; replayed ticks are not hashed, as a client hashes a tick when it's
  confirmed.
- **`versus_systems`**: 64 systems over 16 two-float components in four kinds
  (each component in two kinds), twelve independent lanes of four systems and a
  band ten deep; `--count` from 0. The kernels are memory-bound, deliberately
  cheap: what's measured is the tick around them. C runs the same loops in
  order, or in precomputed stages on `versus_for` from 16,384 entities a kind,
  where it measured faster.
- Tests: `versus_rollback`, `_spread`, `_deep` (`--kept 3 --back 5 --every 1`),
  `versus_systems` and `_empty`, native and web, `--quick` (forced C splitting).

Baseline: three gated rounds at `e66b6477`, `coverage-baseline-r1..r3` in
`bench/results/versus.jsonl`, runner metadata (arguments, binary SHA-256s,
competing work) in `bench/results/perf-pass/coverage/baseline-metadata.json`;
round 2 of the million-mover scaling run overlapped other builds and is marked.
Medians of round medians, ms a period, one thread:

| Rollback, 100k movers (25% moving, first) | Tide | C | C, dirty | Tide/C | Tide/C, dirty |
| --- | ---: | ---: | ---: | ---: | ---: |
| Period | 1.813 | 2.166 | 1.544 | 0.84 | 1.17 |
| 12 ticks | 1.607 | 0.882 | 1.244 | 1.82 | 1.29 |
| 12 snapshots | 0.026 | 0.816 | 0.180 | 0.03 | 0.14 |
| 5 hashes | 0.180 | 0.345 | 0.102 | 0.52 | 1.76 |
| 1 restore | 0.0018 | 0.104 | 0.014 | 0.02 | 0.13 |
| Spread movers: period / ticks / hashes | 2.506 / 1.788 / 0.631 | 2.107 / 0.881 / 0.344 | 2.764 / 1.242 / 0.330 | 1.18 | 0.91 |
| 1M movers, 40k turrets: period / ticks / hashes | 27.76 / 22.85 / 3.90 | 32.11 / 14.93 / 4.64 | 25.88 / 19.90 / 1.21 | 0.85 | 1.08 |

On 1, 2, 4, 8 and 12 threads the million-mover period is Tide 27.8, 22.3, 16.5,
13.6, 12.9 ms; C 32.1, 30.7, 24.8, 21.9, 22.2; C, dirty 25.9, 17.6, 12.7, 9.9,
10.9. Systems at 0/64/4,096/16,384/65,536 entities a kind are 1.50/3.13/1.12/
1.14/1.36× C on one thread; at 16,384 Tide is 0.258, 0.199, 0.136, 0.202 and
0.308 ms on 1/2/4/8/12 threads (0.87× C at 4) and at 65,536 1.292, 0.817,
0.488, 0.526, 0.465. Every versus program's curve is in `bench/README.md`.
Past six threads this machine's curves mostly measure traffic between its two
CCDs, as the harness can't choose cores: memory-bound loops (particles,
systems) are fastest on four to six threads in both languages.

What the parts show, and where the time went (the coordinator's sampling
profiler, `tide_sample`, on Tide-only builds of the fixtures):

- Snapshots and restores cost Tide 30–50× less than whole copies and 5–7× less
  than versioned blocks: they share pages. The cost moves into the ticks: with
  a ring kept, every chunk a system changes is written apart into new pages
  and compared with the shared ones (`tide_table_lanes_end`), and Tide's 12
  ticks take 1.82× C's in place. Move's rows function alone is close to C's
  loop (about 1.1–1.2×); the rest is the page comparisons and copies (about 15% of
  Tide's period in the C runtime's `memcmp`/`memcpy`), Aim's rows (a system
  that writes a list: its rows don't vectorize and each calls
  `tide_scratch_reset` and `tide_heap_flush`), and page taking and giving.
- The hash: per changed page Tide is as incremental as C, dirty, and slower
  only by its function: `tide_hash_wide` runs at 21 GB/s here where wyhash
  runs at 37 (a scratch microbenchmark, 8 KiB to 4 MiB in cache; an
  XXH3-style SSE2 loop ran 1.4–1.9× `tide_hash_wide` in a noisier run), which
  matches the 1.76× at 100k movers. At a
  million movers it's 3.3×, about 8 GB/s, which fits new pages coming from
  memory each tick; not measured apart.
- Systems: with 64 entities a kind about a quarter of the samples were in
  `tide_table_lanes_shared`/`_begin`/`_end`; with 65,536 the loops are
  memory-bound in 8 KiB lane pages (one per 2,048 rows) where C streams whole
  arrays, and the first touch of each page's header shows (`lanes_shared`).
  On threads, 12 workers spent 14% of their samples looking for work
  (`work_once` scanning every system from the first) and 4% counting finished
  tasks, with 1,024 tasks a tick of about 0.25 µs each at 16,384 a kind.

Optimizations kept (engine/src/jobs.c and tide/table.h; notes/ecs.md and
notes/schedule-and-threads.md have the contracts):

- Lane bookkeeping inline for lanes the table alone has, with shared-lane work
  in per-file `noinline` helpers: systems at 64 a kind 4.8 → 3.9 µs a tick
  (alternating runs; 4.1 with everything inline, which grew the executable
  more), at 4,096 65.2 → 63.8 µs. Executable +34 KB (6%).
- On threads: cheap tasks taken a few at a time (`BATCH_WORK`), the search
  for work starting at the first system with anything left, and each system's
  state on its own cache line: systems at 16,384 a kind 0.20 → 0.175 ms on
  2 threads and 0.14 → 0.12 on 4 (alternating runs; 6 and 12 threads vary
  more than that between runs). `jobs_cheap_tasks_are_taken_a_few_at_a_time`
  pins the takings.

Two gated rounds alternate the frozen baseline binaries with the optimized
ones (`coverage-pair-before-p1`, `-after-p1`, `-before-p2`, `-after-p2`; their
runner metadata is in `bench/results/perf-pass/coverage/`). The machine was
busy with other sessions' builds and suites and the owner's own work: round
1's before pass is visibly slower than the baseline in its C ways too, and
three of its runs are marked as overlapping builds. Round 2, the cleaner,
before → after, Tide ms a tick (best C before → after in brackets):

| Program | 1 thread | 2 | 4 | 8 | 12 |
| --- | --- | --- | --- | --- | --- |
| Systems, 64 a kind | 0.0048 → 0.0039 (0.0015) | | | | |
| Systems, 4,096 a kind | 0.0674 → 0.0630 (0.0591 → 0.0573) | | | | |
| Systems, 16,384 a kind | 0.268 → 0.249 (0.231 → 0.225) | 0.206 → 0.171 (0.179 → 0.170) | 0.143 → 0.114 (0.177 → 0.152) | 0.304 → 0.169 (0.360 → 0.288) | 0.244 → 0.301 (0.279 → 0.352) |
| Systems, 65,536 a kind | 1.379 → 1.227 (0.907 → 0.938) | 0.863 → 0.866 (0.561 → 0.656) | 0.492 → 0.407 (0.395 → 0.422) | 0.904 → 0.415 (0.834 → 0.588) | 0.768 → 0.349 (0.879 → 0.640) |
| Rollback, period | 1.990 → 1.812 (C, dirty 1.727 → 1.495) | | | | 1.859 → 1.769 (1.714 → 1.852) |

Systems at 64 a kind go from 3.20× C to 2.60×, and from 1.14× to 1.10× at
4,096, as in the alternating runs above; on 2 and 4 threads at 16,384 a kind
Tide is 17–20% faster and moves from 1.15× to 1.00× and 0.81× to 0.75× C. At 8
and 12 threads both languages' times move by up to half between passes, so
those cells say nothing about the change. The rollback period and the other
programs' curves (particles, wide, sand, life, n-body) change within what C's
own times moved between the passes; nothing there is claimed. The paired
rows' revisions were first recorded wrongly: `run.ps1`'s `-Revision` and its
`$revision` were one variable (PowerShell names ignore case), so the before
rows said `046be867`; the parameter is now `-BuiltFrom`, and the before rows
and their metadata say `e66b6477`, the build they ran. A final gated paired
measurement of the merged branch is the coordinator's.

Tried and dropped: generated apart rows functions that tracked, lane by lane,
whether any row changed a bit (as C, dirty does), so unchanged lanes gave
their page back without `tide_table_lanes_end`'s comparison. The rollback
period went 1.584 → 1.649 ms on 100k movers (three alternating runs each; the
tracking cost more than the comparisons of pages still in cache) and was
within noise at a million, so the codegen change was reverted. Removing Aim's
per-row `tide_scratch_reset`/`tide_heap_flush` calls by hand in generated C
(safe for that body only) took the ticks from 1.66 to 1.58 ms, an upper bound
for making those calls cheaper.

Remaining gaps, largest first, with the best explanation:

1. The page hash's speed (1.76× C, dirty; 3.3× at a million movers). A faster
   page hash (wyhash's 64×64→128 multiply, about 1.75× here, but emulated on
   wasm32; or XXH3's 32×32→64 SIMD multiplies, about 1.2–1.5× here at SSE2 and
   native on wasm SIMD) would change every pinned world hash and `PROTOCOL`, as
   `tide_hash_wide` did on 2026-10-07: the owner's call, with web throughput
   measured first. Done the same day, after measuring (Page hash, measured,
   above): 1.15× C, dirty's hash at 100k movers.
2. Ticks under a kept ring (1.8–2.0× C in place): writing every changed
   chunk's lanes apart and comparing them afterwards is the price of sharing.
   Tracking changes in the loop didn't pay (above). Writing in place when only
   a few rows change would need a different page scheme.
3. Per-row costs of systems that touch text or lists: two calls a row
   (`tide_scratch_reset`, `tide_heap_flush`) where nothing was made or let go,
   about 5% of the rollback ticks here; inline fast paths in `tide/text.h` and
   `tide/heap.h` (a thread-local compare, a `pending` test) would recover most
   of it without new generated calls.
4. Small worlds: 2.6× C at 64 entities a kind after the change, about 20 ns a
   chunk-task of fixed cost (task dispatch, scratch mark, lanes, the rows
   call) against C's direct loops.
5. Big memory-bound worlds: 1.3–1.4× C at 65,536 a kind, from 8 KiB lane
   pages against contiguous arrays.
6. Thread scaling past one CCD: shared by C; the platform pool's topology is
   the coordinator's (platform/src/jobs.c).

Validation on this branch: native release and web debug build every target
warning-free; 247 native release tests (all `tidec_e2e_*`, `tide_tests`,
`tide_platform_jobs`, every `versus_*` and `bench_*`) pass but one, and 47 web
debug tests (`tide_tests`, platform jobs and web threads, rows, world-set and
schedule fixtures, every `versus_*`) pass. The one,
`tidec_e2e_query_local_fields` (two checks of attached local fields) failed in
the release build with this branch's engine changes reverted too, and passes
on web debug: it predates them (a `restrict` on attached local fields that
query rows also write; fixed on the merged branch, notes/language.md, Query
rows reach attached local fields, Correction). The full native and web debug
suites were not run here; the coordinator ran them on the merged branch.

## Drawing against handwritten OpenGL and Vulkan, 2026-10-20

The owner asked for a performance pass comparing each part of the engine
with hand-coded optimal C for the same case. For drawing, the missing
coverage item was a handwritten graphics baseline. `versus_draw`
(`bench/draw/`, desktop only; `bench/README.md`, Drawing) now draws
`tide_platform_draw --bench`'s nothing, 65,536 rects, circles, textured
quads, cube instances and round rects by hand, in OpenGL 3.3 core
(`draw_gl.c`) or Vulkan 1.3 (`draw_vk.c`), as an expert writes these cases: a
static quad or cube, one instance buffer written straight into GPU-visible
memory, one pipeline and one instanced draw a workload, minimal state, one
pixel read back. Same 256 by 352 target, 20 warmup and 100 measured frames,
same shapes, colors, camera and timing split (record; render + readback;
total). Its frames are byte-identical to Tide's on both APIs for all six
workloads (`versus_draw --compare` against `tide_platform_draw --bench
--dump-frames`). Choices measured while writing it: OpenGL's instances are
written through an unsynchronized map (orphaning with
`GL_MAP_INVALIDATE_BUFFER_BIT` had NVIDIA's driver write 65,536 rects in 0.33
ms instead of 0.05; OpenGL 4.4's persistent mapping matched the
unsynchronized map; `glBufferSubData` cost about 0.18 ms more); Vulkan's are
in device-local host-visible memory (65,536 rects 0.146 ms a frame against
0.18-0.20 in host memory). The baseline re-records its command buffer every
frame and doesn't overlap frames, as Tide's benchmark doesn't. It also draws
the cubes with a whole matrix each, Tide's data, as a seventh workload. Rows
have `"competitive_baseline":true` and `"way":"C"` with the API and device;
`node bench/compare.mjs draw --tide <label> --c <label>` prints them side by
side. `tide_platform_draw --bench` gained `--only <n>` and `--dump-frames`.

| Vulkan, ms | Tide before: record / render / total | Tide after | C by hand | Tide / C before | after |
| --- | ---: | ---: | ---: | ---: | ---: |
| nothing | 0.000 / 0.137 / 0.137 | 0.000 / 0.065 / 0.065 | 0.000 / 0.047 / 0.047 | 2.50× | 1.39× |
| 65,536 rects | 0.338 / 0.740 / 1.075 | 0.265 / 0.325 / 0.590 | 0.057 / 0.090 / 0.147 | 7.60× | 4.01× |
| 65,536 circles | 0.339 / 0.716 / 1.054 | 0.252 / 0.284 / 0.536 | 0.057 / 0.088 / 0.145 | 7.36× | 3.71× |
| 65,536 textured quads | 1.104 / 2.037 / 3.160 | 1.100 / 0.905 / 2.005 | 0.057 / 0.089 / 0.146 | 22.54× | 13.70× |
| 65,536 cube instances | 1.580 / 0.605 / 2.193 | 1.491 / 0.414 / 1.904 | 0.034 / 0.147 / 0.181 | 12.57× | 10.52× |
| 65,536 round rects | 0.796 / 1.499 / 2.294 | 0.786 / 0.544 / 1.331 | 0.068 / 0.089 / 0.158 | 14.96× | 8.44× |
| rects, text every 1,024 | 0.340 / 0.800 / 1.139 | 0.252 / 0.372 / 0.624 | - | - | - |
| rects, a round rect every 1,024 | 0.344 / 0.897 / 1.242 | 0.252 / 0.439 / 0.693 | - | - | - |
| cubes, a matrix each (C only) | - | - | 0.183 / 0.149 / 0.333 | - | - |

| OpenGL 3.3, ms | Tide before: record / render / total | Tide after | C by hand | Tide / C before | after |
| --- | ---: | ---: | ---: | ---: | ---: |
| nothing | 0.000 / 0.172 / 0.172 | 0.000 / 0.144 / 0.145 | 0.000 / 0.012 / 0.012 | 9.14× | 11.75× |
| 65,536 rects | 0.337 / 0.747 / 1.084 | 0.266 / 0.403 / 0.669 | 0.055 / 0.110 / 0.167 | 6.07× | 4.00× |
| 65,536 circles | 0.338 / 0.695 / 1.037 | 0.252 / 0.358 / 0.610 | 0.057 / 0.112 / 0.174 | 5.99× | 3.51× |
| 65,536 textured quads | 1.105 / 2.237 / 3.343 | 1.105 / 1.421 / 2.522 | 0.055 / 0.109 / 0.164 | 20.31× | 15.35× |
| 65,536 cube instances | 1.586 / 0.723 / 2.321 | 1.488 / 0.694 / 2.178 | 0.031 / 0.129 / 0.159 | 14.32× | 13.67× |
| 65,536 round rects | 0.801 / 1.591 / 2.395 | 0.787 / 0.780 / 1.567 | 0.058 / 0.127 / 0.189 | 12.59× | 8.28× |
| rects, text every 1,024 | 0.338 / 0.962 / 1.304 | 0.252 / 0.637 / 0.893 | - | - | - |
| rects, a round rect every 1,024 | 0.344 / 0.924 / 1.271 | 0.253 / 0.588 / 0.844 | - | - | - |
| cubes, a matrix each (C only) | - | - | 0.144 / 0.299 / 0.447 | - | - |

Medians of three gated runs' medians, ms, Ryzen 9 7900X / RTX 4080 SUPER
(NVIDIA 617.42) / Windows 11 / Clang 23.1.2, release. Before is `b5ec1a0a`
(`perf-draw-before-r1..3`), after is `18b76c53` (`perf-draw-final-r1..3`, its
binaries; the tree had uncommitted documentation, hence `+local`), each with
Tide on both backends and C in both APIs alternating; C is the same binary in
both, and each ratio is against its own run's C (C's after column shown). The
kept-data workloads (grid, lights, moved mesh) have no C counterpart and are
in the ledger; all five are faster on both backends (Vulkan totals 0.17-0.44
-> 0.10-0.32 ms, OpenGL 0.12-0.41 -> 0.09-0.34), mostly from the readback.
Tide's record is its draw list; its render part converts, uploads, draws and
reads back the pixels asked for. C's record writes instances into GPU memory.
Compare totals. C's OpenGL empty frame moved between runs (0.019 before,
0.012 after), so that ratio says little; Tide's 0.172 -> 0.145 is mostly its
hidden window's swap (below).

What changed (`notes/rendering.md`, Readback, upload memory and runs of
shapes; `notes/drawing.md`, Recording reads what its caller just wrote):
`tide_platform_read_pixels` reads only the box around its points (Vulkan's
whole-target read and swizzle was an eighth of the benchmark's own CPU
time); runs of plain and smooth shapes convert in one loop each and colors
convert without branches; Vulkan's per-frame upload ring lives in
device-local host-visible memory; recording reads a call's color and
transform a float at a time, as Windows passes them by address and a wide
load over the caller's narrower stores waits for them. Every one of the 13
workloads' frames is the same bytes before and after on both backends.

Tried and dropped, with numbers in those notes: OpenGL swapping the hidden
window only when a frame drew in it (the empty frame 0.131 -> 0.034 ms, but
uploads 1.5-5 times slower: NVIDIA recycles `glBufferSubData` memory at
swaps), a cache of converted mesh corners (quads' conversion 0.82 -> 1.4
ms), and word-at-a-time copies of just-built vertices and shapes (no gain or
slower). Profiling used the coordinator's sampler (`bench/profile/sample.c`
on the performance-pass branch) and temporary per-phase timers.

What remains, and why (Vulkan, after; the parts of a frame are from the
temporary per-phase timers, means over 120 frames):
- Rects and circles, about 4 times C: two passes. Tide records a 44-byte
  command through an exported call (about 4 ns a shape), then converts each
  to a 24-byte instance (about 0.14 ms for 65,536) and copies those into the
  upload ring (about 0.085 ms), which the GPU copies again before drawing. C
  writes 20-byte instances once (0.057 ms). Building instances straight into
  GPU-visible memory would need an upper bound on a list's shapes and a
  `gpu.h` call that hands out room in the ring.
- Textured quads, about 14 times: the generic mesh path. A quad is recorded
  as 4 vertices of 32 bytes and 6 indices (about 17 ns), and expanded into 6
  vertices of 20 bytes (7.8 MB a frame: about 0.6 ms converting, 0.4 ms
  uploading). C sends one 20-byte instance a quad. Recognising quads, or a
  sprite call, would be an API or renderer design question for the owner.
- Cube instances, about 10.5 times: about 23 ns a recorded instance (mesh
  lookup, frustum culling in double precision, a 64-byte transform, its
  determinant for the side drawn, run merging) and 4 MB of transforms a
  frame where C's positions are 0.75 MB. With Tide's data (a matrix each)
  C takes 0.33 ms in total, so most of the gap is the recording path.
- Round rects, about 8.4 times: 104 bytes recorded per shape (the command
  and the shape's own 60), converted to 56 (instance and extra) and
  uploaded, against C's 24.
- OpenGL's empty frame stays near 0.15 ms against C's 0.01-0.02: Tide's frame
  loop swaps the hidden window between frames, outside the timed part, and
  the next readback waits for that swap (C swapping the same way measured
  0.025 -> 0.111 ms); skipping it was the setback above.
- Vulkan's empty frame (0.065 ms against C's 0.047) is most likely its
  submission path: a command buffer a pass with its barriers, and
  `vkQueueWaitIdle` where C waits for one fence. Not measured apart.

Measurement hygiene: every timed run, exploratory ones too, held the
shared `Local\TideClaudeContinuationBenchmark` mutex after a quiet period
with no builds, tests or benchmarks; the scratch gate also waited for any
other process using more than half a core (other agents' game runs), except
one Claude Code `pwsh` of another session that had spun a core since
2026-10-16, which was running for before and after alike. The runner
(`bench/results/perf-pass/run.ps1`, which gained the Vulkan baseline entry)
has to be invoked in-process (`& ./run.ps1 -Only a,b`): through `pwsh -File`
the list arrives as one string and nothing runs. An after run labelled
`perf-draw-after` (Tide) / `perf-draw-after-c` (C, rerun separately when
LLVM was briefly uninstalled from the machine and the baseline couldn't be
relinked; the identical frozen binary was used) ran under visibly more noise
(p95s two to three times the before run's) and is kept in the ledger but not
used for the table. Other desktop activity and clocks were not controlled.

Validation: warning-free native and web debug builds with Clang 23.1.2 and
Node 24.21.0; all 2,455 native debug CTests pass (36 `gpu`, Vulkan under the
validation layer with synchronization checks, and OpenGL twins, including
the new `versus_draw` and `versus_draw_opengl`, and `bench_harness`, which
checks the draw comparison on fixture rows), and all 2,362 web debug CTests
pass (WebGL, the D3D11 WebGL run, and 11 WebGPU pages). Release
`tide_platform_draw`, `_targets`, `_shaders` and `_skinned` pass on Vulkan
under validation and on OpenGL after each change, and every benchmark frame
was compared byte for byte before and after. Android, Linux, macOS, MinGW
and sanitizers were not run; no CI was dispatched. The Vulkan upload ring's
device-local placement is checked on this NVIDIA GPU alone; integrated and
mobile GPUs, and MoltenVK, take the same path through their own memory types.

## O2 versus O3 on the external stress test, 2026-10-12

The owner requested an optimization-level benchmark after approving optimized
engine code in development builds. At `0e21a96c`, identical unoptimized caller
objects exercise the unchanged 2,500-character private FBX fixture against
`-O2 -g` and `-O3 -g` engine libraries, retaining assertions, no fast-math and
no FMA contraction. Five alternating process pairs per platform run 30 warmup
and 300 measured 60 Hz manual-world frames, covering idle/run/jump. All twenty
rows and 6,000 measured frames are kept in
[optimization-levels](../bench/results/optimization-levels/README.md), with
input/source/library/binary identities, scripts, summaries and core-test logs.

On Windows/Ryzen 9 7900X/Clang 23.1.2, median-of-process-mean view recording
is 20.615984 -> 21.646871 ms: O3 is 5.00% slower, and every native pair is
slower (median paired ratio 1.0468). Node 24.16.0 WASI is 28.705785 ->
28.675940 ms (-0.10%), within observed variation. Actual combined tick/hash/
view/preparation intervals are native 20.989503 -> 22.023309 and WASI
29.257243 -> 29.227485 ms. This workload gives no reason to change O2;
production defaults remain unchanged. GPU, display wait, interpolation
snapshots, rollback, networking and Rooms UI are excluded; no FPS is inferred.

The named gate/90-second quiet guard waited through eight detections of other
build/test work before runtime timing. No competing work was detected during
measured processes. Other desktop activity and clocks remain uncontrolled.
A subsequent five-pair cold-engine compilation batch holds the gate and
checks before/after each build; twelve compiler jobs, warm tools/filesystem,
configuration/caller compilation/final links excluded. Medians are native
1.487 -> 1.508 s and WASI 1.278 -> 1.344 s; these small noisy
differences do not establish a general compilation penalty. Earlier setup
build rows precede the quiet guard, are retained and explicitly excluded.

All runs match world hash `818c38d6c6daad37` and accumulated active integer
palette/influence texture hash `aef3539b6e00d762`, with state mask 7, 2,500
characters, one draw command and two active integer textures. Separate O3
core-test builds with optimized callers pass 435/435 on native and WASI,
including unchanged exact math/random/pose pins. The harness builds warning-free
on native/WASI and the analyzer verifies every runtime/compile pair and digest.
No all-platform O3 rollout, full-suite rerun, CI dispatch or deployment was
performed for this measurement-only work.

## Production retained assets and transfer checks, 2026-10-11

The owner asked to finish integration and put it on dev after the standalone experiments below. Production now retains stable immutable content across field copies/snapshots/reload and detaches on write, including ordinary asset values. Already-owned reset storage is reused; same known-ID reassignment does no work. Production networking negotiates exact pack identity, sends known references or sparse asset-relative chunks only when smaller, and retries self-contained state when decoding fails. Raw saves include each retained payload once. This supersedes the earlier experiments' *production integration gaps*; their timing claims and deferred adverse-workload timing gate remain separate.

The unchanged test project 100-character project runs 1,200 deterministic ticks and prepares one 100-instance frame. Native and WASI each retain one 114,224-byte animation payload with 100 leases, in a 6,480-byte match heap. Self-contained raw world bytes are native 128,440/web 128,392 (the local save header still includes platform storage layout). Known-pack whole-world transfer is 6,258 bytes versus 120,482 self-contained: 94.8% fewer bytes. Simulation hash `b63eb72b0cc75f1c`, prepared palette hash `ab1b21c3dd4b57f1` and both packet hashes agree exactly. Both platforms decode each other's packets, including full packets after unload. A fresh native hidden three-frame capture also renders the project. These are structural sizes and exact correctness checks, not FPS, CPU timing or real join traffic/latency measurements.

The machine remains busy with other work; the owner deferred timing tests. No production speedup or ordinary-container overhead claim follows from this run. The earlier read-only prototype gain is encouraging, but production timing of cold detachment, owned reset/edit, read-only reassignment, hashing, views and encode/decode remains pending. Comparing both candidate encodings costs CPU only on eligible asset-origin transfer pages; end-to-end measurements must include it. Sources, structural rows and reproduction are in [asset-production](../bench/results/asset-production/README.md). Full native/web and docs validation results are recorded there once complete. No CI, sanitizers or other desktop/mobile platforms were run for this integration.

Production integration validation above passes all 2,189 native and 2,158 web debug CTests, including browser/GPU coverage, plus the docs build. Initial full-suite failures exposed a local-borrow lifetime issue (retired-pool lookup) and the invalid grid-header scan; both are corrected and covered. Descriptor and portable-wire hash pins were updated only after native/WASI agreement. Later dev integration validation is recorded separately.

Integration with newer dev (`39fe3e4f`, optional fields/function task starts/request timeouts) builds every native/web target warning-free and passes 112 native plus 104 web overlapping CTests, including the new features, asset/container ownership, sessions, migration/reload and ordinary sand/gallery controls. The docs build passes again. The asset fixture now stores, reads, clears and retains an asset-backed optional list through snapshots/transfers. Descriptor authentication uses a cached sum/count updated only on lease changes, preserving all pinned hashes; heaps with no asset dictionary avoid the new registry validation allocation/walk. The private project check rerun keeps every structural number and simulation/palette/packet hash unchanged, including both foreign packet decodes after unload. Its source/binary/input identities are refreshed in the artifact directory. A later clean merge of unrelated camera/prototype/docs work does not require repeating these checks.

## Asset-relative value encoding, 2026-10-11

The owner asked to try asset IDs plus changes for saves/transfers, especially
new connections. A standalone C byte-value codec registers the exact immutable
baseline by SHA-256, encodes an unchanged known reference by ID, and uses the
existing delta codec's XOR/unchanged-region compression against the asset for
owned values. Full encoding uses that same codec without a baseline. The smaller
complete full/patch frame wins, including ID overhead. A receiver with that exact
asset version needs no prior world or edit history, reconstructs ordinary owned
mutable bytes and verifies their hash; missing/wrong IDs fail and the independent
full form works without an asset. Production compiler/runtime/protocol, installed
package and user game are unchanged; this is no approved production wire format.

For the first canonical `movementAnims` model blob in the owner's frozen pack
(114,224 bytes), existing compressed full encoding is 107,471 bytes. An unchanged
known reference is 37, owned unchanged 50, one-byte edit 59, and 64 sparse edits
441 (full 107,482). Replacing 4 KiB with deterministic noise is 4,160 versus
107,516; a constant-XOR block compresses to 300 versus 107,247. Dense replacement
uses full at 114,383 bytes, and zeros use full at 158. Appending 257 repeated bytes
is 313 versus 107,478; truncation is 55 versus 107,298. Middle deletion shifts the
remaining bytes and still needs 57,012 versus 107,737: no edit-script compressor
is implemented. The 16-byte reference control is adverse (37 versus 35 full),
while its owned form chooses full. These are exact value-frame bytes rather than
raw-size ratios, whole-world/save sizes, actual join traffic/time or FPS.

Warning-free native/WASI builds and all 38 value cases pass: twelve workloads on
each of 1 MiB noise, repeating-pattern and private animation-byte fixtures, plus
two tiny-value controls. Every reconstructed byte and logical length is checked,
receiver edits leave the asset unchanged, and complete output rows (including
encoded-message SHA-256s) agree across platforms. Each executes 11,252 rejection
assertions for cut frames, trailing bytes, invalid modes, corrupt result hashes,
missing/wrong versions and an oversized logical length; failures preserve caller
output/guards. An initial fixture decoder used uninitialized output, contrary
to `tide_delta_get`'s zeroed-buffer contract; the growing-value check exposed it,
and the final decoder uses `calloc`. No timing evidence came from that run.

The owner has deferred runtime timing measurements while the machine is busy.
No clocks were recorded in this batch. The optional guarded timing runner and
analyzer are ready, with alternating encode/decode order, hashing/compression/
allocation inside timing, and exact message/value checks outside it. Encoding
both candidate forms may cost more CPU; existing eligible joins already reuse
initial-world pages, so an end-to-end comparison remains necessary. Persisted
provenance, stable registry/lifetimes and reload, exact world/allocator/hash
reconstruction, save compatibility, missing-asset recovery, nested/typed values
and all mutation paths remain integration gaps. No production suites, browser/
GPU, other platforms, sanitizers or CI were rerun for these standalone artifacts.
Sources, raw rows, input/library/binary identities, byte-size table, verifier and
reproduction are in
[asset-relative-delta](../bench/results/asset-relative-delta/README.md).

## Owned storage reuse after asset writes, 2026-10-11

The owner asked to investigate the asset-sharing prototype's bulk reset/edit
regression. The naive policy releases an owned list on asset assignment, then
allocates another on the next write before the pending old blocks are flushed.
A scoped candidate copies the asset into an already-owned destination through
the existing `tide_list_set`; empty/still-shared destinations retain the asset
reference and detach on first write. Ordinary owned sources are unchanged.
Only known-asset assignment adds an ownership check; there is no data comparison,
new runtime entry point, allocator/layout change or production storage change.

Instrumented native 16 KiB reset/edit runs confirm the mechanism: naive has
192 pending blocks after assignment and 6,291,456 dirty bytes before hashing;
baseline/reuse each have zero pending blocks and 3,145,728 dirty bytes. Reuse
restores the original 3,146,600-byte heap high-water mark from naive's 6,293,096,
with original heap hash and identical independently checked final values.
These diagnostic clocks were collected under competing work and are not speed
evidence. All 27 WASI checks pass across three policies and nine workloads,
including 4/16/64 KiB reset/edit, fresh first-write, ordinary owned copies/edits
and the unchanged 100-character grid. Every retained snapshot is hash-checked
before/after mutation; assets and every list's expected values are checked.
Native diagnostic values/layouts agree with their three WASI counterparts;
grid semantic/palette outputs agree across all WASI policies.

After continuous work in other checkouts caused a 45-minute quiet-guard timeout,
the owner explicitly deferred timing/tests to later and requested merging this
experiment. The restarted timing runner was stopped; neither attempt produced
a comparison row. No speedup, ordinary-list overhead or preservation of the
previous grid timing gain is established for this candidate. The rotated
81-row native comparison, full native/WASI comparison and timing analysis remain
ready to run later. The existing correctness/mechanism/export verifier passes.
No full production suites, browser/GPU, other platforms, sanitizers or CI were
rerun for these standalone artifacts; production code is unchanged.

The policy keeps once-edited destinations owned even when later repeatedly
assigned assets without editing. That retains original copy/hash costs instead
of recovering naive sharing's read-only benefit; `written-then-read` is included
in the deferred comparison. Stable identities/pack lifetimes, reload, portable
reference packing, nested containers and all mutation paths remain prerequisites
for a production sharing implementation. This is a measured allocation-mechanism
fix in a prototype, with its runtime performance gate still pending. Sources,
checks, diagnostic counters, raw identities, reproduction scripts and the
checks-only verifier are in
[asset-owned-reuse](../bench/results/asset-owned-reuse/README.md).

## Asset sharing ownership gate, 2026-10-11

The owner approved considering known asset sharing with detach-on-write for
ordinary asset values as well as immutable animation data, and required proof
before adopting the broader storage change. A scratch generated-code/C-wrapper
experiment retains current pack handles until writing; no production compiler,
runtime, installed package or user game source is changed. It measures ownership
placement, not a complete stable-reference/reload implementation.

Three alternating release pairs of the unchanged 100-character game, with
one pre-tick snapshot retained, reduce the median of process-mean CPU
tick+hash+view/preparation sums from 4.139521 to 1.023344 ms (75.3% lower).
Every pair improves, with ratios 3.87x/4.06x/4.16x. Tick/hash/views are separately
1.633971/0.879640/1.625910 -> 0.010648/0.000272/1.011959 ms; retaining the
snapshot separately is 0.022408 -> 0.000112. Packed native world size is
13,117,656 -> 7,256 bytes. All game/palette digests agree across both variants
and native/WASI. Raw world hashes intentionally differ across representations.
This excludes GPU rendering, networking, restore/replay, Rooms UI and session
startup; no FPS claim is made.

The corrected ordinary-container controls include snapshotting, cleanup before
hashing, cold detachment and bulk repeated asset reset followed by editing.
Cached owned-edit total is close (0.087626 -> 0.088710 ms), with writes about
1.5% higher; cold first-write totals have mixed pairwise changes and essentially
equal medians. Bulk reset-and-edit is 1.93x slower (0.256220 -> 0.493319 ms),
with doubled heap high-water size while old blocks await the batch flush.
This fails the blanket rollout gate despite the read-only gain. Sharing known
unchanged data is supported; a complete general candidate must address or
explicitly justify that adverse workload, preserve stable identities/value
semantics through reload/snapshots, cover every mutation path and remeasure.
No general container-storage feature is landed by this experiment.

All 66 valid comparison rows, the 30 initial rows and fixture correction,
strictly compiled native/WASI checks, source/binary/library/input identities,
reproduction scripts and verifier are retained in
[asset-sharing-prototype](../bench/results/asset-sharing-prototype/README.md).
An initial C fixture wrongly read a byte asset as a float list; the native/web
digest mismatch exposed its overread. Its mutable-edit results are invalid,
explicitly excluded and retained for audit; both corrected experiments were
remeasured and the float results independently checked. Final comparison runs
each followed a complete 90-second quiet window with no detected competing
build/test/benchmark work. Other desktop activity/clocks remain uncontrolled.
Full production suites, browsers/GPU, other platforms, sanitizers and CI were
not rerun for these standalone experimental artifacts; no production code
changed.

## Owned key reductions and validated binding, 2026-10-11

The owner's unchanged 100-character test project scenario now uses
vectorizable complete validation for owned animation keys and private node
readers after both separate-binding node tables pass. There is no retained
proof/cache, skipped content validation, ownership change or interpolation
arithmetic change. This builds on, rather than replaces, the earlier separate
export binding and owned-channel-span improvement below.

Three alternating release pairs, after a complete 90-second quiet period,
exercise idle/run/jump over 30 warmup and 300 measured manual-world frames per
process at 60 Hz. CPU view recording plus serial palette preparation falls
from a median of process means of 2.765558 to 1.495396 ms (45.9% lower, 1.85×).
Before means are [2.649967, 2.774680, 2.765558], after [1.495396, 1.478381,
1.540453]. All six processes have 100 characters, one mesh command, 5,689,760
pack bytes, 13,117,656 packed-world bytes, state mask 7, final world hash
`10175709146634639136` and accumulated palette/influence texture hash
`5069683498435541530`. No competing builds/tests/benchmarks were detected during
the measured processes; the guard reset while waiting for other work. Other
desktop activity and clocks were not controlled. Tick/hash are observed
separately, without a speedup claim. This excludes GPU rendering, networking,
rollback, Rooms UI and session startup; no FPS claim is made. The longer run
and newer pack distinguish these rows from the prior short comparison below.
Raw rows, harness, identities and reproduction are in
[owned-animation-scans](../bench/results/owned-animation-scans/README.md).

Full warning-free native debug 2,136/web debug 2,107 suites pass, including
exact pose bits and OpenGL/WebGL/WebGPU checks. Both complete runtime test
executables pass again after the final test-only tail-length addition.
The local installed runtime received only these performance hunks, retaining
its older drawing interface; a checkout-built harness using a separate library
compiled entirely from installed sources/headers confirms matching world and
palette hashes across all three states. Project sources remain untouched.
Animation assignments still create large component-owned match data, with
copying, hash, snapshot and networking costs. This improves the existing path;
state/time plus shared asset selection in the view still avoids those copies.

## Owned separate-animation grid, 2026-10-11

The owner's test project assigns an `Animation` component field every tick and samples it in a view. A scratch 10×10 grid exposes repeated key-span validation in this owned-model path, independently of the previous default-pose binding rejection. `channel_valid` now scans the already checked spans once, retaining finite/nonnegative/strictly increasing time checks and finite checks on every value/cubic tangent before mutation. Sampling arithmetic, state bytes, hashes and draw counts are unchanged.

Three alternating release pairs, after over 90 seconds without our builds/tests, measure 10 warmup plus 20 timed frames per process. Both variants include the new binding policy; only owned-channel validation differs. Median of the three process means for CPU view recording plus serial palette preparation is 6.711750→3.463030 ms (48.4% lower); individual before means [7.085040, 6.711750, 6.219630], after [3.463030, 3.619675, 3.433880]. This short CPU-only test excludes GPU rendering, networking, rollback and window/session startup; it is not FPS or an isolated binding-cost measurement. Tick/hash timings do not establish a separate improvement. Every run has 100 entities, one mesh command, 13,117,656 packed-world bytes and final hash `13602177110211490499`. Raw rows, harness and identities are in [separate-animation-grid](../bench/results/separate-animation-grid/README.md).

The large world remains: assigning clips to component fields creates owned canonical model bytes per entity, then tick hashing/snapshots/networking process them. Keeping only animation state/time in match components and selecting the immutable asset clip in a view avoids this storage pattern; no new asset-handle language semantics or runtime storage system was introduced. Hidden manual-world native captures verify run/jump drawing, but do not measure a 100-entity session join. Full native 2,079/web 2,050 debug suites and docs build pass; the existing exact pose hash is unchanged. The owner's project sources remain untouched.

## GPU-resident clip experiment, 2026-10-11

At the owner's request to try a larger animation speedup, `bench_skinned --modes gpu` adds an opt-in visual experiment using existing shader/list/mesh APIs. Untimed setup samples the unchanged one-second, 64-bone, four-influence fixture at 60 Hz into a 245,760-byte retained palette table. The vertex shader interpolates adjacent final matrices and applies each character's independent phase, preserving source geometry, lighting, viewport and coverage. This is a visual approximation of CPU local-TRS/quaternion sampling, not a new language/engine feature or an IK implementation. Default runs keep the original four modes. `--subframe 0..1` supplies fractional-tick rendering time to any selected mode; `--verify-gpu` checks every vertex at 240 phases when GPU mode is selected, outside measured intervals. CPU gameplay/procedural Pose behavior is unchanged.

Three alternating same-binary CPU/GPU pairs on Ryzen 9 7900X / RTX 4080 SUPER / NVIDIA 595.79 / Clang 23.1.2, release deterministic flags, 20 warmup/100 measured frames, repeat one, use a half-tick rendering offset and all distinct character phases. At 10K, median-of-process-medians recording is 25.0526→2.36885 ms, submission 6.1343→0.0322, GPU 13.6929→7.11629 and synchronized readback total 43.5922→9.9702. Median paired recording/submission/total speedups are 10.58×/184.40×/4.37×. At 1K, recording is 2.45715→0.21935 ms (11.04× paired), submission 0.4475→0.0076 and total 4.3982→1.33705. Warmed texture uploads become zero from 4.096/40.96 MB per frame; draws including clear become two from two/eleven. Every experiment frame asserts residency and batching; all 12 rows receive 100 GPU samples. CPU/GPU overlap and readback synchronization preclude a pipelined-FPS claim. GPU intervals include uploads/batching, so they do not isolate shader arithmetic. Source triangles remain 60.48 million/frame at 10K. One-time host table/geometry preparation is about 0.6 ms, excluding renderer upload/pipeline setup.

Full warning-free debug builds and native 2,079/web 2,050 CTests pass. New OpenGL/WebGL/WebGPU checks exercise interpolation and CPU reference error bounds: maximum model-space vertex deviation 0.001320204 and unit-normal vector difference 0.00160562643 over 240 phases, identical native/web results, below the explicit 0.01 bounds. These are CPU evaluations of the approximation, not universal animation guarantees or direct GPU vertex readback. Existing exact pose/hash and GPU pixel checks pass unchanged. A visually inspected final one-character half-tick capture differs in 123/589,824 RGB pixels, two by more than two levels; maximum edge channel difference is 127. Approximate captures are not asserted bit-identical. Linux/macOS/MinGW/Android/sanitizers and CI were not run. [Evidence and reproduction](../bench/results/gpu-clip/README.md) retain raw ledger rows, source/binary identities, paired ratios/p95s, GPU monitoring, reference output, capture hashes/differences and validation. The guard waited for a complete 90-second quiet period after tests; measured runs had no detected competing work or exclusions. Multiple clips/rigs, large-motion quality, blending, procedural/IK overrides, residency and hot reload remain future work; no generic GPU animation API has been agreed.

## Large-scope rerun and optimization, 2026-10-11

All nine versus-C simulation fixtures, Sand/Gallery sessions, drawing and skinned rendering were rerun three times on the Ryzen 9 7900X / RTX 4080 SUPER / NVIDIA 595.79 / Clang 23.1.2 machine at `bbbcd358`. Baseline rows are `scope-baseline-r1/r2/r3`, plus `scope-baseline-steady-r1/r2/r3`, in the existing ledgers. Independent C digests and session world hashes agree. Both animated-scene scale and multiplayer simulation scale are priorities for this pass.

Forced-inline `tide_map_find` specializes fixed generated kinds without changing storage/hash/probe/order or snapshot bytes. Three alternating frozen-binary pairs reduce whole lookup-fixture tick time by 11–13% at 16K and 65K keys. One-thread steady 16K is 1.979→1.735 ms; 1,024 replacements is 1.799→1.593 ms. At 65K these are 9.099→8.031 and 7.149→6.330 ms. Offered twelve workers give similar results; shared map writes remain serial. Steady 16K still costs 10.25× handwritten C, so the performance bug remains. Plain optional inlining and a private generic cached reader were tried unsaved and rejected before the retained forced-inline candidate; no timing claim relies on those exploratory runs.

Explicit skinned draws now reuse the existing unique current pack proof identity to avoid repeating comparisons of unchanged model dependencies; different identities retain exact owned-byte comparisons. At 10K characters, shared-pose recording falls 4.980→3.960 ms (21.5% median paired reduction), independent-pose recording 24.683→23.471 ms (4.7%). Independent submission remains about 6.06 ms. At 1K, paired view reductions are 14.9% shared and 4.2% independent. Static/rest controls gain no meaningful whole-frame time; static recording rises by 0.00685 ms at 1K and 0.03110 ms at 10K. All draw/upload counts remain equal, every case gets all 100 GPU timer samples, and five matching before/after captures have identical PNG bytes. Native readback totals synchronize frames, CPU/GPU intervals overlap, and no pipelined-FPS or GPU-speedup claim follows.

The 10K independent case still uploads 40.96 MB of palettes and draws 60.48 million triangles per frame, with 11 calls including clear, no LOD/culling and no match simulation. It is not established as a 60 Hz game workload. Sampling, pose preparation and uploads remain performance targets; animation LOD/visibility decisions need the owner and a representative game. The simulation rerun still shows Life 7.49× C (one thread), Events 7.33× and nested buckets 6.06×. Multiple retained snapshots with restore/replay and larger-player-count session comparisons remain coverage gaps. Existing eight-player Sand/Gallery joins/replay/snapshot tests converge without resyncs; Gallery's 4.41 MB join takes up to 2.917 s catch-up with the configured latency/loss.

Full native (2,078) and web (2,048) debug suites pass warning-free, including new map collision/chunk/wrap/snapshot and skinned equal/changed-reload ownership regressions, unchanged determinism checks and OpenGL/WebGL/WebGPU pixels. Linux/macOS/MinGW/Android/sanitizers were not run; CI was not requested. [Compact evidence and reproduction](../bench/results/scope-performance/README.md) retain baseline/paired source and binary identities, raw rows, medians/p95s, GPU monitoring, capture hashes and validation commands. All measurements exclude competing build/test/benchmark processes after a 90-second quiet guard.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Building

### Benchmarks

- `bench/` holds games that stress the engine, played by bots, as targets for what a general engine has to handle: `sand` (falling sand and water that every player paints into at once) and `gallery` (every player has a big canvas of their own, and players keep joining). A voxel world, endless, with blocks placed and broken, joins them once the engine can hold one.
- Each is a program, `bench_<name>` (`--help` lists its options), on a harness of its own (`bench/bench.h`): a dedicated server and bots, each a client of its own on the loopback network, with latency and loss, in made-up time, so a run goes as fast as the machine can take it and repeats exactly. It reports each machine's update times, what they spent simulating, hashing, snapshotting and packing worlds (through the game's `tide_game`), what each machine sends, how long joins take, and the world's size.
- Measure with the `release` preset. The machines run one after another, so a run takes about as long as all of them together.
- `bench_skinned` measures rendering through generated Tide views (2026-10-10): static geometry, omitted rest pose, one animated pose shared across characters, and an independently sampled pose per character. Its reproducible embedded-buffer glTF has 3,072 vertices, 6,048 triangles, 64 skin joints (66 canonical nodes), four positive influences per vertex, and a one-second clip with 17 rotation keys per joint. `bench/skinned/generate.mjs --check` verifies the fixture. Geometry, fragment, viewport (1024 by 576) and summed nominal projected areas match across cases; every character remains visible. A preceding view samples the shared pose once and each local Character has its own drawing view. The custom host resets local state and applies entity spawns in an untimed setup frame before each case. This per-entity view boundary matters for temporary lifetime: a single view containing a large draw loop keeps its intermediate value copies until that whole view returns.
  - Defaults are 1, 10, 100 and 1,000 characters, 20 warmup frames, 100 measured frames and three repeats; CLI selectors and methodology are in `bench/README.md`. CPU generated views/recording, CPU renderer submission, and asynchronous GPU queries are reported separately, with median/p95, GPU sample count, draw calls and texture-upload bytes. Native headless runs synchronize each measured frame with framebuffer readback, timed separately and in a whole-frame total; web readback metrics are null. GPU queries exclude upfront renderer preparation/geometry uploads and readback, but include on-demand palette texture uploads inside shaded draws; they are not pure shader timings. CPU and GPU overlap, so do not add them or treat these isolated frame measurements as pipelined FPS. Unsupported GPU timers are null, never zero. Retained process/GPU memory includes caches from previous cases. `--save` appends per-case/per-repeat records with fixture hash and hardware/compiler/source identity to `bench/results/skinned.jsonl`; web prints JSONL. CTest exercises all four cases at small counts on OpenGL and software WebGL/WebGPU without timing assertions. This corrects the broader upload-exclusion description retained in the original measurement metadata; the measured boundaries and values themselves have not changed.
  - Validation: full Windows debug suites pass 2,040 native and 2,013 web tests, including the new benchmark smoke and scratch-lifetime regression. Release OpenGL also completes all four cases at 1,000 characters and captures every instance. The benchmark exposed missing compiler scratch-use tracking for owned structs; that fix and its regression are recorded in `notes/language.md`.
  - Initial native baseline at `56a0d6ad`, saved as `initial-skinned-native` in `bench/results/skinned.jsonl`: three repeats of 100 measured frames at each default count/mode, Ryzen 9 7900X / RTX 4080 SUPER / NVIDIA 595.79 / Clang 23.1.2 release OpenGL. At 1,000 characters, median-of-repeat-medians CPU view/recording costs are 0.057 ms static, 133.064 ms omitted rest, 139.063 ms shared animated pose and 151.682 ms independent poses; GPU queries report 0.500, 5.784, 5.829 and 58.685 ms. Clock observations in the last independent-pose case are all 210 MHz graphics / 405 MHz memory / P8, so GPU numbers are observed low-clock shared-desktop costs, not peak throughput. There were no concurrent task builds/tests; other user apps remained running. Metadata and the 15 clock samples are committed beside the runs.
  - At the initial baseline, shared/default poses batch into one mesh draw; independent poses use one mesh draw per character and upload 4,096,000 palette bytes/frame at 1,000 characters (shared: 4,096; rest: zero). The initial study found approximately linear CPU preparation even when GPU work batches, identifying owned-model copies and per-draw validation/hashing as investigation targets. The follow-up at `280b2180` removes safe generated model/Pose copies, reuses pack-load validation and canonical hashing for verified loaded models, reads only the header for owned-model rig compatibility, and reuses validated animation keys while retaining the sampler's stricter first-time check. Owned/decoded draws retain full validation/hashing and unproven samples retain full node/channel checks. Standalone `Animations` byte assets do not establish provenance, although deduplicated bytes can share a separately verified model block. Replacement, unload and overlapping geometry writes invalidate loaded provenance; no pose cache or independently posed instancing was added. Full Windows debug validation passes 2,041 native and 2,014 web tests, including unchanged pose hashes and OpenGL/WebGL/WebGPU pixels. `bench/README.md` records timing boundaries, results and reproduction commands.
  - CPU comparison, 2026-10-10: preserved `56a0d6ad` and tested `280b2180` release executables, identical host/fixture/settings, three alternating before/after pairs, all 16 count/mode cases, 20 warmup and 100 measured frames each. All 96 rows, 9,600 CPU frames and 9,600 GPU samples completed. At 1,000 characters median-of-three-round CPU view/recording times are static 0.05660→0.05655 ms, rest 132.549→3.46265 ms, shared 139.436→2.66275 ms and independent 151.600→8.96385 ms. Median within-pair speedups are 1.01×/38.30×/52.37×/16.97× respectively. Draw counts/uploads match in every paired case; the final frame-119 independent-pose captures match PNG bytes and RGB pixels exactly. The instrumented baseline attributes about 44 ms/frame to validation and 52 ms/frame to combined hashing/influence capture at 1,000 characters, arithmetic means over ten frames with timing overhead, separate from the uninstrumented comparison. The gate/process guard followed a 90-second quiet window; two earlier attempts interrupted by external builds were excluded and the original ledger restored. Other user applications remained running. Whole-process 250 ms observations mostly show P8 before and P0 after, spanning 210–2,835 MHz graphics and 405–11,501 MHz memory, so GPU timing changes do not establish a GPU shader improvement or pipelined FPS. `bench/results/skinned-cpu/` retains paired rows, summaries, metadata, clocks, logs, baseline phase evidence, scripts and original/normalized artifact hashes; large binaries/captures remain in scratch and their identities are recorded. The main `skinned.jsonl` retains the original 48 rows plus the 96 paired rows.
  - Integration at `e328df18`, merging the image/audio import and format-diagnostic changes from `1008c772`, builds all native and web debug targets and passes 113 native plus 106 web overlapping checks (219 total): importer/editor units, asset and animation diagnostics/e2e, decode/pack/provenance/borrow/default identity, and OpenGL/WebGL/WebGPU rendering including the benchmark smoke. The optimization's pre-merge full suites above are not repeated. Measurement identities remain `56a0d6ad`/`280b2180`; integration validation is separate from the performance comparison.
  - Second CPU improvement at `cffb3752` (2026-10-10): frame-local exact palette memoization shares hierarchy/palette preparation across identical poses; validated sampling reads only binary-search times and selected keys, with contiguous scratch writes and rest initialization; renderer scratch integer textures reuse inactive matching GPU allocations within a frame while protecting every current draw reference. Distinct pose values retain separate captures/draws. Owned/unproven models retain checked fallback behavior, and pose/matrix arithmetic is unchanged. Full Windows debug validation passes 2,061 native and 2,032 web checks, including malformed-data/COW/cache lifecycle regressions and OpenGL/WebGL/WebGPU texture reuse/device-loss pixels. Comparison against preserved `6497cb79` uses three alternating pairs, unchanged settings and 96 rows covering 16 count/mode cases, with 9,600 CPU frames and GPU samples. At 1,000 characters median-of-round-medians CPU views are static 0.05655→0.05940 ms, rest 3.45065→0.64655 ms, shared 2.65005→0.67100 ms and independent 8.74930→4.82380 ms; median paired skinned speedups are 5.36×/3.95×/1.83×. Independent submission is 6.22325→3.26320 ms (1.91× median paired), with optimized round medians ranging 0.62095–3.27460 ms. Draw/upload counts match throughout and final frame-119 PNG/RGB captures match exactly. Instrumented diagnostics confirm one palette/hierarchy computation per rest/shared frame and zero warmed texture creates/frees plus 1,000 updates per independent frame. Those phase means include instrumentation overhead and are separate from paired medians. The gate/process guard followed a 90-second quiet window; one earlier guard-only timeout appended no rows, and no measured process was interrupted. Other desktop apps remained running. GPU clocks are mostly P0 (93/95 observations) with two initial P8 samples, spanning 210–2,835 MHz graphics and 405–11,501 MHz memory; GPU queries include on-demand palette uploads and do not establish shader speedup or pipelined FPS. `bench/results/skinned-cpu2/` retains rows, clocks, both diagnostics, validation summaries, scripts and original/normalized hashes; the ledger preserves its previous 144 rows plus 96 new rows.
  - Integration at `f2b3a8d0`, merging release stripping from `62dafeb8`, passes 52 bounded overlapping CTests: 20 native and 21 web debug checks, plus 4 isolated native RelWithDebInfo and 7 web Release checks. Coverage includes asset-use analysis, skinned/runtime/default/draw-borrow paths and OpenGL/WebGL/WebGPU rendering/benchmark smoke. A standalone automatically pruned game removes a leading unused texture while retaining exactly its used zero-clip SkinnedMesh and separate Animations; a finite native/WASI verifier checks the shifted pack's current model proof, separate clip binding, repeated rest/posed palette reuse and scratch reclamation across three frames. The actual native standalone also completes three hidden frames. Benchmark HOST targets preserve their deliberate automatic-pruning exemption. The isolated release builds leave both recorded executable hashes unchanged. Full pre-merge validation and measured source identities remain those above; the integration adds no new timing comparison.
  - Third CPU improvement at `bc3c7b2a` (2026-10-10): draw-list-owned palette pages plus hidden per-instance matrix bases batch compatible distinct poses; deferred pure palette calculations use up to three additional pool workers for sufficient work. Exact dependencies/TRS are captured immediately, sampling remains inline, and saturated shaders/owned or unproven models keep the immediate checked fallback. Full Windows debug validation passes 2,064 native and 2,034 web CTests, with 40 focused skinned runtime tests and unchanged deterministic bits. Native actual-pool preparation observes three worker callbacks and matches serial bytes; the initial served WebGPU round observes caller-only completion, and WebGL exercises NULL-pool fallback. Comparison against preserved `c75ebcda` uses the same host/fixture/settings and three alternating pairs: 96 rows, 9,600 CPU frames/GPU samples, a 90-second quiet window, no competing builds/tests or exclusions. At 1,000 independent poses, median-of-round-medians view/recording is 4.92020→2.96060 ms and CPU submission 3.33085→0.46480 ms. Palette math moved into submission: the median of per-round sums of those separate medians is a derived estimate, 8.17805→3.42540 ms, with 2.21× median paired ratio; it is not a median combined sample. Submission round medians vary before [3.49680, 0.64595, 3.33085] and after [0.46480, 0.42640, 0.65005]. Rest/shared derived CPU sums remain essentially unchanged (~0.680→0.682 and 0.710→0.711 ms), and their synchronized readback-frame medians slightly increase (~0.072/0.074 ms); no wins are claimed for them or for static submission's small alternating-process variation. Independent total draws fall 1,001→2 including clear; uploads remain 4,096,000 bytes/frame. Ten-pose row padding raises uploads 40,960→49,152 bytes, with 100/1,000 unchanged. Final frame-119 PNG/RGB captures match exactly. Independent synchronized readback-frame medians fall 13.588→4.7883 ms; GPU queries 6.37491→1.07110 ms include uploads and changed batching, not isolated shader arithmetic or pipelined FPS. Whole-process clocks have 65 P0/1 initial P8 observations, 210–2,835 MHz graphics and 405–11,501 MHz memory; other desktop apps remained running. `bench/results/skinned-cpu3/` retains both snapshot identities/source hashes, paired rows, clocks, validation/smoke summaries, scripts and original/normalized artifact hashes. The ledger retains its exact 240-row prefix plus 96 new rows (336 total).
  - Integration at `1af49c5b`, merging web release compression and private-header packaging through `e6bdd9fb`, passes 26 bounded overlapping CTests: 6 native and 7 web debug, plus 4 isolated native RelWithDebInfo and 9 web Release. Native palette preparation again matches serial bytes with three worker callbacks; served WebGPU completes on its caller, while the independent web-thread fixture passes 240 identical ticks with two participating threads. Staging verifies all 42 engine source/header copies and resolves 94 quoted includes, including `skinned_cache.h`. A standalone pruned game retains its used zero-clip model and separate Animations; native and served WebGL/WebGPU observers verify proven model data, matching-rig clip binding, four instances in one batch with bases 0/1, 21 pixels over three frames, and scratch cleanup. The release page uses the generated minified runtime, with exact decompression parity for separately compressed WASM (546,738→223,883 bytes) and pack (1,744→517 bytes). The actual native standalone also completes three hidden frames. All frozen source and measured executable identities remain unchanged; there are no production changes or new timing comparisons during integration. The scratch report aggregate is corrected from its four successful logged stage counts (6+7+4+9).
  - 10,000-character scaling (2026-10-10): the same preserved `bc3c7b2a` executable/fixture measures fresh 1,000/10,000 counts in three processes, all four modes, 20 warmup/100 measured frames. All 24 saved rows, 2,400 CPU frames and GPU samples pass work-count checks, after the named gate/90-second quiet window with no competing builds/tests or excluded attempts. At 10,000, median-of-process-medians views/submission/GPU are static 0.65490/0.02985/4.72422 ms; rest 6.79750/0.04305/8.17869; shared 6.84595/0.04430/8.19200; independent 30.49150/5.08955/13.69750. Fresh 1,000 independent values are 2.95690/0.45375/1.07827. Independent GPU medians span 13.5444–13.9264 ms, with median-of-process-p95 15.4122 ms (not pooled). The derived per-process view/submission median-sum estimate scales 3.40350→35.57640 ms; synchronized readback-frame medians 4.92160→48.28100, not pipelined FPS. Independent drawing uses ten 65,536-matrix pages, ten mesh draws plus clear and 40,960,000 palette bytes/frame; other modes retain one mesh draw plus clear. Sampling remains serial and palette preparation caps at three workers plus caller. Fixed viewport/summed nominal screen coverage makes the 100×100 characters about 4.6 pixels tall, while submitting 30.72 million source vertices and 60.48 million triangles/frame without LOD, culling or match simulation. Whole-process clocks have 134 P0/3 initial P8 observations, 210–2,835 MHz graphics and 405–11,501 MHz memory; other desktop apps remain running with no settings changes. `bench/results/skinned-10k/` retains source/executable/fixture identities, rows, ranges, clocks and reproduction scripts; a final frame-119 capture has recorded PNG/RGB hashes and stays in scratch, with no pixel equality across different grids claimed. The ledger retains its exact previous 336 rows plus 24 (360 total). No production code changes or new correctness suites are needed for this measurement.
  - Fourth CPU improvement at `09c1cc20` (2026-10-10): current pack proof permits private channel reads and preflight of each channel's first key time; all selected channels still pass before output mutation. A four-slot per-call memo reuses binary-search results only for exact short time-array equality, preserving interpolation and both rotation normalizations. Private pose indexing uses the existing wide hash, and synchronous capture borrows contiguous scratch TRS before the retained arena copy. Owned/unproven validation, proof invalidation, palette layout and shader work remain unchanged. Full frozen validation passes 2,067 native and 2,037 web debug CTests, with 42 focused native skinned checks and the unchanged `e5d23f82e5d18f26` pose assertion on native/WASI. Native preparation again matches serial bytes with three workers; WebGL/WebGPU palette and pixel checks pass. An isolated RelWithDebInfo release smoke passes all eight 1k/10k mode cases without saving rows. Three alternating pairs against immutable `bc3c7b2a` add 48 rows, 4,800 CPU frames and completed GPU queries at counts 1,000/10,000, all four modes, 20 warmup/100 measured frames. At 10k, median-of-round-medians view recording is static 0.69395→0.70900 ms, rest 6.79140→4.71755, shared 6.69115→5.18675, independent 30.10100→26.70900; independent submission 4.83890→4.90365. Its derived per-round sum-of-interval-medians estimate falls 34.93990→31.61265 ms (about 9.5% lower), with a distinct median paired ratio of 1.115×. Independent view round medians are before [29.8186, 30.1010, 30.3239], after [26.8006, 26.3477, 26.7090]; median-of-process-p95 falls 30.5573→27.1997. Rest/shared derived sums fall 6.82880→4.75485 and 6.73065→5.22530. At 1k independent, view/submission are 2.93510→2.58355 / 0.43780→0.44060 ms, and derived sums 3.36680→3.02755. GPU queries at 10k independent are 13.8803→13.3345 ms and synchronized readback-frame medians 47.3672→43.5442; unchanged shaders/workload preclude a shader-speedup claim, and no pipelined FPS is inferred. Draws/uploads remain exact, including ten mesh draws plus clear and 40,960,000 palette bytes at 10k. Both 1k/10k frame-119 PNG/RGB captures match exactly. The named gate/90-second quiet guard detects no contention or excluded measurement attempts. Whole-process clocks have 252 P0/2 initial P8 observations, 210–2,820 MHz graphics and 405–11,501 MHz memory, with other desktop apps running and no settings changes. The separate instrumented baseline attributes sampling and pose hashing costs; its nested ten-frame means include material timing overhead and are not improvement measurements. `bench/results/skinned-cpu4/` retains sources/executable/fixture identities, exact two-`#line`-path generated-source comparison, rows, clocks, validation, attribution and reproduction scripts. Its sealed text verifier and the earlier CPU3/10k verifiers pass. The ledger preserves its exact previous 360 rows plus 48 (408 total).
  - Fifth CPU improvement at `57e885b5` (2026-10-11): omitted-pose draws reuse one owned rest capture per current pack proof identity/frame, avoiding repeated rest construction, TRS hashing and model-table comparisons. Explicit poses retain edit-safe capture. Pack loading also records whether every channel starts at a nonnegative time; current strong proof skips selected-channel preflight, while a false flag retains selected-clip checks and unproven/invalidated models retain full checks. No general read-only-local hoisting or new `mut` semantics is added. Full frozen validation passes 2,067 native and 2,037 web debug CTests, 46 focused skinned/30 pack checks and WASI 406/406 with exact pose bits unchanged. OpenGL/WebGL/WebGPU pixels pass; native preparation matches serial bytes with three workers. Three alternating pairs against immutable CPU4 `09c1cc20`, all four modes at 1k/10k with 20 warmup/100 measured frames, add 48 final rows and 4,800 CPU/GPU samples. At 10k, median-of-round-medians views/submission/GPU are static 0.58940/0.02710/4.42061 -> 0.60380/0.02600/4.40883 ms; omitted rest 4.82325/0.04505/7.72966 -> 0.81085/0.03545/7.76602; shared 5.30550/0.04615/7.93242 -> 5.10155/0.04155/7.46189; independent 29.22050/6.50270/13.96680 -> 24.07120/6.45840/12.97460. Default recording is 5.95x faster; independent recording falls 17.6%, improving in each pair, with before [29.2047,29.2205,29.3683] and after [24.6077,24.0712,24.0413]. Independent median-of-process-p95 is 30.3179 -> 29.1059 ms, a smaller tail improvement. Derived median-of-round view/submission median sums fall 35.86385 -> 30.52960 ms (14.9% lower; median paired ratio 1.1747x); default/shared derived sums fall 4.86260 -> 0.84805 and 5.35595 -> 5.14345. At 1k, default views are 0.46535 -> 0.07720, independent views/submission 2.89725/0.49535 -> 2.34155/0.45605 and derived sums 3.39260 -> 2.80595; shared views are 0.52150 -> 0.53410. Independent synchronized readback-frame medians fall 48.11180 -> 42.11020 ms, default 13.02110 -> 9.02925; no pipelined FPS is inferred and CPU/GPU intervals are not added. Shaders and work are unchanged, so GPU observations do not establish a shader speedup. All four default/independent PNG/RGB pairs at 1k/10k match exactly. The 10k workload retains ten mesh draws plus clear, 40,960,000 palette bytes and 60.48M triangles/frame, tiny projected characters and no LOD/culling/match simulation; sampling stays serial with at most three palette workers plus caller. The final gate/90-second quiet guard has no detected contention, reset or excluded attempt; other desktop apps run with no settings changes. Whole-process clocks have 245 observations (243 P0/1 P5/1 initial P8), graphics 390–2,820 MHz and memory 405–11,501 MHz; these are not per-case clock-normalized results. The initial `f10e65ff` comparison is retained as an adverse result (10k independent views 27.08380 -> 30.48430), including all 48 rows and lightweight snapshot/validation identities. Its preflight quiet period reset once for unrelated Last Light tests before the full quiet window passed; measured runs did not overlap detected work. Private timer/layout diagnostics show placement sensitivity but do not establish a sole cause or contribute to final timings; the final measurement covers combined code and layout. `bench/results/skinned-cpu5/` seals final and superseded evidence, identities, ranges, clocks, validation and reproduction scripts with raw and normalized text hashes; BOM-marked PowerShell UTF-16 logs are decoded losslessly. The original 408-row history plus 48 adverse rows stays exact as the 456-row input; 48 distinct final-label rows bring the ledger to 504.
  - `.gitattributes` keeps the generated fixture and saved skinned measurement text in LF form across checkouts, preserving fixture reproduction and artifact hashes. The improvement export records original measured bytes separately from normalized committed text, including the expanded JSONL ledger.
- Runs are kept: measuring a change saves its runs (`--save <label>`, named for the change, with `-1024` for sand at that size) into `bench/results/`, a few of each so the noise shows, and commits them, so the files are a history of improvements, setbacks and noise. A comparison with an older build saves that build's runs too, under its own label. `node bench/compare.mjs [benchmark...] [--last <n>]` puts runs side by side.
- Tests run each one `--quick`, which fails when a client's world went wrong, a bot couldn't join, or the server's world ends with another hash than the one in `bench/CMakeLists.txt`, which every platform and thread count has to agree on. Timings aren't checked: machines differ too much.
- Sand is a game people play too: `sand` (`sand.html` on the web) is `sand/sand.tide` with `sand/play.tide`, its views, GUI and rooms, and the mouse through the input's `Sample`, which the benchmark's bots don't call. The docs site shows it (see Docs site).
- A benchmark holds its game as the engine can today, and says where that's not how it should be. It changes as the engine does (sand's cells were a list, then a grid that a chunk system stepped on threads, then 2 by 2 blocks that a parallel loop steps), and its expected hash with it.
- `bench/versus/` measures Tide against C: a concept written both ways, each as fast as its language allows, on the same work (`bench/versus/versus.h`). Each is a program, `versus_<concept>`: particles (an ECS system streaming through a component), wide (the same through a component of a dozen floats, half of which a tick changes, and with `--tagged 1`, by a system that leaves out the entities with a sparse tag, `--frozen` in a hundred of them), sand (`sand/sand.tide` itself), life (a grid stencil), churn (spawning and destroying), events, nbody (every pair, through a list), rollback (a predicting client's ring of kept worlds, hashes and corrections, by part) and systems (64 systems' schedule, from no entities up). Each takes `--kept 1`, which keeps the world before every tick, as a client keeps every tick it predicts: the snapshot shares the world's pages, so the tick writes none of them in place. `cmake --build --preset release --target versus` runs them all.
  - Every way starts from nothing and runs the same ticks, the first of which sets it up, and has to end with the same result, bit for bit: the same work, so the times compare. A digest adds up a hash of each thing a way holds (`versus_item`), so ways keep things in any order. Tests run each one `--quick` and fail when the ways disagree.
  - `versus_lookup` compares map/set hits, misses, score updates and ordered key replacement. Its Tide host reads entries directly from the world heap for the semantic digest: a signed 64-bit insertion-order header, then the primitive key and value, both map and set entries 16 bytes with the key at 8. It uses `tide_map_live` so negative removed-entry orders are skipped; storage IDs and padding are never included in the digest. This mirror must follow tidec's entry layout. Layout assertions pin its offsets and strides, and `versus_lookup`, `_empty`, `_single` and `_steady` compare live keys, values and insertion order against the independent C tables on one and several threads.
  - The C is what someone who knows the machine writes: arrays rather than structs where that's faster, branches turned into selects for SIMD, arrays staggered so they don't share their addresses' low bits (4K aliasing), and threads on the same pool Tide ticks on (`versus_for`), only once there's enough work for them to pay (`versus_pieces`; `--split` and `--quick` always split). A way with a trick Tide can't do yet is a way of its own (`C, lookup`, `C, SIMD`). The C builds with the flags generated code does, so the results stay bit-identical.
  - It times each tick after the warm-up ones, on one thread and then on every core (or each count `--threads-list` gives), and reports medians, and how many times as long Tide takes, with the parts a concept times its ticks in (rollback's) beside them. `--save <label>` adds a run to `bench/results/versus.jsonl`.

## Shared component syntax migration (2026-10-12)

The skinned benchmark's Character is now a shared component definition placed
with local Spawn and accessed with local bindings, including its shader binding.
Workload, fixture, draw behavior and saved measurements are unchanged. This
syntax migration makes no new timing claim; full native/web validation is
recorded with the compiler's Transform/placement work in notes/language.md.
