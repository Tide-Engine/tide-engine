## Carried entities located by their archetype's number (2026-12-01)

A fix, found as the Unity Sample got local entities (notes/unity.md, top section). An entity's location names its
archetype's number among the game's, and the game numbers the match's and the local world's archetypes together, in
its order: with a local entity spawned, the match's can be 0 and 2 with the local world's 1 (`travel.tide`). Migration
located each carried entity by its archetype's place in the world's own list (0 and 1), so the generated
`unpack_world`'s `tide_world_placed` check refused the carried world: every carry-over by name (a hot reload of
another layout, a recording replayed into another build, a checkpoint) failed in a game that has local entities beside
the match's. `tide_layout_world.archetype_numbers` (`tide/layout.h`, the last member; generated as
`tide_layout_<world>_numbers`) says each archetype's number, and `tide_migrate_world` sets locations by it; NULL (a
hand-made layout, `platform/tests/migrate.c`'s) means their places, as before. `tide_layout_pack`/`_unpack` carry the
array (a layout read back from bytes is only ever the side carried from, which never uses it). Tests:
`tide_platform_travel` (`travel.tide` gains a local `Glint`, so `travel_replay_says_where_it_differs`'s carry-over runs
over interleaved archetypes), `tide_platform_embed`'s `embed_shown_ticks_have_their_own_local_entities` (a recording
carried over by name), `tide_platform_migrate`, `tide_platform_travel_layout`, `tide_platform_reload` and
`_reload_reads` in debug; the travel, embed and migrate ones under Windows ASan too.

## Forced migration, for checkpoints (2026-11-17)

`tide_migrate_world_forced` carries a world whose scene is gone: that scene's own entities and every entity whose
scene column names one of them are dropped (counted, the scene in `tide_migration.scene_dropped`), the rest carried
as ever. Reloads still use `tide_migrate_world`, which refuses. For loading a checkpoint anyway
(notes/standard-host.md, Checkpoints).

## Linear image role and replaced assets (2026-11-14)

[Linear] resource fields retain ordinary reference layouts. Generated header comments select migration when
the mark changes, and private layout field types [Linear] Texture/TextureArray/Cubemap prevent a mark flip from
silently reinterpreting old storage. Compatible fields retain their references; replacing a loaded pack resolves
the new image through the existing declaration identity. linear_textures E2E serializes marked local references,
loads a different pack under the same asset name, and checks the retained field captures the replacement with
its Linear role. Runtime sampled-copy/device invalidation details are in rendering.md; no migration ABI changes.
Since the same day the pack's entry says whether its image was packed for the mark (TIDE_PACK_LINEAR,
notes/assets-and-files.md, top section): a replacement pack whose image was packed for the other reading isn't
drawn through the field, and says so once, where it was read as the wrong encoding before. The e2e's replacement
pack sets the bit, and loads one without it to see the refusal.

# Hot reloading

## A same-layout reload under a stream of repairs (2026-11-16)

