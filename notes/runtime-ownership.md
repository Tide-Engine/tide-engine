## Match recordings: hosting hooks, the timeline's streamed format, the managed exports (2026-12-02)

Clear wins under the 2026-11-17 rule (nothing changes with recording off, results unchanged, tested); the whole is
in notes/recording.md. What crosses the boundary:

- `tide/hosting.h`: `tide_hosting_desc.record_user`, `record_begin`, `record_tick`, `record_end` (engine/src/hosting.c
  sets the match's `desc.journal` to its own `match_journal` where `record_begin` gave a recording). No change to
  `engine/src/session.c` or to the journal record's bytes.
- `tide/timeline.h`: the loader reads versions 1 to 3; version 3 is a recording written as the match ran
  (`TIDE_RECORDING_STREAMED`); `tide_timeline_about.unfinished`; `tide_timeline_record`. `tide_timeline_save` still
  writes version 2, through `tide_recording_write_head`.
- `tide/recording.h` (new, platform): the writers a host with only the engine uses (static inline), the file
  recorder, the replay. `tide_replayed` is an optional symbol of the game's C, weak in `tide/run.h`, and
  `tide_host_game.replayed` carries it.
- `tide/managed_run.h`: exports `tide_managed_recording(version)`, `tide_managed_recorded()`,
  `tide_managed_recording_part()`, `tide_managed_recording_end()`. A host that calls none of them runs the module
  as before; managed ABI 1's other calls are unchanged.

Later the same day, for recordings shown from a player's side (notes/recording.md, Shown from a player's side):

- `tide/platform.h`: `tide_headless_desc.ends`, a run with no window that its host ends itself
  (`tide_platform_quit`), so it needs neither frames nor a script. False is as before.
