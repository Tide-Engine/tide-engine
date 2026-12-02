## The view packet by what the other program reads (2026-11-19)

Since 2026-12-01 (embed ABI 32): `tide_embed_view_want(e, bits, types, local)`, whose `local` bits say which of this
machine's local entities the packet carries after the match's (those with a component whose bit is set, NULL none:
notes/unity.md). Since embed ABI 33, `tide_embed_view_want(e, bits, types, local, prefabs, prefab_count)`: the
`prefabs` bits carry those that are the root of a prefab whose bit is set too (runtime-ownership.md, top). What follows
is as it was.

`tide_embed_view_want(e, bits, types)` says which of the schema's types the other program reads: a bit each for its
first `types` types (64 to a word), set for a component, a singleton or an event. From the next frame on the packet
carries the entities and those alone; a component's local fields and a singleton's come with it, and an event that
isn't read isn't kept by its tap. NULL or 0 types is everything, which is also what an embed that's never told
gets, so nothing changes for a host that doesn't call it. The bits are copied into the embed's own room (65,536
types; any past them are read) and are of the build running: they're kept with its layout hash, and a build laid out
otherwise coming in gets everything until the other program says again (its types are numbered anew).

`tide_embed_view_again(e)` writes the last frame's packet again with what's read now, so a type something reads for
the first time is there in the same frame: the same worlds (the session's view, unblended where the frame's was; a
shown or replayed tick's world from its timeline, with time travel's own local state), entities in the same places,
and the same events, which the game keeps until the next frame's packet or the next event heard. False, leaving the
packet as it was, where that frame's worlds may not be there: after a request (a match may end with it), after
`tide_embed_continue`, and once time travel's worlds or local state went (`drop_live`, `drop_replay`,
`drop_travel_local`). Embed ABI 27; both are in `embed_exports`, and the web program has `tide_unity_view_want`
(bits in `tide_unity_buffer`) and `tide_unity_view_again`.

Test: `embed_view_carries_what_is_read` (`platform/tests/embed.c`): a counter alone (no singleton, a smaller
packet, the counter's text still its STRINGS entry); a singleton asked for after the frame there in the same frame's
packet with the counter as it was; an event nothing reads never in 30 frames' packets, then read, in its frame's
packet, in that packet written again, and not in the next frame's; no packet again after a request; everything for
the next embed, and for types past those said. notes/unity.md has Unity's side and the measurements.

# The standard host: runs with no window, the stats, debug views

## A match kept in a file, and run again with no window (2026-12-02)

`--record-match <file>` and `--replay-match <file>` (host.h; `tide/recording.h`; notes/recording.md has the format,
tests, measurements and limits). What the host adds:

- One session recorder for two listeners (`tide_run_record`): the file and the dev menu's timeline, either or both.
  Told again while a match runs, the timeline begins from the world as it is and the file, already at that world,
  goes on.
- The file is `tide_platform_players_file` of the path, so each of `--players` writes its own. A match that starts
  after another, a hot reload's new build and a match taken over are the next file. The run's end says the file,
  its ticks and bytes, or that nothing was recorded and why; a file that couldn't be written makes the exit code 1.
- `--replay-match` alone ends the program before any window or session (`tide_run_replay_match`, first thing in
  `tide_run_begin`): exit 0 same, 1 different or unreadable, 2 not loaded. It takes none of `--record-match`,
  `--players`, `--interactive`. It runs on the pool.
- `--replay-match` **shown** (with `--replay-player`, `--replay-side`, `--frames`, `--script`, `--capture` or
  `--record`; `tide_run_match_replay_shown`): the headless platform opens with `tide_headless_desc.ends`, local
  state and a session are made, no match starts, and the recording plays in the dev timeline's replay slot a tick a
  frame to its last, then the host quits. The views' player is `--replay-player`'s, a side's, or the head's.
  `tide_run_replay_said` prints the verdict from `tide_run_close`, before the session goes.
- A replay's frames hear the recording's events (`tide_run_travel_gather`, into `game->events`): the shown replay
  and the dev menu's alike. Before this a replayed recording's local handlers heard nothing.
- `--record-match` also writes this machine's player's side (`tide_run_side_frame`, after `tide_session_view`): a
  frame of `tide_side_frame` for every frame drawn in a match. `--replay-side`, or a side found beside the
  recording, drives the shown replay's frames: their length, the tick shown, the devices local code reads
  (overwritten after the poll), and the session's ping, server, open and room (`tide_run_replay_side_step`).
  Format, fidelity and sizes: notes/recording.md, Shown from a player's side.
- `tide_host_game.replayed` is the game's C `tide_replayed` (weak in `tide/run.h`), given every world of the replay.
- Both are refused on the web and Android. A `TIDE_HIDDEN` run takes `--replay-match` without `--frames`: it opens
  nothing and ends by itself (`tide_cli_hidden`).

## The safe area, and scripts' touchscreens (2026-11-29)

- `tide_platform_safe_area()` (`tide/platform.h`): the window less what's over it, in the window's logical pixels
  from the top left. A window layer says its insets (`tide_window_safe_insets`: desktop and embedded none, the web
  page's and Android's below), a run with no window takes `--insets <left> <top> <right> <bottom>`
  (`tide_headless_desc.insets`, refused without a run with no window and for a value under 0 or past 4096), and an
  embedded game none. Insets past the window are cut to it; what's left under a pixel is the whole window. The
  standard host gives it to the GUI each frame before `tide_gui_begin` (`tide_run_gui.safe_area`; `embed.c` too),
  and to the stats drawer's corner. `tide run` passes `--insets` on (`compiler/cli/main.c`, its help line).
- A script with a `touch` line has a touchscreen from the run's first frame (`made.touchscreen`, set as the script
  loads), as a phone has one before it's touched: games that show touch controls by `touchscreen.connected` showed
  them only from a script's first touch. An interactive run's typed `touch` lines still connect it as they come.
- `tide_platform_capture` checks both: the safe area's corner in a picture with and without `--insets 0 0 40 30`,
  and a touchscreen in the first frame of a script with a finger; `tide_platform_capture_refused` the three ways
  `--insets` is refused.

## An embed's host says which tide built it (2026-11-19)