`tide_session_set_game` on a server that is comparing a repair with a player's world lets go of the worlds it
compares (the old build made them) and sends that player the whole projection; on a client that is comparing, it
drops the comparison and asks for the world. Each side does so on its own: the other machine's build may not have
changed, or not in the same update. A client used to refuse a whole projection it hadn't asked for and stopped
for good (3 seeds of 64 with both builds swapped at once, 45 of 64 with the server's alone); it takes one now, and
a late WELCOME of the repair the reload ended no longer costs it the projection's chunks. Cause, fix, seeds and
tests: notes/netcode.md, top section.

## What cached functions remember (2026-11-13)

A `cached` function's table is a static of the game's generated C (notes/pure-functions.md), so a library loaded
anew starts with every table empty: new code never gives a result the old code worked out. That holds natively
(each build is a new library) and on the web (a new program). `tide_run_unload` calls `tide_cached_free()`
(under `TIDE_HAS_CACHED`, as `tide_loop_indexes_free` is) so the old library's tables and their heaps go before it
does. Nothing of a table is in a world, the local state or a layout, so nothing carries over or migrates.

## Heaps by owner and what carries over (2026-11-13)

A world's packed heaps are its first as before, then the others by their owners' ids (`tide_heaps_pack`), and
`migrate.c` still copies those bytes whole (an empty world's are four bytes longer: `empty_heap`). Ids are made from
the owners' names, so they're the same after a reload and handles stay good. Where an owner's id changes (it's
handed to C now, or isn't any more), `tide_layout_field.heap` differs and the field starts again with its default
(`carries`); a heap whose owner is gone is left out by `tide_heaps_unpack`. `TIDE_HOST_SHAPE` counts the layout's
type and field sizes. schedule-and-threads.md, top section.

## A library says which tide built it (2026-11-19)

The shape check below sees tables of another size, not two tides that lay the same tables out alike and mean other
things by them, nor an engine copy in the library that differs from the host's. So a library also exports
`tide_host_library_made_by` (`tide/host.h`'s `TIDE_HOST_LIBRARY_MADE_BY`): text naming the tide that built it. A host
that says which tide built it (`tide_run_desc.made_by` for `tide_host_run_library`, `tide_embed_made_by` for
`tide/embed.h`'s; `library_made_by` in `reload_library.inc`) loads only libraries that say the same text, after the
shape check: another, or a library with no such function, isn't loaded, and `library_say` names both tides and says
to stop the game and start it again once tide has built it (for Unity: leave Play, wait for the build, enter Play
again). The game goes on with the build it has; where it's the first build, nothing runs (`tide_host_run_library`
exits, `tide_embed_create` gives none). A host that says nothing takes any library of its shape, as before.

Who says it: the host `tide unity` builds for Unity and that command's libraries (notes/unity.md, top;
`compiler/cli/build.c`'s `made_by`, per build, from the installation's files as they are), and `tide run`'s
watching host and its libraries (`host.c`'s `tide_run_desc.made_by`, `write_library`). `tide run`'s host can't be
built again while it runs, and its headers are stamped once a run, so tide doesn't build at all once the
installation is another tide than built the host (`run_build`): it says which it was and is, and to stop the run
and start `tide run` again; the game goes on with the build it has. **Provisional (mine).** A full fix would
restart the host with the match carried over, which a checkpoint could do; not built.

Test: `tide_platform_reload`'s last stages (`reload_game.c` exports the text, `tide_platform_reload_game_foreign`
another one's; `reload_host.c` takes the host's from `TIDE_RELOAD_MADE_BY`): a foreign build published while the
game runs is refused with both tides named and the build running goes on to the script's end; a host that says
nothing loads it; a host of a third tide loads neither and nothing runs. Windows ASan.

## A library another tide built isn't loaded (2026-11-10)

`reload_library.inc`'s `load` (`tide run`'s host and `tide/embed.h`'s) checks each library before calling through
its table: the library exports `tide_host_library_shape`, which returns `tide/host.h`'s `TIDE_HOST_SHAPE` as it was
built, the sizes of `tide_host_game`, `tide_game`, `tide_io` and `tide_layout` (16 bits each). One that says
another number, or has no such function, was built with other headers than the host's: it isn't loaded, the host
says it "was built by another tide than the one running it", and the game goes on with the build it has, as for a
library that won't load at all. Until now it was loaded and the host called through members that weren't where it
looked (a crash in `tide_run_bind_io`, found inside Unity on 2026-10-25 with an embed of one tide and a build of
another; a development tide rebuilt while a game runs does the same). tide writes the function into both
`library.c` texts (`compiler/cli/build.c`). It doesn't see members reordered at one size. Test:
`tide_platform_reload`'s last stage (`reload_game.c` with `RELOAD_OTHER_SHAPE`, published while the game runs:
refused on stderr, one build ran to the script's end). The loader's messages go through `library_say`, which a host
showing them itself listens to (`library_problem`; `library_heard` for a library's `Debug.Log`: notes/unity.md,
Made for production).

## Logical Entity clock across migration (2026-11-06)

`tide_layout_world.identity_clock` is an appended offset to the match's public
64-bit causal identity clock; zero denotes a world without that field, including
local state. Generated layouts include the offset and migration carries all
eight bytes to the destination offset independently of named singleton fields.
Both offsets are checked against their header sizes. Migrating into a clocked
world from metadata without a clock, or from a zero clock, fails with a clear
message rather than silently reusing old spawn identities. Layout unpacking
also rejects an out-of-bounds clock offset. The host and game rebuild together
for the metadata ABI change; older Entity8 raw saves are not reinterpreted.

The handwritten migration regression moves a clock above 2^40 between different
header offsets and checks missing, zero and out-of-bounds clocks are refused.
Integration validation is recorded with the complete logical Entity change.

The appended lifecycle_occurrences/lifecycle_count metadata similarly carries
clock-local public player lifecycle counters. Migration copies the common player
prefix and zeros new slots. Count/offset spans are checked with widened arithmetic;
missing source metadata cannot silently restart queued lifecycle identities.
The regression moves nonzero counters, including one above 2^38, while increasing
the configured player count, and rejects a forged UINT32_MAX count.

The appended main_occurrence offset independently preserves implicit Main's
clock-local root occurrence, whose location must not depend on the configured
player count. Its source/destination span and presence are checked too. The
regression carries a value above 2^34, rejects missing/out-of-bounds metadata,
and checks packed layout validation rejects an invalid offset. The complete generated-world migration target passes on Windows ASan and
WASI, including the combined clock/counter case and malformed packed metadata.

## Preparation jobs across reload (2026-11-05)

Sessions drain/discard in-flight preparation jobs and their logs before set_game/migrate/rewind or world destruction.
No old library callback, worker pointer or observational endpoint survives unload. Pending worlds retain committed
preparation metadata and restart against the new code; completed worlds retain completion/player bits through normal
layout migration. A newly introduced preparation flag defaults true on already activated roots, while Scene.Load
explicitly resets it false. Ordinary prediction uses the completed baseline instead of regenerating. Contracts and
coverage: language.md and netcode.md, scene preparation.

## GPU list reads and freed lists across a reload (2026-11-05, later)

The host hands each library it loads its own table of GPU list reads (`tide_host_game.gpu_reads_share`), so the
game's reads are the renderer's and one begun before a reload finishes after it; a list freed at unload leaves the
table. The renderer no longer takes a freed list's buffer for a new list at the same address. `notes/compute.md`,
GPU lists under the library host.

## GPU lists across a reload (2026-11-05)

`gen_resource_value` rebinds `GPUList` fields as targets are: native reloads
adopt the state (`tide_gpu_list_adopt`, which makes a list of another element
stride again, empty, with a new contentRevision), web reloads recreate it at the
capacity its reference carries (`tide_gpu_list_recreate`). The renderer keeps a
list's buffer only where the new build's first frame names it, and reads no old
state before. `notes/compute.md`, Built.

## Repeated compiler generations keep no arena-backed lane cache (2026-11-02)

The mount-and-rifle web-watch corruption report reproduced in the native
compiler without a browser: compiling its 66 game sources plus Rooms repeatedly
in one process crashed on the third generation under Windows ASan. A small
component, spawned entity and mutating helper reproduced a heap-use-after-free
on the second generation, in `code_writes` in `lane_writes_codegen.inc`.

`lane_memo` kept its arena-backed array and capacity while codegen reset only
its count. The watcher's preceding `arena_reset` freed that array; later
generations wrote through the stale pointer, potentially corrupting unrelated
compiler objects when the allocator reused its memory. The analogous view
helper `read_memo` also retained its array, entries and declaration pointers.
`codegen` now zeros both complete vectors at entry. Memoization still works
within each generation; generated contracts, scheduling, match results and
the watcher's last-successful-build behavior are unchanged.

`tidec_recompile` exercises eighteen in-process generations with arena resets:
two valid programs alternate which component fields their helpers read/write,
and each pair is followed by a missing-field failure. Math.Min and Draw.Text
remain in the generated paths. Each successful program must reproduce its
exact original C; each failed generation must preserve the last successful C.
This tests the shared compiler used by native and web watchers, without an
installed CLI, browser, or timing-sensitive filesystem saves.

Validation: Windows ASan recompile regression and the four native wide_lanes /
view_reads runtime and code-generation checks pass. The same real-game probe
passes five complete generations after the fix. The game checkout and pin
were not changed. This isolates a concrete memory-corruption cause; the actual
long-running web-server session from the original report was not replayed.

## Aligned defaults for packed local rows (2026-10-31)

Run 41206262777's Linux UBSan failure in tide_platform_migrate is a real
migration alignment bug. Attached local fields are tightly packed after
counts/entity IDs, so their output rows need not meet the C type's alignment.
The 64-bit text handle made Unit_local require eight-byte alignment, exposing
carry_value calling generated typed defaults directly on an unaligned row.

Attached rows now migrate in the existing malloc-aligned new_value buffer,
then copy into the packed writer, just as component columns already do.
Source field reads already use memcpy. Header singleton/input destinations
remain naturally aligned by their generated layout. There is no allocation
per row, new runtime function, ABI/layout/packed-format change or change in
migration's field/default/entity/born rules.

migrate_local_defaults_are_aligned_at_every_packed_offset checks all eight
header offsets with one, two and three rows, widening an eight-byte local
record to sixteen bytes. Its default callback asserts alignment before any
typed store, so it detects the defect on Windows ASan too. It verifies kept
64-bit values, new defaults, entity IDs, born identities and exact consumption.
The new test fails on the old runtime and passes with the fix. The existing
generated local-field migration and byte-preservation cases remain unchanged.

Validation: Clang 23.1.2, Windows ASan migration 14/14, embed 17/17 and travel
10/10; WASI migration 14/14 on Node 24.22.1. No Linux/UBSan run is available
locally; the normal dev push supplies that coverage. No old run is retried or
extra workflow dispatched. Full suites are unnecessary for this localized
migration path; docs/spec semantics are unchanged.


## Migration's empty heap (2026-10-30)

With 64-bit handles (notes/ecs.md) a packed heap's numbers are `uint64_t`, so
the empty heap a migration writes for a world that had none is the asset
dictionary's count and 26 `uint64_t` (`empty_heap` in `platform/src/migrate.c`).
Fields holding text, lists, maps, sets and grids still carry over as plain
bytes with the heap; a build before the change and one after have different
layouts, which a reload migrates or starts over by the usual rules.

## Resource collection rebinding (2026-10-30)

Generated local resource rebinding follows arrays and live list/map values,
including nested structs/containers. It selects the local heap before traversal
and prepares packed list wrappers before writes. Each resource uses its existing
adopt/recreate/clear rules. No migration runtime, layout or resource API changes.
resource_collections checks saved-local restoration, pack reload, and clearing
external texture pointers inside lists and arrays with no heap context active,
on Windows ASan and WASI. Detailed contracts: language.md, Resource values in
collections.


## Migration skips holes (2026-10-29)

A reload's migration (`platform/src/migrate.c`) gives no row in the new world to
a hole an entity left (notes/ecs.md, Holes): its null entity gets no location
and its columns aren't carried, so its stale text and list handles are never
read. The new world's tables have none.

## Reloaded libraries under a debugger (2026-10-26)

Each `game-<n>` library names its own `.pdb` by absolute path, with that
build's natvis inside, so the host's `loaded-<n>` copy finds its debug
information and a debugger binds `.tide` breakpoints as each loads. A debug
library build also writes `game.natvis` and `game_lldb.py` beside it (the
newest build's; LLDB imports them again after a layout change). macOS watched
builds skip dsymutil. `notes/debugging.md`.

## A reload while a debugger pauses the match (2026-10-26)

Unity's time travel (notes/unity.md) keeps worlds and a local state of the running build's. The embed's
`reload_before` (`reload_library.inc`) lets go of that local state before every swap or full reload; a build of the
same layout keeps the kept worlds and recording (`tide_timeline_set_game`: the new build frees and replays them),
another layout or a full reload drops them while the old code is loaded, and the recording starts again from the
migrated world (the session's recorder `begin`). The match stays paused at its tick through it, and the next step runs
the new build. A paused embed still checks for builds by the frames' real time. Ticks recorded before a reload and
replayed after it run the new code: a change that matters shows as the first tick that differs. The Sample's
`TravelTests.AHotReloadWhilePausedKeepsThePause` covers a same-layout reload.

## Raw Texture field roles (2026-10-25)

**Typed roles (audit, 2026-11-14).** The marker and the layout name were written from `field_is_raw` alone, so
`[Raw(float)]` and `[Raw(int)]` (and `[Raw]`) were all `[Raw] Texture`: an edit between them kept the field, and a
Grid2<float>'s R16F image then went to an `i32` binding (a WebGPU validation error; on Vulkan an image view of the
wrong numeric type). `field_role_spelling` (codegen.c) spells each role, `[Raw(int)] Texture`, `[Raw(float4)]
Texture3D` and so on, for the header comment and `tide_layout_field.type` both; plain `[Raw]` and `[Linear]` are
spelled as they were, so existing games' headers don't move. `raw_texture_layout` now compiles plain, `[Raw]`,
`[Raw(float)]`, `[Raw(float4)]` and `[Raw(int)]` and needs five different hashes, five layout names and one
simulation ID. As defence in depth the renderer gives an integer read none of the uploaded images but a grid of
ints' (`TIDE_TEXELS_INT`, since the same day: textures.md, top), and no other read those (`texture_to_read_as`),
which `tide_platform_images` checks by handing a `[Raw(int)]` field a float grid's image from C (it failed Vulkan's
validation layer without the guard).

Owner-approved Raw Texture fields retain their ordinary C reference layout.
Annotated fields receive a generated header comment so a role flip changes the
game header hash and selects migration, plus private layout spelling
`[Raw] Texture` instead of `Texture`. Existing migration therefore keeps a
compatible Raw reference and resets Raw/plain role changes to destination defaults.
No migration runtime, metadata ABI, match storage or simulation identity changes.
The Raw-free header is unchanged. raw_texture_layout checks role-sensitive game
hashes, identical C headers aside from the marker and unchanged simulation IDs;
raw_texture_fields exercises actual packed-local migration and pack reload.

## Task handles and cached results (2026-10-25)

Compatible reload carries operation identities, registry state and typed
completion tables through ordinary layout migration. Frame fingerprints now
include nested result/container/enum shapes, preventing same-sized schema
changes from reinterpreting retained payloads. A removed/incompatible task
table leaves stale handles, which validate as cancelled and cannot affect
another operation. Pending workers retain owned arguments and restart after
the old provider/code is drained.

task_handles exercises actual layout migration with running and completed
operations and deliberately dropped tables. task_layout changes an int leaf
to a same-sized float inside List<Box> and requires both active and cached
table fingerprints to change. worker_handles covers retained rebind with a
shared grid-input operation and both waiters. Final validation: language.md.

## Pending local workers (2026-10-24)

Generated local headers exclude worker-group/provider pointers from saved bytes.
Restored task tables reset process-local tickets and restart pending calls from
saved arguments/current bindings. Retained reload's rebind_resources forgets
tickets and drains old callbacks while their code is still loaded; changed
layouts drain through old local_free. The platform publishes completion only
after the callback returns, permitting safe unload. Owner loss only abandons
publication; its group keeps captures until completion. local_workers pins
saved-state and retained-rebind behavior.

The gap pass also covers workers nested inside an awaited async helper, with
changed source data before pack/rebind: the saved child arguments are retained.
Draining abandons the entire group before helping, skipping queued calculations
while still waiting for a provider's completion before old code can unload.

## Sharded matches (2026-10-23)

A sharded match on this machine (`tide run --shards`) reloads every shard at once: the host keeps a new build waiting until `tide_session_can_reload` (every frame, at most 3 seconds, then it starts over saying why), and `tide_session_set_game`/`tide_session_migrate` change every shard's server and every followed client together. On the web the page waits for `tide_reload_ready`, and the saved state carries the match as a checkpoint, each shard's world carried over with `tide_migrate_world` in the new program. Before this, a same-layout native reload left shards and followed clients on the unloaded build's table, and a web reload dropped a sharded match. Details: `notes/sharding.md`, Hot reload.

## Optional voice lifecycle (2026-10-22)

Retained native reload calls the old voice provider's stop after mixer forget
and before library unload, detaching session callbacks and freeing private
codec/sample state. Full restart uses the same stop through `tide_run_end`.
No speech history is serialized or carried into the next build. Package
contracts, sender-replacement/reconnect coverage and full validation are in
`notes/voice-package.md`.

Library loading for another program (2026-10-20): `reload.c`'s helpers for
carrying state over and loading, checking and swapping `game-<n>` libraries
moved, unchanged but for one line, into `platform/src/reload_library.inc`,
which `reload.c` and `embed.c` both include: each file including `tide/host.h`
has its own copy of the host's state, and these helpers work on it. Under
`tide/embed.h`, a full restart whose library won't load leaves the game stopped
instead of exiting. `tide run`'s behavior is unchanged. `notes/standard-host.md`.

## Double matrices (2026-10-20)

Double matrix fields use the existing PLAIN matrix layout category, preserving
identical types by bytes. A float/double matrix type change retains the new
default, as other matrix type changes did. Scalar/vector double widening from
the preceding increment is unchanged. No new migration runtime helper or
metadata enum is introduced. Validation: notes/language.md.

## Double layout values (2026-10-20)

TIDE_LAYOUT_DOUBLE is appended after the existing layout kinds, leaving their
values unchanged. Generated double scalar/vector fields use eight-byte elements
and ordinary numeric dimensions. Migration preserves identical double fields
and widens matching byte/int/long/float fields, including float vectors; narrowing
resets to the destination default. The new handwritten migration case checks
all four widening sources, a vector, an unchanged double and refused narrowing.
No new runtime function or layout-file structure is required. Validation:
notes/language.md.

Managed releases (2026-10-15): deployment does not hot-reload production worlds.
Release IDs identify immutable bundles; Simulation IDs govern admission while
`tide_game.hash` retains layout/migration identity. The new macro is appended
outside that layout hash. Client/server closure is computed before stripping.
Existing matches retain their release and ?match=id serves that release's client.
Exact-release durable recovery does not promise cross-release migration.
Contracts, asset watch regeneration and tests: managed-hosting.md.

Docs playground (2026-10-14): locally compiled Wasm is supplied through the
page's manual replacement mode, using exactly the existing web save/migrate
host and layout representation. Program and pack install together after
successful instantiation. The manual queue owns its bytes; restarting uses
only the most recent successful install and carries no previous state.
`platform/tests/reload_web.mjs` now covers ownership, initial/following/reset
installs, serialized restart, bad-module preservation and recovery without a
watch server. The actual docs browser fixture preserves a known counter while
adding a field, confirms the new default, and keeps rendering after a syntax
error. Room closure and the existing state migration rules do not change.
Full-suite and browser/compiler validation are in notes/docs-site.md.

## Retained asset values and heap packing (2026-10-11)

Asset-backed list fields retain assigned bytes independently of the loaded pack. Unload/replacement frees its own cache reference, while worlds/snapshots and detached origin hints retain their copies. Raw packed heaps now start with a self-contained immutable-content dictionary; migration copies that packed heap intact and emits a four-byte empty dictionary for a new empty heap. Optional encoding origins are omitted from raw saves/migration; values and hashes are preserved, though the new world may send full edited pages. Host/game storage and session callback ABIs changed, so rebuild them together; no compatibility with older packed heaps is promised. Snapshot/unload/raw-roundtrip regressions are in `test_asset_lists.c` and generated `asset_sharing`.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Packaging and releases

### Hot reloading

`BoneTransform` defaults (2026-10-08) are ordinary typed expressions: zero position, `quaternion.identity`, and `float3(1)` scale. Layout generation visits the model-related builtin structs too, so their default AST must obey the same contracts as source expressions even when the game never constructs a BoneTransform itself. The C writer handles constant members before reading their receiver. A first SkinnedMesh declaration in a watching run previously exposed receiver-less defaults and crashed during `gen_layout`; valid default expressions fix that path. `compiler/tests/shaders/bone_transform_defaults` pins numeric literal/default emission in GLSL/WGSL, and `platform/tests/skinned.tide` checks those default values in a custom vert on OpenGL, WebGL and WebGPU.

It's for quick iteration, enabled by default under `tide run`, native and web. `tide build` output and runs without a window (`--capture`, `--frames`, `--script`) have none of it.

- `tide run` builds the game as a library (`game-<n>.dll`, `.so` or `.dylib`) and a small host that loads it (`tide_host_run_library`, in `platform/src/reload.c`). tide watches the game's `.tide` files, and its C and C++ files, headers and libraries, and builds again once a change has settled. The game's C is part of its library, so the state C keeps starts over at each reload, and C++ globals are constructed again. Each build is linked under another name and renamed into place when it's whole; between two frames, the host swaps in the newest.
- A build with the same data layout keeps the match and the local state where they are (`tide_session_set_game`). The layout is `tide_game`'s hash: the generated header but for its first line.
- A build with another layout gets the match and the local state carried over by name (`tide/migrate.h`, `tide_session_migrate`). Keep as much state as possible, and when a big change breaks it, starting over is fine. No attribute for renamed fields, like Unity's `[FormerlySerializedAs]`, and no save files. The rules:
  - Fields of the same name keep their values. `int` to `float` or `long` and int vectors to float vectors of the same size convert, as Tide converts them implicitly, and so does `long` to `float`; enums keep their member by name. Other fields, and new ones, get their declared default; new text and lists start empty. A changed default doesn't touch existing values.
  - Entities keep their IDs. Without a removed component, an entity goes to the storage for the rest of its components. It's dropped when there's none.
  - A world whose scene is gone starts over.
  - Local fields carry over with the local state: a component's as rows of a type of their own, "<Component> local" (`tide_layout_world.attached`), field by field, and a singleton's as the local singleton they are.
  - The host says what didn't carry over: fields reset and entities dropped.
- tidec describes a game's layout for this only when asked (`--layout`, `codegen_options.layout`, `tide_add_game(... LAYOUT)`): `tide_game_layout` in the generated `.c`, not the header, so `tide_game`'s hash doesn't change. The migration is in the platform layer's static library (`platform/src/migrate.c`), so only programs that call it link it.
  - The map insertion-order representation (2026-10-08) tags plain layout fields holding maps or sets, including lists, arrays and other containers that hold them through structs, with `#map-order-2` (`layout_field_name` in `codegen.c`). Older heap representations reset instead of being copied with a new stride. Struct fields still migrate recursively so their unrelated fields carry over. Waiting-task fingerprints include this representation transitively too, even when the frame holds only a four-byte list handle. `compiler/tests/map_layout.cmake` checks header/layout markers and that identical async code with a map hidden inside its list element gets another task fingerprint; ordinary non-map containers keep their names.
- Skinned asset content is part of the generated game identity (2026-10-08), because skeletons, poses and geometry can drive match gameplay. `tide run` therefore rebuilds when a named model or external glTF buffer changes, instead of publishing only a new pack; games without skinned assets still repack their ordinary assets. A bad model publishes neither a build nor a pack and remains watched for a correction. The generated asset loader also preflights canonical model content against its build's hashes before loading a pack, preserving the old assets on a mismatch. The CLI watch regression is in `compiler/cli/tests/cache_test.mjs` (`--watch-only`); model/pack bounds are in `tests/test_skinned_decode.c` and `test_pack.c`.
  - The compiler's asset cache and the CLI watcher both preserve subsecond file timestamps (2026-10-09). A same-size external-buffer edit within one second must reread and decode the model before generating its new identity; the web-watch test fixes both timestamps within one second to pin this case without sleeps. Whole-second compiler timestamps on Linux/macOS previously allowed a detected edit to rebuild with stale content.
- In a match, the server's machine carries its world over, and its own player takes that world. A client of another machine carries its last verified world over, and the server sends what it lacks if it comes out different. Inputs sent for ticks to come are dropped: players' last inputs stand in until new ones arrive.
- A waiting task carries over to a build where its code and its frame's layout are the same: each table of tasks in `tide_game_layout` is named with a fingerprint of both, and the header says each one's code, so a change to async code changes the layout. Other waiting tasks are dropped, and the host says how many. A world's task order and the local world's frame count go on.
- A build that fails leaves the game running its last one. Ctrl+R in the watching game, or `r` and Enter in tide's terminal (through a `restart` file in the run's folder), fully reloads the game: match, local state, GUI and the game's C and C++ globals all start over, with no migration. On the web, Cmd+R does the same on macOS. The host says what each reload did, so under `tide run` it's a console program even with `--release`.
- A game started with `--join` or `--connect` joins again a second after its match ends without it leaving: when the server starts over, or still runs an older layout.
- Closing the native game window ends `tide run` with the game's exit code. The daily update check runs before a run, so no network request delays its ending.
- Each run has its own folder, so a server and a client run from one folder never build over each other. Runs without a window use `.tide/<configuration>/run/<tide's process ID>`, build a standalone program there and delete it when it ends; the folder is deleted then, or by a later run once its tide is gone. Watching runs keep the last two published builds and the host's own copy of the active library (`loaded-<n>`), so a full reload can reopen it even after newer builds failed to load and the CLI removed its published file. The host removes its previous copy after a successful swap.
- **Watching runs reuse a folder** (2026-10-26, native and web): `run/watch-<n>`, the first whose `watch-<n>.lock` tide can take (`sys_lock_file`: a file shared with nobody on Windows, `flock` elsewhere, held until tide ends however it ends, and not by the programs it starts). A run leaves behind, and the next one there keeps, its `gen/` and everything made with a `.stamp` beside it: `game.o`, `library.o`/`main.o`, `host.o`, the host program, `game-1` and their `.pdb`s; it removes every other file (`clear_run_entry`, at both ends of a run). The paths are the same, so the generated C is the same (its `#line`s name `gen/game.c`), and what hasn't changed isn't made again: `host.o` has a stamp of its own now, and the host's link and a run's first library link (`link_objects`' `kept`) are skipped when `<output>.stamp` matches the link's command line, the stamp of every file it names but its output, and the natvis it embeds. The first library links in place, as nothing loads it before the host starts or the page is served; later builds still link to `.tmp` and rename. A folder where something can't be removed (a host whose tide was killed still has its `loaded-<n>`) is passed over for the next. Measured on Windows (embedded clang, interactive run stopped just before starting the host, machine shared with other sessions): an unchanged rerun of Duel went from about 0.85 s to 0.15 s and Sumo from 1.2 s to 0.21 s, all of it tidec and tide's start now; before, each run compiled `game.c`/`library.c` (0.36 to 0.88 s), `host.c` (0.1 s) and linked both (0.16 to 0.9 s). A Tide edit compiles `game.c` and links the library, not the host. Tests: `a_locked_file_is_one_process_holders_at_a_time` (`sys_test.c`) and `webRerunTest` in `cache_test.mjs` (a second web run compiles nothing, a third keeps `game-1.wasm` as linked, a run beside a running one takes `watch-2`). Not covered by a test: a native watching run, which needs a window.
- A game's library has its own copy of the engine code it uses. So everything the host and the library share is data: worlds and local state (with their pages, from the C library's heap, which every build of the game shares), devices, the draw list and the GUI. Render targets are what a library keeps track of itself, so the new build takes over those the local state holds (`tide_host_game.rebind_resources`, the generated `tide_local_rebind_resources`). The library frees its scratch area and what's left of its targets' bookkeeping before it's unloaded (`tide_host_game.unload`).
- On Linux, a library's objects are compiled with `-fPIC`. The engine's are kept apart in `engine-pic`, so running and building don't rebuild each other's.
- On the web, each build is a WebAssembly program of its own. `tide run --web` serves the page on 127.0.0.1 (`compiler/cli/serve.c`), opens it (unless `--no-open`), and keeps running until it's stopped. The editors run it with `--no-open` and show the page themselves, at the address tide prints (`tide: the game is at ...`): VS Code's **Tide: Run on the Web** in its browser, and the JetBrains plugin's Tide run configurations in the Tide Game tool window. The page asks tide for the newest build 4 times a second (`/build`: the build and restart numbers; `/game-<n>.wasm`).
- The page starts each new build in the running one's place (`platform/web/tide.js`, between its `tide run` markers): it asks the running one for its state (`tide_reload_save`), deletes what it made in WebGPU (WebGL too, until 2026-11-05), and starts the new one, which carries that state over (`tide_host_run_web` in `platform/src/reload.c`). The state is the old layout, packed with offsets for pointers (`tide_layout_pack`), the server's world and the local state as bytes (`tide_world_pack`, `tide_local_pack`), the GUI, and what the host keeps of its own: whether the stats' drawer is open. The new session goes on from the world with this machine's player in it already (`tide_session_start_from`), so there's no second `PlayerJoined`. A room closes at a reload, for now: the new build goes on with the match closed, and the other players drop out.
- A match on a game's own network (`tide/network.h`, `notes/own-network.md`) isn't carried over a native reload: its transports are functions of the library that made them, so `swap` starts the game over, as a full reload does, before that library unloads. On the web a reload goes on with the match closed, as a room's does.
- Pages without watching (`tide build --web`, `cmake/web_page.mjs`) leave out the lines between tide.js's `tide run` markers, and web programs only link reload code when the watching run's `main.c` calls it.

## Confirmed clocks and collider history (2026-10-11)

The frame callback ABI now includes confirmed previous/fraction endpoints. Repository hosts and reload fixtures rebuild together. Client migration resets the confirmed presentation clock and invalidates the old presented input timestamp when adopting a new first tick. The generated completion-slot pointer is tick-local and omitted from migration/copy/pack/hash. Collider history is ordinary typed match data; missing/newly initialized history fails Rewind explicitly. Disabling maxRewind clears previously retained physics history on its next step.

## T? fields across a reload (2026-10-11)

A field declared `T?` is described in `tide_game_layout` as the struct it's kept as, a type named as the `T?` is ("int?") with the fields `value` and `ok`, so it carries over by name like any struct field: a value stays a value, and nothing stays nothing rather than becoming the declared default again. A field that was a `T` and is now a `T?`, or the other way, is another kind and starts at its default (not built: carrying the value across). `migrate_carries_optional_fields_as_a_value_or_nothing` (`platform/tests/migrate.c`) checks both, text included.

## Transform hierarchy layouts (2026-10-12)

Generated private hierarchy singleton maps and their node/entry types use existing
layout metadata, so retained links migrate with ordinary world-owned containers.
Private local component storage names are stable from the qualified source type;
public values use the source C representation. The former local-component
syntax/storage naming is intentionally replaced, without compatibility aliases.
Snapshot and raw-pack restoration are tested with live parent links; a dedicated
hierarchy hot-reload and portable-wire roundtrip remains future coverage.