- `tide/recording.h`: `tide_recording_read` (a file's bytes), and a player's side: `tide_side_frame`,
  `tide_side_create/_write/_end/_destroy/_status_of`, `tide_side_load/_next/_free`, `TIDE_SIDE_VERSION` 1. The
  header includes `tide/devices.h`; a side's frames are `tide_devices` whole, so a change to that struct's size is a
  new side layout (the head carries the size and the loader refuses another).
- `tide/host.h`: a replay's frame gives `game->events` the recording's events of the ticks it passed. No generated
  code changed.

If the owner takes these over: the head's offsets are read by `compiler/tests/e2e/managed_store_test.c` and
`platform/tests/travel.c` as written in notes/recording.md, and `recording.h` is one of the CLI's identity sources
(`compiler/CMakeLists.txt`).

## Local entities by their prefab, and local singletons' defaults: embed ABI 33 (2026-12-01, newest)

Mine, a clear win under the 2026-11-17 rule (inert where nothing asks for local entities by their prefab, no world,
hash, snapshot, wire byte or runtime function changed, tested; notes/unity.md, top section). The boundary changed:

- **`tide_embed_view_want(e, bits, types, local, prefabs, prefab_count)`** (`tide/embed.h`, `embed.c`): a third set of
  bits, one for each of the game's first `prefab_count` prefabs (the schema's `prefabs`), saying which local entities
  the packet carries by the prefab they're the root of, beside those `local` shows by a component. NULL or 0: none.
  Kept with the build's hash as `bits` are. `TIDE_EMBED_ABI` 33. The CLI's web program's `tide_unity_view_want(bits,
  types, prefabs)` takes all three sets in one buffer and splits them.
- **The packet** (`engine/include/tide/embed_game.h`): `tide_packet.shown_local_prefabs`/`shown_local_prefab_count`
  and `tide_packet_shows_local_prefab`; a local entity's row says the prefab it's the root of (its u32 prefab, which
  was always `TIDE_PACKET_NONE`). The match's rows still say none. No version change: the field was there.
- **The generated C** (`tidec --embed` alone, where local code spawns or loads a prefab): `tide_local.tide_prefabs`, a
  `tide_attached` table (`tide/attached.h`, the local fields' own) of each local prefab root and its prefab's number,
  noted by the prefab's recorder (`tide_note_prefab`, `prefab_codegen.inc`) and read by the packet (`tide_prefab_of`);
  its rows of entities that are gone go as it doubles. Freed with the local state, cleared by its pack and unpack, never
  packed. Nothing in the runtime is new.
- **`tide_embed_game.defaults`** gives a local singleton of the game's declared defaults too, and `tide_schema_json`
  writes a `"struct"`'s `defaults` where it does (another program's component of the singleton is authored from them,
  and its first write starts from them before the game's first packet).

Tests: `tide_platform_embed`'s `embed_local_prefabs_are_shown_by_name` (`platform/tests/embed.tprefab`), debug and
Windows ASan.

## Local entities in the view packet, written by another program: packet 6, embed ABI 32 (2026-12-01, later still)

The owner's (local entities get GameObjects through view rules, notes/unity.md, top section); the shape is mine, a
clear win under the 2026-11-17 rule (inert where nothing asks for local entities, no world, hash, snapshot or wire
byte changed, tested). The boundary changed:

- **The packet** (`engine/include/tide/embed_game.h`, `TIDE_PACKET_VERSION` 6): entity rows of this machine's local
  entities after the match's, flag `TIDE_PACKET_LOCAL_ENTITY` (4), their handles the local world's; their components'
  rows in the component's own COMPONENT section after the match's rows (its local placement names no section).
  `tide_packet` gains `shown_local`/`shown_local_types` (which local entities: those with a component whose bit is
  set; NULL none) and a second place map (`local_places`, `tide_packet_local_place`, `tide_packet_find_local`,
  `engine/src/embed_game.c`), `tide_packet_shows_local`. Written by `tidec --embed`'s `tide_embed_view`, in a match and
  outside one.
- **`tide_embed_game`** gains `placement_count`, `placements`, `placement_of` (last members, so `TIDE_HOST_SHAPE`
  changes): each component's local placement and the component it places. `tide_schema_json` says a placement's kind
  is `"placement"`, with `"of"`. `write_local` and `set_local` take a component of a local entity by the component's
  own type (load the row's value, put, store back; nothing new in the runtime: the generated
  `tide_load_<placement>`/`tide_store_<placement>`).
- **The platform's** (`tide/embed.h`, `embed.c`): `tide_embed_view_want(e, bits, types, local)`, `local` the shown
  bits (as many as `bits`, NULL none), kept with the build's hash as `bits` are; `tide_embed_local_value`/`_texture`/
  `_object` write a local entity's component (a type in `placement_of`) into the local state the last packet's local
  entities were of (time travel's `travel.local` while it showed another tick, else `tide_run_local`) and never
  remember it for `give_again`. `TIDE_EMBED_ABI` 32. The CLI's web program's `tide_unity_view_want` takes both sets in
  one buffer and splits them.
- **Layout** (`engine/include/tide/layout.h`): `tide_layout_world.archetype_numbers` (last member), each archetype's
  number among the game's, which `tide_migrate_world` now locates carried entities by; packed and unpacked with the
  layout (`platform/src/migrate.c`); generated by codegen.c's layout. A fix: worlds carried over by name in a game with
  local entities were refused (notes/hot-reload.md, top).

Tests: `tide_platform_embed`'s `embed_local_entities_are_shown_and_written` and
`embed_shown_ticks_have_their_own_local_entities`, `tide_platform_travel` (a local `Glint` in `travel.tide`), debug and
Windows ASan.

## Local singletons in the view packet outside a match (2026-12-01, last)

Mine, a clear win under the 2026-11-17 rule (additive, inert where nothing reads it, no world, hash, snapshot, wire
byte, section kind, packet version or embed ABI changed, tested; notes/unity.md, top section). `tidec --embed`'s
`tide_embed_view` (`embed_codegen.inc`, `gen_packet_local_singletons`) writes each local singleton's SINGLETON section
outside a match too (`w` none), inside the same `tide_packet_wants` test, its text read from the local world's heap
(`tide_text_use(NULL, &l->heap)`) under a scratch mark, where it has a local state; the packet still says it isn't in a
match (no entities, no match sections). Local state is there before a match and after one, as views run on it, so the
other program reads a local singleton and writes it from what it holds (Unity's `Set` keeps the fields C# has no type
for). `tide_embed_view_again` writes it again outside a match as in one. The dev inspector's match packet still leaves
local singletons out. Test: `tide_platform_embed`'s `embed_local_singletons_outside_a_match` (`Leaving` in
`platform/tests/embed.tide`: L leaves the match).

## Another program writes local state: embed ABI 31 (2026-12-01, later)

Mine, a clear win under the 2026-11-17 rule (additive, inert where nothing calls it, no world, hash, snapshot or wire
byte touched, tested; notes/unity.md, Scripts write local state). The boundary gained:

- `tide_embed_game.write_local` (`engine/include/tide/embed_game.h`, a new last member, so `TIDE_HOST_SHAPE` changes
  with the table's size and a library another tide built is refused): `tidec --embed` fills it with
  `tide_embed_write_local` (`embed_codegen.inc`, `gen_embed_writes`), which writes a local part (a component's, by its
  entity, a match singleton's) or a local singleton of the game's whole from the view packet's layout plus a command's
  tail of text and containers, made in the scratch area and checked first, then put field by field through the
  existing `tide_text_set`, `tide_list<n>_assign`, `tide_map<n>_assign` and `tide_grid_set` (and `tide_grid_new`,
  `tide_grid_poke`, `tide_list_from`, `tide_map<n>_set`/`_add`, `tide_utf8_valid` to make them): no runtime function
  is new. Rendering resources, Tide's own structs and LocalEntity keep what they have; a bool or char that's no value
  becomes zero. It sets the local world's heaps for itself (`tide_text_use`) and puts back what was there.
- `tide_embed_game.set_local` takes a local singleton's own Texture and Unity-object fields too (by offset, no entity),
  as it took a local part's.
- The platform's (the agent's): `tide_embed_local_value` (`tide/embed.h`, `embed.c`), into the running local state and
  the one a tick shown again runs on; `TIDE_EMBED_ABI` 31; the CLI's export lists and the web program's
  `tide_unity_local_value`.

## Local singletons in the view packet (2026-12-01)

Mine, a clear win under the 2026-11-17 rule (additive, inert where nothing asks, tested; notes/unity.md, top
section): the embed's view packet (`tidec --embed`'s `tide_embed_view`, `embed_codegen.inc`) writes each local
singleton the layout has as a `TIDE_PACKET_SINGLETON` section of its own layout type, inside the same
`tide_packet_wants` test as a match singleton's, its text and containers made the packet's by its
`tide_embed_fix_<type>`, so the other program reads a wholly local singleton as any singleton (Unity's data structs:
`runner.Get<Tide.Game.Plates>()`). In a match only, as everything the packet has. The dev inspector's match packet
(`tide_inspect_match`) leaves them out: its local packet has them already. No section kind, packet version, embed ABI,
`tide_embed_game` member, layout, hash or world byte changed; a host that never says what it wants (a NULL `wanted`)
gets the local singletons' bytes too. `embed_game.h`'s format comment says so. Test: `tide_platform_embed`'s
`embed_view_carries_local_singletons` (`Glance` in `platform/tests/embed.tide`).

## Cached primitive meshes for generated shaders (2026-11-27)

Generated C calls `tide_draw_primitive_mesh` to obtain the current draw list's cached raw Vertex3 mesh slot.
The helper validates the shape and requires positive scale on all mesh axes. It returns zero for an undrawable
shape. Generated code supplies the transform and submits the slot through the existing `tide_draw_shaded`.
`tide_cylinder_scale` and `tide_plane_scale` are inline conversions shared with the plain draws. The existing
plain path keeps its packed GPU layout. The new path reuses geometry on cache hits.
Contracts and Windows ASan/Vulkan and WebGPU pixel coverage are in drawing.md.

## A platform layer with no window of its own, for iOS (2026-11-19)

New, the agent's, under the `platform/` maintenance below; Provisional. `platform/embedded/window.c` and `audio.c`
implement `src/window.h`, `src/audio_out.h` and `src/audio_in.h` for a build that lives inside another program
(tide/embed.h) and has no window, GPU or audio device of its own: an iOS game under Unity, and a console's the same
way. Every function answers as "none": no window opens (`tide_window_open` says why and returns false), no key is
held, no pack is beside a program, no device opens. No new function, no changed signature, nothing an existing build
compiles: the files are in `tide_platform` only where `TIDE_IOS` is set, in place of `desktop/glfw.c`,
`desktop/audio.c` and `src/gpu_vk.c`. Generated C calls nothing new; no layout, hash, snapshot, wire, embed ABI or
host shape changed. The rest of the platform layer builds for iOS unchanged, through its `__APPLE__` branches.
`tide unity --ios` gives the same files to a Unity player's Xcode project as sources (`notes/unity.md`, iOS
players), for which a desktop package installs `platform/src`, `platform/embedded` and what a build generates for
them (the font, the renderer's SPIR-V and kernels) under `src/platform`. Contracts and tests: `notes/ios.md`.
If the owner takes this over: a window of Tide's own on iOS (a standalone app, Metal) would be another backend
beside this one, not a change to it.
## A texture of the other program's own (2026-11-19)

**For the owner to confirm** (built as a clear win under the 2026-11-17 rule: additive, inert outside an embed, no
result of any existing draw changed, tested; notes/unity.md, top section). The generated-C/runtime boundary gained:

- `tide_texture_ref`'s fourth kind (`engine/include/tide/draw.h`): `TIDE_TEXTURE_EXTERNAL` as its `image.height`,
  `tide_texture_external`, `tide_texture_is_external`, `tide_texture_external_id`, `_size`. Generated code calls
  none of them: it reads such a reference through the calls it already made (`tide_texture_size`, the
  `tide_draw_texture_source*` functions), which now know the kind (`engine/src/mesh.c`, `engine/src/draw.c`).
  `Texture`'s layout is as it was, 48 bytes.
- `TIDE_PIXELS_EXTERNAL` and `TIDE_PIXELS_EXTERNAL_RAW` (`draw.h`): a draw-list texture with no pixels.
- `tide_embed_game.set_local` (`engine/include/tide/embed_game.h`), a new last member that `tidec --embed` fills
  (`tide_embed_set_local`, `embed_codegen.inc`): a local `Texture` field of a component's or singleton's own, by
  its type and offset, through the existing `tide_get_<part>`/`tide_set_<part>`. The table's size is now part of
  `TIDE_HOST_SHAPE` (`tide/host.h`, with `tide_host_game`'s), so a library another tide built with a shorter one is
  refused rather than called through a member it hasn't; `TIDE_EMBED_ABI` is 28.
- The platform's (the agent's): `gpu.h`'s optional `external`, `TIDE_GPU_EXTERNAL_LINEAR`/`_RAW`,
  `gpu_record.c`'s `record_external`, `TIDE_EMBED_RENDER_EXTERNAL`, and `tide_embed_local_texture` (`embed.c`).

No world byte, hash, snapshot or wire byte changes: local fields alone take one, and a game's layout is as it was.

**Later the same day** (the owner's "introduce a Unity mesh type directly ... similar for others"; notes/unity.md,
top section), more of the same kind, embed ABI 29:

- `tide_external_ref` (`draw.h`: a number, 8 bytes), what generated code holds for Tide's `UnityEngine.Mesh`,
  `UnityEngine.Material` and `UnityEngine.AudioClip`. Generated views call two new functions with it:
  `tide_draw_external_mesh` (`draw.h`, `draw.c`: `TIDE_DRAW_EXTERNAL`, a command with its matrix, appended between
  lists like the rest) and `tide_audio_play_external` (`tide/audio.h`, `audio.c`: a one-shot with no samples, by
  `tide_clip.external`, a new member in what was padding, which the mixer plays nothing of).
- `tide_embed_game.set_local` takes those fields too, by their size (8) against a Texture's (48).
- The platform's: `gpu.h`'s optional `external_draw`, `platform.c`'s `STEP_EXTERNAL` (the window's passes alone),
  `TIDE_EMBED_RENDER_EXTERNAL_DRAW`, `tide_embed_local_object`, `tide_embed_sounds`.

## The view packet carries what's read (2026-11-19)

Mine, a clear win under the guide's rule (measured, what a reader of everything gets unchanged, tested;
notes/unity.md, The packet carries what Unity reads). `tide_packet` (`tide/embed_game.h`) gained `wanted`,
`wanted_types` and `again`, which a host sets before each `tide_embed_game.view` call, and the inline
`tide_packet_wants(p, type)`. Generated C (`embed_codegen.inc`) tests it around each component's and singleton's
block, and its event taps keep a record only for an event that's wanted (`tide_embed_heard_wants`, from the pointer
the last view call was given: the host keeps the bits where they are). The heard events now go as the next is heard
or the next frame's packet is written, where the packet's end dropped them, so the same frame's packet written again
(`again`) carries them again. No `tide_embed_game` member, signature or `tide_host_game` member changed, so
`TIDE_HOST_SHAPE` is as it was; a zeroed packet (`wanted` NULL: the dev inspector's, any host that never says) gets
everything, as before. `tide/embed.h` gained `tide_embed_view_want` and `tide_embed_view_again` (embed ABI 27, with
Unity's `TideLibrary.Abi`). Hosts, libraries and generated games rebuild together, as for any `tide_packet` change.

## Which tide built a library (2026-11-19)

Clear win, no sign-off (measured: nothing in a frame; results unchanged; tested): a game's library built by
`tide unity` or `tide run` exports `tide_host_library_made_by` (text, written by the CLI's `library.c`, not by tidec; no generated
C or game header changes, so no hash moves), and hosts gain a way to say their own: `tide_run_desc.made_by`
(`tide/host.h`, a new last member, NULL for any) and `tide_embed_made_by(text)` (`tide/embed.h`, the process's,
called by a constructor in the host `tide unity` builds, never by the other program: no embed ABI change and no new
export). `reload_library.inc`'s `load` refuses a library that says another text when the host says one.
notes/hot-reload.md, A library says which tide built it; notes/unity.md, top.

## A check's rows on the tick's pool (2026-11-17, parts)

**For the owner to confirm**: `tide_game.client_hashes` (tide/session.h) may now share its work out on the threads
handed to its caller's thread (`tide_loops_enter`, tide/jobs.h), with the same values; the header says so. The
session (`engine/src/session.c`'s `tick_end`, agent-maintained) hands it the tick's pool: `tide_loops_enter(t->jobs)`
around its call, `tide_loops_leave` after (notes/netcode.md, top section). Generated code (`client_spans_codegen.inc`)
calls `tide_parallel_for` for its parts, and asks whether a pool was handed to the thread with `tide_loops_enter(NULL)`
and `tide_loops_leave` (which give back and put back the one there is): both existing runtime functions, so no new
one, though a `tide_loops_jobs()` that only reads would say it plainer if the owner prefers it. No new hook or
`tide_game` member; the signature and every hash are as they were. New in generated code alone: the memo's stages
(`tide_client_stage`, `tide_client_hasher.stage`), the parts (`tide_client_part`, `tide_client_parts`) and, for tests,
`tide_client_check_digest` under `TIDE_CLIENT_CHECK_DIGEST`.

## Repairs read on several threads at once (2026-11-17, later)

**For the owner to confirm**: what the session asks of `tide_game.client_changes` (tide/session.h) is now that it can
be called on several threads at once for one match (one `lineage`), outside ticks and checks, and writes nothing
another call reads; the session reads an update's repairs on the pool (notes/netcode.md, top section). Its signature
and bytes are as they were. Generated code (`client_state_codegen.inc`, `client_changes_codegen.inc`) gained, for
itself alone, `tide_client_memo_share` / `_unshare` (the match's memo held to read, by any number of threads:
`tide_client_memo.readers`), a hasher that reads it and writes nothing (`tide_client_hasher.shared`, `reading`) and
`tide_client_item_holds`; it calls no runtime function that's new. The session's side: `tide_recipient_delta_pack_with`
(engine/src/recipient_delta.h, the session's own codec) takes its index's room from the caller. No new hook or
`tide_game` member.

## A repair's read into the session's writers (2026-11-17)

**For the owner to confirm**: `tide_game.client_changes` (tide/session.h), a hook between the session and generated
code, now takes three `tide_writer *` (plan, `now`, `was`) and returns a `bool`, where it returned the plan and gave
`now` and `was` back as `malloc`ed bytes with their sizes. Generated code (`client_changes_codegen.inc`) writes each
from its writer's start, growing it as any growing writer does; the bytes stay the caller's. The session
(`engine/src/session.c`, `read_room`) hands it writers with room from repairs already packed, so a read writes into
memory it wrote before rather than fresh pages (notes/netcode.md, top section). No new runtime function; what's
written is byte for byte what was. Callers: `session.c`, `bench/bench.c`'s timing wrapper, and seven
`compiler/tests/e2e/visibility_*_test.c`.

## The inspector (2026-11-16)

New, the agent's: `engine/include/tide/inspect.h`, `engine/src/inspect.c` (notes/standard-host.md, The inspector).
Generated code calls `tide_inspect_writable` (a dev build's TideSetField handler) and fills `tide_game_inspect()`;
`tide_host_game` gained `inspect`, and `tide_tweaks_write` (a value as text into a .tweaks file) is new in tweaks.c.

## Tweaks, the .tweaks files (2026-11-16, later)

`tide/tweaks.h` changed with them (notes/language.md, Tweaks, step 5): `tide_tweaks_read`/`_write` (JSON) are gone;
`tide_tweaks_load`, `_format`, `_save` are new; `tide_tweak` gained `type`, `file` and `plain`, and `tide_tweaks_api`
`layout` and `values` in place of `code` and `path`. Generated code calls none of it.

## Tweaks (2026-11-16)

New, the agent's: `engine/include/tide/tweaks.h`, `engine/src/tweaks.c` (notes/language.md, Tweaks, step 2). Generated
code calls nothing of it; it fills the table (`tide_game_tweaks()`) that hosts read. `tide_host_game` gained
`tweaks` at its end, so hosts and game libraries rebuild together (TIDE_HOST_SHAPE).

## Dev views (2026-11-16)

Generated code gained `tide_dev_view_names` and `tide_show_dev_views` (notes/language.md, `dev` declarations), and
`tide_host_game` two optional members at its end, `dev_views` and `show_dev_views`, which `tide/run.h` fills, so
`TIDE_HOST_SHAPE` changes: hosts and game libraries rebuild together. No runtime function generated code calls is new.
The menu is the standard host's (notes/standard-host.md, The dev menu).

## Page references counted atomically (2026-11-17)

Agent-maintained, under the page and heap maintenance (`tide/page.h`, `engine/src/page.c`, and the counts' users in
`heap.c`, `tide/heap.h`, `table.c`, `tide/table.h`, `rows.c`, `delta.c`, `resident.c`, `asset_store.c`). A server lets
go of a kept tick's world on the pool's background threads (`session.c`'s `let_go`, notes/netcode.md, top section),
while the worlds sharing its pages are copied, written and let go of on others, so every count of references a world
can share is atomic: a page's `refs`, a resident's table of pages, a heap's asset origins (entity orders' and asset
pools' already were).

- **New, generated code calls it**: `tide_page_refs(p)` (an acquire load of `p->refs`), where generated C read
  `->refs` (a system's lanes' fallback in `codegen.c`, the indexes' sites in `index_codegen.inc`, the rows cache in
  `rows_cache_codegen.inc`). `tide_page_retain_more(p, refs)` (runtime only: `delta.c`'s shared base pages).
  `tide_page_retain` and `tide_page_release` are atomic; `tide_page_own_copy` and `_own_copy_around` let go of the
  references they took over through `tide_page_release`, which gives the page back where another holder let go of
  it meanwhile.
- **The contract**: whoever sees as many references as it holds has the page alone, and nobody else can change that
  until it shares the page again; seeing more than it holds, it copies, and a holder that let go meanwhile only makes
  the copy needless. What a page holds is never read or written by whoever only lets go of a reference. Writing code
  must keep to it: read `refs` through `tide_page_refs`, change it only through `tide_page_retain`, `_retain_more`
  and `tide_page_release` (a page nobody else can have yet may be set as before: a new one, a copy, a dropped one
  taken again).
- If the owner takes page.c over: these, and that `let_go` relies on them.

## Pages say where they were written (2026-11-17)

**Agreed with the owner 2026-11-17** ("yes you can go ahead"): the runtime keeps which parts of a page were written
since a check last looked, for the projection checks (netcode.md, top section). Agent-maintained, in `tide/page.h`,
`engine/src/page.c` and the heap's and entity table's writes (`tide/heap.h`, `engine/src/heap.c`,
`engine/src/entity.c`), all already under the page and heap maintenance; tests in `tests/test_heap.c` and
`tests/test_entity.c`. Nothing of it is a world's state: never hashed, packed, sent or compared between machines.

- **What a page keeps** (`tide_page`, whose header is 64 bytes where it was 32): `written`, the lines (64 to a page, a
  bit each: `tide_page_lines`) written since `hash` was made, or since the hash it had while it's out of date; and,
  set by `tide_page_hash` each time it makes a hash, `before` (the hash it had) and `wrote` (what `written` was, which
  starts again). `grain`: a heap page of blocks of one size has their size, 1 << grain bytes (0 for any other page).
- **The contract**: a page whose hash is of what it holds (`hashed` isn't `UINT32_MAX`) holds, in every line `wrote`
  leaves out, the bytes it held when it hashed to `before`. `tide_page_same_since(p, kept, from, bytes)` and
  `tide_page_lines_same_since(p, kept, lines)` say it for whoever kept a hash of the page: true where the page hashes
  to `kept` now, or hashed to it before and those lines weren't written in between. A hash is of the bytes (as every
  kept page hash is trusted already), so it holds whichever page, world, copy or world from bytes the hash was kept of.
- **Who says what**: `tide_page_wrote(p, from, bytes)` and `tide_page_wrote_lines` (atomic: a heap's runs write one
  page on several threads), `tide_page_dirty` (all of it); `tide_page_own` says all of it, `tide_page_own_for(p, mine,
  keep, from, bytes)` the bytes it names. A heap write (`tide_heap_write`, `_write_shared`, `_write_over`, a run's copy)
  says the lines of the block its offset is in (`tide_heap_wrote`, by the page's `grain`, which the place sets as it
  takes the page, unpacking too, and copies keep); a slot's change (`slot_to_change`) its slot's. Anything else says
  all of it: a new page, one taken from the spares (`tide_page_start` where a header was a literal), unpacked, a dropped
  page taken again; and code that only makes `hashed` `UINT32_MAX` (tables' lanes, generated systems'), which
  `tide_page_hash` takes as all of it where nothing was said. A copy (`tide_page_copy`, `_own_copy`, `_own_copy_around`)
  has its source's `hash` and `written`, and the lines of what it doesn't copy.
- **What a writer has to keep to**: it writes only within the block (or slot) it said, between the saying and the next
  hash; a block's bytes are within its own block (as `hashed` already relied on, for the page). A delta that shares a
  base's page whose blocks were smaller than its place says now is given a copy (`tide_heap_unpack_delta`), so a page's
  `grain` is never smaller than its blocks.
- **Generated code relies on** (client_spans_codegen.inc, client_state_codegen.inc): the contract above for heap pages
  of one place (`1 << TIDE_HEAP_PAGE_SHIFT` bytes) and slots' pages (`TIDE_ENTITY_PAGE_SHIFT` slots of
  `tide_entity_slot`); `tide_heap_page_used` as what a page's hash covers; reading a page's `before` and `wrote` only
  once its hash is made (`tide_client_page_hash`, `tide_entities_slot_page_hash`). If the owner takes page.c or heap.c
  over, those are what must stay.

## The server's store: a sharded tick run again (2026-11-29)

`engine/src/storage.c`, `tide/storage.h`, agent-maintained, built as a clear win under the 2026-11-17 rule (a bug fix:
no world, hash or wire change; tested; notes/sharding.md, top section). Generated code now calls
`tide_storage_marked(world)` as a sharded tick copies its world and `tide_storage_rewind(mark)` as it copies it back to
run the tick again (`gen_shard_tick`, only in a game that uses the store), so what a run thrown away asked of the store
is no request. `tide_storage_mark` holds the bound `tide_storage`, its count and its bytes; an unbound world's is
empty and rewinds nothing. If the owner takes storage.c over, the rewind must leave the requests before the mark as
they were and make the load index again (`indexed = UINT32_MAX`).

## The server's store: the files a provider has (2026-11-16, night)

`engine/src/storage.c`, `tide/storage.h` (notes/voxels.md, section 3f). Nothing generated code calls changed. Hosts
have two new calls: `tide_storage_forget_files(io)` (the provider's files or folders changed behind the store: listed
again at the next load; NULL for every provider's; `tide_platform_io_init` calls it as its app's folders change) and
`tide_storage_loads` (counts, for tests and the bench). A provider's `list` is now also called by a load, once, from
the thread that carries requests out.

## A heap's places (2026-11-16, night, later)

`engine/src/heap.c`, `tide/heap.h` (notes/ecs.md, top section), under the heap maintenance. No runtime function
generated code calls changed its contract, but `tide_heap` did: `used`, `free` (and the next section's `live`,
`stub`, `gone`, `idle`) are gone; `place` (what's at each place), `index`, `low`, `taken`, `most` and `dropped` are
new, and `pages` counts places with place 0, 0 for an empty heap. A heap's first block is at 16 KiB (place 1).
Generated code changed with it: `tide_client_page_hash` and `tide_client_page_block` (client_state_codegen.inc)
take a page's bytes in use from the new inline `tide_heap_page_used` where they worked it out from `used`, and
`tide_cached_pages` (cached_codegen.inc) mixes in the place count and each free place where it read `used` and gave
up at a NULL page. Also new: `tide_heap_has` (inline, bytes from an offset in a page the heap has now) and
`tide_heap_handed_out` (asset_store.c's lease check). A heap's packed bytes, its delta, its hash and every world hash
are another format: no world from before reads into this build. If the owner takes heap.c over: generated code relies
on `tide_heap_page_used` being what a page's kept hash covers, on a free place's table entry being NULL, and on a
page in the table staying allocated while a system that may read the heap runs (`dropped`).

## A heap's pages given back (2026-11-16, night)

Replaced by the section above (its four fields are gone).

`engine/src/heap.c`, `tide/heap.h` (notes/ecs.md, top section). No generated code changed and no runtime function it
calls changed its contract: `tide_heaps_settle`, which `apply_commands` already called after a tick's changes and
their flush, now also lets go of each heap's pages whose blocks are all free. Generated code and hosts that read
`tide_heap.page[...]` for anything but a block they hold have to take NULL for a page that isn't in memory
(`tide_client_place_page` did). New: `tide_heaps_gone` (the places given back), and `tide_heaps_pages` counts the
pages in memory. `tide_heap` has four more fields at its end (`live`, `stub`, `gone`, `idle`), none of them part of
a world's bytes or hash.

## A guard's few rows shared out (2026-11-16, last)

No runtime function is new or changed (schedule-and-threads.md, top section). A system whose entities' order goes to
threads in shares and whose guard lets few rows through now has a `tide_own_<System>` whether or not it changes a
component, which the runtime calls before its tasks where it has more than one (`tide_system_tasks.own`, as it was):
it marks the rows the guard lets through and keeps their keys in a tick-local array the world points at while its
systems run (`tide_world.tide_live_keys`, `NULL` in a world's bytes, as `tide_run_keys` is), which its tasks read and
its `tide_done_` reads again. It relies on what the lanes in pieces and the keys by run already rely on: `own` done
before any task starts and `done` after the last, on one thread each, nothing moving a row while a system's tasks run
(`tide_entity_location_at` gives in `done` what it gave in `own`), and `tide_table_lanes_end_pieces` called for
exactly the chunks `tide_table_lanes_begin_pieces` was.

## The completed tick's hash at the projection boundary (2026-11-19)

`tide_game.client_hashes` accepts a nullable pointer to the authoritative
whole-world hash of the exact state it receives. The session passes
`ticking.hash` for the completed tick. Generated code uses it only as the
repair journal's node key and retains the value. Standalone callers pass
NULL to compute the key there. The checked build compares a supplied hash
with its own. The generated header marks Session ABI `client hashes (4)`
so the host and game rebuild together. See netcode.md, Projection journals
reuse the completed tick's hash.

## Frozen worlds (2026-11-17)

`tide_game` gained `freeze_world(world)` (`tide/session.h`; optional, generated for a game whose servers repair by
what changed: tidec's `world_freezes`): the session (agent-maintained) says nothing will change a world until it's
let go of or copied over, and generated `tide_world_hash` keeps what it hashes to the first time (a table by address
in the generated C, under a lock; `tide_world_free` and `tide_world_copy` take a world out of it). The session freezes
each kept tick's world and each player's copied confirmed world, which nothing changes. No runtime function is new
or changed, and nothing generated calls the runtime that it didn't (netcode.md, top section).

## Whom entities came to (2026-11-16, last)

`tide_game` gained `client_came(world, recipients, count, out)` (`tide/session.h`; optional, generated for a game
with projections): whether a visibility group's audience gained each recipient in the checks of `world`
(`client_hashes`) since it was last asked. Generated code keeps it (`tide_client_kept.came`, written by
`tide_client_groups_diff`), nothing in the runtime; the session (agent-maintained) asks once a tick and sends a
repair asked for of an earlier tick as the world is now (netcode.md, top section). It reads and clears the memo's
rows under the memos' lock, and says nothing for a world with no memo or one being hashed. No runtime function is
new or changed. `TIDE_STORED_PER_TICK` (256) is new in `tide/session.h`: the store's answers a server takes into a
tick of a game with projections.

## A handler's put, and pages counted (2026-11-16, later)

No new runtime function. A match or local handler's dispatch took every lane of a `mut` component with
`tide_table_column_mut` before its code and stored through the pointers; it now reads them with
`tide_table_column` and, after the code, calls `tide_table_column_mut` for a lane only where the row's bytes
changed (notes/ecs.md, top section). A put of more than 16 lanes calls `tide_table_scatter` (tide/table.h,
engine/src/table.c, agent-maintained with tests/test_table.c) a run of lanes, by the row's number in its table
(`tide_loc.row`). What generated code leans on, as `tide_store_<C>` already did: `tide_table_scatter` leaves a
lane whose bytes are the value's with its page and its kept hash, and makes the page of one that differs the
table's own (a copy when another holder shares it) before the write: one that wrote without comparing would be
right and would cost a page copy a lane again (`tidec_e2e_handler_lanes` and `tide_tests table_scatter` fail it).
And of pages: a page's place in a table is another page only once a page others hold is written (or the table
grows, is unpacked or freed, none of which a handler's code can do), and a page replaced is still its other
holders' to read: a handler compares against the page it read the row from unless its code can have had the row
written another way. A system written in C and the far-entity marks (`predict_far_codegen.inc`) still take whole
lanes with `tide_table_column_mut`.

`TIDE_PAGE_STATS` (a define for a measuring build, nothing in an ordinary one): `tide_page_stats[4]` in page.c,
declared in tide/page.h, counts pages taken and pages copied from a shared one with their bytes
(`tide_page_take`, `tide_page_copy`, `tide_page_own_copy_around`); bench/bench.c prints them for each side.

`TIDE_ALLOC_COUNT` (2026-11-16; defined by `bench/alloc_count.h`, which a counting tree puts in front of every C
file: notes/benchmarks.md, What the process holds): page.c's `spare_size` says no size is kept spare, so every
page is malloc's and freed, and counted as whoever took it. Nothing in an ordinary build.

## Worker priorities (2026-11-15)

Within the worker maintenance exception (Local worker runtime, Worker admission, below): `tide/worker.h` gained
`tide_worker_reserve_at`, `tide_worker_can_reserve_at` and `TIDE_WORKER_NORMAL/URGENT/BACKGROUND`, which generated C
calls only for a worker call that says a `priority:`; the functions without `_at` are those with normal.
`tide_workers` keeps its queues by priority and hands a provider `threads - 1` calculations at a time, so
`tide_background` and `tide_jobs` are unchanged and a provider needs nothing new. `tide_worker_limits`' first two
members count each priority apart. No match storage, tick order, hash or wire format changed: priorities are this
machine's. Contracts and tests: notes/schedule-and-threads.md (Worker priorities), notes/language.md.

## The server's store: a host that keeps it (2026-11-15, managed hosting)

Agent-maintained, and nothing generated code calls (notes/voxels.md, section 3e). `tide/storage.h` gained
`tide_storage_host` (a `keep` callback a line hands each batch to), `tide_storage_line.host` and `tide_storage_answer`
(a host's answer by number, checked against the request); `tide/session.h` gained `tide_server_desc.store` and
`tide_server_store_answer`. In session.c that's one line in `tide_server_create` (`s->stored.host = desc->store`) and
the answer function, which lands any tick in flight first. `platform/include/tide/managed_run.h` (agent-maintained, the
managed reactor) uses them, with three new exports of ABI 1 and no new import. No layout, hash, snapshot or wire
change, and nothing changes for a server without a host: `tidec_e2e_storage*` pass as they were. After review: a
hosted batch keeps copies of its loads and listings alone (not the tick's saved values), and `tide_storage_host` says
the host answers every number it's handed (`FAILED` where nothing else), as one never answered holds back the rest.

## The server's store: review fixes (2026-11-15, after review)

All agent-maintained (notes/voxels.md, sections 3, 3a and 3d). New at the generated-C boundary:
`tide_storage_takes(kind, key, after)` (tide/storage.h, `static inline`), which an awaited load or listing calls after
`tide_storage_ask` to fail at once with `IOError.InvalidPath` where the store refuses its key; it keeps the bounds
`tide_storage_ask` keeps, and the two must stay the same (a request the store refuses that the check took would wait
for ever). `tide_storage_ask` now takes no save or delete addressed to a task and no kind that isn't one. Hosts:
`tide_io.settle` takes a `context` (the work posted with it, or NULL for everything posted before), which
`tide_storage_finish` and a batch that couldn't be queued use to wait for their own line; `tide_server_desc.asked` (the
requests a start the host ran itself asked, taken into the server's), which `shards.c` and the bench pass. The standard
host gives a run with no window's sessions its files with no `post` or `settle`. No layout, hash, snapshot or wire
change; `bench_voxels`' pin is unchanged.

## The server's store: tasks that await it (2026-11-15, later)

For `await Storage.Load(key)` and `await Storage.List(prefix[, after])` (notes/voxels.md, section 3d). The store's
runtime is unchanged; generated code asks with `TIDE_STORAGE_TO_TASK` and a target of its own (the operation's identity:
the identity clock and a cause), and its `tide_game.stored` now takes such answers, putting each into the waiting task's
frame and returning false where none waits. New at the boundary, both agent-maintained: `tide_game.stored_again(world)`
(tide/session.h), generated for a game whose tasks await the store, which the server (session.c) calls with its store
bound after `tide_session_rewind` and after making a server from a given world (`tide_server_desc.world`), so a waiting
task asks again what its frame keeps; and session.c's `dispatch_injected` binds the store around the messages it takes
before a tick (`tide_storage_bind`/`unbind`), so a sharded game's task that arrives with its entity asks again on its new
shard (generated `tide_shard_take_tasks`). No layout, hash, snapshot or wire change; `bench_voxels`' pin is unchanged.
If the owner takes session.c over: those three calls, and that `stored` can return false for an answer it took and
dropped, are what the generated side relies on.

## The server's store: listings, its own thread, answers for tasks (2026-11-15)

The store's runtime (`tide/storage.h`, `engine/src/storage.c`) is agent-maintained, as is the file provider
(`platform/src/io.c`). Generated C now calls `tide_storage_ask(world, kind, key, bytes, after, to, target)` (two
parameters more than before: a listing's `after` and whom the answer is for, `TIDE_STORAGE_TO_EVENT` or
`TIDE_STORAGE_TO_TASK`) from its eight `tide_storage_*` helpers, and its `tide_game.stored` reads an answer with
`tide_stored_read` into a `tide_stored` (where it took four out-parameters) and makes the event's values with the new
`tide_stored_text`, `tide_stored_bytes` and `tide_stored_keys` (where it made the bytes' scratch block itself).
`tide_stored_next_key`, `tide_storage_key`, the line (`tide_storage_line`, `_send`, `_receive`, `_forget`, `_finish`,
`_waiting`) and `tide_io.post`/`settle` are the engine's and hosts'. `TIDE_STORED_MESSAGE`'s bytes changed (a kind and
whom it's for after its first byte), which no wire version marks: an engine of other sources has another simulation
identity (`TIDE_SIMULATION_RUNTIME` hashes them all), so no player of the old one joins. No layout,
hash or snapshot change; `bench_voxels`' pinned hash is unchanged. Contracts and tests: notes/voxels.md, sections 3a to
3c.

## Repairs from the rows a check wrote down (2026-11-16, later)

No runtime function is new or changed, and `tide_game`'s `client_hashes` and `client_changes` take and give what
they did (netcode.md, top section). What generated code relies on now, all of it existing:

- **A world's hash says what the world holds** (`tide_world_hash`, generated; `tide_page_hash` and the tables',
  heaps' and entities' hashes under it): a server's check historically called it once more a tick, and a repair once for the world
  the player confirmed, to know a world as the one a check left. It relies on a copy of a world hashing as its
  source (pages shared, their hashes kept), on the hash taking in everything a projection reads (tables, heaps, the
  entity table's slots, the singletons), and on a kept hash of a page being right while the page is as it was.
- **A check's memo is the world's** (by its address, emptied by `tide_world_free`): the rows written down are kept
  with it, so they go where it goes.
- **A test's symbol**: a build that defines `TIDE_CLIENT_CHANGES_STATS` gets a global `tide_client_changes_stats[3]`
  in the game's C (repairs by the journal, repairs that walked, rows the first looked at). No other build has it.
- The session now passes the tick's hash to `client_hashes` (2026-11-19, above).

## Projection hashes: rows by their bytes, big containers by their chunks (2026-11-16)

No runtime function is new or changed (netcode.md, top section). What generated code for players relies on now, all
of it existing:

- **A table chunk's columns**: it copies and compares runs of a column's page (`tide_page_data` of
  `tide_table.pages`, a column's `tide_columns.sizes` bytes a row), where it hashed them. A row's value of a lane is
  those bytes, padding and all (generated types' padding is zeroed).
- **A list in chunks**: a container whose elements are more bytes than `TIDE_LIST_CHUNK` is hashed a chunk's worth
  of elements at a time (`TIDE_LIST_CHUNK / size`, by index), and where its list is in chunks in the match's heaps,
  chunk `c`'s part is kept by the hash of the page chunk `c`'s offset is in (the block of offsets after the list's
  header, as `tide_list_chunk` reads it): it relies on chunk `c` holding elements `c * per` on, `per` of them, and on
  a map's entries being its list's elements, an entry's first 8 bytes its order (above 0 for a live one:
  `tide_map_live`). What a big container hashes to doesn't depend on any of it (a list that isn't
  in chunks is hashed the same chunk's worth at a time); only what's kept does.
- `TIDE_HASH_START`, `tide_hash_more` and `tide_hash_end` (net.h) chain a list's chunks' hashes.

If the owner changes how many elements a chunk holds, or a map's entry's header, `gen_client_hv`
(client_state_codegen.inc) says what it assumes; a change to `TIDE_LIST_CHUNK` moves what big containers hash to
(the pins of `visibility_trees` and `visibility_hash_memo`), a server's and a player's machine's alike.

## Projection hashes kept by blocks (2026-11-15, later)

No runtime function is new or changed (netcode.md, the section after the top). What generated code for players relies on now, all
of it existing:

- **A block's bytes**: it hashes a block smaller than a page itself, `tide_hash_wide` over `tide_page_data` from the
  block's offset in its page, for `16 << class` bytes: the class its header's `link` says (`tide_block_class`), or for
  a grid's chunk, whose header is cells (grid.c), the class of `tide_grid_chunk_bytes`. It relies on a block never
  crossing its page (heap.c's alloc), on a page of one place holding only blocks smaller than a page, and on a block's
  bytes being all a value read through it depends on. Bounds are its own: it hashes nothing past the page's `size`
  or the heap's `used`.
- **A page's kept hash**: `tide_client_page_hash` reads `tide_page.hashed` (acquire) and `hash` where `hashed` is
  the bytes in use, as cached functions' keys do (Cached functions' tables, below), and calls `tide_heap_block_hash`
  otherwise. So a hash already kept is taken without the call's count of a move: no hash is made there, so nothing a
  grid's chunk cache holds goes stale by it.
- **Entity slots**: `tide_entity_slot_of` (inline, entity.h) for a slot's `entity` and `snaps`, where it kept the
  slot `tide_entity_slot_index` gave. A slot whose entity isn't the row's says nothing.
- **A map's entries list**: the groups' directory is compared chunk by chunk by `tide_list_chunk`'s layout (a block of
  chunk offsets after the list's header, `TIDE_LIST_CHUNK / size` entries a chunk) and each chunk's page hash.

If the owner changes a block's header, a chunk's layout, or makes a page hold blocks of a page or more beside small
ones, `tide_client_key` (client_state_codegen.inc) says what it assumes.

## Projection hashes by pieces; a field given a copy (2026-11-15)

No runtime function is new or changed (netcode.md and voxels.md, 2026-11-15). Generated code for players now hashes
runs of a table chunk's column pages itself, `tide_hash_wide` over `tide_page_data` of `tide_table.pages`, beside
`tide_page_hash` as before, and digests a Visibility's overrides with `tide_map_next` and `tide_hash_more`. A field
given `x.Copy()` goes through a generated `tide_grid_set_copy` over the existing `tide_grid_set`, `tide_grid_copy`,
`tide_heap_of`, `tide_handle_where` and `tide_pack_holds`; it relies on `tide_grid_set` (`tide_grid_own`) copying a
scratch grid's chunks into the field's heap in its records' order and leaving the scratch grid as it was.

## Heaps per owner in games that hide state (2026-11-14, later)

No runtime function is new or changed (schedule-and-threads.md, top section). Generated code for players now reads
`tide_heaps.all`, `tide_heap_slots` and `tide_heap.runs` directly (`tide_client_heap`, so a read never makes a heap),
besides `tide_heap.pages` and `page` as before, and a system in runs whose rows set groups' audiences logs them with
`tide_gather_push` and reads them back with `tide_gathered` in its `done` (the gathering systems' per-task logs, tag
1); with one piece it calls `tide_heap_run_enter(0)`/`tide_heap_run_leave` around the set, as cached functions do.
If the owner takes heap.c or jobs.c over: those fields' meaning, and a `done` seeing its own tasks' logs for a system
that doesn't gather, are what that code relies on.

## Grids in runs (2026-11-14)

Mine, under the grids, heap and jobs maintenance below (schedule-and-threads.md, top section). No new runtime
function. `tide/grid.h`'s and `engine/src/grid.c`'s functions tell a field's own grid by `tide_handle_in` (any run's
heap of its owner) where they compared `where`s, change and release it through the heap its handle names, and
allocate only from a heap this thread may hand blocks out of: a grid in another run's heap is moved whole into this
run's first (`grid_home`), its old blocks released as another run's are. `tide_par_begin` keeps the grid's own
`where` in the loop. Generated code for a system in runs whose rows queue nothing defines `tide_entity_run`, a
`TIDE_HELPER` of its own (the run of an entity, from its identity), and calls the existing `tide_heap_run_enter` for
each row. A caller of `tide_grid_poke` or `tide_grid_release` that passes a `where` naming another run of the grid's
owner (C reaching a grid of an owner a system changes in runs) is now its owner's, where before it was taken for
another world's and left alone.

## Reads of parts and volumes, banded reads (2026-11-14)

Within the owner-approved pixel readback (2026-11-13) and the owner's "make sure everything we can add or validate we
do" (2026-11-14), agents maintain the new `tide_render_target_read_begin_part(target, image, kind, from, size)`
(generated C calls it for a part of an image and for a Texture3D's box), the request's appended `from`, `size` and
`depth`, `tide_gpu_read_result.depth`, a volume's read in `target_read_names`, and the Grid3 and row-run filling of
`tide_render_target_read_grid`; the renderer's bands (`pixel_reads`, compute.inc) and four ReadVolume kernels in
cull.tide. The shared read table changed layout: embed ABI 26, Unity's `TideLibrary.Abi`, and TIDE_HOST_SHAPE counts
`sizeof(tide_gpu_reads)`, so a library of the other layout isn't loaded. Generated C's new grid helpers
(`tide_grid_carry`, `tide_grid_mine`) and GPU-ticket forgetting (`tide_forget_gpu_<frame>`) are written into the game's
C over the existing `tide_grid_set`, `tide_grid_copy`, `tide_handle_where`, `tide_pack_holds` and
`tide_gpu_list_read_forget`: no other runtime function. Contracts and tests: render-targets.md, top section.

## Grids of numbers as textures (2026-11-14)

Within the owner's "make sure everything we can add or validate we do" (2026-11-14), agents maintain the
grid-cells kinds of a grid's Texture (`TIDE_TEXTURE_CELLS_*`, `tide_texture_cells_bytes`,
`tide_texture_of_grid_cells`, `tide_texture_grid_cells`, and `tide_texture_grid` taking kinds 1 to 6),
`tide_draw_grid_number_texture`, `tide_draw_texture_source_raw` (what a `[Raw]`/`[Raw(T)]` Texture field's capture
calls in generated C) and the texel formats `TIDE_TEXELS_HALF2`, `_HALF4`, `_INT`, with `TIDE_GPU_RG16F` in gpu.h.
Generated C calls the first and the capture functions. No resource-reference layout change: the kind is in bits the
reference had for its 1 or 2. Contracts and tests: textures.md (top); the Unity replay's format and ABI: unity.md.
The same day, for `[Raw]` and `[Linear]` globs and frag sources: `TIDE_PACK_LINEAR` on a `TIDE_PACK_LIST` of
textures' element kind and a `TIDE_PACK_TEXTURES` map's count (`lay_textures` strips it and marks each element),
and generated C capturing a frag's marked source with `tide_draw_texture_source_raw` or `_linear`.

## Grids as bytes (2026-11-14)

Within the grids maintenance exception (`tide/grid.h`, `engine/src/grid.c`), for an endless voxel world's chunks in the
server's store: generated code calls two new functions, `tide_grid_to_bytes(g, shape, repair)` (`cells.ToBytes()`, a
`List<byte>` in the scratch area) and `tide_grid_from_bytes(bytes, shape, repair, &out)` (`Grid3<T>.FromBytes`, a scratch
grid, false for bytes that aren't one), and the inline `tide_cell_bool`, `_float`, `_double` and `_char` from the `repair`
functions it generates for a cell type (`tide_grid_repair_fn`). `tide_grid_from_memory` is the raw form for C and the tests;
`TIDE_GRID_BYTES_MOST` the limit. `grid.h` now includes `tide/list.h`. No layout, snapshot, hash or match-state change: the
bytes are values code makes, and a game that calls neither generates the C it did. The owner should confirm the new
generated calls and the format (docs/spec.md, Grids, Grids as bytes). Contracts and tests: notes/language.md, Grids as bytes;
safety: notes/memory-safety.md, Grids from bytes.

## [Linear] image captures (2026-11-14)

The same owner-approved task adds header-only `tide_tolinear_f`, `_f3`, `_c` and
`tide_todisplay_f`, `_f3`, `_c`, used by generated Math calls and image preparation.
They use the existing deterministic Pow primitive; alpha is copied by the Color wrappers.

Within the owner-approved [Linear] task, agents maintain `tide_draw_texture_source_linear`,
`tide_draw_array_source_linear`, `tide_draw_cube_source_linear` (same arguments as their ordinary captures),
`tide_draw_grid_texture_linear`, `tide_draw_grid_array_texture_linear`, and the internal
`tide_draw_texture_edit_linear` grid writer. Generated shade wrappers call the source capture matching the
static declaration role. No resource-reference layout changes. `tide_draw_texture.linear` selects upload
interpretation and a distinct GPU-cache entry, while append preserves the role and pixel ownership.
Runtime Color-grid captures clamp/decode/premultiply/encode RGB using the quantized stored alpha byte
as coverage, so coverage rounded to zero cannot leave encoded RGB; arbitrary
grid shapes remain validated through the existing bounded grid-image path. Backend private target copies,
formats, lifetimes and validation are recorded in rendering.md and web.md.

## Numeric images and typed clears (2026-11-14)

Within the owner's approved numeric output/image task (2026-11-13, "these make sense, lets do all of these"),
agents maintain the appended tide_target_format catalogue, compact handle catalogue in draw.h/draw.c,
tide_draw_clear_images and the tide_clear_value constructors. Generated C calls the typed clear recorder;
its bounded count is checked against the destination's image count and formats before copying 64 uniform bytes.
Only Color values premultiply. New draw commands store byte offsets, never borrowed payload pointers; append
checks both source spans and destination addition. Old target IDs, 16-bit holds and 64 KiB state alignment stay
unchanged, including native adoption and opaque web reload. Contracts/tests: render-targets.md and shaders.md.

# Pixel readback (2026-11-14)

Within the owner-approved rendering task, agents maintain tide_render_target_read_begin and
_tide_render_target_read_grid, generated async lowering, shared read request extensions, pool capture and
internal kernel. No new gpu.h function. Contracts and lifetimes: render-targets.md.
Since the same day they also maintain tide_render_target_read_begin_as (an image and a kind, tide_target_read),
tide_target_read_words/_fits, tide_render_target_color_count, the request's `image` and `kind`, the result's
`step`, and the ten further read kernels in cull.tide (render-targets.md, Readback of every image).


# Depth-bias draw state (2026-11-14)

Within the owner-approved rendering task, agents maintain tide_draw_set_depth_bias, _unset_depth_bias,
_push_depth_bias and _push_no_depth_bias. Generated C uses the existing draw-setting conventions.
Bounds, batching, backend and ABI details are in drawing.md.

# Runtime written by Claude for now

## Image-writing kernels and Texture3D (2026-11-14)

Within the owner's approved image/volume task (2026-11-13, "these make sense, lets do all of these"), agents
maintain the added `tide_texture3d_*` resource API in draw.h/draw.c/mesh.c, `tide_draw_volume_source`,
`tide_texture3d_of_grid`, `_grid`, `_grid_raw`, `tide_grid_volume_extent` and `tide_draw_grid_volume_texture`.
Generated C calls these for construction, lifetime, metadata, reload and Grid3 conversion. `tide_shader` gains
`image_writes` and `image_formats`, its new read is `TIDE_SHADER_READ_VOLUME`, and the draw list has
`TIDE_PIXELS_TARGET_VOLUME`/`_GRID_VOLUME`. The managed target's volume bit is 62 and is removed from pointers.
Contracts, bounds, tests and backend ownership are in notes/compute.md and notes/textures.md. Hosts and generated
games rebuild together for the shader/state layout; the Unity recorder's ABI is recorded in notes/unity.md.

## Cached functions' tables (2026-11-13)

Generated C calls no new runtime function: a `cached` function's table, its key and its locks are helpers
written into the game's C (`gen_cached_tables` in compiler/src/cached_codegen.inc; notes/pure-functions.md), over
`tide_hash*`, `tide_alloc_zeroed`, `tide_heap_read`, `tide_handle_where`, `tide_pack_holds`,
`tide_pack_generation`, `tide_text_use`, `tide_heap_run_enter`/`tide_heap_run_leave` and `tide_heaps_free`, and
they read `tide_heap`'s `pages`, `page`, `used` and `runs` and `tide_page`'s `hash` and `hashed` directly. Two
things in the runtime changed for it:

- `tide_page_hash` (page.c) stores a page's hash and then `hashed` with a release, where it assigned both
  plainly: a thread that reads `hashed` as set (a cached function's key, with an acquire) then reads the hash
  that goes with it. Same values, same callers.
- `tide_run_unload` (platform/include/tide/run.h) calls `tide_cached_free()` under `TIDE_HAS_CACHED`.

If the owner takes heap.c or page.c over: a key relies on every write to a page clearing `hashed` first
(`tide_heap_write`, `tide_heap_write_shared`, `tide_heap_alloc` and the rest), and on a page read through a
heap's table staying allocated while a system that may read that heap runs, as `tide_heap_block` does.
## Columns and a heap kept for a tick (2026-11-13, evening)

Mine, under the table and heap maintenance below (schedule-and-threads.md, top section, `previous` bindings).
New, and called by generated code (`tide_previous_keep`, `tide_previous_release`): `tide_table_keep` and
`tide_table_unkeep` (`tide/table.h`, `engine/src/table.c`), `tide_heaps_keep` (`tide/heap.h`,
`engine/src/heap.c`). Generated code also gives `tide_text_use_verified` the kept heaps while a tick's systems
run, on each of the tick's threads (`tide_prepare`): in a tick, `TIDE_IN_VERIFIED` names the heaps the tick kept,
where in a frame it names the confirmed world's. No existing function changed.

## A gathering system's log (2026-11-13)

Mine, under the jobs maintenance below (schedule-and-threads.md, top section, has the design and the tests). New in
`tide/jobs.h`, and called by generated code: `tide_task_gather` (a thread-local, the running task's log where its
system's chunks go in more than one piece, else NULL), `tide_gather_push(tag, entry, size)`, `tide_gather_row()`
and `tide_gathered(&tasks)`, which a system's `done` calls for its tasks' logs in order. `engine/src/jobs.c` keeps
a log for each task beside its queue, kept from tick to tick by the thread that runs ticks, hands a task its own
(`task_context.gather`), and around `done` says whose logs those are; what `done` takes now counts in the system's
time. Nothing of a log is in a world, a snapshot or a hash. `tide_system_tasks` is as it was: a gathering system
is one that splits, with a `done`.

## A world's heaps (2026-11-13)

Mine, under the heap, text and list maintenance below (schedule-and-threads.md, top section, has the design and
the tests). The boundary between generated C and the runtime changed:

- A world's heap field is a `tide_heaps` (`tide/heap.h`): `tide_text_use`, `tide_text_use_verified`,
  `tide_world_heaps`, `tide_text_read`, `tide_list_read`, `tide_list_read_count`, `tide_grid_read` and
  `tide_grid_copy_from` take it where they took a `tide_heap`, and generated code calls `tide_heaps_copy`, `_free`,
  `_flush`, `_settle`, `_hash`, `_stale`, `_packed_size`, `_pack`, `_unpack`, `_pack_delta`, `_unpack_delta`,
  `_hash_pages`, `_need_pages`, `_used`, `_pending` and `tide_heaps_of` in the place of `tide_heap_*` on a world's
  heap. `tide_heap` and its own functions are one heap's, as they were.
- A handle's bits and a `where`'s (`tide/text.h`): a world's handle is its heap's id in the low 12 bits and its
  block's offset from bit 8; a `where` is the world in its low two bits and the id above (`TIDE_WHERE`,
  `tide_handle_world`). `tide_handle_where`, `tide_handle_offset` and `tide_handle_of` say and make them; nothing
  else may take a handle apart, and a block's offset is not a handle (two places did, schedule-and-threads.md).
- A game says its heaps before any world is made: `tide_heaps_shape(slots, ids, count)`, from a constructor in its
  generated C. Process-wide, as each game's library has its own copy of the engine.
- `tide_heaps_allow(match, ids, count, who)`, called around each system's task by generated code in builds with
  `TIDE_HEAP_CHECKS` (the `sanitize` preset), does nothing in others.
- `tide_layout_field.heap` (`tide/layout.h`), and `TIDE_HOST_SHAPE` (`tide/host.h`) now counts the layout's type
  and field sizes too, so a library whose layout fields are another size isn't loaded.
- `tide_system_tasks.settles` is true for every system that spawns, not only those split in order: the runtime's
  chain (`engine/src/jobs.c`) is as it was.

## Lookups that guess (2026-11-12, evening)

Mine, under the entity and attached maintenance below (ecs.md, top section). `tide_entity_slot_index` keeps a
thread's guesses by key (65,536 slots, allocated at the thread's first lookup and never freed) and
`tide_attached_find` the row it last found; both check a guess against what it names, and their results and
signatures are as they were. Generated C calls no new runtime function: a view's guard is generated code.
`platform/src/embed.c` calls `tide_loops_enter` around its own frame, as `tide/host.h` does.

## A frame's loops and the slot guess (2026-11-12)

Mine, under the jobs and entity maintenance below (schedule-and-threads.md and ecs.md, top sections). New in
`tide/jobs.h`: `tide_loops_enter(jobs)` and `tide_loops_leave(previous)`, called by hosts around a frame's views
(`tide/host.h` does), never by generated code. Generated C calls no new runtime function: a view's steps call the
existing `tide_text_use`, `tide_text_use_verified` and `tide_pack_use`. `tide_entity_slot_index` keeps a
thread-local guess; its results and every signature are as they were.

## Debug.Log's listener and the host table's shape (2026-11-10)

For Unity's Console (notes/unity.md, Made for production; mine, Provisional): `tide_debug_log_to(heard)` in
`tide/debug.h` and `engine/src/debug.c`, a listener `tide_debug_log` also calls after writing to stderr, NULL
unless a host sets it. Generated C calls no new function: `tide/run.h` puts it in the new last member of
`tide_host_game`, `debug_log_to`, which only `tide/embed.h`'s host calls. A game's library also exports
`tide_host_library_shape` (`TIDE_HOST_SHAPE`, the host tables' sizes), written by the CLI's `library.c`, not by
tidec: a host refuses a library whose number isn't its own (notes/hot-reload.md). Hosts and libraries rebuild
together, as for any change to `tide_host_game`.

## Compressed packs (2026-11-16)

Owner-approved ("lets try option 1": release packs compressed at rest and decompressed at load; the LZ4 codec is
Claude's pick, notes/assets-and-files.md, Compressed packs). New in `tide/pack.h`: `tide_pack_compress` (pack.c,
for tools), `tide_pack_expand` (pack_load.c, for tools and tests), `tide_pack_compressed_header` and its
constants. `tide_pack_load` takes a compressed file as well as a raw one and loads the same pack from either;
its raw path is the code it was, split into `file_is_whole` and `take_region`. Generated C calls no new runtime
function and no host changes: each hands `tide_assets_load` the file's bytes as before.

## The pack read while the window opens (2026-11-18)

A clear win (measured, the bytes the same, tested: notes/assets-and-files.md, its first section). New in
`tide/platform.h`: `tide_platform_pack_ahead`, which `tide/host.h` calls before it opens the window.

## A pack loaded where it was read (2026-11-18)

A clear win (measured, the loaded pack the same, tested: notes/assets-and-files.md, its first section). New in
`tide/pack.h`: `tide_pack_give` and `tide_pack_given`; `tide_pack_load` takes bytes offered to it in place of
copying them. New in `tide/platform.h`: `tide_platform_read_room`; `tide_platform_read_counted` allocates more
than the file's size and reads on the pool's threads when it isn't counting. `tide/host.h` offers the pack it read
(`tide_run_load_given`) and keeps no bytes the pack took. Generated C calls no new runtime function. A page's host
offers nothing: the web platform has no `tide_platform_read_room` (its pack is fetched), and the call is compiled
out for `__wasm__`. Correction, 2026-11-18: it wasn't at first, and every page that loaded said tide.js had no
such function; the Docs job's examples caught it, the web test pages didn't.

## A pack laid out before its images are read (2026-11-17)

A clear win (measured, the pack's bytes unchanged, tested: notes/assets-and-files.md, its first section). New in
`tide/pack.h`, for tools that build packs: `tide_pack_hole`, the builder's `holes`, `tide_pack_texture_room`,
`tide_pack_lay`, `tide_pack_recipe` and `tide_pack_seal`; `tide_pack_end` is lay then seal and gives the bytes it
gave. Generated C calls no new runtime function, the format and `pack_load.c` are as they were.

## Pack format 5 (2026-11-10)

Owner-approved ("feel free to change the pack format"): `engine/src/pack.c`'s builder makes the region in place
and its digest is of the file's pieces (notes/assets-and-files.md, Pack format 5). New in `tide/pack.h`, for tools
that build packs: `tide_pack_reserve`, `tide_pack_digest_of`, `tide_pack_each` and the builder's `base`, `front`
and `each`. Generated C calls no new runtime function; `pack_load.c` is as it was but for the version it takes.

## Owned dependency selection's private world data (2026-11-07)

The revised owner-approved Owned mode adds a generated private tick flag and
system-selection array. Prediction snapshots copy them; logical codecs/hashes
and migration metadata omit them, and raw packed headers/loading clear them.
Generated wrappers retain the existing tide_system_tasks ABI and session's
predict_far/near_same callbacks. No new runtime function or session field is
introduced. Threading/state contracts and native/WASI validation are in
language.md and schedule-and-threads.md.

## Owned prediction and repair comparisons (2026-11-07)

The owner's approved owned-and-children prediction extends the existing
predict_far/near_same callbacks and appends TIDE_PREDICTION_OWNED to
tide_prediction. Generated C calls no new runtime function; no callback or
session field is added. Far tagging includes unpositioned archetypes in this
mode. Repair compression reconstructs full authenticated endpoints when partial
predictions intentionally hold stale far state. Contracts, negative-first
regression, work/byte counts and native/WASI validation are in netcode.md.

## Stable logical Entity boundary (2026-11-06)

Owner-approved implementation: Entity is opaque 16-byte `{uint64_t birth,
lineage}`, independently mapped to private dense slots. Generated match spawns
call `tide_new_entity_key(tide_entities*, tide_entity)` with a final causal key;
serial execution registers it immediately and workers retain exact keys until
canonical task settlement registers them with `tide_entity_create_key`. There
are no temporary IDs or payload rewrites. Unkeyed create remains trusted-C/local
only. Shared equality/order/hash cover the full key. `tide_entities_ordered`
returns a cached borrowed sorted ALIVE array; invalidated arrays survive until
settlement, and snapshots do not share mutable cache ownership. The approved
`tide_entities_ordered_archetypes` completion caches copied ascending archetype-ID
sets, invalidating subsets on actual membership changes while preserving them
for row-only moves. Contracts and
focused validation: ecs.md and memory-safety.md.

Since 2026-11-12 generated walks in entity order call
`tide_entities_ordered_archetypes_slots` (the same keys, with each key's slot
beside it) and `tide_entity_location_at(entities, slot, key)` (inline: the
slot when it's still that key's, else the lookup by key), and a view's blend
calls `tide_entity_slot_index`, `tide_entity_slot_of` and
`tide_entity_born_at(entities, slot)`. Contracts: ecs.md, What a row costs in
entity order.

Attached local fields use a full-key hash index. Shard references carry their
full 16-byte entity key plus an 8-byte shard location; world-clock/status/checkpoint
metadata preserves identity clocks (checkpoint 6). `tide_layout_world` appends
identity_clock/lifecycle_occurrences/lifecycle_count/main_occurrence offsets; migration
validates and preserves the 64-bit clock and occurrence counters across moved offsets and
player-count changes, rejecting missing/zero/bad spans. Old Entity8 saves are not
supported. Session protocol 25 gates the changed simulation/wire representation.

The approved embed completion uses native 64-bit birth/lineage command words,
exact four-u32 web transport, packet 5 and embed ABI 18. New generated/runtime calls
`tide_packet_entity_place` and `tide_packet_find_entity` resolve full logical keys
in a reused packet map, including distinct private slot 0 entries from different
shard worlds. Null/NONE is absent; a duplicate exact key replaces its place.
Reset/free ownership, bounds and validation are recorded in unity.md.


## Deterministic scene preparation (2026-11-05)

Owner-requested implementation, agent-maintained: `tide/preparation.h` and `engine/src/preparation.c`, including
`tide_preparation_update`, `_update_clients`, `_free`, `_publish` and `_view`. Generated code calls `_publish`
at safe statement boundaries; sessions own/update/drain private world jobs through the other calls. The existing
worker provider/cancellation/page APIs are reused. `tide_game` gains optional prepare_pending/prepare/prepared_scene/
prepared_command callbacks (Session ABI preparation 1); generated world readiness/preparation helpers specialize
each game. Hosts and game libraries rebuild together. Contracts/tests: language.md and netcode.md, scene preparation.

## GPU lists in pools (2026-11-05)

Under compute's pre-approved boundary, owner-approved lifting of the storage limit: `tide_shader` gains
`storage_ints` and `storage_table` and its `storage_writes` is 64 bits, its `adds` lose `scratch`; `TIDE_SHADER_STORAGE`
is 64; `TIDE_STORAGE_WORDS`/`INTS`/`RUN`, `tide_shader_table_words`, `tide_shader_storage_ints`,
`tide_shader_pool_written` and `TIDE_GPU_LIST_INTS` (tide/draw.h); `tide_gpu_list_state.ints`. Generated code calls
nothing new: `tide_gpu_list_make`, `_adopt` and `_recreate` take `TIDE_GPU_LIST_INTS` in their stride. gpu.h's
`TIDE_GPU_MAX_STORAGE` is 4 and it gains the optional `storage_most` (every backend; NULL in the recorder and
`gpu_none`). No embed op, packet or ABI change. Hosts, libraries and games rebuild together for `tide_shader`'s
layout. Contracts: notes/compute.md, GPU lists in pools.

## Texture arrays and samplers apart (2026-11-05)

Within the drawing maintenance exception, with the owner's go-ahead for both pieces ("just cause nothing needs [it]
isn't an excuse") and the texture-array design the owner picked. `tide_shader`'s `texture_samplers` (1 + another
texture) became `sampler_count`, `sampler_reads` and `texture_samplers` (a mask a texture), with
`tide_shader_samplers`, `tide_shader_texture_samplers` and `tide_shader_texture_filter`; a run's `sampling` is by
sampler. New calls generated code makes: `tide_texture_array_make_sized[_as]`, `_make_scaled[_as]`, `_layer`,
`_depth`, `_resize`, `_dispose`, `_recreate`, `_size`, `_count`, `tide_depth_array_count`, `tide_draw_array_source`
and `tide_pack_texture_array_of` (`tide/draw.h`, `tide/pack.h`; engine/src/draw.c, mesh.c, pack_load.c), and the
reads `TIDE_SHADER_READ_ARRAY`/`_DEPTH_ARRAY`. gpu.h: `image`/`sampler` in place of `sample`, `array`,
`array_depth`, `array_layer`. Embed ABI 15. Contracts and tests: notes/rendering.md, One image a texture, and
notes/textures.md, Texture arrays: built.

Closing their gaps (the owner: "work on the gaps"): generated code also calls `tide_texture_array_of_grid`
(`tide/mesh.h`), and the draw list `tide_pack_texture_array_blocks` (`tide/pack.h`), `tide_draw_grid_array_texture`
and `tide_grid_array_extent`; `tide_draw_texture` gains `layer_blocks` and the space `TIDE_PIXELS_GRID_ARRAY`;
`tide/texture_blocks.h` `tide_texture_blocks_bc1_to_bc3`. gpu.h: `array_blocks`, `array_of`, `array_write`. Embed ABI
16. Details: notes/textures.md, The gaps closed. Then `tide_embed_render_formats` (`tide/embed.h`, embed ABI 17) and
the recorder's `tide_gpu_record_block_formats`; `tide_texture_array_of_grid` takes `raw`, and
`tide_draw_grid_array_texture` too, with `tide_texture_array_grid_raw` (notes/unity.md, ABI 17).

## Sixteen textures, shared samplers (2026-11-05)

Within the drawing maintenance exception, with the owner's "not cap ourselves to arbitrary limits": `tide/draw.h`'s
`TIDE_SHADER_TEXTURES` is 16 and `tide_shader` gains `texture_samplers` (generated code fills it; nothing new is
called), gpu.h's `TIDE_GPU_MAX_TEXTURES` is 16, `TIDE_GPU_STORAGE_BINDING` 33, and `tide_gpu_pipeline_desc` gains
`samplers` with `tide_gpu_own_sampler`. Hosts, libraries and generated games rebuild together; embed ABI 13
(`TideLibrary.Abi`). Contracts and tests: notes/rendering.md, Sixteen textures a draw.

## A game's keyboard on screen (2026-11-05)

New and agent-maintained, like `tide/voice.h`: `engine/include/tide/screen_keyboard.h` and `engine/src/screen_keyboard.c` (`tide_screen_keyboard_set`, `tide_screen_keyboard_get`), which a game's C (the steam package) calls, never generated code, and the host table's optional `screen_keyboard` getter. Contracts: notes/standard-host.md, A machine that slept, and the game's keyboard.

## Indexed loops' indexes and their caches (2026-11-05)

New and agent-maintained: the index runtime, `engine/include/tide/index.h` and `engine/src/index.c`
(`tide_index_make`/`free`/`begin`/`add`/`end`/`count`/`ordinals`/`find`, `tide_index_hits_init`/`free`,
`tide_index_lock`/`unlock`; since 2026-11-14 exact keys, `tide_index_begin_exact`/`add_exact`/`find_exact` and
`TIDE_INDEX_EXACT`, within the voxel-world task that asked for them), which generated code calls for every indexed
loop. The caches of indexes are
generated helpers (`index_codegen.inc`: `tide_ix_*`, `tide_index_cache_prepare`/`free`), like the rows cache, over
existing runtime calls (`tide_page_retain`/`release`, `tide_table_*`, `tide_list_*`, `tide_alloc*`); a game with an
indexed loop gets a `struct tide_index_cache *` at the end of `tide_world` and `tide_local`, and defines
`tide_loop_indexes_free` (its header says `TIDE_HAS_LOOP_INDEXES`), which `tide_run_unload` (tide/run.h) calls
before the library is unloaded, for the indexes kept outside the worlds. Contracts: notes/indexed-loops.md, Code
generation.

Added 2026-11-16, within the task that asked for them (notes/indexed-loops.md, top sections): an index several
hold, `tide_index_share` and `tide_index_shared`, with `tide_index_free` freeing it for the last holder (a copied
world's sites take their source's indexes). Generated `tide_world_copy` calls the generated
`tide_index_cache_share`; a world's `tide_index_cache` is counted by its holders and may outlive its world while a
copy has yet to take its sites. And followed indexes, an exact-key index that takes in the entries that changed:
`tide_index_begin_followed`, `tide_index_followed`, `tide_index_group`, `tide_index_put`, `tide_index_drop`,
`tide_index_clear`, `tide_index_copy` and `tide_index_changes`, which generated code calls for a world's query by
an exact key (`gen_ix_query_follow`); `tide_index_end` ends one too, and writes nothing to one already built.
Generated code reads a table chunk's pages beside the ones a site holds (`tide_page_data` of both) to find the
rows that differ: it relies on a held page keeping its bytes, as the sites always have.

## Meshes over GPU lists, moved runs (2026-11-05)

Under compute's pre-approved boundary: `tide_draw_mesh_fill_pulled` (draw.h, a pulled shader's stand-in mesh, which
mesh.c's `shaded_mesh` makes), `tide_shader.instance_through`, `.vertex_storage`, `.index_storage`, and the renderer's
`tide_platform_render_passes`. Generated code calls nothing new: `tide_draw_mesh_shaded*` and
`tide_draw_mesh_shaded_indirect` take the new forms as they are. No embed op or ABI change: the recorder already has
`DRAW_INDIRECT` and a pipeline's slot strides. Contracts: notes/compute.md, Meshes over GPU lists.

## Compute's reads back in Unity: embed ABI 11 (2026-11-05)

Under compute's pre-approved boundary, for the Unity replay: `tide/embed.h`
gains the op `TIDE_EMBED_RENDER_BUFFER_READ` (appended) and
`tide_embed_render_read(e, token, data, size)`, which hands the bytes of a read
the other program made back to the recorder; `gpu.h` gains
`tide_gpu_record_read`, and `gpu_record.c`'s `buffer_read`/`buffer_read_done`
keep a table of reads instead of failing each. Generated game code calls nothing
new; the `tide unity --web` program exports `tide_unity_render_read`.
`TIDE_EMBED_ABI` and Unity's `TideLibrary.Abi` are 11, so hosts, embeds and the
package move together. Contracts and tests: notes/unity.md, Compute in Unity.

## Culled runs drawn by a count, joined (2026-11-05)

Within the drawing maintenance exception, internal (no Tide or generated-C change, the same pixels): gpu.h's
`draw_indexed_indirect_count` and `indirect` (every backend and the recorder: embed ABI 12, `TideLibrary.Abi`), the
culling's fourth kernel and joins (`cull.tide`, `cull.inc`), `tide_draw_cull.rows`/`rows_revision`, the diagnostics'
`tide_draw_geometry_row_of` and `tide_draw_geometry_add` (`tide/draw_profile.h`), and the platform's
`tide_platform_draws` (`tide/platform.h`, stats). Generated code calls nothing new. Contracts: drawing.md, Culled runs
drawn by a count, joined.

## Listed runs culled on the GPU (2026-11-05)

Within the drawing maintenance exception, an internal performance change (no Tide or generated-C change, the same
pixels): `tide_draw_shaded_culled` (list_data_cache.h, from `tide_draw_mesh_shaded_list`), `tide_draw_culled_places`,
`tide_draw_run_uncull`, `tide_draw_uncull`, `tide_draw_cull_planes` (`tide/draw.h`), the renderer's
`tide_platform_gpu_culling` (which the standard host sets `tide_draw_list.gpu_culling` from) and
`tide_platform_cull_compare` (tests and diagnostics). Generated code calls nothing new. The kernels are the
renderer's own, in Tide (`platform/src/cull.tide`), built by `tidec --kernels`. Contracts: drawing.md, Listed runs
culled on the GPU.

## Compute: GPU lists, runs and reads back (2026-11-05)

The owner pre-approved compute's boundary ("anything you decide should be
provisional"). New generated-C/runtime functions, agent-maintained with
`engine/src/gpu_list.c` and the draw.c/mesh.c additions:

- `tide_gpu_list_make`, `_resize`, `_dispose`, `_capacity`,
  `_content_revision`, `_adopt`, `_recreate`, `tide_gpu_lists_recreated`,
  `tide_gpu_lists_free`; the renderer's `tide_gpu_list_made`;
  `tide_render_revision_next` (draw.c, the revisions targets and lists share).
- `tide_draw_compute_run`, `tide_draw_gpu_list_set`, `_clear`, `_count`,
  `tide_draw_storage`, `tide_draw_set_storage`, `tide_draw_shaded_indirect`,
  `tide_draw_mesh_shaded_indirect`, `tide_gpu_size`.
- Reads: `tide_gpu_list_read_begin`, `_poll`, `_forget` (generated awaits), and
  the renderer's `tide_gpu_read_requests`, `tide_gpu_read_finished`,
  `tide_gpu_reads_frame`.
- Generated per GPU list type: `tide_gpu_words_<n>`, `tide_gpu_set_<n>`,
  `tide_gpu_list_of_<n>`; per kernel: `tide_run_<n>` and
  `tide_shader_<n>_words_<t>`.

Contracts are in `tide/draw.h` and `notes/compute.md`, Built.

## Cheaper draw diagnostics (2026-11-05)

Within the drawing maintenance exception: `tide_draw_mesh_data` gains `profile_name`, `profile_named_by`
and `profile_named_vertices/indices/version`, and `tide_draw_diagnostics` a private `geometry_index`. Generated
code calls nothing new; hosts and game libraries rebuild together for the layouts. Details: standard-host.md,
Cheaper draw diagnostics.

## Quit and bans across the host boundary (2026-11-04)

Owner-approved for mount-and-rifle's two gaps. Generated code calls no new
runtime function: `Application.Quit` and `Session.Ban`/`Unban` are new
`tide_session_request_kind` values (`TIDE_REQUEST_BAN`, `_UNBAN`, `_QUIT`,
appended so earlier values keep their numbers) through the existing
`tide_local_take_request`, and the local struct gains `bool tide_quit`.
`DisconnectReason` gains `Banned` (`TIDE_DISCONNECT_BANNED`, 7). New host-side
calls: `tide_platform_quit` and `tide_platform_on_close` (`tide/platform.h`),
`tide_server_ban`, `_unban`, `_banned`, `tide_session_ban`, `_unban` and
`tide_session_server` (`tide/session.h`); `tide_server_desc` and
`tide_server_recovery` gain `banned`/`ban_messages`; `tide_embed_status` gains
`quit` in a pad byte (embed ABI 10, Unity's `TideLibrary.Abi`); session
protocol 22; managed checkpoint magic `TDM3`. Hosts and game libraries rebuild
together. Details: standard-host.md, Application.Quit; netcode.md, Bans.

## Predicting near the player (2026-11-04)

For the owner's `predictionRange` ask, within the agent-maintained session area: `tide_game` gains the optional
callback `predict_far(world, player)`, which generated code provides and `session.c` calls before predicted ticks
(`tide_client.far_from`). Generated code calls no new runtime function. Hosts and games rebuild together (Session ABI
marker `predict far (1)`). Games without the setting generate a NULL callback and an unchanged world layout. Contracts and tests:
netcode.md, Predicting near the player alone.

## GUI widget listing (2026-11-04)

Under the existing GUI maintenance exception, with the owner's request ("yes lets do that") that agents click widgets by a list rather than by pixels: `tide_gui` gains `listing` (a borrowed `tide_gui_listing *`, NULL by default), `listed` and the `describing` fields, and `tide/gui.h` gains `tide_gui_controls` and the listing types. Generated code calls nothing new and its C is unchanged. The widget functions it already calls describe themselves, so hosts, libraries and games rebuild together for the layout change. The standard host calls the new platform function `tide_platform_list_controls(&tide_run_gui)` each frame, which sets `listing` only in an `--interactive` run. No match state, wire format or simulation changes. Contracts, tests and gaps: gui.md, Widget listing; standard-host.md, Clicking widgets by name.

## Fonts: the checked reader and the registry (2026-11-03)

Under the drawing maintenance exception, with the owner's request for custom fonts and runtime decoding: `engine/include/tide/font.h` and `engine/src/font_data.c` (font files into checked font data, its check, and the registry of a program's fonts) are Claude's on the same terms. New runtime functions generated code calls: `tide_font_find` (a Font's font, in `tide_font_file`), `tide_font_decode` (Font.Decode's helper) and `tide_pack_font_of` (an `asset Font`); the pack builder gains `tide_pack_font`, which only tidec calls. The C drawing API takes `const tide_font *` where it took a weight's file (`tide_draw_text_at`, `tide_measure_fn`, `tide_platform_measure_text`, `tide_draw_measure_text`), `tide_draw_list` has `fonts` in place of `bold`, a text command `words.font` in place of `words.bold`, and `tide_gui_theme` a `font`; hosts and game libraries rebuild together. No match state changes: a Font is local. Details: `notes/rendering.md`, Fonts of a game's own.

## Grids code owns, in the scratch area (2026-11-03)

Within the grids maintenance exception (`tide/grid.h`, `engine/src/grid.c`), for the owner's decision that grids are
values in all code (docs/spec.md, Grids): a grid code makes as it runs (a local's, a function's result, a copy) lives
in the thread's scratch area, as a local's list does, and is written there. `tide_grid_poke_slow` writes a scratch
grid that isn't the pack's wherever `where` says, or makes one for an empty grid when `where` is `TIDE_IN_SCRATCH`;
`tide_grid_poke`'s fast path sends `TIDE_IN_SCRATCH` to it (it has no heap). Its directory grows into a new scratch
block, the old one left for the area's mark, and a chunk is a scratch block whose header is cells too, read through
`tide_grid_chunk_at` with no heap as the pack's are. `tide_grid_own` (so `tide_grid_set`) copies a scratch grid's
chunks into the world it goes in, where it took only the size; the pack's grids still give their size alone.
`tide_grid_clear` forgets a scratch grid's records. `tide_grid_rows_begin` goes through a scratch grid too, where it
gave nothing. One new function generated code calls: `tide_grid_copy(g, shape)`, `cells.Copy()`, a scratch copy of
any grid. Parallel loops (`tide_par_begin`) still go through a world's grid only, which the checker makes sure of.
No layout, snapshot, hash or match-state change: a scratch grid is never the world's. The owner should confirm the
new generated call. Contracts and tests: notes/language.md, Grids as values.

## Build code's constant lists (2026-11-03)

Under the pack maintenance exception, the owner-approved build code (docs/spec.md, Build code) adds one pack
writer, `tide_pack_values` (tide/pack.h, engine/src/pack.c): a list block of `count` plain elements, the header's
count and room set to `count`, shared by a content hash the caller makes cover the element size. Only tidec calls
it, for a constant `List<T>` build code made; generated code loads that block with the existing
`tide_pack_find` and `tide_pack_handle`, as an asset `List<byte>`. No loader, format version, generated runtime
call or match state changes. Details: notes/assets-and-files.md, Build code.

## Diagnostic geometry boundary (2026-11-03)

Within the owner's approved mesh profiling extension, generated frames install
and restore a borrowed mesh-name callback in tide_draw_list. The existing drawing
maintenance exception covers collector-owned geometry rows, list-owned bounded
contribution chains and renderer submission counters. No new runtime function
is called by generated code. Draw-list/mesh structures grow; command size and
Unity packet layout stay unchanged. Names/sources are copied while recording,
never borrowed across reload. Contracts: drawing.md and standard-host.md.


## Presentation correction clock boundary (2026-11-03)

The generated host table adds optional `age_views(local, seconds)`, implemented
by generated `tide_local_age_views` and called by the host before session
updates. This separates existing correction decay from the once-per-rendered-
frame `frame_time` callback so GPU-wait updates neither reseed local randomness
nor shorten `Frame.dt`. It adds no runtime function called by generated code,
Tide language feature or match-state/storage change. Hosts and generated game
libraries rebuild together for the table layout change. Details and validation
are in `notes/language.md` and `notes/standard-host.md`.

## Camera-relative drawing boundary (2026-11-02)

Within the existing drawing maintenance exception, camera records gain relative
projection/origin data and recorded camera commands retain a bounded reference
to those records. Existing draw functions and generated call signatures stay the
same. Hosts and game libraries rebuild for the C layout change. Generated 3D
shader uniform blocks add the owner-approved camera-origin float4, with 3968
remaining game bytes; 2D stays unchanged. No match state, snapshot, hash, camera
query API or recorded Unity packet shape changes. Contracts and validation are
in drawing.md, shaders.md and rendering.md.


## Render-target content revisions (2026-11-02)

The owner approved a per-target content invalidation query and its runtime
boundary. Generated code calls `tide_render_target_content_revision` and installs
the host metadata scope with `tide_render_target_content_resolver`; both are in
draw.h/draw.c under the existing drawing exception. The renderer calls
`tide_render_target_content_observe` on allocation; web reload carries
`tide_render_target_revision_highwater` through its host header and calls
`tide_render_target_revision_resume` before rebinding. The shared managed state
and C draw-list structures grow; the Tide RenderTarget value stays 24 bytes.
No match state or simulation operation uses the counter. Contracts and tests:
render-targets.md, Cached images detect discarded contents.

## Instance lists kept on the GPU (2026-11-02)

Within the drawing maintenance exception, as an internal performance change the task authorized (no Tide or draw
API change, the same pixels): generated `Draw.Instanced` adapters of listable shaders call the new
`tide_draw_mesh_shaded_list` (`tide/mesh.h`) with a generated `tide_shader_N_listed` words function and a layout
number. They return early when it draws; when it says false, they pack instances as before. `tide/draw.h` gained
`tide_draw_shaded_listed`, `tide_draw_run_instance`, `tide_draw_run_unlist`, `tide_draw_run_stride`,
`tide_draw_run.listed`, the listed vertex stage fields of `tide_shader`, and the private `tide_draw_list.listed`.
Hosts, libraries and games rebuild together for the layout changes. The owner should confirm the new generated
call. Contracts: drawing.md, Instance lists kept on the GPU.

## Loop views of lists (2026-11-02)

Owner-approved ("im ok with redesigning things, if it doesnt touch language and is a net position = do it"): generated loops index lists through `tide_list_loop` (`tide/list.h`, new) with `tide_list_loop_chunk` and `tide_list_loop_own` (`engine/src/list.c`, new), agent-maintained as the generated-C side of list access. No existing runtime function, layout, snapshot or hash rule changed; `tide_list_cache` and its fill functions are as they were. Contracts, measurements and tests: `notes/ecs.md`, Loop views.

## Authored immutable texture mip chains (2026-11-02)

The approved foliage pass extends the existing `tide_texture_blocks` format
enum with RGBA8, preserving its layout and generated-C/runtime boundary.
`tide_texture_level_bytes` and `tide_texture_blocks_decode_level` are inline
compiler/platform helpers, never new generated game calls. Complete descriptor
validation precedes decoding, including clipped BC tail blocks. The existing
base decode helper still has its original signature and delegates to level 0.
Pack/draw borrowing and ownership are unchanged. Backend factories synchronously
upload each authored level; unsupported BC uses an owned temporary full RGBA
chain and frees it after upload. Unity's base-only recorder is unchanged and
does not retain authored mip chains. Contracts and validation are recorded in
`notes/textures.md`, Authored foliage mip coverage.

## Mesh keys for meshes the game makes (2026-11-02)

Owner-approved ("go with your recommendations", including a runtime entry
point that draws a mesh at a given version): generated code calls two new
functions in `tide/mesh.h`, implemented in `engine/src/mesh.c`.
`tide_mesh_key(vertices, vertex_size, indices)` is called once as
`Mesh(vertices, indices)` makes a mesh; its result is simulation state (a
`Mesh<V>`'s id), so it's a fixed definition, the same on every platform.
`tide_draw_mesh_key(d, lists, key)` is called around each draw of a `Mesh<V>`
value. `tide_draw_list` gained `mesh_key_vertices`, `mesh_key_indices` and
`mesh_key`: hosts, libraries and generated games rebuild together. Contracts
in drawing.md, Drawing a mesh at a given version.

## Levels for meshes a game makes (2026-11-02)

Owner-approved (the proposal's recommendations, `lod:` on mesh draws). Within the existing drawing maintenance
exception: generated views call the new `tide_draw_want_levels(list, multiplier, layout)` (`tide/draw.h`), before
a mesh draw and again with NULL after it, passing a compound-literal `tide_mesh_lod_layout` of 1 + field offsets.
`tide_draw_levels_pending` is for tests and hosts. `tide_draw_prepare` now also hands waiting level jobs to the
jobs' optional `background`; `tide_draw_reset` collects them and `tide_draw_free` stops and waits for them. The
simplifier moved from tidec into the engine (`engine/src/mesh_lod.c`, `tide/internal/mesh_lod.h`,
`tide_mesh_lod_make`/`_free`), agent-maintained as the draw list is; generated code doesn't call it. Draw list and
mesh data layouts grew, so hosts, libraries and games rebuild together. Contracts: drawing.md; tests and
validation: assets-and-files.md, both "Levels ... meshes a game makes". Follow-up the same day: generated skinned
draws with `lod:` also call `tide_draw_want_bones(list, model.data)` (`tide/mesh.h`), and tidec's bone weighing
moved beside the maker (`tide_mesh_lod_bones_of`, `_apart`, `_free` in `tide/internal/mesh_lod.h`), which tidec
calls for assets; generated code calls neither.

## Flat shader-data capture memo (2026-11-02)

Within the approved forest submission optimization and existing drawing
maintenance exception, `tide_draw_list` gains private `list_data` metadata.
`engine/src/list_data_cache.h` defines its eight bounded frame-local entries;
`mesh.c` probes current ordinary flat heap lists and `draw.c` resets/frees the
metadata alongside texture lifecycle. No generated call, runtime entry point,
simulation storage, hash or list representation changes. Hosts, libraries and
generated games rebuild together for the C draw-list layout change.

Valid page hashes witness mutation; `heap.moves` alone does not, because unique
pages change in place. Cache hits preserve the hash helper's moves increment so
existing retained writable addresses must revalidate before their next write.
Heap identities are integer values, never dereferenced retained source pointers;
every probe resolves and bounds-checks current storage. Dirty, scratch, packed,
immutable asset-backed and chunked lists retain the original checked path.
Contracts and the three focused Windows ASan regressions are in drawing.md,
Repeated flat numeric-list captures. Full integration passes all 2,908 native
Windows sanitizer and 2,794 web-release CTests; three 1920x1080 before/after
forest captures (10k canopy, 100k wide and 100k ground) match every RGBA pixel.
Independent cache review found no blocking issues. The containing task's
[measurements and reproduction](../bench/results/forest-opt-20261102/README.md)
cover the complete optimization rather than this cache alone.

## All of a pose's model matrices (2026-10-31)

Owner-approved ("OK" to the proposed `pose.Models()`): generated code calls
the new `tide_skinned_models(data, transforms, where)` (`tide/skinned.h`,
`engine/src/skinned.c`) through the adapter `tide_skin_pose_models`, which
returns an empty list for a pose whose count isn't the model's. It reuses the
palette's `global_matrices` (parents before children, `tide_mul_f4x4(parent,
local)`), the order `chain_model` multiplies in, so every element is the bits
`tide_skinned_model` gives that node; the packed-model fast path and the
opened-model path mirror `tide_skinned_model`'s. The result list is made in
`where` before the scratch mark the pass resets. Tests:
`skinned_models_are_each_nodes_model_matrix` (tests/test_retarget.c, owned
bytes, edited scale/rotation, wrong count, no model) and
`tidec_e2e_baked_poses` (packed models, five poses, by bits). Used by
`BakedPoses.Add`/`Of`: 3,000 rows of the 64-deep benchmark chain 134 -> 19 ms.

## Asset LOD multiplier metadata (2026-10-31)

Under the drawing/pack maintenance exceptions, the approved `[LOD(multiplier)]`
adds `tide_mesh_levels.multiplier` and `tide_draw_mesh_data.lod_multiplier`.
The existing pack writer/reader and `tide_draw_mesh_levels` carry it; no new
runtime entry point is introduced. Pack word 27 was reserved and now holds
the multiplier, zero meaning 1. Hosts/libraries rebuild for the C structure
changes; simulation, snapshots and generated mesh values retain their layouts.
Contracts and native ASan/WASM tests are recorded in assets-and-files.md.

## Destination LOD pixel tolerance (2026-10-31)

Within the draw-list maintenance exception and the owner's approved tolerance
task, generated settings call `tide_draw_set_lod_pixels`,
`tide_draw_unset_lod_pixels`, `tide_draw_push_lod_pixels` and
`tide_draw_push_no_lod_pixels`. These replace the former C-only global
`tide_draw_lod_pixels` with destination-local state and ordinary block cleanup.
`lod_pixels` moves from `tide_draw_list` to `tide_draw_place`; hosts, libraries
and generated games rebuild together. No match state or simulation changes.
Contracts and native ASan/WASM validation are recorded in drawing.md.

## Parts and non-uniform retarget scale (2026-10-30)

Under the skinned/retarget maintenance exceptions: `tide_skinned_data_decode_parts`
(build-time; `tide/skinned_data.h`) decodes keeping chosen parts, and
`retarget.c` accepts non-uniform scale on nodes the transfer doesn't need. No
generated call or plan layout changed; uniform rigs give the same bits.
Details: assets-and-files.md, [Parts], and retargeting past non-uniform helpers.

## Compressed pack images alone (2026-10-30)

Under the pack and drawing maintenance exceptions: a pack texture block may be
its GPU blocks with no RGBA (`texture_at`; `tide_pack_texture_find` gives NULL
pixels; `tide_pack_texture_blocks_find`), and `tide_texture_blocks_decode`
(inline in `tide/texture_blocks.h`) decodes their largest level where the
platform can't upload them (`texture_for`). Generated code calls nothing new;
C reading a pack image's pixels must allow NULL for a compressed one. Details:
textures.md.

## Sampler constants and scratch lifetime follow-up (2026-10-30)

Within the approved animation performance task, retained immutable sample
plans now fold unique single-key channels into their starting pose, including
folded wrapper locals. The value uses the sampler's existing key reader and
final quaternion normalization. A channel is eligible only when no other
channel writes the same destination node/path; all duplicate writers retain
their original per-frame order. Mutable/unkeyed models retain the existing
per-call path and complete validation. Canonical cubic tracks require at least
two keys, so this folding applies to STEP and LINEAR single-key tracks only.
Plan keys, bounded cache ownership, pack-generation invalidation, refusals,
public API, world storage and exact sampled bits are unchanged.

`plan_apply` now reclaims its temporary arrays when the output is proven flat
scratch storage sized before its mark. Other scratch outputs keep the prior
conservative lifetime rule because writes can copy chunks after that mark.
This prevents large channel/group arrays accumulating across samples in one
view. The 192-channel stack threshold remains: a measured 256-channel trial
was slower and was reverted. The cold `plan_constants` helper stays out of
line; `sampled_value` is forced inline so its new preparation-time caller does
not introduce a call per channel in the hot loop. Release object disassembly
confirms no `sampled_value` symbol/call, while preparation retains its helper.
No interpolation or normalization expression was changed.

Two focused tests compare retained packed/asset plans to the unchanged mutable
path across single keys, mixed interpolation, duplicate order, signed zeros,
non-unit rotations, nonfinite clocks, folded wrappers and snapshot-preserving
heap outputs. A 300-channel/300-group fixture exercises both temporary-array
spill paths and checks stable scratch marks plus exact pose hashes across
repeated sampling. Full native ASan and WASM suites pass: 2,906 and 2,794
enabled tests respectively, with one preexisting disabled MicroDuck test on
each. Every existing deterministic hash pin is unchanged. Final paired
measurements and the separate, approximately unchanged cold-load cost are in
assets-and-files.md and `bench/results/retarget-playback-20261030/`. The related
generated fresh-pose and redundant Clamp-duration fixes are in language.md.

## Owned runtime-baked animations (2026-10-30)

The owner approved `map.Bake(animation, target.skeleton, sampleRate = 60)`
and the AnimationCatalog overload, returning ordinary owned animation values
with `fails IOError`. Generated wrappers use the shared baker below. Their
temporary results are ordinary scratch byte lists; no scratch asset marker,
global payload registry or new value layout is introduced. The existing
scratch lifetime and caller capability rules remain in force.

The agreed generated-C boundary adds
`void tide_skinned_own(tide_list *data, uint32_t where)`. Animation model-data
ownership, including nested values and each catalog source, calls it when
storing a copied value. A valid canonical model copied to a real match/local
heap becomes an existing `TIDE_LIST_ASSET` descriptor with its own lease in
that heap's refcounted asset pool. Already immutable values acquire another
descriptor lease; the borrowed source is never released. Assignment promotes
the incoming value before releasing its old destination, including aliases.
Scratch/no-heap destinations and noncanonical bytes follow generic byte-list
ownership. Packed descriptors are span-checked before their trusted list path.

The private `tide_asset_model` constructor makes and validates the immutable
payload once, hashes its existing content identity, and transfers its sole
reference to the destination pool. It registers nothing globally. Snapshot,
raw/delta transfer, clear, unload and write-detachment use existing asset-list
machinery. Stored baked or decoded Animation bytes therefore get existing
immutable sampling/model caches; immediate scratch-only playback retains the
checked cold path. An edited/detached value loses its immutable sampling proof.
No pointers enter world pages, and no cache is part of match state.

Catalog wrappers stage every successful part before publishing a result. The
new `tide_retarget_bake_with_budget` shares bounded samples, source-plus-target
transforms, sampled key numbers and encoded bytes across all source models;
both its budget and outputs remain unchanged on a failed part. Its original
single-model entry point delegates with a zero budget. Canonical output and
solver arithmetic are unchanged, so the bake algorithm version stays 2.

Three `skinned_own_` C tests cover cache proof and exact samples, independent
leases, replacement aliases, match/local ownership, scratch reset, source
release, snapshot retention, raw pack/unpack, mutable detachment, chunked data,
invalid data fallback and pack unload/span safety. The additional baker budget
test checks cross-source totals, every work limit, hostile uint64 totals and
atomic failure. All three ownership fixtures and the 26-test combined retarget
filter pass within the complete native ASan and WASM engine suites.

Promoting a stored decoded Animation changes its physical heap representation
from copied byte pages to immutable descriptors. The existing skinned e2e's
world-hash pin intentionally changes from `13181359130345510980` to
`18284937891356215991`, identical on native ASan and WASM. Its pose bits,
snapshot, packing and replay checks remain unchanged and pass. This is an
ownership representation change, with no calibration or sampling math change.
Final compiler/release integration and stored-bake timings are recorded by the
coordinator in language.md and assets-and-files.md.

## Shared retarget baking support (2026-10-30)

Within the owner's approved profile-assets and Retarget-attribute task, agents
maintain `tide/retarget_bake.h`, `engine/src/retarget_bake.c` and their focused
tests alongside the existing skinned/retarget maintenance exception. The C
helpers `tide_retarget_bake`, `tide_retarget_bake_with_budget` and
`tide_retarget_bake_skeleton` are compiler and cold-path support. The first two
also serve the approved generated bake-on-load wrappers described above.
There is no tide-motion dependency.

The baker borrows canonical source/target lists, a prepared pointer-free map
and scalar settings. Clip index -1 selects the source catalog; a nonnegative
index selects one clip. Successful output is free-compatible canonical bytes
owned by the caller, independent of input lifetimes. Both output parameters,
scratch and world bytes remain unchanged on failure. It uses existing sampling
and retarget application, with temporary scratch poses and bounded owned
sample/encoder buffers; no pointer enters simulation state or a prepared map.
It does not depend on the map's private layout. The skeleton-only helper
strips reference geometry and animation without changing original target
identity. No existing runtime signature or canonical format is changed.

Sampling, compression, named resource limits, approximation boundaries,
profile/cache integration and tests are recorded in assets-and-files.md,
Profile assets and retargeted animation baking. The seven focused C fixtures
pass native ASan and WASM as part of the 25/25 combined retarget filter,
including immutable caller/snapshot state, complete truncated source coverage
and scale rejection. Private native/WASM comparisons agree over all 1,181 bake
samples and every node. Final compiler/build/editor integration coverage is
recorded in notes/tide-programs.md.

## Humanoid retargeting boundary (2026-10-30)

Within the owner's approved standalone retargeting task, agents maintain
`engine/include/tide/retarget.h`, `engine/src/retarget.c` and their focused C
tests until the owner takes them over. This adds three generated-C runtime
calls: `tide_humanoid_auto`, `tide_retarget_create`, and `tide_retarget_apply`.
The compiler owns HumanoidRig/HumanoidBone/HumanoidBoneStatus, RetargetMap and
RetargetError wrappers, typed Bone provenance checks, and value lifecycle
handling. Public contracts and supported limits are in assets-and-files.md
and the Pose documentation. There is no tide-motion dependency.

Auto takes canonical skeleton bytes plus reference transforms and returns
55 integer role indices and statuses as ordinary owned lists. Create takes
actual source bytes separately from source reference bytes/transforms/roles
and target reference bytes/transforms/roles. It returns an immutable List<byte>
plan and the initial leg-length root scale only on success. Error codes are
OK, InvalidRig, MissingBone, AmbiguousBone, InvalidReferencePose,
IncompatibleSkeleton and UnsupportedScale in that order (0 through 6). Role
values follow the declared HumanoidBone order, ending with UpperChest. Status
values are Missing=0, Automatic=1, Uncertain=2 and Manual=3. Missing and uncertain
required-role diagnostics identify the role; a failed Create preserves outputs.

The v3 plan contains a 136-byte header, a 12-byte record per actual source node,
and a 160-byte record per target node. Static assertions pin their padding-free
layouts. Records carry parent/source indices, scalar options, calibrated
quaternions and reference local transforms; they contain no pointers, caches,
asset offsets or allocator handles. Lists therefore keep normal copy-on-write,
snapshot, hashing and packing semantics. Changes to this private plan layout
must change its magic. No existing canonical asset format or skinned ABI changes.

Preparation validates canonical data and positive uniform reference scale,
accumulates model transforms once, binds export names using stable sorting,
then prepares semantic anchors and torso/twist chains. Hand ancestry and chain
sampling use parent-first/monotonic passes. Apply reads only the immutable
skeleton headers for node counts and SHA-256 identity (with a chunk-size static
assertion); it does not flatten or traverse whole mesh/animation payloads.
Packed skeleton and plan headers and payload spans are checked before access.
Needed source/target globals and every output local are staged in scratch; only a completely
valid result prepares/resizes/writes the destination transform list. Existing
destination storage is reused. Source transform/output aliasing is supported;
aliasing a transform output with a byte-list plan or model is rejected. Reused
scratch outputs and world outputs release the temporary staging mark; only a
newly allocated scratch output retains it. No persistent pointer escapes.
Current source scales must match the prepared static export scales. Finite
options, hierarchy order, indices and intermediate transforms are checked;
malformed inputs cannot partially mutate the output or its match heap.

The arithmetic uses Tide deterministic quaternion/vector functions and basic
IEEE operations. Original `tests/test_retarget.c` rigs verify independent
geometric expectations, export separation, missing optional source roles,
automatic/manual diagnostics, invalid data atomicity, copy-on-write snapshots
and cross-platform output bits. Native ASan and WASM passed all twelve new C
fixtures, the existing retarget regression and both new public API e2e cases.
The initial 13-frame pose hash was `a669d398066dafa5`. The intentional local-space
arithmetic change below replaces it with `1c354e8036dca9f4`, verified and pinned
on native ASan and WASM. Existing skinned CPU coverage passed 62/62 on each. Private user-asset
measurements and visual checks are recorded with the asset contract.

The same-day performance follow-up keeps the public C ABI and all ownership
rules. Prepared inverses, alignment rotations, heading and twist axes are
normalized once; direct matching source/target parent chains additionally keep
two local calibration quaternions. Applying these directly avoids reconstructing
and cancelling whole global chains. Other joints, torso/twist helpers and hips
retain the global solver. This is mathematically equivalent but intentionally
changes float rounding, so the private plan magic is v3 and the bake/cache
algorithm version is 2. Existing imported or baked asset formats are unchanged.

Prepared source/target dependency flags close over ancestors of every required
global transform. Every input local and accumulated scale is still checked.
Unused global positions are proved finite with a conservative bound: the
unit-quaternion rotation's intermediates are bounded by 13 times the maximum
scaled local-position component; the fast proof uses 16 times that component,
adds the parent's bound and requires at most FLT_MAX/4. If inconclusive, the
whole source or target hierarchy is evaluated with the original composition
before any output is committed. This preserves rejection of overflow in unused
branches. Specialization indices, sentinels, matching-parent eligibility and
dependency flags are checked before use. Input lists use one checked view and
output writes copy contiguous runs, including copy-on-write heap chunks.

Five additional C fixtures cover retained scratch, multi-chunk input/output and
plans with snapshots, finite and overflowing large-position fallbacks, static
scale/nonfinite rejection in skipped nodes, signed/nonunit quaternions and
forged specialization metadata. All 25 tests in the combined retarget filter
(17 new runtime fixtures, the earlier binding regression and seven bake
fixtures) pass native ASan and WASM with the new pinned bits. Release timings and
old/new geometric error measurements are recorded in assets-and-files.md.

## Kept sample plans and model facts (2026-10-30)

`tide_skinned_sample` and `tide_skinned_sample_into` keep what they decide
from a model's bytes (validity, binding, output nodes) in sample plans,
private to `engine/src/skinned.c`. `tide/pack.h` gains
`tide_pack_generation()`, which the runtime reads and generated code doesn't
call; it changes on every pack load, unload and `tide_pack_mesh_updated`.
The same day, keyed models' facts and looked-up names are kept per thread
for Pose indexing and Model, and Model multiplies only a bone's ancestors. No
generated call, signature, layout, pose bit or world byte changes. Contracts
and tests: assets-and-files.md, Kept sample plans and model facts.

Merge review found a same-slot lifetime bug in the new compatibility fast path:
looking up the second model can replace the first model's cache slot, making
two different skeletons compare equal. `tide_skinned_compatible` now copies
the first node count and skeleton hash before the second lookup. This preserves
the identity checks used by Pose blending and HumanoidRig reference-pose edits;
it changes no ABI or arithmetic. The regression
`skinned_known_model_compatibility_survives_cache_collisions` packs 33 distinct
identities against the 16-slot cache and checks every packed, asset-held, mixed
and owned pairing, including equal identities held through different handles.

## GUI looks boundary (2026-10-29)

Within the owner's approved GUI looks task, generated code gains the
tide_gui_animate[_float2|_color][_from] calls (GUI.Animate) and sets
tide_gui.seconds from the frame's length at the start of tide_frame.
tide_control gains hover/press/focus floats and tide_gui_theme nine fields;
tide_gui grows the motions table, so hosts, libraries and games rebuild
together. The existing GUI temporary maintenance exception applies. Fills add
no runtime function: they're compiler-supplied Tide code over Draw.Instanced.
No match state, wire format or simulation arithmetic changes. Contracts,
validation and gaps: gui.md, Looks.

The desktop demo's gaps (2026-10-29, same task) add generated calls
tide_gui_begin_target, tide_gui_begin_target_unshown, tide_gui_tween[_from],
tide_ease_in_f, tide_ease_out_f, tide_ease_in_out_f, tide_ease_in_back_f,
tide_ease_out_back_f, tide_render_target_logical and
tide_render_target_valid_id, and draw helpers tide_draw_restore_to and
tide_draw_move_gui_in. tide_gui and tide_gui_group grow fields (space,
in_target; home, targeted, space_before), so hosts, libraries and games
rebuild together. No match state or wire format changes; the easing functions
are plain IEEE arithmetic usable in match code.

## Private cached-chunk task shortcut (2026-10-29)

The follow-up performance change is confined to compiler-generated tasks. An
all-private whole chunk calls its existing cached rows helper after invalidating
the same changed pages' hashes; the existing task handles every fallback. No
runtime source, function, signature, ownership rule or persistent layout changes.
Contracts: language.md, Whole cached-chunk task shortcut. Measurements and
validation: benchmarks.md and its linked evidence.

## Derived sparse-selection cache (2026-10-28)

The selective-query performance task adds compiler-private retained selection
plans through existing `tide_page_retain`/`release` and allocation functions.
No runtime file, exported engine function or generated-C/runtime signature
changes. Eligible generated worlds append an opaque derived-cache pointer;
hashes/components keep their bytes, copies keep independent cache ownership,
and raw save headers clear that pointer (with a small zero header-size growth).
The generated header's cache ABI marker forces migration whenever private
payload or cleanup layout changes; same-layout payloads own all descriptor
metadata and contain no code addresses. Detailed contracts: language.md,
Retained sparse row selection. Validation, measured gains and remaining Bevy
leads are recorded in benchmarks.md and the linked raw evidence.

## Conditional destruction row optimization (2026-10-28)

The owner's sparse-filter/churn performance task changes only private generated
compiler helpers: bool-returning row-update variants and validated-location
`destroy_at`, with bounded C-stack predicates before ordinary destroy recording.
Generated code calls the same queue/entity/table runtime functions with their
existing contracts. No runtime entry point, persistent layout, ownership policy,
deterministic order or hash changes. Eligibility, fallback and regression
contracts: ecs.md, Pure row updates before conditional destruction.

## Blend shapes kept by name (2026-10-27)

`tide_skinned_data_keep_shapes` (`tide/skinned_data.h`, `skinned_decode.c`)
is build-time support tidec calls for `[BlendShapes]`; generated code calls
nothing new. Contracts and tests: assets-and-files.md.

## Lenient separate-rig binding (2026-10-27)

Owner-decided (docs/spec.md, Separate-file binding): `tide_skinned_sample_into`
and `tide_skinned_pose_into` skip required source nodes the target lacks;
present nodes keep the strict parent rule. No signature, generated call,
canonical byte or world byte changes. Contracts and tests:
assets-and-files.md, Clips skip nodes the model lacks.

## Blend shapes (2026-10-27)

Owner-decided import and CPU bake (docs/spec.md, Skinned meshes). Within the
existing skinned maintenance exception: `tide/skinned_data.h` version 2 with
shape tables and getters `tide_skinned_data_shape`/`_shape_delta`, and the new
generated-C calls `tide_skinned_shape_count`, `tide_skinned_find_shape`,
`tide_skinned_shape_name`, `tide_skinned_shape_weight` and
`tide_skinned_shaped(data, weights, vertices, vertex_size, position_at,
normal_at, tangent_at)` (`tide/skinned.h`, `skinned.c`). Generated code calls
them only in programs that name `blendShapes`, `Shaped` or `BlendShape`; no
existing function, struct, draw entry point or shader changes, and models
without shapes keep their version 1 bytes. Contracts and tests:
assets-and-files.md, Blend shapes.

## Prehashed asset lookup (2026-10-27)

The owner explicitly approved lookup by the pack's existing SHA-256 name ID
and equivalent fingerprint support before generated code depended on it.
The existing pack maintenance exception covers tide_pack_find_id and
tide_pack_find_mesh_id (tide/pack.h, pack_load.c). Their string counterparts
remain ordinary C convenience APIs. Pack format, model geometry/provenance,
simulation storage and deterministic identities are unchanged. The fingerprint
request's optional id is private compiler/emitted-loader support, not a new
exported runtime structure. Contracts/tests: assets-and-files.md; CLI shipping
policy and validation: cli-and-packages.md.

## Time travel's session calls (2026-10-26)

Unity's time travel (notes/unity.md) extends the agent-maintained session and platform areas. Generated code calls
no new runtime function. It provides one new optional `tide_game` callback, `keep_commands(to, from)` (a copy of the
hidden `tide_command_state` singleton, generated for games with commands), which the session calls; the generated
header's Session ABI marker says `rewind (1)`, so hosts and games rebuild together. New host-side session calls in
`session.c`: `tide_session_record` (with `tide_session_recorder`), `tide_session_remote_players`,
`tide_session_rewind` and `tide_replay_check`. New platform surface: `tide/timeline.h` (`platform/src/timeline.c`),
the embed's travel calls (embed ABI 7), `tide_run_unblended` in `tide/host.h` and `reload_before` in
`reload_library.inc`. Contracts and tests: netcode.md and unity.md.

2026-11-19 (notes/unity.md, Time travel's gaps): `tide_replay_heard` in `session.c` (a replayed tick's events, by the
existing `tick_events` / `tick_client_events`) and `tide_timeline_heard` in `tide/timeline.h`, both host-side and
agent-maintained. Generated code calls nothing new, no `tide_game` member is new, and no layout, hash or wire
format changed. The same day: `tide_session_recorder.verified` (a client's confirmed ticks to a recorder, read from
its ring after its update) and `tide_timeline_follow` / `_follows`, on the same terms. And
`tide_timeline_desc.layout`, `tide_timeline_set_layout` and the recording file's version 2 (its layout and its
worlds as `pack_world` has them, carried over by `tide_migrate_world`): platform-side, nothing in the engine.
Later that day: `tide_session_recorder.beside` (a sharded match's other followed worlds), a client's journal for its
session's recorder (`tide_client.journal`, internal to session.c), `tide_timeline_follow_beside` / `_beside`, and
embed ABI 30 (`tide_embed_travel`'s three counts). Still nothing generated code calls, and no layout, hash or wire
change.

## Twelve texture drawing boundary (2026-10-25)

The owner-authorized Render3D extension completes the existing drawing/platform
boundary at twelve shader textures. Existing tide_draw_shaded, shaded_instances,
blit and mesh-shaded wrappers take uint64_t sampling instead of uint32_t; no
runtime entry point is added. tide_shader/tide_draw_run and GPU descriptor
layouts grow, so hosts, game libraries and generated games rebuild together.
Texture reference storage, capture ownership, skin palette/influence functions
and simulation state are unchanged. The platform's existing pipeline bridge
takes a second read-kind bank; the recorded pipeline shape and matching Unity
consumer move together to embed ABI 6. Contracts and scoped validation are in
drawing.md, rendering.md, web.md, unity.md and shaders.md.

## GUI priority follow-up boundary (2026-10-25)

Within the owner's delegated GUI/API/performance task, generated code gains
Rect-based drawing wrappers, tide_gui_begin_scroll/begin_layout_scroll and
focus_next/clear_focus calls. GUI_SCROLL lowering stages offset values in locals
and writes back through ordinary checked assignment on all exits; no pointer
into game heap storage crosses a block. The existing GUI/drawing temporary
maintenance exception applies. tide_gui grows local navigation/scroll/edit state
and an optional clipboard callback, so hosts and games rebuild together. The
standard host binds that callback to tide_platform_copy; a zeroed/custom host
keeps it absent. No match state, wire format or simulation arithmetic changes.
Contracts, validation and remaining gaps: gui.md and drawing.md.

## Worker admission, stopping and task handles (2026-10-25)

The owner requested automatic backpressure and cooperative abandonment, then
approved explicit Task/LocalTask handles and shared waiter semantics. The
existing worker maintenance exception includes tide_worker_cancelled, reserve/
can_reserve/submit, transfer_ready/begin/transferred and tide_workers_frame.
The worker group owns a ticket hash index, live/retired lists, soft capture/
transfer budgets and worker-side timestamps. Parallel helpers inherit the
current cancellation predicate. Provider completion still owns safe release.

tide_gui borrows optional worker_limits. Worker profile rows and counts extend
tide_profile; only the frame thread publishes the worker's measurements.
Hosts/libraries/generated code rebuild together. The generated Task registry,
typed result storage, tracing, cancellation context and operation validation
use existing list/table/heap/layout APIs and add no runtime task function.
Contracts, measurements and validation: language.md, schedule-and-threads.md
and benchmarks.md.

## Custom GUI composition (2026-10-24)

Owner-delegated GUI work continues the existing GUI/drawing maintenance exception.
Generated calls add `tide_gui_layout_reserve`, `_reserve_flexible`,
`tide_gui_begin_draw`, and `tide_gui_begin_key`, `_key_long`, `_key_text`.
GUIControl's adapter copies four new interaction fields. The GUI uses the new
drawing helpers `tide_draw_restore_window` and `tide_draw_move_gui`; these are
not language builtins. No renderer backend, simulation or networking interface
changes. Hosts/games rebuild for GUI/group/control layout additions. Contracts
and validation: `notes/gui.md`, Custom control composition.

## Local worker runtime (2026-10-24)

The owner approved local workers with owned inputs/results, local async callers
and shared-pool parallel loops. Agent-maintained with the compiler and existing
jobs/platform maintenance: tide/worker.h and engine/src/worker.c. New generated
calls are tide_worker_start/_poll/_forget/_enter/_leave and
tide_workers_collect/_free. Existing parallel_for delegates to
tide_worker_parallel only outside simulation ticks. Groups retain captures
until provider completion and release them on the frame thread.

tide_jobs appends optional background/help callbacks using tide_background.
Providers publish done after returning from game code and prioritize loop
helpers. tide_gui borrows an optional jobs pointer, supplied by the standard
host. Generated local state has transient group/provider pointers, cleared
from saved headers, and resettable worker tickets. Hosts, libraries and games
rebuild together; positional jobs initializers were completed. No match storage,
tick order or math contract changed. Contracts/tests: language.md and
schedule-and-threads.md.

Worker audit changes are internal to the same maintenance exception: a private
dispatch wrapper skips abandoned queued items, and disposal abandons every item
before helping/draining. Existing public signatures and provider completion
ownership are unchanged. Tests and compiler boundary corrections: language.md.

The owner-approved read-only grid inputs add no runtime function: a private
generated capture copies directory/chunk bytes through tide_heap_alloc/_write
and existing grid accessors. Ordinary runtime grid copy/assignment semantics
remain unchanged. CPU helper reachability and foreach emission are compiler-side.

## Shard recovery admission release (2026-10-24)

`tide_server_unadmit` (`tide/session.h`, session.c) is part of the existing
agent-maintained shard/session implementation. The shard agent calls it for
a zero-cookie admission instruction after a global departure. It removes the
reservation and clears an unused slot's old cookie/digest/identity, preserving
an active connection or ordinary migration reservation. Anonymous allocation
cannot take an admitted slot meanwhile. Generated code calls no new runtime
function: lifecycle deduplication uses a hidden, bounded match-state bitset
through the existing list/COW functions. Checkpoint envelope 5 commits player
metadata and pending notifications before game delivery. Contracts, failure
reproductions and validation: `notes/sharding.md`, Border and recovery audit.

## The host's events from the server's tick (2026-11-04)

The owner decided the server's machine keeps no client world of its own. The
generated `tide_game.tick_client_events` takes a fourth argument, `all`: the
log `tick_events` would record, for the host player's local handlers (NULL:
recorded nowhere, as before). Generated code calls nothing new; the session
calls it. The Session ABI marker says `host events (1)`. Contracts and tests:
notes/netcode.md, The host's player shares the server's world.

## Every player's frame at once (2026-10-24)

The owner, after the Earth stress test: "seems like we should optimize stuff".
Two optional `tide_game` callbacks extend the existing visibility session
boundary, generated and called by the session: `client_hashes` (every
recipient's projection hash at once) and `client_input_masks` (which input
slots each recipient may have). Generated code calls nothing new. The session's
`store_client_frame` takes the batch's hash and inputs (`frame_inputs`).
Contracts and tests: notes/netcode.md, Per-recipient simulation.

## Journals and recovery (2026-10-23)

The owner asked for recovery from an input log. Engine-side and the agent's:
`tide_server_desc.journal`/`journal_user`, `tide_replay` and
`tide_replay_tick` (`tide/session.h`); `tide_shards_desc.journal`, `flush`,
`checkpoint`, `checkpoint_seconds` and `tide_shards_recover`
(`tide/shards.h`); `tide_shard_status.ranges_end` and
`tide_shard_game.owned`, which generated code fills (a new last member). The orchestrator is now a shard agent (`tide/shard_agent.h`) and a coordinator (`tide/shard_coordinator.h`) exchanging bytes, both engine-side; `tide/shards.h` runs them in one process.
Generated code calls nothing new. Contracts and tests: notes/sharding.md.

## Shards (2026-10-23)

The owner agreed the design (docs/spec.md, Shards) and that the engine has the
shard protocol and a one-machine orchestrator. New runtime the generated code
calls, all the agent's, in `tide/shard.h` and `engine/src/shard.c`: the
thread-locals `tide_shard_code`, `_occurrence`, `_this` and `_delay_now`;
`tide_shard_use`/`tide_shard_owns_now` (the world a tick or frame reads
`Shards.Owns` against); the tick reruns `tide_shard_tick_begin`, `_again`,
`_free`, `_skips` and `_touched`; `tide_shard_note`, `_dropped` and
`_note_dropped`; `tide_shard_next_outgoing`; the byte lists `tide_shard_bytes_*`;
and the inlines `tide_shard_header`, `_patch_u32`, `_write_regions`,
`_box_holds` and `_box_near`. In `tide/entity.h`: `tide_entity_create_at`, `_install`,
`_forget` (with `TIDE_ARCHETYPE_AWAY`), `_died_here` and `_set_snaps`. In
`tide/jobs.h`: `tide_new_entity_by` and `tide_tick_systems.create`, a new last
member every generated initializer fills (`NULL` outside sharded games). In
`tide/session.h`: `tide_game.shards` (the generated `tide_shard_api`) and the
server calls `tide_server_inject`, `_injected`, `_admit`, `_connected` and
`_cookie`. The orchestrator (`tide/shards.h`), the shard client
(`tide/shard_client.h`) and the hosting calls `tide_hosting_server`, `_keep`,
`_front`, `_open`, `tide_hosting_client_beside` and `_of` are engine-side and generated code doesn't call them. Contracts
and tests: notes/sharding.md.

## The game's shaders, for prewarming (2026-10-22)

The owner asked for shaders to be compiled as a game starts rather than at
their first draw. Generated code calls no runtime function for it: tidec
writes a data symbol in the game's C, `const tide_shader *const
tide_game_shaders[]` (every shader and `NULL` after them, in every game; not
in the header, which is the game's hash), and `tide_shader.blit` for a blit's
shader (`tide/draw.h`). `tide/run.h` declares the table and fills
`tide_host_game.shaders`, a new last member (`tide/host.h`); the standard
host hands it to the new platform surface, the agent's:
`tide_platform_prewarm` and `tide_platform_prewarm_waiting`
(`tide/platform.h`), and the test hook `tide_platform_shader_pipelines`
(`platform/src/gpu.h`). Hosts, libraries and generated games rebuild together
for the two layout changes. Contracts and tests: rendering.md, Pipelines made
before they're drawn.

## LookRotation normalizes its arguments (2026-10-22)

`tide_lookrotation_q` in `tide/math.h` (existing math maintenance) keeps its
signature and now normalizes forward and up, with decided fallbacks for a
zero forward and an up along it. It calls the existing inline
`tide_fromto_unit_f3`, `tide_fromto_q` and `tide_normalize_q`. No new function,
structure or generated call. Contracts and tests: `notes/language.md`,
LookRotation of any length.

## Tide's audio inside Unity (2026-10-22)

Owner: "lets get audio working". An embedded frame now submits its audio:
`tide/host.h` calls `tide_platform_audio` embedded too (it skipped it), and
`platform.c`'s embedded branch submits to the mixer and stops natively, or opens
the page's own audio device once on the web. The new embed surface is the
agent's: `tide_embed_audio` and `tide_embed_microphone` (embed ABI 5, `embed.c`,
over the existing `tide_audio_out_fill` and `tide_audio_in_push`),
`tide_platform_embed_microphone` (`embedded.h`), and `tide_embed_status`'s
`microphone` byte. `tide_embed_destroy` forgets the mixer first. Generated code
calls nothing new. Contracts and tests: `notes/unity.md`, Audio and the editor's
workflow.

## Tide's renderer inside Unity (2026-10-22)

Owner: "let's do the 3d drawing and shaders". The Unity front end's drawing
replays the renderer's GPU calls (`notes/unity.md`, Tide's renderer in Unity). The new platform
surface is the agent's:
- `platform/src/gpu_record.c`: `tide_gpu_record` and its begin/end/reset/close,
  declared in `gpu.h`.
- `tide_platform_embed_render`, `_render_view` and `_reset` (`embedded.h`, at the end of
  `platform.c`), which point `gpu` at it and run `draw_list`. The scene view's picture
  added `view_only_3d` and `view_world_to_clip`, read in `camera_3d_to_clip` and
  `draw_list`'s step loop.
- `TIDE_RENDERER_WGSL` (`shaders.h`), the list `platform/tools/spirv_shaders.c`
  now writes from.

`tide/host.h`'s embedded camera became matrices (`tide_run_view_camera_transform`,
`_projection`, set with `tide_draw_set_camera_matrices`) for `tide/embed.h`'s new
`tide_embed_camera`. Generated code calls nothing new.

## Optional session voice (2026-10-22)

The owner requested an optional Opus voice package and selected working session
voice after the need for local audio/session hooks was explained. This maintains
the existing agent-owned package/session/platform areas. No new generated-C
runtime function or language builtin is introduced: ordinary extern calls reach
the package. New C host surface is `tide_voice_provider`, set/get registration,
`tide_host_game.voice`, and `tide_session_listen_data`, `_send_data` and
`_data_generation` with its callback/byte limit. The codec, queues and stream
state are in `packages/voice`; mixer and capture APIs remain unchanged. Hosts
and libraries rebuild together for the optional host-table member. Stop runs
after mixer forget and before unloading package code. Full contracts, limits,
tests and provisional implementation choices: `notes/voice-package.md`.

## Session.invite (2026-10-21)

Owner-approved (every web game's multiplayer as "host a room, copy a link,
send it"). Generated code calls no runtime function for it: `session.invite`
reads the generated `tide_local.tide_invite` (256 bytes, so a game's layout
hash changes once), which the generated `tide_local_set_session` sets to the
room and the new generated `tide_local_set_invite` replaces. New platform
surface, the agent's: `tide_platform_room_invite(room, out, size)` and
`TIDE_INVITE_BYTES` (`tide/platform.h`, `platform/src/rooms.c`), the page's
`tide_web_room_invite` import (`tide_web.h`, `tide.js`), and the optional
`tide_host_game.set_invite` after `set_session`, which `tide/run.h` fills and
`tide/host.h` calls each frame: hosts and game libraries rebuild together.
`tide_embed_status` is unchanged. Contracts and tests: webrtc-and-rooms.md.

## Draw.Sprite (2026-10-21)

Generated code calls four new `tide/draw.h` functions for `Draw.Sprite`, the
owner having asked for a sprite call ("yes do it", 2026-10-20):
`tide_draw_sprite(d, texture, center, size, color)`, `tide_draw_sprite_rotated`
(a rotation before the color), `tide_draw_sprite_part` (a `tide_rect` of uvs)
and `tide_draw_sprite_part_rotated`, all inline over
`tide_draw_sprite_placed` (more of a run of quads is stored where the call
is, as a mesh's is). The texture is a `tide_texture_ref`, as
`tide_draw_mesh_texture`'s, already sampled as the call says. The list gained
`pack_named`, `pack_slot` and `pack_frame`, the pack image found last this
frame. Contracts in drawing.md, A sprite in one call.

## Drawing's third round (2026-10-20)

Generated code calls the same `tide/draw.h` names as before; several are now
header-inline over out-of-line functions that are the old bodies
(`tide_draw_plain_placed`, `tide_draw_round_rect_placed`, `tide_draw_mesh_placed`,
`tide_draw_mesh_3d_placed`, `tide_draw_instance_stored`), and
`tide_draw_mesh_with` is what `mesh.c` calls for Tide's lists. The draw list
gained `quads`, `quad_count`, `quad_capacity` and `mesh_last`, and
`tide_draw_kind` gained `TIDE_DRAW_QUADS` at its end: hosts and libraries
rebuild with the engine, as for any draw-list layout change. The embed packet
is unchanged (quads go out as meshes). Contracts in drawing.md, Recording
inline and quads as quads.

Plain shapes as records, after: the list gained `plains`, `plain_count` and
`plain_capacity`, `tide_draw_kind` `TIDE_DRAW_PLAIN` (after
`TIDE_DRAW_QUADS`), the command a `plain` member, and `tide/draw.h`
`tide_draw_plain`, `tide_draw_color_bytes`, `tide_draw_plain_color` and
`tide_draw_expand` (a list's commands with each plain shape one of its own,
which the embed packet goes out as), and `plain_open` and
`tide_draw_plain_run` (a run's count, the open one's being the list's records
from its first on). `tide_draw_rect` and the other plain shapes keep their
names and arguments. `tide_gui_group` gained `panel_plain`, `commands_from`
and `plains_from`.

## Map views generated code keeps (2026-10-20)

Owner-approved (the performance pass's second round: "a list view resolved
once per function", for map lookups): generated code now calls `tide/map.h`'s
`tide_map_view` (a struct of two `tide_list_view`s), `tide_map_views_none`,
`tide_map_find_in` and `tide_map_view_entry`, and through them
`tide/list.h`'s `tide_list_view_hold`, `_holds`, `_find` and `_at`, all
inline. `tide_list_view_of` became `tide_list_view_find`, which fills a view
in place (it grew a held list's identity and the first 32 chunks' places);
`tide_map_find` keeps its signature over `tide_map_find_in`. Each function
declares `tide_mv`, a view for each map it reads or sets by key (codegen's
`declare_list_caches`), beside `tide_lc`. Contracts in ecs.md and
language.md, Map views. `tide_list_cache_fill_mut` finds a side-by-side
list's block once (internal; same results).

`tide_scratch_mark`, `tide_scratch_reset` and `tide_heap_flush` are inline
over `tide_scratch_top` and the out-of-line `tide_scratch_reset_to` and
`tide_heap_flush_pending` (the functions as they were), as
`tide_list_prepare` is over `tide_list_prepare_borrowed`: generated code
calls the same names as before (ecs.md, Per-row scratch reset and heap
flush inline).

## A page's hash by stripes (2026-10-20)

`tide_hash_wide` in `engine/src/net.c` keeps its signature with a new
definition (ecs.md, A page's hash by stripes), and `tide/net.h` gains
`tide_hash_wide_baseline`, the same number without AVX2, for tests. Generated
code calls neither directly and nothing new; `tide_page_hash` is unchanged.
Session `PROTOCOL` is 17 (netcode.md).

## Events in runs (2026-10-20)

No runtime function is new to generated code, and none changed its signature
or behavior. Generated code that records a system's one Send in runs now
pushes them with `tide_queue_push` (one item a run, notes/ecs.md, Events in
runs) and no longer calls `tide_queue_push_run`, which stays in tide/table.h
with its tests (`tests/test_table.c`). `tide_table_column_mut`'s inline fast
path skips writing back a page pointer that didn't change.

## Performance pass (2026-10-20)

No runtime function is new to generated code. `tide/list.h` gains
`tide_list_view`, `tide_list_view_of` and `tide_list_view_at`, and `tide/map.h`
`tide_map_hash_word`; `tide_list_prepare` is inline over the new
`tide_list_prepare_borrowed` (the function as it was). These are helpers of
the inline `tide_map_find`, `tide_map_hash_bytes` and `tide_list_prepare`
(and of map.c), which generated code reaches only
through those, as before. `engine/src/grid.c`'s window functions keep their
signatures; `buffer_for` is private. Generated list helpers read
`tide_list_cache`'s fields as `tide_list_cached_at_mut` does. Contracts are in
ecs.md and schedule-and-threads.md, Performance pass.

## View packets and schemas for tide/embed.h (2026-10-20)

The owner approved the Unity front end's interface (`notes/unity.md`, Phase 1
interface): a view packet written by generated code, a command packer and a
schema. Generated code built with `tidec --embed` now calls new agent-maintained
engine functions in `engine/src/embed_game.c` (`tide/embed_game.h`):
`tide_packet_begin`, `_grow`, `_section`, `_text`, `_list`, `_places`, `_end`
and `_free`, and `tide_schema_json`. They grow buffers through `tide_realloc`
and bound every size; a game built without `--embed` calls none of them, and
no existing function, struct or the generated header changed. The platform's
`tide/embed.h` host is agent-maintained with the rest of `platform/`.
`tide_embed_game` later gained a last member, `defaults`, a generated function
`tide_schema_json` calls for each component's default bytes (Unity's inspector
shows them), and then `component_scenes` after `component_locals`, a generated
table of which components are scenes' tags, which the schema marks (2026-10-21);
still no generated call into the engine beyond those above. On 2026-10-22 the packet gained an EVENTS section
(`TIDE_PACKET_EVENTS`, version 3: the events this machine heard, which the generated code keeps in a `tide_packet`
of its own and writes with `tide_packet_grow`), `tide_embed_game` its last members `event_count`/`events`, the
schema an "events" list and kind "event", and `defaults` commands' values too; no new engine function. The same
day `tide_packet_text` and `tide_packet_list` began each entry from a multiple of 8 of STRINGS' bytes (version 4), and
generated code packs lists, maps, sets and grids with the functions above.

## Double Position attribute (2026-10-20)

The owner-approved attribute extension changes compiler acceptance and uses
existing generated correction helpers. Double errors retain the field's type;
no new generated-C/runtime function, storage contract or runtime implementation
is introduced. Scope and validation: notes/language.md.

## Double math and matrices (2026-10-20)

The owner's completion request extends the existing temporary math maintenance
area with tide_*_d transcendental functions and inline tide_*_d2x2/d3x3/d4x4
matrix helpers, following float naming and operation order. No engine state,
container or networking runtime API changes. The vendored binary64 kernels
live in engine/src/math64 and ship as source through the existing recursive
engine-source installation/CLI build. Float kernels remain in math.c unchanged.
Contracts, numeric accuracy limits and validation: notes/language.md.

## Double numeric values (2026-10-20)

The owner-approved scalar/vector addition extends the existing temporary math,
text/JSON and migration maintenance areas. Generated basic math/conversion/hash
calls use inline tide_*_d/d2/d3/d4 in tide/math.h. Text calls
`tide_str_add_double`, `tide_str_add_d2/d3/d4`, `tide_str_parse_double`,
`tide_json_double` and `tide_json_add_double`, following their float counterparts.
The feature is authorized; these helper shapes and narrowing/literal choices
are first-build implementation picks, recorded provisionally in the spec.

No world/container/session runtime structure or exported networking function
changes. Input doubles reuse two ordered tide_bits_put/get calls. Layout metadata
appends TIDE_LAYOUT_DOUBLE; generated games and migration hosts rebuild together.
Full contracts, gaps, safety and validation: notes/language.md and
notes/memory-safety.md.

## Shared player ceiling (2026-10-20)

The owner approved the shared 65,536-player/connection ceiling. This maintains
the existing temporary player/session/hosting/platform exception. No new runtime
function is generated or exported. tide_player_set gains an active-word prefix;
tide_server_recovery carries caller-provided game-sized digest/identity output
buffers instead of global-ceiling arrays. Its getter fills those buffers.
Generated hosts/games rebuild together through the Session ABI marker. Session
protocol 16 and managed checkpoint envelope 2 are described in netcode.md.

## Inside Out conventional completions (2026-10-20)

Under the owner's conventional API-completion instruction and existing math
maintenance exception, generated Math calls use inline tide_asint_f/f2/f3/f4,
tide_asfloat_i/i2/i3/i4 and tide_hash_f/f2/f3/f4. Bit casts use memcpy; float
hashes reuse existing integer xxHash mixing. No simulation layout or arithmetic
changed. The standard host additionally obtains the existing window ratios
through tide_platform_screen_scale and supplies draw-list screen_scale metadata;
generated frames call no platform function. Hosts/libraries rebuild for that C
layout addition. Private CPU aggregate borrowing adds no runtime entry point or
public Tide reference semantics. Contracts/validation: notes/language.md and
notes/drawing.md.

## Explicit skinned instance adapters (2026-10-20)

The approved `Draw.Instanced` skinned-model overload needs no new runtime API.
Generated code uses the existing rest/pose atlas or saturated-layout capture,
separate-rig pose binding, scratch reset and shaded-draw recording interfaces.
Runtime implementation and ownership stay as recorded below. Pose values are
captured before return and compatible items batch through existing palette
pages. Compiler fixtures and platform pixels are recorded in `notes/drawing.md`.

Recorded containers (2026-10-19) introduce no runtime API, struct or function
contract. Compiler-private read analysis and self-contained journal tails reuse
existing value codecs, tide_writer/reader, heap resolvers/allocation and event
log ownership operations. The shared generated codec moves from
client_state_codegen.inc to value_codec_codegen.inc; recipient state retains
its existing encoding. Delivery/validation uses a temporary heap and restores
both resolvers/scratch afterward. Details and validation: notes/language.md.

Query local fields (2026-10-19) add private generated get/mut/reset helpers and
conditional row birth metadata. They use existing tide_attached_*, tide_table_*,
scratch, seeding and owned-value functions. No runtime declaration or new
generated-C/runtime function contract is introduced. Mutable mismatched births
reset in place so active outer field pointers stay valid. See language.md.

Recorded-owner event filters (2026-10-19) use compiler-private payload metadata
and optional player parameters on generated private availability helpers.
No engine runtime API, tide_heard structure, world state or session protocol
changes. The existing agent-maintained event log/hearing functions retain
their occurrence deduplication contract. Details and validation are in
notes/verified-and-local-handlers.md.

## Conventional resource metadata (2026-10-18)

The Render3D resolution follow-up (2026-10-29) completes DepthTexture.size by
reusing tide_texture_size with a compiler-created TIDE_TEXTURE_DEPTH marker in
the temporary reference's image.height. No runtime entry point, signature,
stored resource layout, frame resolver or ownership contract changes. The
existing temporary draw/mesh maintenance exception applies; details and tests
are in textures.md, Depth dimensions.

Within the owner's authorized API-completion pass, generated local code now
calls `tide_texture_size(tide_texture_ref)` and borrows/restores a frame resolver
through `tide_texture_target_pixels(tide_target_pixels_fn)`. Both live in the
existing temporary draw/mesh maintenance area. The resolver is a borrowed
machine-local callback, carried by tide_draw_list.target_pixels, not a world
pointer or a simulation allocation. Hosts and game libraries rebuild together
for the draw-list C layout change. Asset/grid/target safety and coverage are in
notes/textures.md; no container layout or simulation ABI changed.

## Approved math API completions (2026-10-18)

The owner authorized FromToRotation and Scale as conventional additions within
the existing math maintenance exception. Generated code now calls inline
`tide_fromto_q(float3, float3)` and `tide_scaling_f4x4(float3)` in `tide/math.h`.
The former uses a private inline `tide_fromto_unit_f3` to normalize directions
across the finite float range before building the shortest rotation. The
existing two-argument `tide_scale_f4x4` still means scalar multiplication of a
matrix. No runtime data structure, world layout or existing function changed.
Contracts and validation are in `notes/language.md` and `notes/shaders.md`.

## Recipient visibility (2026-10-15)

The owner approved entity/component visibility, shared live audience groups,
partial client simulation, authoritative corrections and separate availability
events. This work maintains the existing temporary session/entity/event runtime
exception. Generated code uses private specialized group/policy and canonical
value codecs built on existing containers; it calls no new exported runtime
function. Optional `tide_game` projection, input-filter, lifecycle-journal and
availability callbacks extend the existing session boundary. Hosts and generated
games rebuild together through the Session ABI identity marker. Protocol 15's
simulation identity includes the recipient state and listener journal schemas.

Entity metadata pages may be absent between visible global entity IDs. Dense
tables keep their previous hash/pack/delta representation; sparse tables have an
explicit indexed-page representation. Generated local delivery reconciles
Shown/Hidden against its last presented predicted and verified endpoints, with
private COW snapshots and destruction-cause tracking. Rollback can restore a
resource after canceled concealment without replaying unchanged availability.
Contracts and validation are in ecs.md, netcode.md, memory-safety.md and
verified-and-local-handlers.md. The Tide API spellings and conservative handling
of opaque server state are documented
separately from agreed visibility semantics in docs/spec.md.

## Managed hosting and simulation identity (2026-10-15)

The owner requested implementation of local deployment, isolated WASM matches,
prepaid billing and durable recovery. The existing temporary session/hosting
exception includes `tide_game.simulation[32]`, protocol 15 HELLO negotiation,
hosting envelope 2 and the handwritten managed reactor launcher. New host-only
`tide_server_recovery`/getter and descriptor identities restore reconnect
cookies/identities, pending players, seed, dt, start and admission metadata;
`tide_session_fail_message` provides actionable host admission failures.
Generated Tide calls no new runtime function. World packing/hashes and game
save content remain separate from host metadata. Earlier statements below
about unchanged protocol/ABI describe the original native-host increment.
Full contracts, ownership, validation and launch gaps: managed-hosting.md.

## Frustum culling (2026-10-15)

The owner approved automatic culling plus developer bounds and disable controls. Generated settings call new agent-maintained draw functions: `tide_draw_set_frustum_culling`, `tide_draw_unset_frustum_culling`, `tide_draw_push_frustum_culling`, `tide_draw_set_bounds`, `tide_draw_unset_bounds`, `tide_draw_push_bounds` and `tide_draw_push_no_bounds`. They use the existing draw-list boundary. Place, mesh-cache, shader and draw-list C layouts grow with visual bounds/plane caches, so hosts/libraries/generated games rebuild together. No simulation layout or hash changes. Contracts, conservative fallbacks, append behavior and validation are in `notes/drawing.md`, Frustum culling.

## Dedicated hosting (2026-10-15)

The owner approved multiple headless matches per process, match IDs, separate
create/join policies and pluggable authentication. New hosting.h/hosting.c and
platform serve/server_run hosts are agent-maintained under the temporary runtime
exception. Optional tide_server_desc.identity and host metadata getters bind
reconnects to verified identities outside world state. Generated Tide calls no
new runtime function; the handwritten server launcher/host uses these APIs.
No inner session protocol, tide_game ABI, snapshot or hash changes. Contracts,
provisional C entry points and validation are in dedicated-servers.md.

## Vulkan's SPIR-V in tide_shader (2026-10-14)

`tide_shader` (`tide/draw.h`, agent-maintained) has two more fields, `spirv` and `spirv_words`. Generated code fills them under `TIDE_SPIRV`, which the header defines everywhere but the web (Android since 2026-10-14, when it began drawing with Vulkan), with the words tidec translated from the shader's WGSL. No runtime function is new, and generated code calls nothing it didn't. The struct's layout changed, so hosts, game libraries and generated games rebuild together, as with every `tide/draw.h` layout change. The platform's `tide_gpu_pipeline_desc` (`platform/src/gpu.h`) carries the same two fields. Contracts and tests are in `notes/rendering.md` and `notes/shaders.md`, both under Vulkan / SPIR-V.

## Input prediction callback (2026-10-13)

The owner approved input Predict() and [DontPredict]. Their generated adapter
adds optional `tide_game.predict_inputs(world, keep) -> bool` to the existing
agent-maintained session boundary. It changes only remote inputs of a predicted
world, preserves real sampled slots and suppresses invented button edges. The
session tracks changed guesses for authoritative replay; the existing let-go
callback still enforces the guess limit. No new exported runtime function or
match-world state is added. Hosts and generated games rebuild together through
the changed Session ABI header marker. Contracts/tests are in notes/netcode.md
and notes/language.md.

## Retained asset lists boundary (2026-10-11)

The owner explicitly approved `tide_list_prepare(tide_list *list, uint32_t element_size, uint32_t where)` before generated writable element access. It preserves the logical value and detaches borrowed asset storage with actual destination ownership. This task maintains the temporary list/heap/pack/session implementation and its generated wrappers; no user-facing reference type or mutability change was added. Runtime reads use existing list interfaces, and `_at_mut` refuses immutable descriptors/raw pack data until preparation. `engine/src/asset_store.*` owns private retained content/proof/pool/origin lifetimes. `notes/ecs.md` describes the storage contract, `notes/netcode.md` the protocol 14 callback change, and `notes/assets-and-files.md` the asset semantics and tests. Animation interpolation and palette math remain unchanged.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Layout

A game's own network (2026-10-11): new runtime surface, the agent's, in a new `engine/include/tide/network.h` and `engine/src/network.c`. The owner asked for what it's for (a game brings its own transport and service with no engine change) and saw a sketch of the provider; the functions' shapes are the agent's. Generated code calls none of it: a game's own C calls `tide_network_set`, and hosts call `tide_network_get` (through the new `tide_host_game.network`, which `tide/run.h` fills) and `tide_network_match_host`, `_join`, `_leave`, `_update`, `_after` and `_address`. `tide/net.h` gained `TIDE_ADDRESS_NETWORK`, which `tide_address_format` writes and `tide_client_update` gives a room's 15 seconds for a first answer; `tide_host_game` grew by one pointer at its end, so hosts and game libraries rebuild together; generated `tide_local.tide_room` is 64 bytes where it was 8 (`TIDE_NETWORK_ADDRESS_BYTES`), so a game's layout hash changes once. No session function changed its signature and the wire format is as it was: a network's meeting place travels as the room's key. Contracts and tests are in `notes/own-network.md`.

Texture compression (2026-10-11): `tide_draw_texture` now carries an optional borrowed `tide_texture_blocks` mip chain beside its RGBA fallback. Pack construction/lookup helpers are called by compiler/engine implementation code only; generated code gains no runtime call and `Texture` values keep their existing layout. Hosts/libraries rebuild with the C draw structure. GPU residency retains no CPU pack pointer. Contracts, safety bounds and validation are in `notes/textures.md`.

JSON and text as bytes, pieces and numbers (2026-10-11): generated code calls new runtime functions, all the agent's, in a new `engine/src/json.c` and in `engine/src/text.c`. The owner approved the language feature (typed JSON generated at compile time) and the text primitives' names; the functions' shapes are the agent's, on the same terms as the rest of the text and list runtime below. `tide/json.h`: `tide_json` (a reader: where it is, its text's end, depth, what it has made, whether it failed), `tide_json_begin`, `tide_json_begin_bytes`, `tide_json_end`, `tide_json_null`, `tide_json_bool`, `tide_json_int`, `tide_json_float`, `tide_json_text`, `tide_json_char`, `tide_json_name`, `tide_json_number_next`, `tide_json_array`, `tide_json_item`, `tide_json_object`, `tide_json_field`, `tide_json_key`, `tide_json_skip`, and for writing `tide_json_add_text`, `tide_json_add_char` and `tide_json_add_float`; the header is included only by a game that calls `Json.Read` or `Json.Write`. `tide/text.h`: `tide_str_parse_int`, `tide_str_parse_long`, `tide_str_parse_float` and `tide_utf8_valid` (defined in `json.c`, with the numbers' code). `tide/list.h`: `tide_str_to_bytes`, `tide_str_from_bytes`, `tide_str_split` and `tide_str_split_char` (defined in `text.c`, beside its search). Nothing existing changed its signature or its layout, and no world byte is new: what a read makes is ordinary text, lists and maps in the scratch area. Contracts and tests are in `notes/language.md`; what the reader does with hostile bytes is in `notes/memory-safety.md`.

Web requests (2026-10-11): `tide_io` gained `request_begin` and `request_poll`, and the engine `tide_web_request_begin`, `tide_web_request_poll` and `tide_web_answer` (`tide/io.h`), which generated code calls for `await request.Send()`; `platform/src/fetch.c` and `platform/web/tide.js` implement them beside the fetch they extend. The owner asked for the feature; the functions' shapes are the agent's. Contracts and tests are in `notes/assets-and-files.md`.

A request's time limit (2026-10-11): `tide_io.request_begin` and the engine's `tide_web_request_begin` each gained a last parameter, `float timeout` (seconds; 0 is none), `tide_io_error` gained `TIDE_IO_TIMED_OUT` (11), and `tide/io.h` has `TIDE_REQUEST_TIMEOUT_MOST`. `platform/src/fetch.c`'s `tide_request_begin` and the page's `io_request_begin` (`tide_web.h`, `tide.js`) take the same parameter. Nothing else changed its signature; a host's own `tide_io` that fills `request_begin` takes one more argument. The owner didn't see the shapes: the lead agent announced the feature and the owner didn't object. Generated code passes `request.timeout` and calls nothing new. Functions that start tasks (the same day) call no runtime function that wasn't called: they're handed the task's owner and worlds as hidden parameters and call the generated `tide_start_*` functions. Contracts and tests are in `notes/assets-and-files.md` and `notes/language.md`.

The temporary-maintenance exception applies to the AI agent working on an assigned task. References to Claude below record who wrote these implementations, not an exclusive right to maintain them. The owner still takes them over when ready, and new runtime functions needed by generated code require agreement before either side depends on them. This clarifies the existing working agreement; it does not transfer ownership of other runtime work.

`tide_draw_list` owns a retained texture lookup index alongside its texture array (`texture_index`, `texture_index_capacity`). `tide_draw_reset` rebuilds it when textures are pruned and compacted, `tide_draw_forget` clears it, and `tide_draw_free` releases it. Its private `skinned` pointer owns frame-local palette memoization; reset clears its entries before pruning, forgetting clears them, and freeing releases its retained capacities through private `engine/src/skinned_cache.h` lifecycle helpers. No generated runtime call changes; the C structure layout does, so hosts, libraries and generated games rebuild together.

### Runtime written by Claude for now

Folded armature nodes in separate-export binding (2026-10-27): `tide_skinned_sample_into` and `tide_skinned_pose_into` fold a named top-level node absent from the other hierarchy (Blender's armature object) into its bound children's local transforms, requiring uniform scale, and print the reason for a failed binding once per model pair and clip through `tide_debug_log`. No signature, generated call, canonical byte or world byte changes. Contracts, evidence and tests are in `notes/assets-and-files.md`.

Owned-animation scans and binding (2026-10-11): `channel_valid` checks the first time separately, then reduces independent adjacent-time comparisons and finite-value bit checks, allowing native/Wasm vectorization without changing interpolation arithmetic or accepted keys. Every time, value and cubic tangent remains checked before output writes; either ordering of consecutive signed zeros is invalid. Separate sample/pose binding validates both complete node tables before private little-endian node readers reuse those checks for names, parents and local TRS within the same opened models. No cache, retained pointer, generated runtime call, API, representation, world byte or allocation change is introduced. `notes/assets-and-files.md` records the failure/ownership coverage; paired measurements and remaining component-owned state costs are in `notes/benchmarks.md`.

Separate-export binding and owned-channel validation (2026-10-11): the owner approved matching unique names/parent chains independently of source defaults, with direct source local TRS copying. This supersedes the rest-equality requirement in the original separate-export implementation below. In-place sampling now initializes required ancestors from source defaults, keeping parity with rebinding sampled poses; unrelated target nodes retain target rest. Exact Bone/blend compatibility and unsafe-wrapper rejection are unchanged. The generated-C boundary, canonical representation and public function signatures are unchanged. `channel_valid` scans already checked channel spans directly, checking all key times and every value/cubic tangent for finiteness before any output writes; it avoids repeating descriptor/span checks and constructing temporary vectors for every key. No cache, borrowed lifetime or deterministic arithmetic changes. All 48 skinned checks, 2,079 native and 2,050 web debug CTests and the docs build pass. `notes/assets-and-files.md` records real-export evidence and remaining binding limits; `notes/benchmarks.md` records the paired owned-animation measurement and remaining world-copy cost.

Large-scope optimization (2026-10-11): existing `tide_map_find` is now forced inline in `tide/map.h`, allowing fixed generated kinds to specialize checked list addressing and hash/equality calls. Its signature, stored hashes, probe order, insertion order and snapshot bytes are unchanged; all callers rebuild. Explicit skinned capture now passes the existing current pack proof's unique numeric identity into the private model memo. A matching identity skips repeated node/palette byte comparisons; different identities still compare exact owned dependencies, including equal-content reloads and version collisions. Captured bytes remain owned for deferred preparation after unload. No generated runtime entry point or draw-list layout changes. New regressions cover map collision chains across chunks/index wrap and immutable snapshots, plus immediate/atlas captures across equal and changed pack reloads. Full native (2,078) and web (2,048) debug suites pass, including deterministic and GPU checks. Measurements and remaining scope limits are in `notes/benchmarks.md`.

Omitted-rest capture validation (2026-10-11): the frozen implementation passes all 2,067 native and 2,037 web debug CTests, plus 46 focused native skinned and 30 pack checks. The WASI runtime passes all 406 checks with the unchanged pose-bit assertion `e5d23f82e5d18f26`. OpenGL, WebGL and WebGPU palette/pixel checks pass; native preparation still matches serial bytes with three worker callbacks. The complete 2,895-file production/test manifest stays unchanged throughout validation, and builds are warning-free. Performance comparisons are recorded separately in `notes/benchmarks.md`.

Sampling/capture optimization validation (2026-10-10): the frozen implementation passes all 2,067 native and 2,037 web debug CTests, plus 42 focused native skinned runtime checks. The WASI runtime passes all 402 checks with the unchanged pose-bit assertion `e5d23f82e5d18f26`. OpenGL, WebGL and WebGPU palette/pixel checks pass; native preparation matches serial bytes with three worker callbacks. All builds are warning-free. Paired performance measurements are recorded separately in `notes/benchmarks.md`.

- `engine/include/tide/entity.h` and `engine/src/entity.c` (the entity table) are a temporary implementation Claude wrote so generated code could run. The owner takes them over later. Until then Claude maintains them. Generated code depends on the functions declared in `entity.h`.
- `engine/include/tide/devices.h`, `engine/src/devices.c` (input devices) and `engine/include/tide/player.h` (`PlayerID`) are Claude's too, on the same terms. tidec reads the device member lists from `devices.h`, so Tide and C always agree. `tide_devices` has no padding the compiler adds: the input holds one when match code reads devices.
- `engine/include/tide/math.h`, `engine/src/math.c` (vectors, quaternions, matrices and transcendental functions) and `engine/src/noise.c` (Perlin, simplex and cellular noise) are Claude's too, on the same terms. Generated code calls them by the names `tide_<function>_<type>`. The transcendental functions are in-house, computed in double from basic operations; CORE-MATH remains an option to replace them.
- `engine/include/tide/random.h` (random number generators: the state, its seeding and every method) is Claude's too, on the same terms. Generated code calls the `tide_random_*` functions by the names in `compiler/src/builtins.c`, and uses `tide_random` as Tide's `Random`.
- `engine/include/tide/color.h`, `engine/include/tide/draw.h`, `engine/src/draw.c`, `engine/src/draw_coordinates.c`, `engine/src/primitives.c` (colors, the draw list, render targets, screen and world conversions, and the 3D primitives' meshes), `engine/include/tide/mesh.h` and `engine/src/mesh.c` (Tide's mesh draws: lists, and grids as textures) are Claude's too, on the same terms. Generated views call the `tide_draw_*` and `tide_render_target_*` functions (`tide_draw_mesh_shaded` and `tide_draw_grid_texture` for a mesh through a shader), and a game's C does when a view passes it its list.
- `engine/include/tide/mesh_data.h` and `engine/src/mesh_decode.c` (the static mesh reader: glTF 2.0 and OBJ into one mesh's streams) are Claude's too, on the same terms, approved 2026-11-02 for `Mesh<V>.Decode` (notes/assets-and-files.md, The static mesh reader in the engine). tidec's `asset Mesh<V>` imports call it through `compiler/src/mesh_files.c`, which keeps FBX and file names. `tide_mesh_data_decode` takes the caller's limits (`tide_mesh_decode_limits` for a game's decode) and returns malloc-compatible streams freed by `tide_mesh_data_free`; nothing it gives points into the caller's bytes.
- `engine/include/tide/attached.h` and `engine/src/attached.c` (what the local world keeps for the match's entities: the tables of local fields) are Claude's too, on the same terms. Generated code calls the `tide_attached_*` functions.
- `engine/include/tide/skinned.h`, `engine/src/skinned.c`, `engine/include/tide/skinned_data.h`, `engine/src/skinned_data.c` and `engine/src/skinned_decode.c` (portable model data and decoding, deterministic animation/pose operations and GPU palette capture) are temporary runtime implementations maintained with the transpiler, on the same terms. The approved generated-C boundary uses ordinary immutable `List<byte>` model data and owned `List<BoneTransform>` pose data; `tide_bone_transform` is the ten-float C alias (40 bytes). Generated adapters call the `tide_skinned_*` functions and either `tide_draw_skinned_atlas` or the immediate `tide_draw_skinned_data`; omitted poses use `tide_draw_skinned_rest_atlas` or `tide_draw_skinned_rest_data` with the same respective output shapes. No platform headers enter simulation code.
  - The raw decoder returns free-compatible temporary canonical bytes through `tide_skinned_data_decode`/`free`; runtime input is self-contained GLB only. Build-time glTF uses the same decoder with an explicit side-buffer callback. Parser/accessor code is shared with the static importer in `tide/internal/gltf_json.h` and `gltf_read.h`, and allocations use the engine's worker-safe page functions. Full portable validation and checked getters never retain pointers beyond the caller's bytes. The pack's model-content preflight runs before replacing a loaded pack; its entry records are three ordinary list handles (`notes/assets-and-files.md`).
  - Sampling starts from authored defaults each time, supports STEP, LINEAR (shortest-path quaternion Slerp) and CUBICSPLINE (Hermite with tangent times the key interval, normalized rotations), and clamps the already selected playback time. Hierarchies resolve parent before child; skin palettes are global node transforms times inverse binds. Blend supports aliased inputs/output, ordinary list COW ownership and snapshots. Invalid checked input leaves an output pose unchanged; lookup failure is -1, missing names are empty text, invalid model matrices are identity. Compatibility compares the complete portable skeleton SHA-256 and node count.
  - **Separate animation exports** (2026-10-10): the generated-C boundary also has `tide_skinned_sample_into(targetData, animationData, clip, seconds, transforms, where)` and `tide_skinned_pose_into(targetData, sourceData, sourceTransforms, transforms, where)`. They bind required nodes by unique exact names, the complete parent chain and numerically equal authored rest TRS; opposite quaternion signs are equivalent. Source node indices and unrelated unanimated branches do not affect binding. Sampling requires only the selected clip's channel targets and ancestors; rebinding a pose requires all its source clips' targets, changed local transforms and their ancestors, so a rest-equal frame still verifies its animated rig. Other target nodes start at target rest. Missing or ambiguous required names, changed parents/rests, invalid data and a wrong transform count leave the destination untouched. An unnamed identity scene wrapper directly below the canonical root is transparent only while source pose values and relevant clip channels remain at rest, including zero cubic tangents; an animated/nonidentity wrapper and deeper unnamed ancestors still fail. Wrappers are skipped rather than copied onto node zero, preserving procedural edits of the canonical root. This accommodates the harmless scene-root node and constant duration channel emitted by FBX conversion without altering imported bytes. Exact skeleton compatibility and Bone fingerprints remain strict, and exact-model sampling delegates the existing sampler without changing its bits. Binding uses scratch name indexes and stages aliased pose copies before resizing, with ordinary persistent list ownership and snapshots. It adds no retargeting or canonical-blob change. Five `skinned_separate_*` runtime tests cover animation-only glTF exports, reordered nodes and extra branches, selected/union clip validation, procedural edits, quaternion signs, rejected bindings, aliased output, captured GPU palettes, exact bits, match snapshots and safe/rejected scene wrappers.
  - `tests/test_skinned.c` pins these behaviors, malformed data and captured GPU streams. `skinned_crossplatform_pose_bits` hashes sampled/blended local TRS and model matrices across all interpolation modes, expected `e5d23f82e5d18f26`; native and WASI must agree. GPU computation is solely visual, before a user vert; the matrices are evaluated deterministically on the CPU.
  - **Packed draw validation** (2026-10-10): `pack_load.c` collects canonical byte-list handles from completely validated skinned records, revalidates them after all load-time sanitizing writes, and computes each distinct blob's exact content hash once. Only bytes wholly inside the original file region qualify; relocated mutable texture/clip references do not. `tide_pack_skinned_version` is runtime support for this current-pack provenance; generated C keeps its existing calls. `tide_draw_skinned_data` uses registered validity/hash while continuing to check the opened model and pose count. Other packed bytes, copied/owned models and runtime Decode values retain full validation and content hashing at each draw. The registry owns no model pointers, is cleared on replacement/unload, and never enters world state, snapshots or deterministic hashes. Sorted header/payload spans with prefix maximum ends let `tide_pack_mesh_updated` invalidate physically aliased proofs in forged packs in logarithmic time for ordinary disjoint blocks. Packed model opening checks the complete list header and claimed payload against the current region before reading them. Four provenance regressions cover these boundaries; all 24 focused native skinned tests passed with the unchanged pose-bit hash after the compatibility improvement below.
  - **Frame-local palette memoization** (2026-10-10): `tide_draw_skinned_data` checks current pack proof before every lookup. A full canonical-content version indexes exact owned copies of node/palette tables, including all parent and inverse-bind dependencies; pose hashes index exact owned current local-TRS bytes, never list handles, pointers or page hashes. A hit also verifies the draw list's retained texture slot identity/version/shape/epoch before marking it used. Mid-frame pack replacement, scratch-handle reuse, procedural edits and heap COW/snapshots cannot reuse a different capture. Entries and byte-arena usage reset before texture compaction, capacities remain for later frames, and free releases them. Unproven/owned/decoded models bypass the memo and keep full validation/hash behavior. Draw-only hierarchy/palette preparation reads validated little-endian parents/inverse binds without revalidating names/rest fields; public Model/Palette retain checked getters. TRS/matrix arithmetic and deterministic state are unchanged. Four tests in `tests/test_skinned_cache.c` exercise the memo's lifecycle, captures, chunked/snapshot ownership, index growth, slot guards, replacement and alias invalidation, alongside ordinary owned fallback.
  - **Deferred atlas capture** (2026-10-10): the approved `tide_draw_skinned_atlas(..., textures[2], info[4])` adds only the per-instance matrix base to the existing counts; the legacy function remains immediate. Only currently proven packed models enter the atlas, and every call checks that provenance before lookup. Capture copies the exact validated node/palette dependencies and current TRS into the draw list's retained arena, with exact comparisons behind the hash indexes. `tide_draw_prepare(const tide_draw_list *, const tide_jobs *)` completes pending palettes from those owned bytes; it never retains a pack/list/heap pointer across the call or passes a handle between threads. Workers atomically claim four-pose chunks, read fixed arena/model arrays and write disjoint preallocated page slices, using their own scratch only for global matrices. A join precedes renderer upload or source append. Small work and NULL jobs run serially; large work uses `run_some` with at most three additional workers, falling back to `run` if needed. Ordinary pages target 4 MiB, an oversized single palette stays within the prior 32 MiB maximum, and page identities come from a separate atomic namespace, stable across resets. Page versions hash ordered captured dependencies; identical frames may retain a version. Pending state is discarded before texture compaction on reset/forget and all retained storage is freed with the list. Append first prepares the source, then copies pages under immutable source-id/content-version identities, including already copied pages. Unproven, invalidated, owned and decoded models retain the complete immediate checked fallback with base zero. The four `skinned_atlas_*` tests in `tests/test_skinned_cache.c` compare exact public palette bits, dispose/overwrite source dependencies before preparation, exercise COW snapshots, page growth/splitting and job contracts, retain two appended source frames, and check invalidation/fallback; the platform test exercises the actual pool. These visual caches never enter world storage, snapshots or deterministic hashes.
  - **Omitted rest capture** (2026-10-11): the two `tide_draw_skinned_rest_*` functions construct authored local TRS only on the first capture for a current immutable-pack proof identity. A frame-local index then reuses the already owned rest capture without filling or hashing TRS and without comparing node/palette tables per instance. Every call obtains `tide_pack_skinned_proof`; its nonzero identity uniquely names one registered block in one load, including identical reloads, while invalidation removes the proof. Entries retain only numeric proof/version and owned-cache indexes. Immediate hits keep the existing texture-slot guard; atlas hits check the current owned page identity, version, shape, epoch and slice bounds, permitting legitimate page growth and completed preparation. A rejected atlas palette slot takes the checked immediate path with base zero and remains rejected on repeated calls; influence-only misses may recapture normally. Immediate and atlas captures can share an entry. Unproven, invalidated, owned and decoded values construct/check rest through the existing explicit preparation path; explicit `Pose` draws and procedural edits keep their existing behavior. Reset/forget clears the rest index before texture compaction, free releases its storage, and append still prepares and copies owned source pixels. Three `skinned_rest_capture_*` tests cover exact rest palette parity, explicit pose edits, repeated hits after preparation/page growth, alternating capture modes, slot corruption/recovery, reset/forget, append after unload, identical/changed reloads and index growth, unchanged-byte proof invalidation, malformed data and owned fallback.
  - **Rest initialization** (2026-10-10): `tide_skinned_rest` reuses current immutable-pack node validity, retaining complete node checks for owned/unregistered or invalidated models. All three private `fill_rest` callers establish node validity before resizing/writing; it decodes only the ten stored little-endian TRS words rather than repeating parent/name/finite checks. Float bits, output ownership and failure-before-output behavior are unchanged. Proof invalidation forces the checked fallback before rest output is touched. `skinned_rest_rechecks_invalidated_proof_and_keeps_owned_outputs` pins exact packed/raw/owned rest equality, then independently corrupts parent/name/rest position/rotation/scale through a writable packed alias and ordinary copies; all reject while sampled scratch/heap outputs and the heap hash stay unchanged.
  - **Owned model compatibility** (2026-10-10): `tide_skinned_compatible` reads a private header-only identity instead of flattening a whole owned model. Ordinary byte lists keep at least the complete 120-byte model header in their first contiguous run, pinned by a compile-time chunk-capacity assertion. The existing `tide_skinned_data_open` checks only that header and all declared table spans against the logical total size; its partial view stays local and supplies only node count and the complete 32-byte skeleton fingerprint, never table getters or retained pointers. Packed handles use the checked header/payload path above. All prior header rejection and empty-input behavior remains, including compatibility's existing header-only treatment of body data. This adds no cache or API and leaves fingerprint, sampling and matrix arithmetic unchanged. `skinned_compatibility_reads_owned_chunked_headers_and_keeps_snapshots` uses a half-megabyte chunked model with nodes at its distant end, checks repeated read-only comparisons and unchanged heap/scratch state, all header/identity rejection cases, header-valid malformed body behavior, and a preserved COW snapshot.
  - **Verified model sampling** (2026-10-10): `tide_skinned_sample` reuses the same current-pack proof for registered loaded models, skipping repeated hierarchy validation and complete selected-channel key scans. It still checks the selected clip getter. Since 2026-10-11, `tide_pack_skinned_sample_proof(data, nonnegativeFirstTimes)` obtains current provenance plus an optional stronger fact in one registry lookup: after full validation and all sanitizing writes, the loader checks every channel's first key once for `time >= 0`, including negative zero and channels outside any clip. This is vacuously true for zero channels. When true, sampling skips the selected-channel preflight entirely; proven finite strictly increasing keys establish all later times. When false, the ordinary proof remains usable and sampling checks only the selected clip's first times, so an unrelated negative-first channel does not reject a valid clip. Full portable validation permits first times above -1, so the stronger fact never replaces ordinary validity. Replacement recomputes it; unload or overlapping writes remove its proof, and a failed query leaves the optional output untouched. Owned/unregistered/decoded models retain the complete checks. Standalone `Animations` assets stored as ordinary packed bytes do too, unless deduplication shares their bytes with a separately verified model block. After this validation, private little-endian readers fetch only times when binary search is needed and decode only the selected endpoint values/tangents, preserving stored float bits and positive-zero fourth lanes for three-component channels. Both sampler callers prove these spans and finite values before writing any output; the model remains open throughout and no unchecked reader or pointer escapes. Scratch pose initialization and the main sampler retain a contiguous transform pointer only after sizing and only while no resize is possible; selection uses the actual list tag, while heap/chunked outputs retain the existing checked COW path. Required binary searches, interpolation expressions and both rotation normalizations stay unchanged; binding and public palette boundaries are unchanged. `skinned_packed_samples_match_owned_bits_and_reject_negative_first_keys` compares exact TRS bits across every interpolation mode and several times, rejects negative-first clips without altering output, leaves unrelated valid clips usable, and covers same-handle reloads that change the stronger flag, negative zero, optional outputs and owned-model exclusion. `skinned_packed_sampling_rechecks_later_keys_after_proof_invalidation` changes only a later key through a forged geometry alias, verifies invalidation, and requires the full fallback scan to reject it without altering the output pose. Three `skinned_sampling_*` regressions add nonuniform five-key searches, exact STEP keys and cubic midpoints, endpoints/signed zeros/nonfinite clocks across raw/packed/owned models, malformed later times/values/tangents/spans with unchanged scratch/heap outputs, and correctly sized chunked heap outputs requested through the scratch path while preserving snapshots. Final validation of sampling, rest initialization, palette memoization and transient GPU texture reuse passes all 36 focused native skinned tests and the complete Windows debug suites: 2,061 native and 2,032 web checks, including unchanged deterministic pose hashes and OpenGL/WebGL/WebGPU pixels.
  - **Per-call sampling intervals and transient capture reads** (2026-10-10): current immutable-pack proof allows the main sampler to decode its six channel descriptor words and inspect only the first key time during preflight. All selected channels pass before output is resized or written; owned/unregistered/invalidated models still perform complete descriptor and key checks. The second pass reads only already validated descriptors. Four stack-local interval slots reuse only the original binary-search result when key count and complete little-endian time bytes agree exactly, including physically separate equal arrays. Only tracks of at most 32 keys qualify, bounding comparisons at 128 bytes; collisions replace a slot, longer tracks keep the original search, and no cache state or pointer survives the call. Values, modes and paths are sampled normally with the existing expressions and both rotation normalizations; separate-rig sampling retains its uncached search. `skinned_sampling_intervals_match_isolated_search_bits` compares combined clips against isolated one-channel searches across mixed paths/modes, equal/different time arrays, count collisions, long and one-key tracks, exact keys/endpoints/nonfinite clocks and raw/packed/owned data plus persistent outputs. Negative-first coverage includes a later selected channel under valid proof, accepted signed zero and unchanged scratch/heap output and heap hashes. `skinned_sampling_rechecks_later_channel_fields_after_proof_invalidation` independently corrupts all six fields of a later channel through a packed alias and requires checked rejection before output mutation. Private draw pose-index hashes use the existing four-chain `tide_hash_wide` (stripes since 2026-10-20, ecs.md), retaining model-index mixing and exact-byte collision checks; this changes no deterministic hash or palette arithmetic. Synchronous capture borrows only actual contiguous scratch TRS, while heap/chunked inputs retain a contiguous staging copy. Retained cache/atlas arenas always copy TRS before returning, so existing disposal, scratch-reuse, COW/snapshot and deferred-preparation tests continue to pin capture lifetime.
- `engine/include/tide/events.h` and `engine/src/events.c` (what a tick records of the match's events for local handlers, and what a client remembers of the ticks it ran, so each is heard once) are Claude's too, on the same terms. Generated code calls the `tide_event_log_*` functions, and sessions the `tide_hearing_*` ones.
- `engine/include/tide/debug.h` and `engine/src/debug.c` (`Debug.Log` and `Debug.Assert`) are Claude's too, on the same terms. Generated code calls `tide_debug_log` and `tide_debug_assert`.
- `engine/include/tide/page.h`, `engine/src/page.c` (pages that worlds share with their snapshots), `engine/include/tide/table.h`, `engine/src/table.c` (archetype storage and the command queue), `engine/include/tide/jobs.h`, `engine/src/jobs.c` (running a tick's systems on threads), `engine/include/tide/heap.h`, `engine/src/heap.c` (a world's heap), `engine/include/tide/text.h`, `engine/src/text.c` (text, its formatting and the scratch area) and `engine/include/tide/list.h`, `engine/src/list.c` (lists), `engine/include/tide/map.h`, `engine/src/map.c` (maps and sets: two lists, the entries in order and an index by hash) and `engine/include/tide/grid.h`, `engine/src/grid.c` (grids, and loops over their cells) are Claude's too, on the same terms. Generated code calls `tide_run_systems`, `tide_recording`, `tide_new_entity`, `tide_settled`, `tide_parallel_for`, `tide_pages_hash`, the `tide_table_*`, `tide_queue_*`, `tide_heap_*`, `tide_str_*`, `tide_text_*`, `tide_scratch_*`, `tide_list_*`, `tide_map_*`, `tide_grid_*` and `tide_par_*` functions.
- `engine/include/tide/rows.h` and `engine/src/rows.c` (what a system written in C is handed: a run of rows, and its components as arrays) are Claude's too, on the same terms. Generated code calls `tide_rows_begin` and `tide_rows_end`, and a game's C the rest.
- `engine/include/tide/net.h`, `engine/src/net.c` (addresses, transports, the loopback network, packing bytes and bits, and hashes), `engine/include/tide/delta.h`, `engine/src/delta.c` (worlds as deltas: what changed from a base, page by page), `engine/include/tide/session.h`, `engine/src/session.c` (servers, clients and sessions: the netcode) and `platform/src/udp.c` (the UDP transport) are Claude's too, on the same terms, as a first version the owner takes over. Generated code calls the `tide_bits_*`, `tide_write_*`, `tide_hash*`, `tide_delta_*` and `tide_needs_*` functions (and each part's `*_pack_delta`, `*_unpack_delta`, `*_hash_pages` and `*_need_pages`) and fills a `tide_game`.
- `engine/include/tide/gui.h` and `engine/src/gui.c` (the GUI's widgets, controls, theme, layout, focus, typing and claims) are Claude's too, on the same terms. Generated views and the functions they call call the `tide_gui_*` functions, with IDs tidec derives from where each widget is called and the entity the view runs for, and `tide_frame` calls `tide_gui_view` before each view. Tide's `Anchor` has `tide_anchor`'s values.
- `engine/include/tide/profile.h`, `engine/src/profile.c` (what ticks and frames say they took), `engine/include/tide/profiler.h`, `engine/src/profiler.c` (the profiler's panel) and `engine/include/tide/stats.h`, `engine/src/stats.c` (the stats' drawer) are Claude's too, on the same terms. Generated code calls `tide_profile_now`, `tide_profile_tick` and `tide_profile_view`.
- `engine/include/tide/layout.h` (a game's data layout, which tidec describes for hot reloading) is Claude's too, on the same terms.
- `engine/include/tide/sha256.h` and `engine/src/sha256.c` (SHA-256, for sessions' cookie digests and the desktop WebRTC's crypto, which uses it through `rtc.h`) are Claude's too, on the same terms.
- `platform/` (the platform layer), `demo/`, `bench/`, `relay/` and `packages/` are Claude's too, on the same terms.
  - What the platform layer does with input devices and pixels is in `notes/input-devices.md`.

Map iteration calls `tide_map_next` with a last insertion order and an index hint, both ordinary locals that tasks save across waits. Reading a cursor changes no map and allocates nothing. Entry headers are signed 64-bit orders: positive live, negative removed, with the same magnitude retained until compaction. `tide_map` keeps the last order across `Clear`; copies and assignment keep it too. Its explicit reserved word stays zero. `tests/test_map.c` checks compaction after the cursor's entry is removed, removals without compaction, clear/copy/assignment, orders beyond 32 bits and at the signed limit, and unchanged heap/map/scratch state during traversal.

Levels of detail (2026-10-11, agreed with the owner as the feature was: `docs/spec.md`, Levels of detail): generated views call the new settings' functions, `tide_draw_set_lod`, `tide_draw_unset_lod`, `tide_draw_push_lod`, `tide_draw_push_no_lod`, `tide_draw_set_lod_camera_3d`, `tide_draw_set_lod_camera_matrices`, `tide_draw_unset_lod_camera`, `tide_draw_push_lod_camera_3d`, `tide_draw_push_lod_camera_matrices` and `tide_draw_push_no_lod_camera`, and nothing else new: a mesh draw is the call it was, and finds its levels by its indices' list (`tide_pack_list_levels`, in `engine/src/mesh.c`). The standard host calls `tide_draw_screen_size` each frame. `tide_draw_list`, `tide_draw_place` and `tide_draw_mesh_data` grew, so hosts, libraries and generated games rebuild together. The whole of it is in `notes/assets-and-files.md`, Levels of detail.

Static and skinned mesh vertex defaults finish with `tide_pack_mesh_updated(vertices, vertexSize)` (`tide/pack.h`, `engine/src/pack_load.c`). Generated asset loading calls it after filling a mesh's defaults and before drawing; it refreshes the stored nonzero version from final vertex bytes once per fill. The renderer keeps its constant-time packed-list version lookup. Repeated loads and shared blocks with the same final values retain the same version.

Generated skinned loading also validates each imported model's typed geometry and canonical bytes, and the asset content reached by vertex defaults, before `tide_pack_load`, preserving the loaded pack, globals and retained draw/owned model values on rejection. The fingerprint walker is private compiler support reused in the generated preflight, with no new exported engine API; selected names are resolved together in one directory pass per batch, and temporary lookup storage is released before returning. Ordinary static-mesh defaults and unrelated visual assets retain their reload behavior. `notes/assets-and-files.md` records the closure and compatibility regressions, including runtime Decode-only defaults.

Clip preparation in `engine/src/audio.c` queues stable indices into its decoded cache. Gathering may reallocate that cache; it finishes before jobs resolve the indices and decode into the final allocation. Decoded WAV samples and opened Vorbis packets own their bytes until `tide_clips_free`, so pack replacement or unload leaves active voices' data valid. `tests/test_audio.c` checks preparation across cache growth and replacement, aliases, repeated preparation and retained samples.

## Approved physics completion hook (2026-10-11)

The owner explicitly approved the internal tick-completion hook before generated code depended on it. Generated ticks now use `tide_rows_finish_tick`, and physics C registers through `tide_rows_after_tick`; both live in the existing agent-maintained rows runtime. The callback is after queued changes, with final readonly entity/Snap metadata, deterministic slots/order and stable singleton contexts. This keeps the agreed Tide API unchanged. The compiler also uses existing scratch/grid access helpers to build private readonly interpolation snapshots; no additional runtime function is introduced there.

## T? fields (2026-10-11)

Generated code calls no new runtime function for fields declared `T?`, and no engine header or structure changed: what a field is kept as, its conversion to and from the `T?` code reads, its text and list ownership, its packing and its JSON are generated, over `tide_text_view`, `tide_text_temp`, `tide_text_release`, the generated list and map helpers and the `tide_json_*` and `tide_bits_*` functions there were (`notes/language.md`, T? fields).

## Approved profiler source boundary (2026-11-02)

As part of the owner's approved agent-facing profiling work, generated systems and
views now call `tide_profile_sources` in the existing agent-maintained profiling
runtime. Its `tide_profile_source` carries the full diagnostic name and optional
file/line/column. Timing rows own copies, retaining the existing 48-byte panel
label separately; changed names or locations reset measurements, count changes
release old sources, and free releases every owned string. Clearing totals retains
source metadata and lifetime measurement counters. This keeps a host's retained
profile valid after a game library unloads.

Generated views also borrow their static source entry through
`tide_draw_list.profile_source` while drawing diagnostics are attached, restoring
the caller's pointer before local changes/tasks. Draw diagnostics own any source
they retain. This boundary adds no match data or changes to hashes, snapshots,
ordering or gameplay. The profile/draw structure changes require hosts and game
libraries to rebuild together. Source registration does no clock reads; ordinary
unmeasured execution remains clock-free. Runtime ownership/lifetime tests are in
`tests/test_profile.c`; compiler fixtures and the stripping contract are recorded
in `notes/language.md`. Coordinated validation is in `notes/standard-host.md`.

The same exception covers host-owned `tide/profile_report.h` and
`tide/draw_profile.h` collectors. No generated call reaches the report writer.
Profile tables and rows carry replacement revisions so capture baselines can
recognize reset counters. `tide_headless_desc.finished` is an optional host
finalization callback, called before GPU shutdown and multiplayer process joining;
it propagates report write failure as an exit status. The existing
`tide_platform_players_file` helper is declared publicly for consistent report
suffixes. These remain presentation/diagnostic data outside world storage.