`tide_embed_made_by(text)` (`tide/embed.h`; the process's, before `tide_embed_create`): the libraries the embed loads
from `library_dir` have to say the same text (`tide_host_library_made_by`), and one that doesn't isn't loaded, with a
`TIDE_EMBED_LOG_PROBLEM` record saying which tide built what and what to do. Said by the host library `tide unity`
builds as it's loaded (a constructor in its generated `embed_host.c`), so the other program's side and the embed ABI
are as they were. A linked game (`desc.game`) isn't checked, and a web program does nothing with it. `tide run`'s
host has the same check through `tide_run_desc.made_by`, which tide doesn't set. notes/hot-reload.md, A library says
which tide built it.

## Pausing, stepping and going back (2026-11-17)

The owner: part of the dev menu. Built on `tide/timeline.h` (Unity's time travel, notes/unity.md), mirroring
`embed.c`'s travel for the standard host (`tide_run_travel`, host.h; the embedded host keeps its own).

- **Recording**: while a dev build's (`game->inspect`) session runs the match's server here, not sharded and not
  embedded, `tide_run_travel_follow` makes a timeline (600 ticks kept: page-sharing `copy_world` snapshots, so a
  tick costs its changed pages) and records into it (`tide_session_record`); dropped with the session
  (`tide_run_end`), a client, or a build of another layout (`tide_run_travel_reload` as `reload_before` in
  `reload.c`; the same layout keeps it with `tide_timeline_set_game`).
- **The frame**: `tide_run_travel_seconds` gives the match the frame's length, or paused none but a step's (to just
  past the next tick), which goes into `tide_run_frame_now` and `frame_time`; paused, views are unblended. Shown an
  earlier tick (`tide_run_travel_world`), the views and the menu get its world in place of the session's, on this
  machine's own local state (a copy would share its render targets), and `tide_run_travel_discard` drops the
  commands and requests they made. Go on from here: `tide_session_rewind` with the shown world and
  `tide_timeline_cut`, as `tide_embed_continue` does.
- **Menu** (`tide_run_dev_time`, in the tabs' box): Pause/Play, then paused Back, Step and "tick N of M", and Go on
  from here at an earlier tick; where it can't pause, "Can't pause: <why>" (another machine's match, other
  machines' players, a sharded match, not started). Inspector fields are in a Disabled block at an earlier tick.
- Tests: `tide_platform_dev_menu`'s clock square (magenta even ticks, cyan odd): paused it holds over 10 frames,
  Step flips it once, Back shows the tick before, Go on from here goes back to Pause and ticks again.
- **Closed the same day** (the owner: "close the gaps", no shortcuts): a scrub bar (`tide_run_dev_scrub`, an int
  slider over first..last, `tide_run_travel_show`); with other machines' players (`tide_run_travel_background`) the
  match isn't held (`tide_run_travel_seconds` gives it the frame's length), the frames hold the tick shown, and
  `tide_run_sample` gives the match a zeroed `tide_devices` while another tick shows; Go on from here rewinds for
  everyone. Recordings: Dev tab RECORDINGS, Save recording (`tide_timeline_save` at the match's rate and this
  player's id) to `<checkpoints>/recording-<n>.recording` (`tide_checkpoint_write`/`_read`/`_list_of`, the file
  functions generalized by extension), a row click replays (`tide_timeline_load`: same layout only, its about's
  other_build said) in the match's place, playing at its rate, with Play/Pause, Back, Step, the bar,
  `tide_timeline_check_of` said ("As recorded, to tick N", "Tick N differs", "can't replay"), Stop replay; the live
  match pauses at the latest meanwhile unless others play; the replay's views get `set_session` with its player.
  Web: the page's checkpoint imports take a kind (0 checkpoint, 1 recording) and tide's server `kind=recording`.
- Tests: the dev menu test also drags the bar to its start (Back does nothing there, Step one tick), saves and
  replays a recording (pauses, holds, steps, Stop replay leaves the match paused, Play), and runs `--players 2`:
  the host pauses, its square holds while the second's goes on, Go on from here and it ticks again.
  `reload_web.mjs` lists and fetches the recording kind; `cache_test.mjs` saves/lists one through the server (CI).
- Gaps: no keyboard shortcuts (the owner: not for now).

## Checkpoints (2026-11-17)

The owner's asks: save/load (and start over from one) quickly for testing, agents able to make them and launch from
them, a project `checkpoints` folder, the loader takes the saver's player, carried over to later builds, and loadable
"anyway" so a minor change doesn't lose one. The rest are my picks (spec, Dev tools, Provisional).

- **Format** (`platform/include/tide/checkpoint.h`, `platform/src/checkpoint.c`): a 40-byte header (magic `TIDK`,
  version 1, the game's hash, the saver's player index, the server tick), the layout (`tide_layout_pack`) and the
  server world (`tide_game.pack_world`), 8-aligned. Same hash: `unpack_world` as is; another: `tide_layout_unpack` in
  place, `tide_migrate_world` (or `_forced`), then `unpack_world`; `fields_reset` from `tide_layout_fields_reset`.
  `tide_checkpoint_pack`/`_unpack` work on bytes (the page's path); `_save` writes `<name>.checkpoint.part` and
  renames it into place; `_list` is newest first (mtime; a WASI runtime without one sorts by name). Names: letters,
  digits, `-`, `_`, `.` (not first), under 64 bytes, so no path gets through.
- **Forced migration** (`tide_migrate_world_forced`, migrate.c): a gone scene's archetype is dropped instead of
  failing, and every row of another archetype whose scene column is one of that archetype's entities (per-row
  `dropped`, skipped where holes are); `tide_migration.scene_dropped` names it. The other refusals (identity clock,
  queued changes, bad bytes, memory) still refuse.
- **Host** (host.h): `tide_run_layout()` is the inspector's layout (every dev build) or the library's.
  `--checkpoints <dir>` (tide run passes `<project>/checkpoints`; default `checkpoints` in the working folder),
  `--from <name>`, `--force`. Requests (menu, script queue) are carried out as the next frame begins
  (`tide_run_checkpoints_poll`), before anything reads the match. Save reads the world through
  `tide_session_server` (which settles a tick running alongside); a client of another machine's match is told it
  can't. Load = `tide_run_end` + `tide_run_begin`, which starts `tide_session_start_from` the loaded world with the
  saver's player (`tide_run_from_world`, handed over so it's read once); `tide_run_from` stays, so Ctrl+R's restart
  goes from it again until Start fresh. `--from` that fails exits 2 the first time; later begins start fresh.
  `--from` with `--join`/`--connect` is refused; with `--host` the loaded match is opened.
- **Menu**: the Dev tab shows for any dev build (inspector present). CHECKPOINTS: Save (next `checkpoint-<n>`),
  Start fresh (when starting over from one), what the last did, Load anyway (after a scene refusal), and the
  list (rows as the tree's, "starts over here" on the current one), listed again a second apart and after a save.
- **Scripts** (`script.c`): `checkpoint save|load|force-load <name>`, at its frame once drawn
  (`tide_script_drawn`), the first player's only, queued for the host (`tide_platform_checkpoint_asked`, 8 at
  once); in an interactive run also unnumbered, before the next frame, recorded in the replay with the frame.
- **Web**: imports `checkpoint_save/saved/fetch/copy/list` (tide.js). Every page has stubs (nothing kept); under
  `tide run --web` they POST/GET `checkpoint?name=` and GET `checkpoints` with the X-Tide header. A load fetches,
  shows "Loading", and the poll goes on from it as it comes; a page's `--from` is fetched before the first build
  starts, and if it isn't there the game starts fresh (no exit on a page).
- Tests: `tide_platform_dev_menu` (script save, change, load back to black, a missing one said, the menu's Save
  and list, then `--from dark` from the first frames and `--from nowhere` exiting 2); `tide_platform_migrate`
  (`migrate_forced_drops_the_entities_of_a_scene_thats_gone`; `a_checkpoint_loads_into_a_build_of_another_layout`:
  names, list, same build byte-identical, another layout equal to `tide_migrate_world`'s, scene refused then
  forced, missing and broken files; native and WASI, the list native-only as Node's WASI opens no folders on
  Windows); `reload_web.mjs` (the page's functions: --from fetched before the first build, copy once, missing,
  save with the header and its result, listing throttled, a page without tide); `cache_test.mjs` web run (the
  server: save, refused without the header, a path name refused, read back, missing, list), which needs an
  installation: CI's `--web` run, not run locally.
- Gaps: no rename/delete in the menu (the files are the project's); loading closes a room as a full reload does,
  so other players rejoin; checkpoints of a sharded match aren't made (one server world).


## The inspector (2026-11-16)

The owner's picks list (agreed "go with your picks for now"): numbers/vectors/bools/Colors/enums edited; text, lists,
maps, entities shown (an entity a button); no game labels; a Local tab; any player of a dev build edits.

- **Runtime** (`engine/include/tide/inspect.h`, `engine/src/inspect.c`, the agent's): `tide_inspect_api` {layout,
  view (the match's and the local world's packets), set (to the server), set_local}; `tide_inspect_field` (the leaf
  field at an offset, through STRUCT fields: INT/FLOAT/LONG/BYTE/DOUBLE/ENUM, PLAIN `bool` (1 byte) and `Color` (16);
  never Entity/text/lists/PlayerID, all PLAIN); `tide_inspect_writable` (that, and a finite float/double, a bool 0/1,
  an enum member, zero-extended for byte/ushort enums); a bounds-checked packet reader (`tide_packet_entities`,
  `_entity`, `_next`, `_text_of`).
- **Compiler**: a dev build parses `inspect_prelude` (`<tide>/inspect.tide`, tweaks.c): `command TideSetField { int type;
  int offset; int size; long a, b, c, d; }` and an empty handler (it must name its sender), `decl.inspect_set`. The
  dispatcher calls `tide_inspect_apply` (inspect_codegen.inc, before the dispatchers) in the handler's place: the
  value's bytes, `tide_inspect_writable` against `tide_game_layout`, then `tide_load_<C>`/`tide_store_<C>` for a match
  component or a memcpy into a match singleton (target null). Dev builds always generate the layout. The match packet
  is the embed one (`gen_packet_view`, moved out of `gen_embed` with `heard_wanted`), no births needed
  (`tide_entity_born` gives 0); the local packet (`tide_inspect_local`) has local archetypes' entities, their
  components (a locally spawned component's twin, `tide_local_component_X`, named as X in the layout) and local
  singletons. `set_local` covers local components, local parts of match components (`tide_get/set_X_local`) and
  local singletons (a match singleton's local fields are one). `gen_embed_packers` when not `--embed`.
- **Host** (`tide_run_dev_inspect`, host.h): the menu's tabs `Dev`/`Match`/`Local` (`tide_run_dev_tab`; Dev only for a
  game with dev views or tweaks), held above the list in a scroll container of the row's height a frame before, each
  tab with its own scroll offset, all in a GUI area (the theme's panel, its shadow) as tall as the tabs and list were a
  frame before; `dev_menu.mjs` samples the game's pixels right of it (a 480-wide window); accent headings (`tide_run_inspect_heading`) for Tweaks, Singletons, Entities, an
  the components of an open entity. A tree (`tide_run_inspect_tree`, 2026-11-17, the owner's ask: "show all", sideways
  scrolling for depth): singletons, then entities from the roots down through the packet's `parent` (a parent not
  among them, or itself, is a root; a cycle with no root isn't shown), depth-first by an explicit stack, children in
  packet order. A frame's index (`tide_run_inspect_index`): each entity's listed component sections side by side
  (counts, starts, fill) and first-child/next-sibling, in buffers kept between frames. Open rows are a list of 256
  (entity handle, or singleton kind+type, and the tab's world), the oldest closing past it; open content sits in a
  horizontal row (14 px a level of room) with a vertical in it, so the GUI's container depth stays constant however
  deep the tree. Every row is laid out, but only those in the list's viewport are widgets: `tide_gui_layout_next`
  says where the next goes, and one outside is only its room (indent wide, a line tall), so no label is made or
  measured for it and `TIDE_GUI_MAX_RECTS`/IDs aren't spent. A row's id is a hash of its entity, so it's the same
  widget wherever it is. An Entity field's button opens the entity and its ancestors and scrolls to it as its row is
  laid out (two frames to find it). Numbers: `#birth`, with `/` and the lineage's low 16 bits in hex where the packet
  has another of that birth (spawned in the same tick); shown only inside an open entity (the owner: "magic
  characters"), and in rows' labels for scripts. A row says its components and a preview
  (`tide_run_inspect_summary`: the first non-hidden string field of its components, else the first that
  `tide_run_inspect_brief` can say: numbers and vectors, bool, enum member); an Entity field is a link saying the
  same. Look (2026-11-17, the owner's ask for readable): the menu's own theme (`tide_run_dev_theme`: 14 px text,
  washes of white for controls, sunk fields, a soft blue accent, a bordered panel), text tabs with the current one
  underlined, small dim section headings, rows drawn by the host over a `tide_gui_control` (chevron, name, dim
  preview, "· N under it", hover wash, focus ring) labelled through `tide_gui_describe`, faint guides down from
  open rows' chevrons, fields under the row's name with each component's 12 px further in, read-only values in the
  editors' value column (130 px). Fields go through `tide_run_dev_value` (the tweaks' editors).
  Sent changes are kept (16) and shown over the packet's value until it matches, a second at most. Packets are made
  only while the inspector is open. `TideTweaks`/`TideTweaksHere` are left out of the lists, as are fields the layout marks `hidden`
  (`tide_layout_field.hidden`, from the compiler's `field.hidden`: the engine's own) and types all of whose fields are
  (`tide_command_state`, `tide_ghost`, the hierarchy, the visibility policy); `tide_inspect_field` refuses a hidden
  field, so the server never writes one. `tide_run_dev_menu`
  takes the frame's match world; the menu shows in every dev build now.
- Tests: `tidec_e2e_inspect` (native and web: packets' entities, components, text, local fields, local entities and
  singletons; set through `tide_game_api.command` for a float heard by a `Changed` handler, an enum, a bool, a nested
  struct's int and float3, a Color, a singleton's double; refused: a non-member, bool 2, NaN, part of a vector, a text
  handle, `tide_command_state`'s hidden sequence, a wrong size, a singleton with a target, an entity without the component; set_local for each kind and never
  the match's). `tide_platform_dev_menu`: the Match tab (no `tide_` singleton, no Dev tab's tweak), then Dev again, a singleton's bool (black screen), a
  group, an entity, an int typed and entered (white square), the Local tab's singleton (yellow square). The test now
  resets its .tweaks file in `finally`, so a failed run doesn't leave Green worked out for the next. With the tree:
  `Shade` opened in place (scrolled two lines to its field) and closed, the Lamp's row opened, `Glow`.
  Nesting was checked by screenshots with a scratch hierarchy (rooms under rooms), not by a test.
- Gaps: no game-chosen entity label; keyboard/gamepad focus can't reach a row outside the viewport (it isn't a
  widget); scenes aren't roots (the packet doesn't say an entity's scene; a scene's tag shows as a component); text/lists/maps/entities read-only; very large worlds pay a whole packet per
  frame while the inspector is open; sharded games get the edit on the shard that dispatches it, untested.

## Tweaks in the dev menu, and tweaks.json read again (2026-11-16)

`tide_run_tweaks_poll` and `tide_run_dev_tweaks` (notes/language.md, Tweaks, step 2, has what they do and their tests).

**On the web (later the same day)**, under `tide run --web`: the page has no files of this machine, so tide's server
carries both ways. `/build` gains a 4th number, a hash of `<gen>/game_tweaks.bin` (0 for none); tide.js fetches
`/tweaks` when it changes and keeps the bytes, which `tide_run_tweaks_poll` copies with the `tide.tweaks_copy` import.
The menu's change goes through `tide.tweak_write(file, name, value)` (the value as `tide_tweaks_format` writes it) to
`/tweak?file=&name=&value=`, which tide writes with `tide_tweaks_write` (engine/src/tweaks.c, linked into the CLI).
The server keeps a query only on requests with an `X-Tide` header (a cross-site page can't send one without a CORS
preflight, never allowed), and writes only a `.tweaks` file under the game's folder, a dotted name, and a value with
no `;`, newline or `/`. Writes go one after another (a promise chain), their strings read at once. Then the watch
loop's `asset_stamp` sees the file, repacks, and the new bin reaches the page as a native run's file does. A built
page (no `tide run`) has no-op imports. Tests: `reload_web.mjs` (fetched once per stamp, copied, writes in order with
the header); end to end checked by hand with a scratch installation.

**New `.tweaks` files**: `asset_stamp` also hashes every `.tweaks` under the game's folder (`folder_find_own`), so one
made or removed starts a repack, as an edit does.

## The dev menu (2026-11-16)

`tide/host.h`: `tide_run_dev_views(game)` before `game->frame` hands the game which of its dev views run
(`tide_host_game.show_dev_views`), and `tide_run_dev_menu(game)` after the frame's views, in the frame's GUI, shows
the menu while the key under Escape (`keyboard.backquote`, the owner's pick) has it open: a label and a `tide_gui_toggle` per name in `tide_host_game.dev_views` (IDs
`0xDE700000 + i`, its own `tide_gui_view(UINT32_MAX)`, the pointer claimed over its rows). What's on is kept by name
(`tide_run_dev_on`, up to 64), so a reload keeps it. Only a game with dev views has the menu; the game sees the key.
`--interactive` lists its switches (`controls`), so `click Marker` works. Test: `tide_platform_dev_menu`
(`dev_menu.tide`/`.mjs`, label `gpu`): the view off, the key, the switch listed, clicked, the view drawing, the key hiding the
menu with the view kept on. It's `tide_run_frame`'s, so the web has it too (untested there: no web test presses
the key). Frames the embed draws itself (time travel's `show_frame`, tide/embed.h) don't call it, so dev views stay off
there. Decisions are in docs/spec.md, Dev tools.
- **The menu frees the cursor** (fixed 2026-11-18, found in LOAM): `tide_run_frame` locked the cursor whenever the
  game asked (`Cursor.Lock`) with the menu open, so in a first-person game the mouse turned the camera and no switch
  could be clicked. It's locked now only while the menu is shut (`!tide_run_dev_open`), as a modal frees it. The
  test's game locks it every frame (`Grip` in dev_menu.tide), which failed at the first click without the fix.

## The game named before its window opens (2026-11-16)

`tide_run_open` calls `tide_run_name_game` before `tide_platform_open` (and before a run with no window opens its
hidden one), so the window's Vulkan can tell NVIDIA's driver to keep its cache in the game's folder
(`tide_platform_driver_cache`; why and how measured: rendering.md, The driver's cache in a folder of the game's).
Naming again later (`tide_run_bind_io`, the loader's first frame) changes nothing, as before.

## A managed match's store (2026-11-15)

- `managed_run.h` gives every server it makes (`init`, `restore`, a shard's) the hosting service's store when the
  service offered one (`tide_managed_store(1)` before the server is made): each tick's requests go to the service as
  bytes it takes after each call (`tide_managed_store_requests`, in `tide_managed_bytes()`, now outside the sharded
  part), and its answers come back by id before an update (`tide_managed_stored`), checked by `tide_storage_answer`.
  ABI stays 1, as the calls are new exports and no new import: a service older than them runs the module as before,
  keeping nothing. A restore drops what the server it replaces never handed over (the start of the instance it
  recovers in). A shard's start is bound to a store of its own and handed over as `tide_server_desc.asked`.
- `TIDE_MANAGED_TEST` builds the header natively for a test's fake host (`TIDE_MANAGED_IMPORT`/`TIDE_MANAGED_EXPORT`
  empty, the game's weak hooks static pointers): `tidec_e2e_managed_store`, and since the review the sharded half too
  (`tidec_e2e_managed_store_shards`; its `journal` import is `TIDE_MANAGED_IMPORT(journal)` now, which a native build
  took as an unknown attribute). The host answers every id it's given (`tide_managed_stored`'s comment). The rest, with
  its tests and a wasm build of the fixture run under the services' worker, is in notes/voxels.md, section 3e.

## A run with no window keeps the server's store without the files' thread (2026-11-15)

- A run with no window promises that nothing about it is timed (Rendering and platform, below), but since the server's
  store moved off the tick's thread (notes/voxels.md, section 3a) a game that loads or lists had its answers reach
  whichever tick was running as the provider's thread finished: world hashes, captures and `--players` runs could
  differ from run to run. Found in review; no test ran such a game with no window.
- `tide_run_bind_io` hands a run with no window's sessions `tide_run_store_here`, a copy of the platform's provider
  with `post` and `settle` NULL, so the server carries each tick's requests out as the tick ends and every answer
  reaches the next tick, as before 2026-11-15. The copy is written again only where the provider changed, as a reload
  binds again while a server may read it. The game's local files (`set_io`) keep the provider as it is. A window's run
  and `tide_serve` keep the thread: they have clocks.
- `tide_platform_store_headless` (`platform/tests/store_headless.c`, `store_headless.tide`, desktop, no GPU): the real
  host with the embedded platform, `tide_run_headless` set as the flags set it and `--data-dir`'s folder given, 400
  values of 2,000 bytes saved in tick 1 and loaded in tick 3: no `post` on the store, the first answer in tick 4 and
  all 400 found. With the thread the first came in tick 5 or later.

## Ticks beside the frame, and a hidden run's frame rate (2026-11-12)

- Each frame, before the session's update, `tide_run_frame` asks the session for ticks beside the frame where
  `--ticks-alongside` (`tide_run_alongside`) or the game's `ticksAlongsideViews` says
  (`tide_session_set_alongside`): a reload can bring the setting or take it away. What it is:
  schedule-and-threads.md, A tick beside the frame.
- The update the host makes while it waits to present (`tide_run_wait_update`) is where a tick usually falls
  due on a display faster than the tick rate. It begins there, runs through the rest of the wait and the next
  frame, whose views are of a moment before it, and ends at the frame after: the session holds the server's
  update for the one frame between (`tide_session_update`).
- Where a frame's time goes: the tick's own time isn't in the frame's parts. The report has it as
  `ticks_alongside` (`tide_profile_report_alongside`, fed from `tide_session_alongside_ns` when the count of
  ended ones moves), and F7 as a "Ticks alongside" row with no share bar; "Ticks" under "Match" counts the
  update's own ticks alone (`tide_profiler.beside`, `beside_ms`).
- `--frame-rate <n>` (1 to 1000; `tide_headless_desc.frame_rate`, 0 for 60): how many frames make up a second
  of a hidden run's time. At 60 every frame of a 60-tick match has a tick, so what a faster display's frames
  cost, with and without one, never showed in a profile. The headless mixer renders 48000 / rate samples a
  frame, the remainder carried, so `--capture-audio` stays in step; a recorded GIF still plays 30 pictures a
  second. `tide run` passes both flags through (`compiler/cli/main.c`, help in `help.c`).
- `--paced` (2026-11-16; `tide_headless_desc.paced`, `step` in `platform/src/platform.c`; Claude's pick,
  Provisional in `docs/tools/cli.md`): a run with no window holds each frame as long as a display would, waiting
  out what's left of the frame's made-up length on the wall clock once its work is done
  (`tide_window_wait`, the hidden window's own wait). A run with no window made a frame as fast as it went (about a
  millisecond), so local workers had a sixteenth of a frame's time and nothing said what a player at 60 Hz would
  see (notes/voxels.md, At scale, section 4). The run's own time is made up as ever: the session takes no clock,
  the match, the pictures and the recordings are the bytes they are without it, and only the run's length and the
  workers' time differ. As it ends it says on stderr how many frames there were, how many took longer than one
  frame's length, and the longest (`tide: paced: 600 frames of 16.7 ms, 0 took longer than that, the longest 9.8
  ms`): the frame's work as `step` sees it, from its start to before the wait, the present included. Not what
  `--realtime` was (turned down 2026-10-08, below): that paced a run to the wall clock so two processes would
  meet, and nothing of it repeated. With `--frame-rate`, the length held is that rate's. Desktop only; with a
  window it does nothing. `tide run` passes it through; `tide_cli_help` and `tide_cli_run_exit` have it. No test
  of its timing (it would rest on a clock): the same pictures with and without it were checked by hand
  (notes/voxels.md).
## A frame's views get the pool (2026-11-12)

`tide_run_frame` calls `tide_loops_enter(tide_run_gui.jobs)` before `frame_shards` and `frame` and
`tide_loops_leave` after, so the views' parallel loops take the platform's pool as a tick's do
(schedule-and-threads.md, top section). Local handlers run before it, on the frame's thread alone. The tick and
the frame still run one after the other on this thread; the pool takes one caller's rounds at a time.

## What an embedded game says (2026-11-10)

`tide_embed_log(e, &size)` (embed ABI 19) gives the other program what the game and the host said since the last
call: `Debug.Log` (`TIDE_EMBED_LOG_GAME`) and the host's own problems (`TIDE_EMBED_LOG_PROBLEM`: a library that
didn't load, an argument left out, no build in the folder), as records of a kind, a length and the text. All of it
still goes to stderr. `tide_debug_log_to` (`tide/debug.h`) is the engine's side, set for the host's engine copy and,
through `tide_host_game.debug_log_to`, for each game library's; a window's host sets none, so `tide run` is as it
was. Not a callback into the other program and not the process's stderr taken (as `log.c` does for a window): the
reasons, the limits and Unity's side are in notes/unity.md, Made for production. Test:
`embed_log_is_the_other_programs` (`platform/tests/embed.c`).

## Web first-frame readiness (2026-11-07)

The standard host's own loader could satisfy the page's first-draw promise
before `tide_run_begin` had even requested a game's scene shaders. Web builds
now set `tide_platform_startup_ready(false)` in `tide_run_begin_loaded`, retain
the wait in `tide_run_begin` for match Main, and report ready once the frame
has a match view (or Main is local). This only gates initial page presentation;
the host's loop, local controls, session updates and async compilation continue.
The page combines this with actual drawing and required-pipeline readiness.
Custom hosts keep the platform's ready default. No native host policy, language
contract or generated game function changes. A terminal initial connection
failure also releases the wait so local error/retry UI can appear without a
match view. The WebGPU host-wait/first-tick,
draw/shader/prewarm tests and the Render3D startup trace pass; detailed contracts
and validation are in web.md and rendering.md (2026-11-07 entries).

## Views while scenes prepare (2026-11-05)

Sessions expose observational scene-preparation progress endpoints through their existing view API, including initial
baseline preparation before connection finishes; these are never verified worlds. Networking/local views continue
while match ticks and Time wait. Standard hosts already supply background jobs; custom hosts without them prepare
synchronously. Leaving/restart/reload cancels and drains owned work. No host loading percentage/timeout is inferred:
game components supply progress and Scene.IsPrepared supplies completion. Contracts/tests: language.md and netcode.md.

## Crash reports sent to a hosting project, masked (2026-11-05)

The owner's decisions:
- a game linked to a hosting project sends reports "directly without even prompting the user"
- the window still shows, with "some preview of the reports/logs" so a player may see what led to the crash
- personal data is avoided automatically ("full paths for example can include their name")
- all relevant data is sent, the dump included
- reports are billed

The service side is in `Tide-Engine/tide-services` (`notes/managed-hosting.md` there): ingestion, grouping, the console and billing.

**Masking** (`platform/crash/scrub.c`, `scrub.h`)
- Same-length `*` masking, so a dump's structure stays.
- Rules:
  - the path folder after `Users`/`home`/`Documents and Settings`, with spaces allowed in it (`John Smith`); `Public`, `Default`, `Default User`, `All Users` and `Shared` are kept
  - the user's name, the home folder's last name and the machine's name, as whole words, where only ASCII letters/digits/`_` continue a word. That applies only to names of 3 or more characters and not to common words like `user`, `admin` or `player`.
  - IPv4, except `127.*`, `0.0.0.0` and broadcast, and not inside a longer dotted run such as `1.2.3.4.5`, or with a part over 255
  - IPv6, with one `::` or all 8 groups; not `::1`, times, or C++ `a::b::c`
  - email addresses, with a final label of 2+ letters
- Text files get every rule.
- `crash.dmp` gets the path and name rules over the whole file, in bytes and in UTF-16 from both offsets.
- The text rules also apply inside the memory ranges of `MemoryListStream` and `Memory64ListStream`.
- Two findings during testing:
  - The dump's UTF-16 module paths sat at odd file offsets, so even-only scanning missed 3 of 4.
  - A stack held a truncated `s\<name>` followed by binary, which a "≥0x80 continues a word" rule left unmasked.
  - With both fixed, the log test asserts the zip's dump never contains the home folder's name in either encoding.
- Only the zip is masked; the crash folder keeps the originals.

**tide-crash** (`crash.c`)
- It reads the folder's files into memory, with Player.log's last 4 MiB cut to a line start, masks them, and builds the stored zip in memory. It writes that zip beside the folder and sends the same bytes.
- `crash.json` beside the program holds `{origin, reports, build}`:
  - `origin`: https, or `http://localhost`/`127.0.0.1`
  - `reports`: a 16–64 character base64url key
  - `build`: lowercase hex
- With `crash.json`, it starts `POST <origin>/api/reports` at once, using the engine's HTTP client (`src/fetch.c` over `src/rtc/tls.c`'s system TLS, linked into tide-crash with `net.c` and the engine library). The request carries:
  - headers `X-Tide-Report-Key`, `X-Tide-Build` and `Content-Type: application/zip`
  - a 30 s limit
- If the player closes the window first, the send still finishes.
- Modes:
  - `--zip`, and hidden runs, only zip and never send, as with telemetry.
  - `--send <folder>` zips and sends with no window, printing the zip's path and then `sent` or `not sent: <why>`.
- The window is `crash_show(view, status, user)`:
  - heading `<title> stopped unexpectedly.`
  - a status line polled every 100 ms: Sending… / sent / couldn't be sent, or the old "A report was saved…" line without a link
  - a read-only monospace preview of `crash.txt` plus the log's last 80 lines
  - **Show report** (reveal the zip) and **Close**
- Per system:
  - Win32: an EDIT control (selectable, copyable), resizable window, Enter/Escape caught in the loop.
  - X11: drawn lines, scrolled with the wheel, arrows, PgUp/PgDn and Home/End; no selection.
  - Mac: an `NSAlert` with an `NSScrollView`/`NSTextView` accessory, shown after the status settles, because an alert's text can't change while it runs modally. It has never been built or run here, and only CI compiles it.

**Linking**
- `tide deploy` saves the account's `projects[].reports` key in `tide.deploy.json` as `"reports"`, rewriting it on every deploy, so a key turned off or replaced reaches the file.
- `tide build`, for desktop non-server builds, writes `crash.json` beside the game from that file, with `build` set to the program's SHA-256 (`place_report_link`). It removes a stale `crash.json` when the folder isn't linked.

**Tests**
- `tide_platform_scrub` (`tests/scrub.c`): every rule, plus a synthetic dump with a UTF-16 path at an odd offset, addresses inside a memory range, and an unchanged header and directory.
- `log.mjs`:
  - the zip's log has the home folder's name masked
  - the dump never names it
  - a copy of tide-crash with no `crash.json` reports "not sent"
  - with a `crash.json` pointing at a local server, it sends: the POST path and headers are checked, and the body is byte-identical to the zip beside the folder
  - a 402 answer reports "not sent: the service answered 402"

**Validation**
- Windows debug: passed.
- Windows sanitize (ASan): passed. The crash case is skipped there, so the send runs on the abort's folder.
- The docs build passes.
- WSL clang 18: `ui_x11.c` and `scrub.c` pass `-Werror`, and the scrub test passes there. `crash.c` was checked against a stub `fetch.h`, because WSL's clang 18 can't read the engine headers.
- The macOS window and Linux's full link are CI's.

**Gaps**
- Builds have no symbols upload, so the console shows module+offset.
- The build ID is the program's hash, not the simulation identity.
- A game's own personal data in its log (a player's chosen name, chat) is the game's to keep out. The docs say so.

## A machine that slept, and the game's keyboard (2026-11-05)

Steam Deck work, asked for by the owner ("lets work on touchscreen support, on-screen keyboard stuff and the sleep/resume"). Touch is in `notes/input-devices.md`, Steam's keyboard in `notes/lobby-steam-package.md`.

**Sleep.** `tide_platform_slept` (`platform/src/sleep.c`, `tide/platform.h`) is true once after each sleep. Seconds asleep are a clock that counts sleep less one that doesn't (Linux and Android `CLOCK_BOOTTIME - CLOCK_MONOTONIC`, macOS `mach_continuous_time - mach_absolute_time`, Windows `GetTickCount64` less `QueryUnbiasedInterruptTime`), and it's a sleep when that grew by a second or more since the last call (`SLEPT_LEAST`, above the clocks' reading noise: Windows' tick count moves in steps of about 16 ms). Always false on the web. The engine's clock (`tide_time_now_ns`) doesn't count sleep, so before this a session saw no gap at all: a woken client predicted alone until its own 5-second timeout, and a woken host went on with a match its players had left or migrated away from.

`tide_run_frame` asks right after the script's player actions, before the session's update, and `tide_run_slept` leaves (`TIDE_REQUEST_LEAVE`, as `Session.Leave`: `Disconnected` with `Left`) a match others can be in: a client's (`client.state` not offline, or migrating), a server's that's open or has `tide_session_remote_players`, or a hosted one (`tide_run_hosting`). A server alone and closed (single-player) goes on. Not inside another program's frame (`tide_run_embedded`), whose host decides.

**My picks, Provisional, awaiting the owner:** leaving on wake rather than pausing, as AGENTS.md has a phone that goes to the background leave; `Left` as the reason (a new `DisconnectReason` would be a language change); single-player going on; leaving only after the wake. **A goodbye before the sleep, on Linux** (the owner asked for it next, 2026-11-05): logind's `PrepareForSleep` on the system bus, with a `delay` lock on sleep (`Inhibit`), in `sleep.c`. libdbus is `dlopen`ed (`platform/src/dbus.c`, `dbus.h`, declared by hand as its headers aren't everywhere). The connection is made at the first `tide_platform_slept`, never in a quiet run unless `TIDE_SLEEP_BUS` names another bus (tests only), with `exit_on_disconnect` off. The match takes `sender='org.freedesktop.login1'`, which the bus resolves to logind's own connection, so nobody else's signal counts. Inhibit is sent without waiting and its reply found among the popped messages by its serial: `pop_message` hands replies over as ordinary messages, so a pending call never completes (the first version used one and never got its lock). `PrepareForSleep(true)` makes `tide_platform_slept` true; the host leaves that frame, the goodbye going out as the client or server is destroyed, and the lock is closed at the next call. `PrepareForSleep(false)` asks for a new lock; the clock's wake check then finds the machine out of its match already. A bus that goes away closes the connection and the lock. Not on Android (no logind for apps), Windows or macOS, which still leave on waking.

`tide_platform_sleep_logind` (`tests/sleep_logind.c`, Linux, skipped with 77 without `dbus-daemon` or libdbus) starts a `dbus-daemon` of its own and owns logind's name on it: the lock asked for is a sleep delay, held from the start; another connection's `PrepareForSleep` is ignored; logind's is said once, with the lock held that frame and closed at the next; waking takes a second lock; the bus going away lets it go and ends nothing. Passed under ASan and UBSan in WSL (Ubuntu, clang 23), three runs. Against WSL's real logind, an unprivileged program's lock was listed by `systemd-inhibit --list` ("Tide ... sleep, Leaving the match, delay"). Not done: a real suspend; whether Steam's container (pressure-vessel) passes the system bus through.

**Running in the background** (the owner, 2026-11-05: "if we can run it in the background without sacrificing tick rate then we should, we do it for the web"): desktop and Android already do. A window nobody sees waits for the frame the session asks for instead of the display (`step` in `platform.c`), so matches tick at their rate, drawing nothing; the web's hidden page has its worker heartbeat. What stops it is the system: Android freezes apps in the background, which keeping running would need a foreground service for (Java, a notification and Play's foreground-service rules).

A script's `sleep` line (`script.c`, `EVENT_SLEEP`) calls `tide_platform_pretend_sleep`. In a run of several players it needs `player <n>`; in a run of one it takes none. `tide_platform_players` (`players.mjs`, `players_leave.tide`, which now draws a cyan block for `Left`) checks that a sleeping joiner leaves at once, not timing out, and the match hears `PlayerLeft`; that it rejoins as the same seat; that a sleeping host leaves its open match and the other gets `ServerLeft`; and that a run of one, in a closed match, stays connected through a sleep. User docs: Matches, A machine that sleeps; CLI Scripts and Several players; the AI overview.

**The game's keyboard.** `tide/screen_keyboard.h` (`engine/src/screen_keyboard.c`): a game's C registers a `tide_screen_keyboard` (`self`, `typing`) in its own engine copy, as with `tide/voice.h` (`tide_keyboard` is the keyboard device's type), and the host table gains an optional `screen_keyboard` getter (`tide_screen_keyboard_get` in `tide/run.h`). `tide_run_typing`, where `tide_platform_typing` was called, tells it once each time `tide_gui_typing` changes, and tells one that's new (another `self` or function, as after a reload) the current state at once. Never in a run with no window, inside another program's frame, or a quiet run (`TIDE_HIDDEN`): Steam's keyboard is a window of its own. That leaves the host's part without a test; the package's is in its test.

## GPU culling asked each frame (2026-11-05)

The standard host sets `tide_run_draw.gpu_culling = tide_platform_gpu_culling()` beside the screen's scale before
the views record: listed draws are then recorded for the GPU to cull where the backend computes and isn't the
recorder, unless `TIDE_GPU_CULLING=0` (`decide`: recorded so, decided by the CPU as they're drawn, for tests). A
custom host leaves it false and keeps the CPU path. drawing.md, Listed runs culled on the GPU.

## Application.Quit (2026-11-04)

The owner's ask, from mount-and-rifle, whose workaround was C `exit(0)`, which
skipped engine shutdown: a clean quit from local code. The behavior per
platform is the agent's pick (spec, Provisional; docs `game/local-state.md`,
Quitting).

- **Language**: `Application.Quit()`, checked like `Clipboard.Copy`
  (`check_quit_call`, `CALL_QUIT`): views, local handlers and functions they
  call; never match code, `Sample`, a comparison or a parallel step; a
  statement; no arguments. Generated: `tide_l->tide_quit = true`, and
  `tide_local_take_request` gives `TIDE_REQUEST_QUIT` once, after every other
  request of the frame (copy included). No new runtime function.
- **Host** (`tide/host.h`): `TIDE_REQUEST_QUIT` sets `tide_run_quit` and,
  outside another program, calls the new `tide_platform_quit()`. `tide_run_open`
  registers `tide_run_close` with the new `tide_platform_on_close`: it runs
  `tide_run_end` (voice stop, hosted admission left, session destroyed, so the
  server says BYE or hands the match over and a client says it leaves; local
  state freed) when a session exists. `TIDE_DISCONNECT_BANNED` isn't a drop.
- **Platform** (`platform.c`): `quit_asked` / `closing_asked`. A window that
  closes now sets `closing_asked` before `finish(0)`, so the host's closing
  runs on window close too: both paths leave the match before the platform
  writes its used shader keys, closes audio and the window and exits.
  `finish` runs the hook once, first. The frame a game quits in is the last:
  headless runs treat it as the script's `quit` (`headless_drawn`'s `last`,
  so `--capture`/`--capture-audio`/recordings are that frame's); windowed
  runs present it and end with 0 (no between-frames wait update after it).
  Not called for a frame function's own exit code or `--frames`' end.
- **Web**: the same `finish`: the hook, `tide_web_stop`, `exit(0)`, so
  `tide.js` stops the loop and calls `Tide.onExit(0)`; the canvas keeps the
  last frame. A page can't close its tab.
- **Android**: `finish` closes the window, which finishes the activity, and
  the process exits.
- **Embedded** (`tide/embed.h`, ABI 10): no exit; `tide_embed_status.quit`
  (a pad byte, so the struct's size is unchanged) stays set until the embed
  ends (`tide_run_end` clears `tide_run_quit`). Unity's `TideRunner` reads it:
  a `QuitAsked` handler decides, otherwise play mode ends in the editor and
  the player calls `Application.Quit` (notes/unity.md).
- **Dedicated servers** have no local code, so nothing quits that way.
- **Several players** (`--players`): a player that quits ends its process at
  that frame, which ends the run as a process that stopped does (Ending,
  below); a quit of the whole run is the script's `quit`.
- **Tests**: `tide_platform_quit` (`platform/tests/quit.mjs` over `quit.tide`,
  label `gpu`): a match runs and a view quits at frame 30 of a 600-frame run;
  exit 0, frame 20's capture taken, frame 100's not, the run's `--capture` is
  the green frame it quit in. `tide_platform_web_quit` (served, real-time
  animation frames): the page ends with exit 0, which only the quit makes.
  Generated requests: `net_local_code_joins_rooms_and_connects_to_addresses`.
  Errors: `tidec_error_application_quit_in_system`, `_takes_nothing`.
- **Gaps**: no "are you sure" or cancel; a web page's own after-exit screen is
  the page's; `Application.Quit` in the reload host ends `tide run`'s game
  with 0 as a closed window does.

## Loading screen while the pack loads (2026-11-04)

The owner's ask: Mount & Rifle opened a white window that didn't answer for
seconds before its first frame, unlike a web page's loader. Measured on this
machine: its pack is 1.38 GB; reading it takes about 0.6 s warm (more cold), and
`tide_pack_load`'s SHA-256 of the whole file (`pack.digest`, the session's pack
identity) about 6 s at the portable hash's 217 MB/s; the region copy 0.6 s.
All of it ran on the main thread after the window opened.

- `tide_run_load_shown(path)` (`tide/host.h`) starts the first pack load as a
  pool background job (`tide_jobs.background`): read (`tide_platform_pack_counted`
  for the program's own pack, `tide_platform_read_counted` for `tide run`'s
  `pack-<n>`) then `game->assets`, which may take its time on that thread. Only
  with a window and a pool with background threads, not on the web (the page
  has the pack and its own loader) and never headless or embedded: those load in
  place as before, so scripted frames are unchanged. A pack that changes during
  a run, and builds swapped in, still load in place.
- Until the job is done, `tide_run_frame` is `tide_run_loading_frame`: polls and
  consumes the devices (input during loading isn't the game's), then draws the
  shell's loader (platform/web/shell.html colors, 220 by 4 bar, 14 px text 16 px
  under it): `Loading x / y MB` with a known bar while reading, then `Preparing`
  with a third of the bar easing side to side every 1.2 s. The frame the job is
  done in keeps the pack (`tide_run_assets_kept`), runs `tide_run_begin` and then
  the game's first frame. Nothing calls the game before that: no session exists,
  so `tide_run_wait_update` does nothing, and `reload_frame` skips build checks.
- The pack's memory is mapped per thread (`tide_pack_use`); the loading thread
  maps its own, and the main thread's is mapped by generated `tide_local_init`.
- Pack reads are 64-bit on Windows (`_ftelli64`): `long` limited them to 2 GB.
  Android reads its APK asset in 16 MB pieces (`AASSET_MODE_STREAMING`).
- Test: `tide_platform_loading` (Vulkan, label `gpu`; its `_opengl` twin went 2026-11-05;
  `platform/tests/loading.c`): a C game table whose `assets()` waits for the test,
  in the real loop and a hidden window. Frames go on while it waits; the loader
  reads back with the shell's background, a bar and text; the game begins in the
  frame the pack is in, once, with the pack kept, loaded off the main thread.
  A negative control that skips drawing the loader fails it.
- 2026-11-05: after the pack, the loader stays up while the game's pipelines
  are prewarmed (`Compiling shaders n / total`), and also shows for games with
  no pack; see notes/rendering.md, Vulkan pipelines on the pool's threads.
- 2026-11-10: the loader names the game on its first frame (`tide_run_loader.named`) and calls
  `tide_run_prewarm` every frame while it waits, so the renderer reads one pipeline cache file, in the background,
  and asks for pipelines a few milliseconds' worth a frame; with the renderer's own changes no loader frame after
  the first takes over 34 ms on Mount & Rifle, where one took 4 s (notes/rendering.md, The loader's frames while
  pipelines are made).
- Not built: an icon on the loader, a game's own loader, async loading of a pack
  that changes during a run. The SHA-256 that was most of a big pack's load is
  gone from it: the build writes the digest (pack format 4, the owner's pick,
  notes/assets-and-files.md), and hashing uses the CPU's SHA instructions.

## Clicking widgets by name (2026-11-04)

The owner noticed that agents miss clicks because they guess a button's pixels from a picture at a resolution they assumed, and proposed listing the buttons and pressing one by index. Built for `--interactive` (the names are Claude's picks, Provisional in docs/tools/cli.md, Clicking widgets by name):

- **`controls`** prints `tide: control <n> <kind> "<label>" <x> <y> <w> <h> at <x> <y>[ disabled][ covered][ focused]` for each widget the current frame drew, then `tide: controls <count>`, then the usual `ok`. Logical pixels, the units of `mouse` lines. The label is quoted with `\"`, `\\`, `\n`, `\t` and `\xNN` escapes. The GUI's side is in gui.md, Widget listing.
- **`click <n>`, `click "label"`, `click label`**, optionally after `<frame>` and `player <n>`: the target player works out the point (by number, then by exact label, label ignoring case, part of a label; refusing an ambiguous label, a disabled or covered widget, a number not listed). Each of those processes then queues `<frame> [player n ]mouse x y` and `<frame> [player n ]button left` through `interactive_event`, so the replay has ordinary lines and the click is identical on replay. The coordinates go through text (`%.9g`, which round-trips a float) before every process parses them. It prints `tide: click <frame> <x> <y>`. With no frame it goes at the next frame.
- **Host and platform**: `tide_platform_list_controls(&tide_run_gui)` (`tide/platform.h`, in `script.c`) runs each frame after `tide_gui_begin`. It remembers the host's GUI and gives it a listing (allocated once) only in an interactive run, and sets NULL otherwise, so ordinary runs, the embed and the web describe nothing.
- **Several players**: `tide_platform_players_control_done(ok, reply, from, answer, capacity)` now carries one player's answer to the first player. A child's acknowledgement blob is its result byte followed by its reply, which is its listing, its click point or its error. The first player keeps player `from`'s reply (or its own). So `player 2 controls` lists the second player's widgets, `player 2 click ...` clicks there, and a child's error text reaches the controller, where it used to say only "see stderr". An answer larger than the room (1 MiB for the GUI commands) arrives empty.
- Tests: `tide_platform_interactive` lists capture.tide's Go button with its exact line, refuses `5 controls`, `controls now`, an unknown label, a number not listed, unclosed quotes and a past frame, clicks `go` by label (case-insensitive) at frame 2 with the green witness at frame 5, checks the replay has `2 mouse 80 40` / `2 button left` and no `click`, and checks that the byte-identical replay still holds. With two players, `player 2 controls` gives `controls 0`, and `player 2 click 1` returns the second player's own error. `tide_platform_players_net_control` checks the answers of three processes (each round from another player, and one too large for its room).
- Validation: Windows Clang 23.1.2 ASan: all 627 engine tests, the GUI/rooms e2e and safety tests (10), interactive, capture, players and the players-net tests; the WASI engine suite in web-debug. Other desktops are CI's. The docs build passes.
- Gaps: `tap` with a finger for touch-only games, a `GUI.Control` label, and listing what a game draws and reads through `Devices` itself.

## Geometry profile reports (2026-11-03)

The additive `geometry` object in tide.profile version 1 exports actual submitted
cached 3D/shader mesh work, independent of timestamp support. Rows carry asset
name, mesh/version identity, originating view source, destination, selected LOD,
stored vertices/selected indices and submitted instances/vertices/triangles.
Only draws actually issued by the renderer contribute; rejected/skipped draws
and overlays do not. Repeated submissions/passes count again. Names are copied
before game unload. Empty/unsubmitted rows are omitted. Bounded attribution loss
is `geometry.dropped_instances`, counted at recording, not GPU submission.
F7/F8 presentation and the existing GPU timing objects are unchanged. Reference,
coverage limits and ranking example: docs/tools/debug-views.md.

Validation: all 620 engine runtime tests pass on Windows ASan and WASI, including
six draw-profile and twelve report tests. Focused asset-mesh, skinned-rest and
profile-source E2Es pass native/web; native profile capture passes warmup, exact
asset/source/geometry counts, overlays and identical measured/unmeasured PNGs.
Renderer checks pass Vulkan/OpenGL/WebGL/WebGPU, including LOD regrouping and
repeated submissions. Stripped asset-mesh generated C passes strict C17 syntax
checking and hides asset names/glob keys. Production docs build passes on Node
24.22.1. Other OSes/Android and Unity itself were not run locally.


## GPU pass profile reports (2026-11-03)

`--profile` now installs the optional GPU pass collector after warmup and drains
it after rendering and once at final export, without waiting. The additive
`gpu_passes` object in tide.profile version 1 contains rows grouped by target,
pass encounter order, pixel size and exact shader-membership labels. Each has
its own bounded distribution (mean/p50/p95/max, counts and reservoir semantics)
and submitted draw/vertex totals for those completed observations. CPU views
and the existing asynchronous frame GPU distribution remain separate.

`pending`, `unmeasured` and `dropped_observations` expose incomplete coverage.
The report owns its labels; 1,024 rows and 1 MiB of labels bound storage, while
existing rows keep collecting after saturation. Pending query metadata has its
own 1,024-slot/4,096-label-byte-per-slot bound. Closing/reloading/cancelling
cannot give a delayed query another pass's identity. Backend details and pixel
checks are in rendering.md. Native desktop export, other platform export
refusals and F7/F8 aggregate presentation retain their existing behavior.

Validation: all 11 profile_report tests pass on native Windows ASan and WASI,
including copied/mutated labels, distinct targets/pass ordinals, exact work,
mean/p95/max, invalid samples and row-limit loss. Native profile E2E passes
warmup, panels, empty captures, per-player and interactive runs with the new
pass rows, as well as byte-identical measured/unmeasured pictures. User reference
and ranking example: docs/tools/debug-views.md, Finding expensive GPU passes.


## Host-wait accounting fixture clock (2026-11-03)

Run 41547870181's Windows web-release shard failed the new host-wait fixture's
two positive-work assertions. A short update can start and finish at the same
browser clock value, so measured work need not be positive. That test now
substitutes a controlled nanosecond clock only for its own inline host copy;
the real session and generated game still run. It checks an exact 1,250,000 ns
stats increment and 1.25 ms profiler increment, without extra rendered frames.
Repeated, backward and invalid elapsed values read no additional clock and add
no work. No runtime clock, scheduling or accounting behavior changed.

Validation: the target builds and all three cases pass on Windows ASan,
web-debug and a scoped optimized web-release build with Clang 23.1.2 and muted
Chrome. A negative control zeroing just the host's two wait-work additions
builds, runs and fails the exact accounting assertions; restoring the host
byte-for-byte makes the browser test pass again. There is no runtime diff.
Hosted coverage on other platforms remains the ordinary push-triggered run.

## Match updates during Vulkan presentation waits (2026-11-03; Android 2026-11-14)

The standard and native reload hosts register `tide_run_wait_update` through
`tide_platform_update_while_waiting`. Only the next-frame Vulkan fence wait
after a complete frame calls it: GLFW's window's, and since 2026-11-14
Android's activity's, which until then presented without it
(`notes/rendering.md`, Match updates during Vulkan frame waits). It advances the custom network and session
on the same thread, returning the next tick deadline. No view, event handler,
audio submission, reload, migration request or GPU work runs from this hook.
Queued local events and session connection events remain for the next frame;
only rendered views call `tide_session_mark_presented`.

`tide_run_frame_now` sums rendered frame seconds; `tide_run_now` is the latest
serviced time, including elapsed time inside a wait. The next render frame
already includes that elapsed time, so it advances only the remaining interval.
Neither a repeated wait callback nor a rounded-short frame moves time backward.
`frame_time` still receives the full frame interval once. Optional `age_views`
ages existing visual corrections before each session update, so a new correction
does not age for time before its arrival. Generated-host details and the manual
host migration are recorded in language.md and runtime-ownership.md.

Input polling remains once per rendered frame. Wait updates use the last polled
device state, with sample consumption preserving held input and preventing a
second use of an edge or mouse delta. This improves receipt/simulation of remote
input while a local GPU is busy; it does not raise local device polling or view
rates. Extra polling would need separate accumulation of view-facing motion,
wheel, text and GUI claims. Hidden fixed-time runs, embeds, web and Android
retain their existing scheduling (OpenGL, which did too, is gone since 2026-11-05). The profile capture path is headless
and therefore has no between-frame updates to account for.
The live F8 CPU total and F7 Match total include measured wait-update work
without adding rendered frames; GPU sleeping time remains outside CPU work.

`tide_platform_host_wait` exercises synthetic elapsed waits through the real
generated game and host without a GPU: continuing ticks, consumed input edges,
ordered once-only events, clocks, full Frame.dt, presentation stamps and errors
arriving partway through a wait. GPU boundary/resource tests are in rendering.md.
Validation and real-game measurements are recorded in netcode.md.

## Profiler fixture Release build (2026-11-02)

Run 41405770153 failed compiling tide_platform_profile on MinGW Release:
VISUALIZERS supplied -fno-eliminate-unused-debug-types without debug information,
which Clang 23.1.2 rejects as an unused argument under -Werror. The fixture now
explicitly compiles with -g, following tidec_debugger_fixture. Its optimization,
visualizer/source metadata checks and normal Release link policy are unchanged.
Only this desktop test target changes; runtime, CLI and web builds are untouched.

Validation: the target builds and its full profile capture test passes under
Windows ASan and MinGW Release, with Clang 23.1.2 and Node 24.22.1. Both runs
use TIDE_HIDDEN. Other platforms remain normal push-triggered workflow coverage.

## Render phases (2026-11-06)

`--profile` reports `render_phases`: the renderer's parts of `cpu_phases.render` (`tide_render_part` in
`tide/profiler.h`: prepare, steps, uploads, culling, record, finish) and `other`, the render phase less them (the
host's prewarm, overlays, audio hand-off). `tide_platform_render_parts` gives the last list's (`platform.c` times
`draw_list`'s parts with six clock reads a list, overlays aside; zero for a frame that drew nothing);
`tide_run_frame` hands them to `tide_profile_report_render` after marking the render phase, not when embedded. The
report samples them only for frames that gave them, so an unseen window's frames don't count as zero. Present (where
Vulkan submits and waits for frames in flight) is outside the phase, as before. Why and what it found:
rendering.md, The render phase's CPU, measured and cut. Docs: `docs/tools/debug-views.md`.

## Agent-readable profile captures (2026-11-02)

Cheaper draw diagnostics (2026-11-05): `--profile` tripled Mount & Rifle's views (4.05 ms a
frame against 1.34-1.46 without it; notes/benchmarks.md, Mount & Rifle's views). Main-thread samples put
22% of the program's own in `geometry_row`, which went through every geometry row comparing names for each
recorded draw (1,024 rows, full on that route), and 9% in the generated `tide_profile_mesh_name`, which went
through every mesh asset for each draw. Now (engine/src/draw_profile.c): the rows are found through an index
by a hash of the key's text and numbers (`tide_draw_diagnostics.geometry_index`, 4,096 places for the 1,024
rows, emptied by `tide_draw_diagnostics_clear`), each hit compared with its row, and a key the index hasn't
is one no row has, so a full table drops it without a scan; and a mesh slot keeps the name it was given with
the list handles, version and naming function it was given for (`tide_draw_mesh_data.profile_name` and
`profile_named_*`), asked again only when one changes (tide_draw_forget frees the slots and clears the
function, so a reloaded library's names are asked anew). Rows, counts and names are what they were; text
changed in place is another key, as before. With `--profile` the route's views took 1.50 / 1.68 ms against
1.44 without (noisy machine). `draw_profile_geometry_rows_go_by_text_and_names_by_mesh`
(tests/test_draw_profile.c) pins rows by text across addresses, changed text, a full table and clearing,
and one name asked for a mesh drawn 100 times.

Owner-approved first profiling slice: `--profile <file.json>` captures the
ordinary desktop host independently of F7/F8. `--profile-warmup <n>` excludes
the first n frames (default zero, integer 0..1,000,000,000). It requires a
profile path; profiling requires `--frames`, `--script` or `--interactive`.
The existing runner still enforces a script's quit/frame cap. Profile alone
does not open a window or select an endless run. CLI paths are made absolute
before changing to the game folder. Web, Android and dedicated-server export
are explicitly refused; the engine collectors are portable C and tested on WASI.

The report is `schema: "tide.profile", version: 1`. It contains actual timed
CPU work and input/match/views/render/other distributions, all measured
system/view rows with full declaration source locations, existing worker
queue/compute/copy categories, tick totals, asynchronous GPU samples, submitted
draw/vertex totals, and view/destination/camera-attributed mesh-recording
diagnostics. Drawing contracts and exact counter definitions are in drawing.md.
Mesh-recording time includes bounds, frustum tests, LOD and instance recording
after acquisition; it is not an isolated frustum timer. It is part of the view,
not additional time to add to that view. Source metadata contracts are in
language.md and runtime-ownership.md. Shipping builds retain opaque identities.

`tide/profile_report.h` owns copied timing identities, bounded distributions
and a draw collector. At each measured frame, begin snapshots cumulative row
counters before starting its clock; end stops its clock before collecting
deltas, then the overlay may clear its own totals. Table/row revisions identify
counter replacement even when new totals exceed the old baseline. F7/F8 clears
and opening/closing panels therefore preserve capture totals. No report pointer,
timing or counter enters simulation state or affects scheduling. With profiling
and panels disabled, generated views and draw recording read no diagnostic clocks.

CPU work excludes interactive stdin waits, window presentation, headless audio
mixing, scripted PNG readback and report collection/writing. It includes instrumentation and any
enabled overlay work. In particular, the hidden runner's fixed simulation
seconds are never exported as measured FPS. System rows retain their first-job
start to last-job end span, and overlapping systems/workers must not be summed.
GPU timing starts afresh after warmup so previous drawer samples cannot leak
into capture. It is drained once for both report and stats, without waits or
forced synchronization. Available means completed samples were observed; pending,
unsupported and skipped samples are absent, not zero, and no originating frame
or pass identity is claimed. CPU and GPU distributions are never paired or added.

Metadata records executable SHA-256 when argv[0] can be opened (otherwise null),
layout and simulation identities separately, compiler, optimization/sanitizer
flags, renderer, dimensions/scale, thread count and process player/exit status.
Each player gets the normal filename suffix. `tide_headless_desc.finished` lets
the host write after replay/captures close, before GPU shutdown and the join of
other players' exit codes. Write/close failures turn an otherwise successful
process into exit 1 and name the report path. This is normal-run finalization,
not crash recovery. A warmup covering the whole run writes an explicitly empty
report with zero samples and null unknown timings.

Capture storage is bounded: 8,192 timing identities with a 1 MiB string budget,
1,024 draw rows with a separate 1 MiB string budget, and 4,096 samples per
distribution. Longer captures retain deterministic reservoir samples for
estimated quantiles; counts, sums, means and maxima cover every observation.
Limits report dropped observations/calls/candidates rather than aliasing rows.
The JSON and user docs state these semantics. No automatic redundancy claim is
made from a low rejection rate; compare an optimized scripted workload with the
scoped opt-out and inspect images, including other cameras/shadow destinations.

Validation: full Windows ASan and optimized WebAssembly builds pass, followed
by all 2,925 native and 2,810 web tests (including WebGL and WebGPU) on Node
24.22.1. Focused coverage includes 23 profile/draw/worker tests, generated source
attribution and stripped-name regressions, and CLI argument/help checks.
`tide_platform_profile` verifies exact warmup/source/culling counts, identical
measured/unmeasured and culling-on/off PNGs, F7/F8 transitions, empty and failed
reports, two-player suffixes and interactive observations. The docs production
build passes. Logs are build/profile-native-tests.log, profile-web-tests.log
and profile-docs-build.log. Other native platforms and Android were not run
locally. These diagnostics establish no performance improvement.

Integration with dev through 4dce92689 preserves its mesh-version hints, shared
shader preparation and CLI diagnostic improvements. Only independent notes
sections conflicted. Affected native/web targets rebuild cleanly; all 16 native
and 11 web integration tests pass, covering the profile report, engine/draw
tests, mesh values/runtime/LOD, shared bindings and native CLI/source stripping.
The merged docs production build also passes. Logs use the
build/profile-merge-{native,web}-{build,tests}.log and
build/profile-merge-docs-build.log names.

## Compact vertex counts (2026-10-30)

The stats drawer formats vertices with decimal K/M/B/T/P/E suffixes, rounded
to one decimal with trailing zeroes omitted (123.5K, 97M, 4.3B). Values below
1,000 remain exact. Rounding promotes to the next suffix at its boundary,
so 999,950 shows 1M. Integer arithmetic covers the full uint64 range without
overflow. Only presentation in engine/src/stats.c changed; submitted geometry
counting and the host/runtime interfaces retain their contracts.

Validation: all 13 stats drawer tests pass on Windows ASan and WebAssembly
under Node 24.22.1, including rendered text, suffix/rounding boundaries, zero,
values above 32 bits and UINT64_MAX. The docs production build passes with
the existing unstaged-example 404 messages. Builds used TIDE_PLATFORM=OFF
and no external prototypes; no GPU/browser or other OS tests were needed
for this text-formatting change. User documentation: docs/tools/cli.md, Stats.

## Dynamic agent play (2026-10-29)

The owner requested agents that can inspect rendered games and queue input
while the same game stays alive. `--interactive <replay.txt>` selects the
existing desktop hidden host. It draws frame 1 normally, then blocks on stdin
between explicit `step <n>` requests. No session/simulation clock advances
while waiting. Keyboard/mouse/clicks/movement/scroll/text/touch/gamepad and
player leave/drop/rejoin use script.c's existing parser and device path.
No generated C, match behavior, embed ABI or runtime function changed.

The provisional protocol is documented in docs/tools/cli.md, Interactive play:
absolute future-frame script lines queue actions (stable order for equal
frames, sorted insertion across frames); step advances 1..1,000,000 frames;
capture reads the current frame, optionally for one player; status observes;
clear frees pending actions without releasing held input; quit/EOF ends at
the current frame. Flushed `tide: interactive ready/ok/error` lines report
completion and permit recovery from malformed requests. Lines are limited to
4,094 bytes, pending events to 65,536, frames to 1,000,000,000. --frames can
cap the session, --capture/--capture-audio write final outputs; --script is
mutually exclusive. Dynamic audio-capture lines are refused because audio
not requested ahead of time can already have been discarded.

Only player 1 reads stdin and writes the replay. players.c broadcasts control
commands on the existing private coordinator connections, and acknowledges
completion/error from each process, separate from frame datagram exchanges.
Every process steps together, including while disconnected from its match.
An observation targeting another player's capture is acknowledged after the
file is written, and a failure there reaches the controller. External peers
and services do not stop with this process; --players keeps a whole local
match under frame control.

Executed events alone are flushed to the replay in frame/arrival order,
including events targeting other players. Current-frame observations append
only after successful acknowledgement. Consumed events are freed; abandoned
future plans do not enter the replay. Clean exits append the last frame's
quit. Replay uses the normal --script path and requires matching runtime
settings and starting saves/external state. Relative captures/recordings are
beside the replay file, matching ordinary scripts.

Validation: Windows Clang 23.1.2/Node 24.22.1 strict native builds and the web
platform archive build pass. tide_platform_interactive passes visual
observe/click/step decisions, held/released movement, text, no advancement
between observations, out-of-order queues, clear, error recovery/long lines,
two synchronized players, targeted input/capture, a second player's capture
failure, leave, EOF, a --frames cap, and byte-identical normal script replays.
All ten existing capture/refusal, multiplayer/refusal/network and CLI
compatibility CTests pass. The final interactive, no-GPU three-process control
acknowledgement/error test and CLI forwarding test also pass (3/3).
Docs production build passes (the existing unstaged-example 404s remain).
No browser was launched, deterministic hash changed, or extra CI dispatched.
Integration: merged origin/dev's routine Windows sanitizer configuration,
retaining both new CLI notes sections. The affected ASan targets build with
Clang 23.1.2 and all six selected CTests pass: visual interactive play/replay,
three-process control acknowledgements/errors, capture refusals, CLI dispatch,
help and hidden/unsupported modes. No sanitizer finding or hash change.
Other desktop OS execution and Android remain untested locally; the interactive
command itself is desktop-only.

## Agent-tool play verification (2026-10-29)

After the owner clarified that the goal is agents seeing and controlling a
running game, the existing interface was exercised through the agent's actual
persistent terminal and image-viewing tools, rather than only a subprocess test.
The hidden capture fixture reached ready 1; terminal input stepped to frame 3
and captured it; image inspection located the Go button at (80,40). The agent
then queued mouse/click and held/released D input, advanced to frame 12, and
inspected another capture: the button's green witness appeared and the red
mover moved. Quit ended the same process cleanly. Artifacts are
build/debug/agent-before.png, agent-after.png and agent-live-proof.txt.
No game input was prewritten to the replay file, and no file transport was
needed. The proposed append-file detour was discarded before commit. The AI
guide now explicitly describes keeping a terminal session handle, writing
controls to it, and using an image tool between decisions.
The docs production build and diff checks pass; no runtime code changed.

## A slow network to play on (2026-10-27)

The owner's ask: tune how a match feels online (Parry's blocks, struck through a guard that looked up in time) without
two machines on the internet, from `tide run`, scripts and `--capture` included.

- **Options** (`tide_run_configure`, `tide_run_condition` in `tide/host.h`): `--latency <ms>` each way (0 to 10,000),
  `--jitter <ms>` (up to that much more each way, at random, so datagrams also reorder), `--loss <percent>` (0 to 100,
  each way). `<player>:<value>` (`--latency 3:150`) is one player's of a `--players` run and wins over everyone's,
  whatever the order; a player the run doesn't have, a player's value without `--players`, and player 0 are refused with
  exit code 2 before anything opens. `tide run` passes them on (repeatable: `game_args` grew to 128 in
  `compiler/cli/main.c`), `--server` refuses them, and `tide run --web` puts them in the page's arguments. On the web the
  address's `latency=`, `jitter=` and `loss=` are the same words (`tide.js`, beside `stats`; the page's own
  `Tide.arguments` win), so a page takes them as a desktop command line does.
- **One implementation, the loopback's** (`tide_net_conditioned`, `tide/net.h`): a transport wrapping another, both ways,
  whose queue, seeded randomness and conditions are a `tide_loopback`'s (`queue_put`/`queue_take` in `engine/src/net.c`,
  which the loopback's own send and receive now call: the same draws in the same order, so seeded fixtures are
  unchanged). What's sent waits on the queue as endpoint 1 (the address it's for kept as `from`), and what the inner
  transport brings waits as endpoint 2, from when it arrived (`inner.arrived`, else now). Its time is the inner
  transport's clock, or the clock it's given where there's none (`--players` ends: the host gives `tide_run_now`, the
  run's made-up time). Datagrams move only when it's used, so on a real network they go and arrive at frame granularity.
  Its `clock`/`arrived` are the inner clock and the delayed arrival, so the session's ping counts what's added. Closing it
  sends what was on its way out at once (a goodbye isn't lost), then closes the inner one.
- **Where it applies** (`tide_run_conditioned`, Claude's pick, Provisional in `docs/tools/cli.md`): a match this machine
  joins, every way it joins one: `--join`/`--connect` and `Session.Join`/`Connect` (rooms, UDP, the made-up network, a
  game's own network), a dedicated server's match (`tide_run_hosted_request`) and a migrated match joined again. A machine
  that runs the server adds nothing, as the web's `Tide.lag` already did (notes/web.md): its player has no way to go, and
  each joiner's way is that joiner's. So in `--players 2 --latency 80` player 2 is 80 ms from player 1's server each way,
  and in three, players 2 and 3 are 160 ms from each other through it. One machine's setting delays both ways, so it's
  meant for one side: two machines both set to 80 would be 160 apart.
- **Repeats.** Each process seeds its own (`0x6E6574636F6E6400 ^ tide_platform_player()`), and a `--players` run's time
  is made up, so the same datagrams are lost and late every run: a run with jitter and loss repeats byte for byte.
  Real-network runs use the same seed but real clocks, so they don't repeat.
- **Not the web's `lag`.** `Tide.lag`/`lag=` (agreed 2026-10-05) is a target ping that the page reaches by measuring
  what the trip takes and holding back the rest in `tide.js`; `latency` adds a fixed amount each way in the program. Both
  can be on; they add up.
- Tests: `tests/test_net_conditioned.c` (engine, native and WASI): both ways' delays and arrival time by the inner
  clock, jitter reordering and repeating by seed, loss each way, a close sending what was on its way, and a clockless
  inner transport taking the given clock. `tide_platform_players` (`players.mjs`, label `gpu`): two players at
  `--latency 80 --jitter 10 --loss 5` both see both blocks end where they do, the second's ping is 150 ms or more
  (`players.tide`'s yellow block at 300,140), the first's has none, and the run repeats byte for byte; three at
  `--latency 3:80` give the third a slow ping and the second the made-up network's own. `tide_platform_players_refused`
  has the six refusals. `tide_cli_run_exit` passes the options on (and an option given 48 times is still refused).
  `tide_platform_web_debug_views` has `latency=80&jitter=10&loss=5` in its address and checks the host's conditions.
- Measured: not timed; the added cost is one queue scan a datagram, only where an option is set.
- Not built: changing them while a run goes (a script line such as `player 2 latency 150`, or a key), bandwidth limits,
  and conditions for a machine that runs the server.

## Time travel inside another program (2026-10-26)

`tide/embed.h` gained the debugger's calls (embed ABI 7; notes/unity.md, Time travel, has the design, decisions and
tests): `tide_embed_travel_of`, `_travel_keep`, `_pause`, `_step`, `_show`, `_continue`, `_recording`, `_replay`,
`_replay_end`, on `tide/timeline.h` (platform). The embed library and `tide unity --web`'s program export them
(`embed_exports`, `unity_web_exports` in `compiler/cli/build.c`).

The host's part: `tide_run_unblended` (`tide/host.h`), set by the embed for a paused match's frames, makes
`tide_run_frame`'s views draw the session's latest tick with no previous world and alpha 1; nothing else of the frame
changes, and no other host sets it. The loop handing local code's commands to the session at the end of
`tide_run_frame` is `tide_run_send_commands` now, which the embed also calls before a paused match's step. `reload_library.inc` has `reload_before(old, next)`, called first in `swap` and
`restart` while the old build's code is still loaded; only the embed sets it (time travel's worlds and local state
are the old build's), so `tide run`'s host is unchanged. Frames that show another tick than the latest don't go
through `tide_run_frame`: the embed's `show_frame` runs the views over that world with a local state of its own and
the host's draw list, GUI and devices (consumed after it), and writes the view packet from it. Since 2026-11-19 that
local state's handlers hear the ticks shown (`travel_gather`, `tide_timeline_heard`: notes/unity.md, Time travel's
gaps), and a background frame's own packet is written and dropped so what the match's taps heard isn't in the shown
tick's. A sharded match's kept ticks hand their other worlds to `frame_shards` before the views and the packet
(`hand_beside`). The dev menu's timelines carry the game's layout since then too (`tide_timeline_desc.layout`), so
its recordings replay across a layout change.

## Runtime stats argument and documentation pages (2026-10-25)

The standard host now recognizes `--stats` in its runtime command line and
enables `tide_run_settings.stats`. It leaves `stats_open` and the drawer's
configured initial open/closed state unchanged. Ordinary standalone builds
therefore start with the collapsed line; a CLI `tide run --stats` host keeps
its existing generated `stats_open = true` choice. No runtime API, layout,
measurement policy or reload ownership changed. The embed's independent
option parsing retains its existing behavior.

`platform/web/tide.js` maps the presence of `stats` in a page's query to
`--stats`, unless the page-owned `Tide.arguments` already contains it. Repeated
query keys still add one argument; existing host/join/connect selection and
debug-view options keep their behavior. Docs embedded and standalone launch
paths request this query (`notes/docs-site.md`). The root owns regeneration
of the checked-in release web runtime before builds or publication.

`platform/tests/web_stats.c` configures the real host against a copied game
without its stats setting, checking disabled-by-default, runtime enable with
a collapsed drawer, preservation of a preconfigured open drawer and repeated
arguments. The existing browser drawer/input/timing checks remain intact.
`cmake/web_runtime.test.mjs` executes the production argument-assembly block
in a VM, checking exact NUL-terminated WASI argv for no query, unrelated keys,
stats, duplicate query/config requests and concurrent debug/join/host options.

Final integration: the full native and web builds pass. The native full suite
passes 2,773 of 2,774 enabled tests; the sole failure is the unchanged private
CRACKED hash failure reproduced on the pre-existing baseline. Repository web
checks pass, including 11 scenarios on all three backends. Optional private
InsideOut WebGL play has a mismatch under read-only attribution, and remaining
optional private playthroughs are running; final overall web-suite status
remains pending. Node argv/query tests and both WebGL/WebGPU stats tests pass.
Native material-demo runs with
`--frames 240 --stats` at 376 x 400 and 960 x 540 pass, fit the cube above open
controls and show the collapsed stats line at bottom right; the base-demo
capture also shows its collapsed 60 FPS line. Final Svelte check reports zero
errors/warnings, the staged production docs build passes, and fresh combined
material code/docs integration review is clean. Final selected docs browser
runs pass for both demos on WebGL/WebGPU, with scene-pixel witnesses for orbit,
zoom, exact camera Reset restoration, height command, cutoff/opacity sliders
and collapsed zoom above stats, plus displayed-source and stats-URL deduplication
checks. Captures are `build/material-docs-final-webgl` and
`build/material-docs-final-webgpu`; WebGL cutout/blend/collapsed shots were
visually inspected. All three exports/admin HTTP checks and 301 grammar checks
pass; the latest five-test playground rerun is active. Isolated JavaScript
syntax and diff checks pass; this child ran no browser.

## GUI selection clipboard callback (2026-10-25)

The standard host binds tide_gui.copy to tide_platform_copy after begin, allowing
Ctrl+C/X selection editing without including platform headers in the GUI runtime.
The callback is optional for custom hosts; hidden runs retain the platform's
existing refusal to access the system clipboard. GUI layout changes require
hosts/games to rebuild together. Contracts and validation: notes/gui.md.

## Worker limits and profile rows (2026-10-25)

Custom hosts can supply tide_gui.worker_limits; zero fields select the internal
64 pending/64 MiB capture/4 MiB per-frame transfer defaults. The standard host
uses those defaults. These are soft private-job limits, not a process memory
cap; first-class task argument state follows normal allocation rules.
The profiler adds Workers per-job rows (queue/compute/capture/transfer) and
Worker copies frame cost. Callbacks only record timestamps; the frame thread
updates profile structures after safe provider completion. Contracts and
measurements: language.md, schedule-and-threads.md, benchmarks.md.

## Local workers (2026-10-24)

The standard host supplies its existing platform pool in tide_gui.jobs before
each generated frame. Local worker captures/results are private to generated
local state. Missing platform background support keeps the synchronous poll
fallback. Free/rebind drains callbacks before game code unload. Custom hosts
opt in through the same optional GUI field; views keep their serial draw order.
Contracts and coverage: notes/language.md and notes/schedule-and-threads.md.

## Optional voice provider (2026-10-22)

The host table's optional `voice` getter obtains registration from the game's
own engine copy. After views and before audio submission, a non-embedded host
runs its provider's frame callback with the session/audio list/current time.
Teardown forgets audio before calling stop; retained native reload also stops
the old provider before unload. Games with no registered provider allocate or
send nothing for voice. The actual three-process headless capture regression
and all C/API/lifetime contracts are in `notes/voice-package.md`.

## Leave, drop and rejoin in a run of several players (2026-10-21)

A fourth line, `sleep`, came later: see A machine that slept, and the game's keyboard (2026-11-05).


The owner approved Claude's proposal after AI trials could not test
`PlayerLeft` or seat reuse: three script lines, each needing `player <n>` and
`--players` of 2 or more (`script.c` refuses either missing, naming the fix).

- `player <n> leave`: that player's host does what `Session.Leave` does
  (`tide_run_request` with `TIDE_REQUEST_LEAVE`). The match hears `PlayerLeft` at once.
- `player <n> drop`: `tide_platform_players_drop` (`players.c`) sets `silent`. From
  that poll on, `end_send` drops whatever this player's ends send, and `deliver`
  drops whatever comes for them, so each side times out (`TIMEOUT`, 5 s: 300
  frames). Routing through the first player's process is untouched: a dropped
  first player still routes the others.
- `player <n> rejoin`: clears `silent` and asks the host to join again what it
  last joined. The host keeps the last Join or Connect it made in
  `tide_run_joined`; Main's automatic join at `tide_run_begin` and a game's own
  `Session.Join`/`Connect` both count. The session keeps its cookie for the same
  server, so the player is the same `PlayerID`. A match that already let it go
  hears `PlayerJoined`; one that hadn't noticed the drop gets the takeover with
  no events. A player that never joined says so on stderr and does nothing.
- Leave and rejoin cross from the platform to the host as
  `tide_platform_players_action` (`tide/platform.h`), a queue of up to 16
  actions taken in the script's order right after the frame's poll, in
  `tide_run_frame`. Drop needs no host. Web and Android compile the queue and
  never fill it.
- A host that leaves or drops is allowed (the proposal had refused player 1):
  in a game that starts in a menu player 1 needn't host, and the others getting
  `ServerLeft` or timing out is what a network does.

Tests: `tide_platform_players_net_drop` (no GPU; every desktop in CI): a drop
silences both ways, the queue returns rejoin then leave in order, and speech
resumes after the rejoin. `tide_platform_players` runs `players_leave.tide`
with three players. A leave is heard at once; a drop only at the timeout, on
both sides; both rejoin as their old seats with no new `PlayerID`; a drop and
rejoin inside the timeout is a takeover; the host leaving gives the others
`ServerLeft`. The run repeats byte for byte. `tide_platform_players_refused`
has the three refusals. User docs: CLI Scripts and Several players, and the AI overview.

## Inside another program's frame (2026-10-20)

`tide/embed.h` (`platform/src/embed.c`) runs the standard host's loop inside
another program's frame loop with no window, GPU or audio device: phase 1 of the
Unity front end the owner approved (`notes/unity.md`, Phase 1 interface).
`tide_embed_create` takes a linked game's `tide_host_game` (`tide/run.h`'s
`tide_host_game_api`), its pack, tick rate, command line and relay, and starts
Main's match or what the command line asks, through `tide_run_begin`. Each
`tide_embed_frame(e, seconds, input, width, height, scale)` is one
`tide_run_frame`; the session's clock is the frames' summed lengths (NaN or
negative add none). `tide_embed_status_of` gives a flat copy of
`tide_session_status` (no compiler padding, size asserted, so C# lays it out
the same on every platform), the room code (`tide_run_room`, what the frame
told local code), a kick's message and what the game asked of the window
(typing, cursor lock); `tide_embed_request` takes Session
requests (Start of Main only for now: named scenes come with the schema);
`tide_embed_background` leaves the match on Android and iOS, desktop nothing.
`tide_embed_camera(e, transform, projection)` is the camera the frame's views
start with, the other program's, as `tide_draw_set_camera_matrices` takes one:
16 floats each, column by column. The transform places the camera, which looks
along its +z (Unity's camera transform, unscaled). The projection is OpenGL's,
looking down -z (`Camera.projectionMatrix`). It took a position, rotation and
field of view from 2026-10-21; matrices came on 2026-10-22 so Tide's 3D shares
Unity's depth, near and far planes, and orthographic cameras.
`tide/host.h` keeps the matrices (`tide_run_view_camera_transform`,
`_projection`) and sets them right after `tide_draw_reset` and before the views,
so `Draw.WorldToScreen`/`ScreenToWorld` of a float3 and 3D draws go through it;
a view's own `Draw.Camera` still wins. NULL for either, a value that isn't
finite, or a matrix with a zero determinant goes back to Tide's first camera.
One at a time: the host's statics are the process's.
`tide_embed_abi()` returns `TIDE_EMBED_ABI`: 5 since `tide_embed_audio`,
`tide_embed_microphone` and the status's `microphone` byte (2026-10-22: an
embedded frame submits its audio, which the other program plays;
`notes/audio.md`, Inside another program), 4 since `tide_embed_render` and the
matrix camera, 3 since the first camera, 2 since `tide_embed_draw`. It changes
with anything another language lays out or calls, so a binding refuses an
embed built by another tide. Test: `embed_camera` (`platform/tests/embed.c`).
`embed.tide`'s Show projects (0, 0, 5) and draws a circle there in screen
pixels. Through Tide's camera it lands at the 800 by 600 screen's middle; through
a camera 1 to the right with a 90-degree perspective projection, 60 pixels left
of it; and in the middle again after a projection of zeros.

`tide_embed_render(e, &size)` (2026-10-22) draws the frame's list with Tide's
renderer through the recording backend (`notes/rendering.md`, Recording) and
gives its commands, which Unity's TideRender replays (`notes/unity.md`, Tide's
renderer in Unity). `tide_embed_render_reset` forgets the objects made, so the
next render makes everything again. `tide_embed_destroy` frees the backend's
memory, and the next embed numbers from 1. The embed host exports both.
`tide_embed_render_view(e, transform, projection, width, height, &size)` draws the
frame's 3D again through another camera (Unity's scene views): the window's 3D alone, through
that camera's world-to-clip matrix (made as `tide_draw_set_camera_matrices` makes one), the
2D, clips and targets left out. NULL for a size outside 1 to 16,384 or a value that isn't
finite. Test: `embed_render` (also: the view's commands draw `embed.tide`'s cube alone,
through the 3D meshes' pipeline, its uniforms that camera's matrix).

Events and text commands (2026-10-22): the view packet is version 3, with an
EVENTS section, the match's events this machine heard since the last packet as
its local handlers hear them, each heard as predicted (flag 1) and again once
confirmed (flag 2), with its tick, target and the target's place among the
packet's entities; and `tide_embed_command` takes a command's text and byte
lists after its value, as STRINGS lays them out, saying false for text that
isn't UTF-8 or a command too big to send. Both are the generated game's
(`notes/language.md`, Events, text commands and command defaults); the embed
host passes them through unchanged, and `TIDE_EMBED_ABI` stays 3 (no function
or struct of `tide/embed.h` changed; the packet says its own version). Tests:
`embed_heard_events`, `embed_commands_and_scenes`. Version 4 the same day: lists, maps, sets and grids, what they
hold included, each STRINGS entry from a multiple of 8 (`embed_containers`).

Stats inside another program (2026-10-21, owner: `--stats` in the runner's
Arguments did nothing). They were left out embedded ("the other program has
stats of its own"), and the embed took no `--stats`. Now `embed_options`
reads `--stats` as `tide run --stats` does (the setting, and the drawer
starting open), and the game's `stats` setting counts too: `tide_run_frame`
keeps the drawer embedded, drawn into `tide_run_draw` after the views and the
GUI, so `tide_embed_draw` has it for the other program to draw, rather than
into `tide_run_over` for a window. The values say `elsewhere`
(`tide_stats_values`, `engine/include/tide/stats.h`), which leaves out the
draw calls, vertices, render and GPU lines (the other program's), and memory
is 0, as the process is the other program's. Tests: `embed_stats` (the
packet has the "N fps" line and `cpu`, and no `draw calls`) and
`stats_drawn_elsewhere_leave_out_the_other_programs_lines` (`tests/test_stats.c`).

- Input is raw, as a window reports it (`tide_embed_input`: held keys as bits,
  cursor, this frame's scroll and locked movement, buttons, one gamepad, typed
  code points, this frame's touch events, all top-left y-down). The approved
  draft named `tide_devices`; raw input replaced it so presses latch and
  movement adds up in the platform's own poll, unchanged.
  `tide_platform_embed_frame` (`platform/src/embedded.h`) makes it the poll's
  source in the window's place, as a headless script is (`key_held`,
  `mouse_state`, `gamepad_state`, `touchscreen`, `take_touch`, `take_char` in
  `platform.c`), and sets the screen; sizes outside 1 to 16,384 and scales
  outside 0.25 to 16 (NaN too) become 1. Embedded, typing and cursor lock are
  kept for the status, the clipboard is left alone and no paste is taken.
- `tide_run_embedded` (`tide/host.h`) keeps the frame off the GPU timers, the
  draw and audio submission and the stats drawer; the draw list is still
  recorded, and `tide_embed_draw` gives it to the other program as bytes (made
  when asked, into a buffer the embed keeps): a 64-byte
  `tide_embed_draw_header` (magic "TIDD", version 1, counts, this build's
  struct sizes, the screen), then commands, shapes, vertices, indices, text,
  matrices and text turns, each from a multiple of 8, zeroed between.
- The host's own option parsing ends a program at a bad flag, so the embed gives
  it none: `tide_run_arguments` still reads `--host`/`--join`/`--connect`, and
  `--seed`/`--data-dir` are parsed apart, a bad one left out with a line.
- `tide_platform_set_relay` (`rooms.c`) picks a relay over `TIDE_RELAY` and the
  default on desktop; a page's is its own (`Tide.relay`), so it does nothing on
  the web.

- A game built with `--embed` (`tide_host_game.embed`, `tide/embed_game.h`;
  `tide/run.h` fills it and `.layout` when `TIDE_HAS_EMBED` is defined) gets
  its view packet written after every frame from `tide_session_view`'s worlds
  (`tide_embed_view`), its schema from the game itself
  (`tide_embed_game.schema`, built again when a new build comes in), commands
  with an optional target (`tide_embed_command`) and START by a scene's name,
  limited to the scenes `tide_start` has: those the game's code starts.
- `desc.library_dir` (desktop): the newest `game-<n>` there and its newest
  `pack-<n>`, loaded and swapped as `tide run`'s host does, through
  `platform/src/reload_library.inc`: the helpers moved out of `reload.c` so
  `embed.c` runs them on its own copy of the host's statics (each file that
  includes `tide/host.h` has one). Embedded, a failed full restart leaves the
  game stopped and saying why rather than exiting the program.

Tests: `tide_platform_embed` (`platform/tests/embed.c`, `embed.tide`, built
with EMBED; native only: on the web it builds, but needs a page's imports)
runs Main at 30 Hz from made-up 60 Hz frames, one at a time, a one-frame key
tap reaching one tick, the screen reaching `Screen.width`, requests (leave,
start again, refused kinds), bad flags left out, NaN or negative frames and
screens, the packet's bytes as another language reads them (two entities,
owner flags, a root, blended values, text and a list through STRINGS, a
singleton), the schema's types and kinds, a command reaching its handler and
refusals of a wrong size or type, a scene started by name, and the draw
packet (its header, parts, and the view's rect and text among its commands,
nothing once ended). The library path is covered end to end by
`unity/Sample`'s play mode test.

On the web, `embed.c` runs in the program `tide unity --web` generates
(`compiler/cli/build.c`, `unity_web_main`): `main` creates the embed with the
page's pack (`tide_platform_pack`) and runs `tide_platform_run`, whose frame
calls `tide_embed_frame` with the input Unity's jslib last copied in (zeroed
for a frame without, as the worker's while the page is hidden), and exports
`tide_unity_*` for the jslib (`notes/unity.md`, Web as built).

## Window scale frame metadata (2026-10-20)

The host supplies `tide_platform_screen_scale()` in the draw list's
`screen_scale` before every frame, beside the existing target-pixel callback.
Generated `Screen.scale` is the same read-only frame-local float2 as the
renderer's physical/logical ratios. Zeroed custom-host metadata defaults to one
per axis. This adds no frame pacing, simulation pause or lost-contents event.
Hosts/libraries rebuild for the draw-list layout change. Validation is in
`notes/language.md`; other new Inside Out ideas are saved in the prototype audit.


Texture metadata (2026-10-18): before calling the generated frame the standard
host supplies tide_platform_target_pixels in tide_draw_list.target_pixels.
This borrowed callback crosses the host/game-library boundary explicitly;
the generated frame saves/restores its thread-local binding. Custom hosts that
need render-target Texture.size provide the callback too. See notes/textures.md.

## Explicit save directory for test runs (2026-10-18)

UNDERFOOT's scripted tests wrote player saves. The desktop standard host now
takes `--data-dir <folder>` in both bounded and windowed runs. It overrides
`Application.persistentDataPath` and relative I/O, creating parents when the
game uses files. It is explicit: existing saves remain the default, the selected
folder survives exit/repeated runs, absolute file paths still name those files,
and temporary caches keep their normal paths. It does not select headless mode.
Several `--players` processes use `player-1`, `player-2`, etc. under that folder;
one player uses the folder itself. Web, Android and dedicated server runs reject
the option; the CLI does so before building. Paths forwarded by `tide run` are
made absolute relative to the invoking directory.

The host passes the directory to `tide_platform_io_init(app_id, directory)`;
NULL selects normal storage. The provider resolves native roots to full paths
before use and keys reuse by app ID and selected root. Rebinding the same root
preserves pending flushes; selecting another root forgets old work through the
existing app-switch path. An invalid/unwritable root reports ordinary I/O failure
and never falls back to actual saves. The web C provider requires NULL. Existing
C callers were migrated to NULL; no generated Tide/runtime function changed.

`tide_platform_data_directory` runs the real host with relative/nested/space and
absolute roots, repeated/scripted runs and two players, checking actual files
and the runtime path. It uses only its explicitly created scratch directories.
`tide_platform_io` checks independent same-app roots, pending flush reuse,
unusable-root failure and restoring the default. CLI forwarding, help and
unsupported/missing-argument tests cover dispatch; capture refusal tests cover
the host parser.

Validation: warning-free full Windows native and web debug builds with Clang
23.1.2 and Node 24.19.0. All 2,372 native CTests pass (60.54 s, including 32
GPU tests on Vulkan/OpenGL), and all 2,282 web CTests pass (201.32 s, including
WebGL/WebGPU). The expanded CLI unsupported-target/missing-directory checks
also pass afterward. The docs production build and diff checks pass; docs retain
their existing unstaged-example 404 placeholders. Math/random/world hash pins
are unchanged. Every run used TIDE_HIDDEN; browser suites retain mute flags.
Android, other OSes, sanitizers and private prototype playtests were not run;
no CI was dispatched or deployment made.

Managed hosting (2026-10-15): `managed_run.h` is a separate single-threaded WASI
reactor launcher without rendering, platform devices or a local client. Ordinary
host admission copies `tide_game.simulation` into protocol 2 and reports a clear
update message on mismatch. The session protocol independently checks it too.
Typed native entry starts are reused; unsupported native process hooks fail
closed. Contracts/tests/launch limits: managed-hosting.md.

Dedicated service (2026-10-15): serve.h/server_run.h run authoritative matches
without the graphics capture host or any local player/view/audio. The ordinary
host recognizes Connect("host:port/id") and built-in Join("room/id"), with 0
requesting creation, pumps admission before its session and reports the assigned
endpoint in Session.room. Game networks retain their Join text. Dedicated
creation/authentication, ownership, limits and tests: dedicated-servers.md.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Vertex count in the stats (2026-10-15)

The open drawer now has a `vertices` row after the GPU/draw-call row. The
host passes the current frame's `tide_platform_draw_vertices` through the
64-bit `tide_stats_values.vertices`; the row also shows zero for an empty
frame and exists outside a match. Its scope is the game's submitted geometry
in every pass, excluding the host overlays; see `notes/rendering.md`.
`TIDE_STATS_LINES` is 16 to leave room for the additional row alongside both
render timers and all three slow systems. Existing layout/input tests cover
the added row, small-screen truncation and a value above 32 bits. User-facing
counting rules are in `docs/tools/cli.md`.

Validation: Windows Clang 23.1.2, Node 24.19.0; the full native debug suite
(2,337 tests) and web debug suite (2,250) pass after correcting the new blit
fixture's vertex layout and rerunning the affected draw tests. Native coverage
includes OpenGL and Vulkan with both descriptor paths under validation; web
coverage includes WebGL/WebGPU and exact host-to-drawer vertex totals.
The production docs build and `git diff --check` pass. A 960×540 hidden capture
was visually checked: a clear plus one rectangle reports 9 vertices, with the
drawer excluded. Android, other OS builds and sanitizers were not run; no CI
was dispatched. Hardware vertex-shader invocation counts remain outside this
submitted-geometry counter's scope.

## Rendering and platform

- `tide/run.h` is the standard host: `tide_run(&(tide_run_desc){.title = "...", .argc = argc, .argv = argv})` opens a window and runs the game in a session (`tide/session.h`), sampling this machine's input from the devices once per tick it runs, and draws its views and their GUI. The devices keep what happened for the next sample (a key that went down and up between two ticks, how far the mouse moved), and a sample clears them (`tide_devices_consume`). Where no tick can sample, the host clears them itself at the end of each frame (`tide_run_frame`): in a game with no input, and while the session isn't connected (in no match, connecting, or finding a match that changed hands), which is the session's to say, never a count of frames. So a match started from a menu reads what's held as it starts, never what was pressed before it; in a match that runs, a frame with no tick clears nothing. `tide_platform_web_first_tick` (`platform/tests/web_first_tick.c` with `first_tick.tide`) checks both in a page, and `tide_platform_first_tick` (`first_tick.mjs`, label `gpu`) the first in a run with no window. When `Main` is the match's, it starts at once, and opens it with `--host [port]`, or joins another with `--join code` (a room's) or `--connect address`. This machine's player joins before the first tick. A game needs no other C. Its loop is in `tide/host.h`, which runs a game through a table of its functions (`tide_host_game`), so that `tide run` can swap builds (see Hot reloading).
- Seeing what a game draws needs no window (agreed: agents never open one on the owner's screen, and CI wants pictures too; the names are provisional). The standard host runs a game headless when its command line has `--capture <file.png>` (the run's last frame, as a PNG), `--frames <n>` (the run ends after them) or `--script <file>`, with `--size <width> <height>`, `--scale <s>` (as on a display scaled that much) and `--seed <n>` (the seed of its matches, below), so every game `tide_add_game`, `tide run` and `tide build` make has it: `build/debug/bin/duel --script play.txt --size 1280 720`. `tide run` passes them on, and the two of audio's that make a run one with no window too (`--capture-audio`, `--microphone`: `notes/audio.md`), and runs the game once: nothing is watched or reloaded, and tide's exit code is the game's. Which options `run` passes on is a list of its own, which the host's has to be kept with (`notes/cli-and-packages.md`). It's the way to look at a game: no scratch host, no hidden window of one's own.
  - A script (`platform/src/script.c`, `docs/tools/cli.md`) is a line an event, the frame it happens at (from 1, in order) and what: `120 key d down`, `200 key enter` (a tap), `210 mouse 640 360` (logical pixels from the top left), `211 button left`, `220 move 40 -8`, `230 scroll 0 -1`, `260 text K7QF2M`, `300 touch 1 down 100 200`, `330 pad buttonSouth down`, `400 capture fight.png` (beside the script) and `500 quit`. A line that's wrong is named, with what to write, before anything opens.
  - `tide_platform_open_headless` (`platform/src/platform.c`) is what the host opens. Its window is GLFW's, never shown, and only there for its graphics context: frames draw into a target of the platform's own (`gpu_state.frame`), the size asked for times the scale, through the path a window's frames take (not `offscreen`), so text is measured and fitted at that scale, and the stats and the profiler are in the picture. `tide_platform_frame_pixels` reads a frame whole, and `tide_platform_capture` writes it as a PNG (`platform/src/png.c`: ours, from the RFCs, deflate's fixed codes with matches, or stored blocks where that's shorter, so a frame of flat colors is a few kilobytes).
  - Nothing about a run is this machine's, or timed. The frame loop makes time up, a 60th of a second a frame (`step`), frames are counted, and the host's session takes no clock and no entropy (`tide_run_new_session` in `tide/host.h`, which every session the host makes comes from), so its matches start with seed 0 and a game that rolls plays the same every run. `--seed <n>`, from 0 to 2147483647, picks another seed, to see the game roll otherwise: it's the seed of every match the machine starts in that run (`tide_session_desc.seed`, which a session with no entropy starts its matches with). It's the standard host's on every platform and with a window too, where it stands in for the system's entropy, and `tide run` passes it on. The devices are made up too (`script.c` says what `window.h` would, and `tide_platform_poll` takes it the same way, so the GUI's hiding and views' claims go as in play): never the system's, as even a hidden window knows where the real cursor is. The cursor locks whenever the game asks, and the clipboard is left alone. So a run's match is the same on every machine, and its pictures on one machine byte for byte; GPUs differ in what they blend.
  - Exit codes: 0 at `--frames` or `quit`; 1 when a picture can't be written; 2, before anything ran, for a flag or a script's line that's wrong, or a run nothing ends. Desktop only: a web page is driven and screenshotted in headless Chrome, as the web tests do.
  - `tide_platform_png` (`platform/tests/png.mjs`, every platform, no GPU) reads what the writer wrote with Node's zlib; `tide_platform_capture` (`capture.mjs`, label `gpu`) runs `capture.tide` with a script of every kind of input and reads its pictures' pixels, the match's seed and what it rolled from it among what they show, then runs it again for the same bytes, and with `--seed` for the seed it asked for and other rolls; `tide_platform_capture_refused` checks what a run refuses, with no GPU.
  - **Recordings** (the owner's ask, 2026-10-27: they record runs as GIFs a lot, and had stitched `capture` lines together with ffmpeg; the owner picked GIF from an encoder of Tide's own, runs with no window, and `--record` plus script lines, over MP4 and over recording a windowed game). `--record <file.gif>` (`tide_headless_desc.record`) records the whole run; a script's `record <file.gif>` records from its frame and `record stop` ends it, as do another `record` and the run's end (`tide_platform_record`, `_record_stop` in `tide/platform.h`). The two are separate slots in `platform.c` (`run_recording`, `script_recording`), so a script's stretches don't cut the run's. A recording takes every second frame from the one it started at, the frame a `record` or `record stop` line is at among them when it's one of its own: 30 a second, because players show a frame of under 2 hundredths for a tenth, and GIF counts in hundredths, so delays go 3, 4, 3 and a recording lasts as long as the run would in a window. Each frame is read back (`tide_platform_frame_pixels`), encoded and written at once, so a recording holds a frame and the last one's pixels, never the run. Its file is named as a capture's is: beside the script for a line, from where `tide` ran for the flag (`tide run` makes it absolute, in its list of file options), with the player's number in a run of several. `finish` writes out what's still recording when a run ends otherwise; one that can't be written makes the exit code 1, as a picture does.
    - `platform/src/gif.c` is ours, from the GIF89a specification and Netscape's looping block, as `png.c` is from the RFCs. A frame is the rectangle that changed since the last, its unchanged pixels transparent (disposal 1, so the last frame shows through) and the rest with a palette of their own: their exact colors when there are 255 or fewer, and otherwise 255 by median cut over 5-bit bins, each box its pixels' mean (exact colors from the sums, not the bins' centers), each bin the nearest. No dithering, so a run's recording is the same bytes every time, as its pictures are. LZW with a 13-bit open-addressed table, which starts over at code 4095. A frame like the last is one transparent pixel. Measured: 240 frames of `towers` at 960 by 540 recorded as 120 in 447 KB, its last PNG 35 KB, and the debug run took 2 seconds.
    - Tests: `tide_platform_gif` (`platform/tests/gif.c`, `gif.mjs`, every platform, no GPU) decodes made-up recordings with the tests' own reader (`gif_read.mjs`): a panel that moves and stops (exact, the changed part only, a still frame as one pixel), a gradient of more than 256 colors (within 24 of each pixel, 3.25 on average) and noise of many codes (exact, through the table's restart); its delays and that it loops. `tide_platform_capture` records the whole run and a `record`/`record stop` stretch of `capture.tide`, checks their frame counts and lengths (60 frames and 2 seconds; 6 and a fifth), that frame 5 of each is the PNG captured at it, and the same bytes on a second run; `_refused` checks a bare `record` and `--record` without a file. `tide_cli_run_exit` passes `--record` on as a path.
    - Not built: a windowed game's recording (a key or a flag while a player plays), other rates or a cap on size, MP4 or another format, and `tide open`'s editor runs, which weren't tried.
- **A run of several players** (`--players <n>`, the owner's card of 2026-10-08): a run with no window plays a game `n` times at once, as the players of one match, and takes a picture from each. Before it, two players with no window on screen meant two pages in headless Chrome through the relay: a windowless run plays 1,200 frames in 1.6 seconds, so the session's 5 seconds of patience are 0.4 of a clock's, and a `--host` run was over before a `--connect` one started. Every agent of the 2026-10-06 trial asked for it too.
  - **The design is the owner's pick of three** (2026-10-08). The two turned down: `--realtime`, a windowless run paced to the wall clock so that `--host` and `--connect` processes meet (small, but a run takes real time, nothing repeats, two scripts line up only by a margin, and its test rests on timing); and the players in one process (the same from outside, but the standard host's some 45 statics and the platform layer's devices, script, mixer and frame all become a player's, and a game's C statics would be shared by players as no match shares them). What's picked inside it is Claude's, Provisional in `docs/tools/cli.md`: the names, who's put in the match, the rooms' codes, what an address reaches, the files' numbers.
  - **Each player is a process, and they go a frame at a time together** (`platform/src/players.c`, `players.h`). The first player's process is the one the command line started. In `tide_platform_open_headless`, once the script is read and before it has a window or a thread (a fork takes neither along), it listens on TCP at 127.0.0.1, any port, and starts itself again for each of the others (`start_copy`: `CreateProcess` or `fork` and `execv`, on its own path), with its command line and `--player <number> <port>` after it. The others connect and say which they are. Then `step` (`platform/src/platform.c`) calls `tide_platform_players_step` once a frame drew, unless it was the run's last: each player sends what it said of the frame (a size, then records) and waits for what it's told; the first reads everyone's, routes it (`route`) and answers everyone. So a datagram sent in frame k is read in frame k+1, by whom it's for, in the players' order and then the order it was sent in, the same every run, and no player starts a frame the others haven't finished the one before of. Nothing in it takes a clock: the one wait with a time on it is `gather`'s, a 20th of a second at a time for a connection, between which it asks whether a player that hasn't connected has ended, which only decides how soon that's noticed.
  - **The network is made up below the host's requests.** While `tide_platform_players()` isn't 0, `tide_run_request` (`tide/host.h`) opens, joins and connects through `tide_platform_players_open`, `_join` and `_connect` in the place of `tide_platform_host_open`, `tide_platform_room_join` and UDP, the room's code is `tide_platform_players_code`'s, and a room that failed is `tide_platform_players_failed`'s. No port opens, no name is looked up and the relay is never asked. A process has two ends at most: where its match takes the others, and where it reaches a match it joined. A session closes the end it had after it has the next, so ends are numbered and only the last of its kind is live: a close of an older one does nothing, and a datagram for one is dropped. A match sees who joined it as `{TIDE_ADDRESS_ROOM, host: which of the player's ends, port: the player}`, so a player who joins again is another address, as on a socket of its own; a joiner has its server as a room's address (the code, packed) or as the IPv4 address it was given.
  - **Rooms and addresses.** A player's room has six of the player's own character for a code: `AAAAAA`, `BBBBBB` and on through `ABCDEFGHJKLMNPQRSTUVWXYZ23456789`, which is why a run has 32 players at most. A code that's no player's of the run joins nothing (the request fails as `tide_platform_room_join`'s does). A room nobody has open is refused by the first player's process as it routes (`'R'`), which the joiner's end takes for a failure only while that room never answered it: a match that says goodbye and closes in one frame refuses what was on its way, and the goodbye's reason has to stand. Whose match is open is as the frame left it, before anything sent in the frame arrives, so a match opened in the frame a hello was sent in takes it. An address reaches the first player whose match is open on its port; one nobody has open is dropped, and the session times out as on a network. A match whose host leaves ends for the others, with `ServerLeft`: host migration goes through the relay's rooms, and the host of a made-up one has no code or key to give its server for a handover (`tide_run_migrate` asks the real rooms, which have none).
  - **Who's in the match.** Where `Main` is the match's, `tide_run_begin` has the first player open it, as `--host` would, and the others join the first's room, before the first frame. Where it's local, nothing is automatic: the game's own code opens and joins, at the script's keys and clicks. `--host`, `--join` and `--connect` are refused with `--players` (exit code 2), as is more players than the game's `maxPlayers`, and `--players` in a run with a window, which `tide run` says before it builds.
  - **One script.** Every process reads the whole script, so a line that's wrong is named once, by the first, before it starts anyone. A line says whose it is after its frame (`120 player 2 key d down`, `player_of` in `platform/src/script.c`); input with none is the first player's, a capture with none is everyone's, and `quit` takes none. Each process keeps its own lines. A file a player writes has its number before the extension in a run of more than one (`tide_platform_players_file`: `fight-2.png`), for `--capture`, `--capture-audio` and the script's lines alike.
  - **Ending.** `--frames` and `quit` are every process's, so all end at the same frame, and the last frame has no exchange. The first then hangs up and waits for the others (`tide_platform_players_finish`, from `finish`), and the run's exit code is the first that isn't 0. A run of one frame heard from nobody yet, so the first lets the others connect before it hangs up, or they'd find no run. When a player's process ends before the run does (it stopped, or couldn't write a picture), the first finds its connection closed at that frame's end, says whose game ended and at which frame, hangs up, and ends with that process's exit code, or 1 for one the system stopped; each of the others finds nobody at its own frame's end and ends with 1, saying nothing. So no process is left running, and none waits on a time.
  - **Measured** (2026-10-08, Windows, debug): Tag, two players, 1,200 frames at 640 by 360, in 3.4 seconds, where one player's run took 1.6.
  - Tests: `tide_platform_players_net` and `tide_platform_players_net_ended` (`platform/tests/players_net.c`, no GPU, every desktop's tests) are three processes with no window that send text through the network and check, frame by frame, when it arrives, in what order and from whom, what a room nobody opened says, that an end let go of is nobody's, and that a process that ends at frame 3 ends the run there with its exit code. `tide_platform_players` (`players.mjs`, label `gpu`) runs `players.tide`, whose Main is the match's, with two and three players and one, and `players_menu.tide`, which starts in a menu, where the script has the players open and join by the rooms' codes, an address and one nobody is at: it reads every player's pictures, runs each again for the same bytes, and has a game stop and a picture fail. `tide_platform_players_refused` is what such a run refuses, with no GPU, and `tide_cli_hidden` that `tide run` passes `--players` on and refuses it with a window. CI leaves the `gpu` label out, so `tide_platform_players_net` is what runs the processes and the sockets on Linux and macOS.
  - A network worse than a frame each way: `--latency`, `--jitter` and `--loss` (A slow network to play on, 2026-10-27, above).
  - Not built: several players with windows (two at one desk, in real time); a player whose game ends on purpose while the run goes on (`player 2 quit`; `leave`, `drop` and `rejoin`, above, cover its match); host migration on the made-up network; and players who start apart where `Main` is the match's.
- That nothing an agent runs shows on the owner's screen doesn't rest on the agent remembering: `TIDE_HIDDEN` in the environment, set to anything but nothing or 0, says nobody watches a run (`tide_hidden`, `tide/page.h`), and then no Tide program shows a window or a dialog, or opens an audio device. Desktop only. Inside Unity, whose audio plays an embedded game's, the package's `TideAudio` clears each block it fills and opens no microphone under it (2026-10-22).
  - Where agents' shells get it, and the rules that stand beside it, are in `AGENTS.md`, Rendering and platform.
  - A window that isn't `hidden` has only its closing to end its run, which nobody could do, so the program is refused: it ends with exit code 2 before it opens anything, having said what to give it instead (decided over running hidden for a counted number of frames, which would end with 0 as if something had been checked, and as a run with no window that nothing ends is refused already). `tide_platform_open` refuses any such window (`platform/src/platform.c`), the standard host names its flags first (`tide_run_open` in `tide/host.h`), and `tide run` refuses before it builds (`compiler/cli/main.c`); `tide run --web` serves its page and opens no browser. A window that's `hidden`, as every test's is, and a run with no window go as they do without the variable, but for the window's sound (Nobody listens either, below). Under the refusal, `tide_window_open` shows no window whatever asked (`platform/desktop/glfw.c`).
  - A program that stops shows no dialog either. On Windows a debug build's `abort()`, which every stop of the engine's and of generated code ends in, shows one that waits for a click, a failed `assert` shows one in a program with no console, and the system shows its own for a crash or a library that's missing. With the variable they're off before `main` (`hidden_start` in `engine/src/page.c`, a constructor, there because every program of the engine's links that file: programs with no window stop too, and none has to remember it), and tide turns the system's off for what it starts (`sys_hidden`).
  - **Nobody listens either** (the owner, 2026-10-08, who could hear an agent's test runs and would rather not; asked the same day, that the variable means it, and the microphone with the output, are the owner's). With the variable, a window opens no output device and no microphone: `tide_platform_open` notes it (`unheard` in `platform/src/platform.c`) and leaves `tide_audio_out_open` uncalled, and `tide_platform_audio` opens no capture device for a frame that names the microphone, which is then silent. Nothing is said of it, and nothing else differs: the mixer is handed every frame and nothing renders it, as on a machine with no device (`notes/audio.md`). Until then every window opened the device, a `hidden` one too, so a test's hidden window that played was heard on the machine it ran on; only a run with no window opened none. What code relies on:
    - **The gate is the platform's, above the devices' own functions** (`platform/src/audio_out.h`, `audio_in.h`), which open what they're asked whatever the environment says. So `tide_platform_audio_device`, which calls them itself to run the system's device on purpose, goes as it did with the variable (an agent's run, CI's) and without, and needs nothing taken out of its environment: it plays a voice of no volume, and opens the microphone for a tenth of a second. Picked over a gate in the devices' functions with that one test run without the variable, and over skipping the device there, which would leave WASAPI against a real device to the owner's own runs.
    - Desktop only, as the variable is. A page's sound is its browser's: every browser a test starts is muted (`notes/testing.md`).
    - A program that plays and has to be heard in a test has no way to be, with the variable: none is, and one that checks what it plays reads it from a run with no window (`--capture-audio`).
  - `tide_platform_hidden` (`platform/tests/hidden.mjs`, with `hidden.c`, no GPU) checks what's refused, by a game and by a host of its own, that a stop ends at once, and that nothing changes without the variable; `tide_platform_hidden_runs` (label `gpu`) that a run with no window draws the same picture with it and without, that a window asked to show doesn't, and which audio devices a hidden window asks for (below). `tide_tests_hidden` and `tide_tests_watched` check a program with no window, and `tide_cli_hidden` checks `tide run`. Whoever runs the tests may have the variable, so a test that starts a program says which it's for: set, or taken out of the environment.
  - **`hidden.c`'s audio devices are its own**: it defines the devices' four functions (`tide_audio_out_open` and `_close`, `tide_audio_in_open` and `_close`), which open nothing and, in its `audio` mode, print what they're asked. The platform layer is a static library, so a program that has all four isn't linked with `platform/desktop/audio.c`; a fifth function there that the platform calls has to be given here too, or the link fails on the four, defined twice. So the test knows what a window asked for, by the devices' own word and with nothing timed, and neither of its runs opens the machine's device. `audio` hands a hidden window a voice and, for two frames, the microphone's name: with the variable nothing is asked for, and without it the output opens with the window and closes with it, and the microphone opens at the first frame that names it and closes at the first that doesn't. In both, the mixer has the voice (the test's thread renders a block of it, as no device's does). With the gate taken out, the first of the two fails (tried).
- The stats are a drawer (agreed 2026-10-05: always open, they covered two thirds of a game at the size the docs embed one, and a game can't ask where they are; what's picked is Provisional in `docs/spec.md`, Settings). `tide/stats.h` (`engine/src/stats.c`, in the engine beside the GUI and the profiler, so its tests need no window) is the drawer, and `tide/host.h` drives it:
  - Closed, it's one line, with what's worth a glance: the frame rate, and the ping when another machine runs the match (`tide_stats_values.remote`: this machine's own is the loopback's). Open, the rest is listed above that line, which stays where it is, so a click in the same place closes it again. The list is cut from its end where a screen is too low for it, and a system's name is cut where a line is too wide, never what the system took. It shows outside a match too, with the lines that aren't a match's.
  - **The list reads as two columns, and nothing in it shifts but the digits** (2026-10-07; the owner found it hard to read, "things shift a lot", and `cpu` unclear as a total; the shape is Claude's pick, Provisional in `docs/spec.md`, Settings). Each line is a label on the left and its value on the right (`tide_stats_line.label` and `value`, which `tests/test_stats.c` checks by; `entities 2472`, where it was `2472 entities`), labels dimmer than values, in four groups with a little space between (`gap`): a frame's times, the match's, the machine's, and the systems. `cpu` is the whole of a frame's work, and `render` is indented under it (`indent`) as the part of it that's rendering; `gpu` stands beside them, as the two overlap. What belongs together is one line (the owner, the same day): the frame's draw calls are in the GPU line's label, `gpu (22 draw calls)`, and a line of their own, `draw calls`, only where the backend has no GPU timer; the input delay is in the ping's, `ping (delay 3 ticks)`, and a line of its own only in a remote match, whose ping is in the drawer's one line; up and down are one `network` line, `↑2.0  ↓0.5 KB/s`, whose arrows the drawer draws itself (`draw_arrow`, a shaft and a head of thick lines, as its chevron is: Tuffy has U+2191 and U+2193, and at 16 pixels they look like a 1); and the tick is gone (`tide_stats_values` has no `tick`), as it said nothing at a glance and changed every frame. A system keeps its row while it stays among the three slowest, and one that joins them takes the row of the one it replaces (`tide_stats_collect`), so the rows don't shuffle twice a second; the first three are slowest first. Open, the panel keeps the widest it has been (`tide_stats.held`), so its edge doesn't jump as a long system name comes and goes, and closing it, or `tide_stats_off`, lets that go; the screen still bounds it, and a label is cut where the values' column leaves it no room.
  - A click or a tap on it opens it and closes it (the left button or a finger that went down on it and is let go on it), and so does F8, beside the profiler's F7: the game reads the key too. `tide_run_drawer_input` asks right after `tide_platform_poll`, before anything reads the devices.
  - It starts closed, and `tide run --stats` starts it open (`tide_run_desc.stats_open`, which tide sets for `run` alone: `opts.stats_open` in `compiler/cli/main.c`), since whoever typed that wants to read it. A game's setting, `tide build --stats` and `STATS` are what players get: the one line.
  - Open or closed is the host's (`tide_run_drawer`), never a build's, so a hot reload keeps it: on desktop the host outlives the game's library, and on the web it goes with what a program leaves the next one (`saved.stats_open` in `platform/src/reload.c`).
  - **A press on it is the host's, as the pointer on a widget is the GUI's,** but by where the press began, not where the pointer is now: a button that goes down with the cursor on the drawer, and a finger that touches it, are the drawer's until they're let go, wherever they go meanwhile, and a press that began elsewhere stays the game's when it crosses the drawer (a brush that paints across the corner isn't cut). A mouse whose cursor is locked is on nothing. `tide_stats_hide` takes the drawer's presses out of a copy of the devices: the copy `tide_run_sample` samples the game's input from, after `tide_gui_hide`, and the copy the frame's GUI and views read (`tide_gui_begin` is given it while a press is on the drawer), so neither sees the press, from the frame it lands in. The drawer keeps a press once it's let go while the devices still say it was down (a button's `pressed`, `down` and `up` stay until a sample consumes them, and a finger's slot until then), or the next tick's sample would take it for a click; in a host that never consumes, it's the drawer's until the button goes down elsewhere. The GUI knows nothing of the drawer: a widget under it still shows the pointer on it, and games keep the corner free (the line's rect is about 84 by 40 logical pixels, and up to about 190 wide with a ping).
  - **Nothing is measured that isn't shown.** Closed, the frame rate is frames counted over made-up or real seconds the host has anyway, and the ping is the session's: no clock is read, ticks get no `tide_profile`, and the memory isn't asked for. Open, a frame's work is timed (`began`), the pool gets the profile (`tide_run_debug_views`), and the memory is read: the list's `cpu` line shows once a frame was timed. The numbers that are rates change once a second, and the first time after a quarter of one: the drawer shows from then (`tide_run_stats_known`), never a frame rate of 0.
  - Timings refresh every half second (2026-10-06, the owner asked for readable system times and GPU timing): the three slowest systems are ranked by their average measured run, with names and rows held between updates (above), rather than by the last tick. Their counters survive the F7 profiler clearing its own totals. The CPU total includes rendering; `render`, under `cpu`, shows preparing and submitting the draw list, and `gpu` shows GPU drawing with its render targets, without the drawer or display wait. Vulkan (desktop and Android) uses timestamps around the game's drawing where the device times; WebGPU sums render-pass timestamps when the optional timestamp-query feature is available (until 2026-11-05 desktop OpenGL used elapsed queries, and WebGL 2 and OpenGL ES 3 had none). Both read results asynchronously and skip samples when their small queues are full; a device without timestamps shows no GPU line. Closing or reloading discards old samples. Timers run only while the drawer is open. CPU and GPU overlap, so their times aren't added. `gpu_timing_web.mjs` covers delayed results, full queues and cleanup (`platform/tests/gpu_timing.c`, the GL mock, went with OpenGL); `tide_platform_gpu_time` checks real devices, on Vulkan and on WebGPU.
  - It's drawn into a list of the host's own (`tide_run_over`), over the frame (`tide_platform_draw_over`, as `tide_platform_draw_overlay` draws a host's text: neither counts in the frame's draw calls, nor moves its camera). So a run with no window has it in its pictures, and a script's click or `key f8` opens it as a player's would. Closed, it shows nothing this machine measured, so such a run still repeats byte for byte (a frame is a 60th of a second, so the line says 60); open, it shows this machine's clock, and pictures differ there.
  - Tests: `tests/test_stats.c` has the drawer with made-up numbers and devices, each frame in the host's order (closed and open, the key, a click, a tap, a tap shorter than a frame, a second finger, whose each press is, a game that samples nothing, small screens); `tide_platform_stats` (`platform/tests/stats.mjs` with `stats.tide`, label `gpu`) runs the standard host with no window and reads the drawer and what the game read off its pictures; `tide_platform_web_stats` (`platform/tests/web_stats.c`) does it in a page with the DOM's own events, and checks nothing is measured while it's closed, and that it's open as it was left when the setting goes and comes back.
  - Examples that ask for the stats keep their own things out of that corner by their own numbers: Duel (`examples/duel`, `StatsCorner` in `hud.tide`) has its Menu button in the top right corner on every layout, its touch ring above the line, and its row of keys as far left as the line needs.

- **A game's own network** (2026-10-11, `tide/network.h`, `notes/own-network.md`): the host asks the game for the network its C registered (`tide_host_game.network`) and serves `Session.Open` and `Session.Join` from it before the `--players` network and the rooms; a match on one has its address, failure, callbacks and host migration from `tide_network_match_*`, and `platform/src/reload.c` starts the game over at a reload while one is on. `Session.room` is up to 63 bytes there (`tide_local.tide_room` is 64).

## Language

- `Debug.Log(text)` and `Debug.Assert(condition[, text])` (`tide/debug.h`) are output for whoever runs the game, to stderr: they change nothing in the match, so they go anywhere, and codegen passes Assert the Tide source line and position for its message, after which a failed one ends the program. The stats (`tide run --stats`, or the `stats` setting) list the three systems that took longest in the last tick: while their drawer is open, the host gives the pool a `tide_profile` (`tide_platform_jobs_profile`, each frame, before or after the pool is made), which ticks fill with each system's name and time, since the host and a reloaded game's library share data, not statics.
- Debug views are the standard host's panels over a running game, for whoever makes it. The profiler is the first: where a frame's time goes, and a tick's.
  - They're on with the game's `debugViews` setting (`tide_game.debug_views`, which the host reads every frame, so a reload changes it), with `--debug-views` on the game's command line (on the web, `debug-views` in the page's address, which `tide.js` makes the argument), and with `tide run --debug-views` or `tide build --debug-views`, which set `tide_run_desc.debug_views`. F7 then shows the profiler, and hides it again (`tide_run_debug_views` in `tide/host.h`, from the key as the last poll left it); the game sees the key too.
  - Nothing is measured while nothing shows it: no clock is read. What's measured is said by the code that does the work, into a `tide_profile` (`tide/profile.h`) the host hands over as data, since the host and a reloaded game's library share data, not statics. A tick says its systems' times (`tide_run_systems`) and its own (generated `tide_world_tick_on`: its systems, then its changes, events and tasks) through `tide_jobs.profile`: the pool's (`tide_platform_jobs_profile`), or where there's no pool (one core, a page without threads), the host's own `tide_jobs` of one thread (`tide_run_alone`). A frame says its views' times (generated `tide_frame`) through `tide_gui.profile`. Each time is the last one and a total since the host cleared the profile, under the system's or view's name in Tide, copied. A system's is from its first task's start to its last task's end, so systems on several threads add up to more than the tick took.
  - The panel is `tide/profiler.h` (`engine/src/profiler.c`, in the engine beside the GUI, so its tests need no window). The host marks its frame's parts (input, the session's update, the views, drawing), and twice a second the profiler takes stock: averages a frame and a tick, the six slowest views and the ten slowest systems by name, as rows it adds to the frame's draw list after the GUI's, in the top left corner. What the session's update took beside its ticks is one row (Netcode): the session times none of it, and only counts the predicted ticks it ran again (`tide_client_status.again_ticks`). `tests/test_profile.c` checks it with made-up times, never measured ones, and `tide_platform_web_debug_views` (`platform/tests/web_debug_views.c`) runs the host's own loop in a page and presses F7: on by the command line, on by the setting, and nothing without either.
  - The stats are apart, and read the same profile: their line shows whenever they're asked for, and the profile is filled while their drawer is open or the profiler shows.

## Confirmed presentation interval ABI (2026-10-11)

Generated `tide_frame` and standard/custom-host callback signatures now take verified_previous and verified_alpha after verified. The standard host forwards the separate session interval and marks the frame presented, which stamps the next input's confirmed viewTime when maxRewind is enabled. Existing prediction correction snapshot bookkeeping remains independent. Manual single-world callers pass NULL/1 for the additional interval. Repository hosts/tests were migrated together; saved benchmark results were left unchanged. Full native/web coverage exercises the ABI, hidden-run safeguards and existing capture/browser hosts.

## Player.log and crash folders (2026-11-05)

The owner asked, from a shipping angle, how a player's crash or problem gets investigated; nothing was kept until then (stderr only, lost for a GUI-subsystem build). Approved: a log file and crash capture. Names and limits are Claude's picks, Provisional in `docs/spec.md` (Debug.Log); Unity's names where no Tide convention applied.

- **`tide_platform_log_begin(app_id, directory)`** (`tide/platform.h`, `platform/src/log.c`): the standard host calls it from `tide_run_bind_io` after `tide_platform_name_game`, except in a run with no window (`tide_run_headless`: tests' output is theirs and must not land in a developer's AppData) and inside another program (`tide_run_embedded`). Once a program; reloads call it again and nothing happens. The folder is `tide_platform_data_folder` (`files.h`, `io.c`: the persistent save folder by app ID, or `--data-dir`, made), the same `Application.persistentDataPath` the game sees. TIDE_HIDDEN doesn't turn it off: a hidden run with a window is refused anyway, and the test needs the hidden runs' dialog suppression.
- **The log**: `Player.log`, the last run's renamed to `Player-prev.log` first. stderr's descriptor becomes a pipe's writing end, and a thread copies what it reads to the original stderr and the file, so everything written there arrives (Debug.Log, every `fprintf(stderr)` of engine and platform, a game's C), not only what goes through one function. A first line names `TIDE_VERSION` (a compile definition of `log.c` alone, `platform/CMakeLists.txt`), the app ID, the system and the UTC start. Stops at 100 MB with a line saying so. On Windows a program with no console (distribution's GUI subsystem) gets `NUL` as stderr first, and `SetStdHandle` points at the pipe; the file is opened `FILE_APPEND_DATA` with every share mode, so a player can open it while the game runs and the crash handler's writes don't overwrite the thread's. At exit (`atexit`) stderr goes back, the thread reads to the pipe's end and is joined. On Android stderr is already the activity's pipe to logcat (`log_output`): the thread forwards to it and closes its copy at the end, so `end_output`'s join still finishes.
- **A crash** (desktop only: Android has tombstones, `CRASHES` is undefined there) writes `Crashes/Crash_<UTC yyyy-mm-dd_hhmmss>[_n]` (a number where a second has two), with `crash.txt` (what, then for an abort `said before it:` and the last line on stderr, then `memory:` and the memory's figures, then the stack as `module+offset`: notes/memory-safety.md, Running out of memory), a copy of the log, and on Windows `crash.dmp` (`MiniDumpWriteDump` from `dbghelp.dll`, loaded at the start; unloaded modules, indirectly referenced memory, thread info, and since 2026-11-06 the memory regions without their contents; ~110 KB, ~190 KB with the regions in an ASan test program). The ten newest folders are kept, pruned at start. The log gets the crash's line and where the folder is, and so does the original stderr. The handler allocates nothing and formats its own text (`text`, `put_*`). It first hands stderr back so the thread reaches the pipe's end, and waits for it up to two seconds before writing (so the abort message precedes the crash's line), bounded because a crash must never hang. Windows: `SetUnhandledExceptionFilter` (dump first, then the stack by `RtlLookupFunctionEntry`/`RtlVirtualUnwind` from the exception's context, x64 and ARM64), plus a `SIGABRT` handler that captures a context and goes through the same path, since `abort()` is no exception. It returns `EXCEPTION_CONTINUE_SEARCH`, so WER and the exit code are as before. The dump is written by a thread of its own, waited for 10 s at the most (`DUMP_MOST_MS`, 2026-11-06): `MiniDumpWriteDump` suspends the other threads, and from the aborting thread on MinGW it sometimes never returned (CI's `tide_platform_log` timed out on the abort case in 3 of 16 `dev` runs, its folder made and no `crash.txt`); past the wait the report goes on, the dump perhaps cut short. POSIX: `sigaction` for SEGV/BUS/ILL/FPE/ABRT/TRAP with `SA_ONSTACK` on a 64 KB alternate stack (the main thread's only), `backtrace`/`backtrace_symbols_fd` (called once at the start so its first use doesn't load in a signal), then the default action is restored and the signal raised again (core files and macOS's crash reporter as before). A second crashing thread waits forever while the first writes.
- **Tests**: `tide_platform_log` (`platform/tests/log.c` + `log.mjs`, no window or GPU, desktop): stderr still reaches the caller, the header, the rotation, a null write and an `abort()` each leave a folder with `crash.txt`, a stack, the log copy and on Windows an `MDMP` dump. AddressSanitizer catches a crash before the handler and ends the program itself, so in the `sanitize` build the null-write case is skipped (the program prints `sanitized`); `debug` runs it. Verified on Windows (debug and sanitize) and, built by hand with WSL's clang 18 and a stub `tide_platform_data_folder`, on Linux (log, rotation, SEGV and ABRT folders and backtraces); macOS and Linux CI run the test.
- **tide-crash** (2026-11-05, the owner: a program of its own, "if their game is big it might take too long to open the handler"; "our own UI ... no fancy stuff"; no Send button until the services have one). `platform/crash/`: `crash.c` (arguments, a stored zip with CRC-32 and the central directory patched sizes, `system.txt`, revealing the zip) and one window a system: `ui_win32.c` (GDI, flat buttons, DPI from LOGPIXELSY, Enter/Escape; `UNICODE` for the IDC_/IDI_ resources; `WinMain`, which MSVC and MinGW links both start a Windows-subsystem program at, with the command line read wide), `ui_x11.c` (Xlib, core fonts with `fixed` last; -1 with no display), `ui_mac.c` (an `NSAlert` through `objc_msgSend`, the one window that isn't drawn by hand: never built or run locally, only CI compiles it). `tide-crash <folder> <title>` asks; `tide-crash --zip <folder>`, and any run under TIDE_HIDDEN, zips with no window and prints the zip's path, which is how `log.mjs` checks the whole chain (the crash starts it from beside the program, it zips both crashes' folders, `crash.txt` byte for byte, `system.txt`). `log.c` finds it at the start (`find_reporter`: `GetModuleFileNameW`, `/proc/self/exe`, `_NSGetExecutablePath`) and starts it once the folder is written: `CreateProcessW`, or `fork`/`execv` in the signal. Pruning removes a crash's zip and `system.txt` with its folder. CMake builds it with `tide_platform` (a dependency, so repository games in `bin/` have it beside them) and installs it into `TIDE_PACKAGE_LIBS` (`lib/native`; on Windows the MinGW build's, as with the platform library); `tide build` copies it beside a desktop game unless `--server` (`place_crash_reporter`, `sys_make_executable`), `tide run` doesn't. `cache_test.mjs` checks it's beside a native build, runnable; only CI's package jobs run that, as this machine has no package layout. The window itself was not shown by an agent (no screen takeover): the owner runs `build/debug/bin/tide-crash.exe <a crash folder> "Game"` to see it. The owner ran it on Windows the same day: "it seems to work fine".
- **The GPU in the log**: `tide_platform_log_note` writes a line to the log alone, not stderr, so no test's output changes; `gpu_vk.c` notes the device, Vulkan version, driver, vendor and device IDs once picked. The web notes nothing.
- **The crash it didn't record** (2026-11-05): the owner's Mount & Rifle crash at 15:20 local (WER: `game.exe`,
  `loaded-1.dll`, 0xc0000005 at +0x69733e) ran a host and library built by nightly.67, pinned then; `log.c` came in
  nightly.69 (the tag of the commit that added it), and nightlies 67 and 68 have no `tide_platform_log_begin`. The
  dump loads no `dbghelp.dll`, which `prepare_crashes` would have. The `dev.tide.game` Player.log files beside it
  (16:06 and 17:40 local) are later runs': a log with only its first line is an ordinary run that wrote nothing to
  stderr (a reload's lines go to stdout). Nothing in the reporter missed it: the filter is the process's, and a crash
  inside a loaded library reaches it like any other; it also stays installed through Vulkan's instance and devices
  made on both of this machine's GPUs (NVIDIA and AMD, checked with a scratch program). The crash itself was the
  GPU culling's (drawing.md, A culled set's join past its top level), symbolized from WER's own dump in
  `%LOCALAPPDATA%\CrashDumps`.
- **Gaps**: worker threads have no alternate stack, so a stack overflow off the main thread on POSIX dies without a folder; `__fastfail` and `/GS` failures on Windows bypass the filter; the web keeps nothing (the console has it). The owner's next steps (2026-11-05): keeping symbols and names so a shipped build's reports can be read (distribution strips them, `notes/cli-and-packages.md`), a build ID in the header, and a replay/reporting service that needs the exact build: open.

## Native world-transfer diagnostics (2026-11-06)

The open stats drawer now shows remote clients' cumulative resyncs, repairs and world data in MB. Resyncs count full-world replacement after initial join; repairs count accepted authoritative projected repairs. World data comes from the existing world_bytes counter and includes deltas and page hashes, so comparing captures separates state-transfer traffic from the total network rate. The same drawer works on native and web; no platform callback override is needed. Hosts and runtime rebuild together for the stats value layout. The 19-line capacity preserves slow-system rows when space allows; small screens retain normal truncation.

Validation: Windows ASan stats 14/14 and visibility 9/9 pass, including a cumulative world count above 4 GiB and remote-only rows. Web stats validation and the host build are recorded by the integrating task. No simulation data, wire format or tick behavior changes in this diagnostic presentation.
