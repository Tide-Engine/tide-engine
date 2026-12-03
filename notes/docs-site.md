# The docs site

## The dark theme is the hosting console's near-black (2026-12-03)

The console (`Tide-Engine/tide-services`, `hosting/src/app.css`) took a neutral
near-black dark palette that day, the owner's pick of two shown. Asked whether
the website follows, the owner: "yes docs should share theme". So the dark
tokens in `docs/src/app.css` are the console's, under the site's names:

| Site token | Was | Is | Console token |
|---|---|---|---|
| `--bg` | `#1b1b1f` | `#0f1013` | `--bg` |
| `--bg-alt`, `--code-bg` | `#161618` | `#0a0b0d` | `--bg-alt` (its code's background too) |
| `--bg-elv`, `--bg-soft` | `#202127` | `#17181d` | `--panel` |
| `--text-1` | `#e6e6e1` | `#f0f0ec` | `--text` |
| `--text-2`, `--info` | `#a3a3ad` | `#9a9ba6` | `--muted` |
| `--text-3` | `#6e6e78` | `#686973` | none: the same step under `--text-2` |
| `--divider` | `#2e2e32` | `#25262d` | `--line` |
| `--border` | `#3c3f44` | `#34363f` | `--border` |

The amber, teal, rose and yellow, the soft fills and the light theme are
unchanged (the console's light palette was already the site's). Written out
where no stylesheet reaches: the playground editor's dark background
(`playground/editor.ts`), the dark `theme-color` (`routes/+layout.svelte`) and
the admin sign-in page (`admin.js`). A change to either palette is made in
both repositories.

**The games follow** (the owner, the same day: "let's change those too").
What the examples, the playground's demo, the samples (`examples/sumo`,
`towers`, `network`) and Earth draw is written out in each (see Examples
below), so it was changed in each, 155 files with their C# copies and expected
outputs in `compiler/csharp/tests/examples` and the Unity sample's camera:

| | Was | Is |
|---|---|---|
| Behind everything (the code background) | `Color(0.086, 0.086, 0.094)` | `Color(0.039, 0.043, 0.051)` |
| Lines (`--border`) | `Color(0.24, 0.25, 0.27)` | `Color(0.2, 0.21, 0.25)` |
| Quiet text (`--text-2`) | `Color(0.64, 0.64, 0.68)` | `Color(0.6, 0.61, 0.65)` |

The frames' own backgrounds (`.example-viewport`, a sample card's picture, the
playgrounds' and Earth's frames, `docs/static/playground/runtime.html`,
`examples/earth/page.html`) are `#0a0b0d` with them, so a game still comes up
over its own background. `gui-theme`'s dark theme, which is the site's look as
a `GUITheme`, took the rest of the new tokens (text, panel, control, and a
step under and over for pressed and a hot field). Left as they were: the
amber, teal and rose; grounds and other scene colors
(`Color(0.13, 0.13, 0.15)`); the rocket's gray part (`art/make_rocket.mjs`,
which writes `rocket.glb`); the GUI's own default look in the runtime; the
gallery's pictures in `docs/static`, taken on the old background.

Validation, by the owner's word ("no need to trigger all tests for a const
value change"): the replacement was checked by search (none of the three old
values is left in an example, a sample or their C# copies) and

`npm run build` in `docs/` passed. No example or sample was built or run
here: the suites are Actions'. The home page, a guide page and the packages
page were looked at in the dark theme at 1440 and 390 wide, before the games
changed.

Correction, the same day: that push's Build run failed `tide_graph_editor` on
every native platform, and nothing else. `tools/tide-graph/test/rebuild.test.mjs`
makes `shaders` and `events` through the editor by typing their values, the
colors among them, and compares the result with the examples' sources, so it
names the colors too (typed values and two patterns, which a search for the
plain triples missed). It types the new ones now and passes here (3 tests).
An example's colors are written a third time there.

## Language spec excluded from the docs site (2026-11-29)

The language spec stays at `docs/spec.md` for engine development. The site
excludes it from page discovery, and Vite denies direct access to the raw
source in development. The sidebar, user guides and README no longer link
to it. Search, the sitemap and Markdown exports derive from the public pages.
The offline bundle covers all public pages, and the former bundle that
included the spec has been retired.

On Node 24.22.1, the production build and both HTTP export tests passed.
The tests cover the retired URLs, the index and offline bundle links, and
the absence of the spec from production search and the sitemap.

## Public demos in the gallery, and the trial samples removed (2026-11-29)

The owner: "Lets make some of our prototypes demos and maybe clear some of the
older demos that aren't very polished ... Underfoot, Inside Out, FOLDLINE,
GRAVEWAKE, Two Forks all public demos ... the Tower Defense, Sumo Rung, etc can
go, i dont have all of them in mind but some are really low effort." Which
samples went past the two named, how a prototype becomes public, and the
page's layout are Claude's picks.

- **Removed:** the nine one-file games of the 2026-10-06 docs trial
  (`examples/samples/`: pong, snake, tanks, bomberman, connect-four, asteroids,
  sumo, tower-defense, marbles), with their cards and thumbnails. They were one
  batch, made the same day from one-line prompts, and none stood beside the
  games that stay. `sample_games` builds Tag and Two Forks. Their sources are
  in git's history (last at `a40fdbffa`). The engine's own gallery is five
  games: Sand, Duel, Towers, Sumo arena, Tag.
- **A prototype is a public demo by its catalog card:** `"public": true` in
  the prototypes' `catalog/catalog.json`, with `summary` (the sentence its
  gallery card says, in place of the longer `description` the admin catalog
  shows) and optionally `source` (an https address of its code; only Two Forks
  has one, as the others' sources are in the private repository, which this
  change leaves there: publishing them is the owner's decision).
  `docs/prototypes.js` validates the three (`public` a boolean, `source` https
  and only on a public card) and has `publicPrototypes()`. The engine still
  names no prototype: the five are in the gallery because the staged catalog
  says so.
- **The Samples page** (`docs/guide/samples.md`) has `<div
  data-tide-demos></div>`, which `demos()` in `docs/src/lib/server/content.ts`
  replaces at build time with a "Games" section: a line of prose and a
  `sample-grid` of the public cards in the catalog's order, each the gallery's
  own card (`data-sample="<id>"`, `/prototypes/<id>/?stats`, the thumbnail
  beside the game, `kind · players`, the summary, and Source when the card has
  one). It runs for the page and for its Markdown export alike. Without a
  staged catalog, or with no public card, the section isn't there. After it,
  "Samples with source" has the engine's five. The page's first paragraphs now
  say how to play together by the menu's words (Host a room, the invite link,
  Join a room).
- **Search, exports and the sitemap:** a public card's name and summary are on
  the Samples page, so they're in `/search.json`, `llms-full.txt` and the
  page's Markdown export. The sitemap still lists no game's address, and
  `admin.js` still sends `noindex` for a game's own page, as for every sample:
  search engines should land on the gallery. A card without `public` stays out
  of all of it, as before.
- **Search finds a game by its card:** `render` in
  `docs/src/lib/server/markdown.ts` adds each card of a `sample-grid` block to
  its section's text as "name: kind. description". The index was made of
  Markdown's inline text alone, so no gallery game had ever been found by
  search, the engine's five included.
- **The build's link check** lets `/prototypes/<id>/` pass as it does
  `/samples/<id>/` (`docs/vite.config.ts`): nothing serves `static/` while
  pages prerender.
- **The admin catalog** labels a public card "In the gallery".
- **Addresses didn't move:** a public demo is still at `/prototypes/<id>/`,
  so links already shared keep working, and the one-address rule (retired
  aliases refused) is as it was.
- **Tests:** `admin.test.mjs` covers the new fields and `publicPrototypes`;
  `admin-http.test.mjs`, with a staged catalog, expects the gallery to show
  exactly the public cards in order with their thumbnails and source links,
  search to find them, and every other card to stay out of the gallery, search
  and sitemap (with stand-in cards the site was built without them, and none
  may appear); `exports.test.mjs` counts the gallery's cards and source links
  from the staged catalog instead of fourteen. `examples.mjs` needed no
  change: it opens every `a.sample-card[data-sample]` and waits for it to
  draw, which now includes the public demos.
- **Validation** (Windows, Node 24.22.1, with the prototypes' catalog staged):
  `npm run check` with no errors or warnings, the production build, and
  `test:grammar` 430, `test:access` 8, `test:releases` 11, `test:analytics`
  26, `test:exports` 2, `test:seo` 3, `test:access-http` 1 and
  `test:admin-http` 1 pass; `tests/examples.mjs` for the gallery (the five
  demos, Sand, Duel, Towers, Sumo arena, Tag and Earth) draws each on software
  WebGPU. The site also builds, and `test:exports` and `test:admin-http` pass,
  with no staged catalog, where the page has no Games section. The page was
  looked at in muted headless Chrome at 1440 and 390 pixels wide. This
  engine push went out before the prototypes' (which the Docs job builds at
  their `dev`), so the push that carries this paragraph is the one whose
  deploy has the five cards.
- **The demos' menus and phones** are the Rooms package's and each game's:
  `notes/rooms-package.md` (One standard menu) and the prototypes' notes.
  Two Forks, the one whose code is here, keeps its HUD in `Screen.safeArea`
  (2026-11-29, later): the board's top and bottom margins add the insets
  (`Look` in `show.tide`), the touch pad sits in the safe area's bottom right
  and the `?` in its bottom left, a round control that takes no focus
  (`GUI.Control(rect, false, true)`, `ui.tide`). Looked at in captures at
  390 by 844 with `--insets 0 44 0 34` and 844 by 390 with
  `--insets 48 0 48 21`; `two_forks_tests` pass native and web.

## Discord navigation (2026-11-25)

The shared site header links to the Tide Discord invite in both desktop
navigation and the mobile menu. The production docs build passed on Node
24.22.1 with the expected unstaged-example 404s. The prerendered home and
guide pages both contain the invite URL.

## Graph playground (2026-11-24)

The owner asked for visual scripting on the docs as a playground. `/guide/graph-playground` (Get started, after
Playground; linked from Visual scripting and the text playground) edits and plays a game made with graphs only.

- **The game**: `docs/playground/stars.tidegraph`, "Star catch" (a basket the pointer or A/D moves, stars that fall
  faster with each catch, a score). Written as Tide, made a graph with `tidec --to-graph`; only the graph is kept.
  `tide_playground_stars` (docs/playground/CMakeLists.txt) builds it natively with tide_add_game like the text
  demo, and staging copies it as `generated/stars.wasm`; `runtime.html?demo=stars` starts with it (any other value,
  or none, is the text demo).
- **The editor** is tools/tide-graph's page, its own files: `GraphPlayground.svelte` imports `files.json`, the
  scripts and style.css as `?raw` (lazily, their own chunks), and makes a `srcdoc` frame of them plus a few lines of
  the frame's side of the host (postMessage to and from this origin; pane sizes for the frame's size, since the page's
  are a window's; on phones, under 640 px, CSS that stacks the outline, canvas and inspector). The site's colours go
  as the editor's `theme` message (as JetBrains sends), again when the site's theme changes. Nothing in
  tools/tide-graph changed.
- **The host**, `docs/playground/graph-host.mjs` (`GraphHost`, shared with its Node test): the document in memory and
  as the visitor's draft in localStorage (`tide-graph-playground-draft`, removed when it's the starter again), the
  schema from `compiler/src/graph_schema.json` (tidels's replaces it if it differs), page requests `tide/*` to tidels,
  `host/clipboardRead` and `clipboardWrite` to the browser's clipboard, published diagnostics to the page, a server
  that stops as `{type: 'server', available: false}`. On load the host reveals system `Fall`.
- **tidels**: the same `tidels_browser` worker; `open` takes a `uri`, and the graph's is `file:///game.tidegraph`, so
  analysis lowers it by its extension (`LanguageServer(module, files, uri)`, `diagnosticsOf(replies, uri)`).
  tidels.c needed nothing: server.c routes `tide/graph*` and the document-less graphSchema/graphLayout itself.
- **Play**: the compiler worker takes `name` (`BrowserCompiler.compile(source, progress, name)`), `game.tidegraph`
  here, so tidec reads the graph as it reads any file and says a node's errors as `game.tidegraph:@id:`. Builds,
  Auto reload, Restart, Reset graph, Expand, the divider (35-80%, its own localStorage key) and errors leaving the last
  good game running are the text playground's. A draft from an earlier visit is built once the preview is up.
- **Show as Tide**: the editor's `showTide` opens a dialog with the Tide; **Open in the text playground** hands it
  over in sessionStorage (`tide-playground-from-graph`), and the text playground starts with it and builds it.
  Both playgrounds have a Text/Graph switch (`PlaygroundModes.svelte`). Markdown exports drop the page's marker.

- **Layout**: graph | divider | preview (graph 35-80%, default 70%), the preview as tall as the graph; stacked
  under 1050 px. The frame's host CSS also names the editor's grid rows (`grid-row` 1-5): tools/tide-graph's
  `.tg-root` rows are positional, and its banner, hidden with `display: none`, leaves the grid, so the panes move
  up a row (the main pane in an `auto` row, the Tide panel in `1fr`, the last row empty). That is the editor's own
  bug in every host; the fix belongs in tools/tide-graph/style.css (the same rule), not made here. Under 640 px the
  Tide panel starts hidden (its toolbar button shows it). The first view is `Fall`'s start at zoom 0.75 (a host
  message the frame's glue handles), not the editor's whole-graph frame, which is unreadable for a long system.

Validation (Windows, Node 24.22.1, web-debug `docs_playground` with `-DTIDE_DOC_PLAYGROUND=ON`; stars.tidegraph
compiles natively from the graph): `npm run check` 0 errors/warnings; `npm run build` passes (no 404s in this
checkout's build log); `test:exports` 2/2 and `test:seo` 3/3. `test:playground` 17/17: the two new compile tests (a
graph through the browser pipeline; `game.tidegraph:@<id>: error` for a renamed method node) and
`graph-playground.test.mjs`, six tests of GraphHost with the staged tidels on the starter (load, no diagnostics,
graphText with spans, the Spawn call's span and type, the schema; a broken node's diagnostic on its `data.node` and
its clearing; graphMembers of `star` (type Star, position, speed), hover and completion; graphLayout of Fall; the
draft kept, reopened and removed by Reset; Show as Tide and an unknown request). `TIDE_EXAMPLES=playground,graph-playground
node tests/examples.mjs` (headless muted Chrome, SwiftShader WebGPU) passes: the text playground's run as before,
and the graph playground's: Fall's nodes all drawn with wires (no NaN paths), outline and theme, "Checked by
tidels" with the Tide panel, the starter drawing in the preview (`demo=stars`, stats once), an edit through the
editor (FALL 200) built and live and kept as the draft, a broken node marked by tidels and named by the build while
the last game draws, undo recovering, Reset, the phone layout (no page overflow, the editor's panes stacked), and
Show as Tide opening its Tide in the text playground, which builds and runs it. Screenshots were inspected: desktop
dark and light, phone, the Show as Tide dialog. Not run: other browsers, real phones, Linux/macOS (CI's Docs job runs
`test:examples`, which now includes the graph playground and its Node tests).

## Shader progress for embedded examples (2026-11-07)

While `Tide.start()` waits for required pipelines, `examples.ts` subscribes to
the frame's `Tide.onProgress` and shows “Compiling shaders X / Y” in the parent
status. Two-player examples identify the player. A `start` event returns to
“Starting example”; the usual successful reveal clears the status. Existing
callbacks are forwarded and restored when startup settles, and aborted examples
cannot overwrite their replacement's status. Stop remains available during
compilation; the game frame loop continues asynchronously (web.md). Node runtime
tests exercise the production embed handler without needing staged game pages.
All 12 runtime tests, the docs type check and production build pass on Node
24.22.1. No staged-game browser run or new GPU timing measurement is claimed.

## Camera smoke waits for rendered updates (2026-11-06)

Docs run 42263895626 failed only the material example's exact Reset-image
comparison. The camera helper's `afterFrames` actually waited for 20 GPU draw
calls; Render3D issues many calls per frame, so this did not establish even two
rendered updates. Reset is handled by Overlay after Present: one update can
still draw the camera state from before the button was handled.

The test now counts completed animation callbacks that issued actual GPU draws,
wrapping the game's existing requestAnimationFrame callback and preserving its
receiver. Empty callbacks and callbacks that only prepare resources do not count.
Each camera action waits for two such updates. This is neither 20 real frames
nor an independent animation timer; scene equality, scene-change witnesses,
input coordinates, shader/error checks and existing deadlines remain unchanged.
No renderer, game, runtime or production website behavior changed.

Validation uses the exact failed workflow's docs-site artifact, Node 24.22.1,
and muted headless Chrome with software WebGPU. The focused materials run and
combined render3d/materials/effects run pass all source, camera, exact Reset,
material and collapsed-control assertions. A 30x CPU-throttled materials probe
also passes: the new gate advances at least two completed drawing callbacks.
The corresponding old-gate probe records waits of only one callback (33-42 draw
calls), demonstrating the counter defect. Its Reset happened to pass locally;
the exact hosted timing failure was not reproduced. Correct initial/reset
captures share the failing CI run's final-image hash, while its earlier initial
hash differed. Captures and diagnostic logs are under build/ci-docs-camera-final
and build/ci-docs-materials-*; the production docs build passes. Hosted
confirmation remains the integrating task's normal dev workflow.

## The examples' test runs on Windows (2026-11-05)

With WebGL gone, the docs' examples draw with WebGPU, and GitHub's Linux runners draw it without the page ever
showing it (Chrome's software WebGPU; notes/testing.md, GL backends removed), so `npm run test:examples` failed
there: the render3d examples compare what they show, and Chrome's GPU process also lost its device after a few
examples. `.github/workflows/docs.yml` now has three jobs: Build (Linux: the examples, the site and its other
tests, uploading `docs/build`, `docs/static` and `docs/prototypes.json` as the `docs-site` artifact), Examples
(windows-2025, whose Chrome draws WebGPU through WARP: `npm ci`, the artifact, `npm run test:examples`) and Deploy
(dev only, after both: the artifact into `docs/`, `flyctl deploy`). The site deploys only once every example drew.

## Playground editor: Monaco, Tide colors and the browser language server (2026-11-04)

The owner asked for Tide colors and completion in the playground, and for a wider
code area ("the code editing part is very small horizontally"), keeping it in the docs.
The textarea is now Monaco 0.57 (`src/lib/components/playground/editor.ts`, imported
only after mount). It loads only the editor feature modules it uses
(`monaco-editor/features/*/register`, plus the suggest widget's controller, which
`features/suggest` doesn't bring), not Monaco's other languages. Colors come from
`tools/tide-syntax`'s grammar through Shiki (`@shikijs/monaco`), as in the docs' code
blocks, with the github light/dark themes on the site's code background. The site's
theme toggle switches the editor's theme.

The language server is the real tidels: `tidels_browser` (docs/playground/CMakeLists.txt)
builds `compiler/lsp/*.c` without its stdio `main.c`, plus `docs/playground/tidels.c`,
as a WASI reactor (`-mexec-model=reactor`). Its exports take one JSON-RPC message
(`tidels_input`/`tidels_handle`) and return what the server sent, NUL-separated
(`tidels_output`/`_len`). It runs without `defer`, so each change is analysed at once;
the page sends the whole text after a 200 ms pause, and before any request so
positions match. The compiler sources are now the static library
`tide_browser_compiler`, shared by `tidec_browser` and `tidels_browser`, with
unchanged flags. `language.mjs` (the client, shared by its worker and the Node test)
and `language-worker.mjs` run it off the page's thread. The editor wires completion,
hover, signature help, diagnostics (markers and a clickable problem list), document
highlights, definition within the file, rename, formatting and folding. Definitions
in engine headers are dropped, as the page has no tab for them. A server trap stops
the language features; editing and compiling continue.

Staging adds `tidels.bin` (1.17 MiB compressed) and `headers.bin` (0.39 MiB, the
`include/tide/` headers that hovers and built-ins read), checked for imports like
tidec. The editor downloads only these on load, while the compiler's 25 MiB still
waits for the first build. `assets.mjs` holds the manifest/hash/gunzip loading both
workers share.

Layout: the playground's docs column has no maximum width, and a draggable,
keyboard-adjustable divider sets the code's share (30-78%, default 60%, kept in
localStorage). **Expand** fills the window below the header; Esc or Exit returns.
Phones keep the stacked layout. `section.playground` carries `tideEditor` (value,
setValue, focus, hasFocus) for the browser smoke. The layout's `.content.playground`
div shares the class, so tests select the section.

Validation: the web-release `docs_playground` build, `svelte-check` (zero errors and
warnings) and the production build pass. All playground Node tests pass, including
two new ones against the staged `tidels.bin`: hover on a component field and an
engine built-in, member completion, error diagnostics and their clearing, rename
and formatting. `TIDE_EXAMPLES=playground node tests/examples.mjs` (WebGL) passes
with new checks for grammar coloring, editor markers and the problem list during
a syntax error and their clearing after Reset. Screenshots checked by eye: dark,
light, Expand, the member suggestion list and phone. Other browsers, the WebGPU
smoke and real phones are not exercised.

## Browser host and native build code (2026-11-03)

Merging the new build-code feature exposed native process headers (`spawn.h`,
signals/wait) in the browser compiler's source glob. The playground cannot run
native executables. Its target now substitutes a host implementation of
`build_code_run` for the native runner: programs without build roots continue
through the same compiler, while a root gets a source diagnostic explaining the
browser limit and pointing to `tide build` or `tide run --web`. No native build
runner or language/checker behavior changes. This follows the existing host
boundary that refuses native URL-fetch processes; it adds no browser execution
service. The playground and Build code pages describe the installed-tool path.

The actual merged Clang 23/WASI compiler, demo and staging import checks pass.
All seven playground integration tests pass, including build-code refusal with
its source location and actionable note, real texture packs and the existing
compiler/reload/error-recovery checks. Six focused Windows ASan CLI CTests pass
after the merge, including all eight overlap scenarios. The production docs
build passes. Linux/macOS and final package/release validation remain CI gates.

## Browser compiler asset-cache integration (2026-11-03)

The persistent importer cache exposed two missing pieces in the browser target:
its direct compiler-source build lacked the vendor fingerprint that native
`tidec_core` receives through a source property, and WASI requires explicit
`getpid` emulation. The compiler CMake directory now exports that same computed
fingerprint for `tidec_browser`; its build defines `_WASI_EMULATED_GETPID` and
links `wasi-emulated-getpid`. The placeholder process ID and per-process serial
serve temporary cache filenames inside each compilation's private virtual
filesystem. Browser builds still start with a fresh filesystem; this does not
add persistent browser storage or change native cache behavior.

Validation: the actual Clang 23/WASI `docs_playground` build and staging import
checks pass. All six `test:playground` integration tests pass, including a new
real PNG import compiled twice in separate virtual filesystems with identical
nonempty packs, alongside reload exports, syntax recovery, layout changes,
missing assets and unsupported-import rejection. The next normal push run
validates the Linux Docs build and deployment.

## Geometry capture guidance (2026-11-03)

Debug views documents `geometry.rows`, asset/view attribution, stored versus
submitted counts, LOD, repeated passes, coverage/identity limitations and bounded
loss. Its Python example ranks meshes by submitted triangles per measured frame.
No route, browser or export pipeline change. Node 24.22.1 production build
passes, including the usual allowed unstaged playable-page 404 diagnostics.


## GPU pass capture guidance (2026-11-03)

Debug views now documents the additive gpu_passes report object, target/order/
size and shader membership, completed-sample work counts, percentile ranking,
coverage/storage limits and platform availability. The AI guide, compact context
and starter AGENTS.md point agents to that breakdown during GPU optimization.
Mixed passes have no fabricated per-shader/view attribution; CPU recording and
frame GPU total keep their meanings. Runtime tests are in standard-host.md and
rendering.md. The Node 24.22.1 production docs build passes with the usual
allowed unstaged playable-page 404 diagnostics. No browser UI or route changes.


## Profile captures and agent guidance (2026-11-02)

The CLI and Debug views pages document native desktop JSON captures independent
of panels, bounded runs, warmup, per-player reports, actual CPU work and source-
attributed draw diagnostics. Debug views distinguishes draw recording from GPU
submission and frustum-only timing, and explains a controlled scoped-culling
comparison without treating low rejection as proof of redundant work. The AI
guide, compact overview, starter AGENTS.md and portable skill link that workflow.
The Debug views reference describes schema/version checks, build metadata,
source declarations versus helper attribution, aggregate worker categories,
CPU phase/source-row denominators, asynchronous GPU availability, empty
captures, 4,096-sample percentile estimates and independent source/draw caps.
Its Python example ranks views and inclusive mesh recording without treating
camera ordinals as stable named passes or low rejection as proof of waste.
Markdown/LLM/skill exports continue to derive from these same sources; no export
format, route, navigation, browser behavior or dependency changes. Runtime and
CLI contracts/tests belong in standard-host.md and cli-and-packages.md.
Validation: Node 24.22.1 `npm ci` and `npm run build` passed (logs
`build/profile-docs-install.log` and `build/profile-docs-build.log`), with the
existing allowed unstaged example/game 404s. Windows ASan CLI dispatch, help and
hidden-run checks and the generated stripped-metadata regression pass. Final
native/web profiler integration results are recorded in notes/standard-host.md;
no new onboarding trial or performance result is claimed by the prose change.

## Code-oriented particle package guide (2026-11-02)

The package overview and sidebar include Particles, with a guide covering
code-defined emission/movement, local ownership, capacity and timing,
instanced 2D/3D drawing, custom shaders and explicit render targets. Its
source-shown smoke/sparks example uses the ordinary pure-Tide package map,
local state, pointer bursts and compact controls above the host stats corner.
The example builder links a package target only when the package has C sources;
a pure-Tide package's same-named test executable is not a library dependency.
No site infrastructure, language or engine rendering behavior changed.
Package contracts and focused validation are recorded in `notes/particles.md`.
The production docs build passes on Node 24.22.1, with the existing allowed
404 diagnostics for unstaged playable pages in this checkout.

## Render2D package example (2026-11-02)

The new package guide and sidebar/overview entry link an interactive lantern
garden. The ordinary docs-example build selects the render2d package, with
analytic color/normal/alpha PNGs and their standard-library generator beside
the source. Raised copper plates, cutout foliage and two shadowed point lights
demonstrate elevation, normal maps, GI and bloom with independent controls.
The camera and compact controls fit both 376x400 embeds and 960x540 windows.

Native and web-release examples compile without warnings. Scripted native
captures verify the toggles; narrow and wide captures were visually inspected.
The Node 24.22.1 production docs build and selected source/rendering checks pass
on WebGL and WebGPU, with the existing allowed unstaged-example 404s. Rendering
contracts, backend tests, measured costs and limitations are in render2d.md.
After merging dev's compiler and draw-resource changes, the native/web example
rebuilds, docs build and both selected browser smoke checks pass again.

## Newton removal (2026-10-31)

Owner retired the slow experimental Newton package. Its public page and
sidebar entry are removed, along with references in the package overview,
usage guide, README and sharding spec. Eight bundled packages remain, including
two physics integrations (Box2D and Box3D). No redirect or alternate Newton
integration is introduced. Removal/build validation is in notes/newton.md.


## Unity version selection (2026-10-31)

The CLI's Unity guide and package README document Window > Tide > Versions,
paired package/compiler switching, dev updates and unpublished-commit handling.
The release endpoint adds an exact-match flag; releases-and-ci.md and unity.md
record its contracts and regression tests. Node 24.22.1 docs production build
passes with the existing allowed unstaged game/example 404s. Normal dev
deployment publishes the endpoint; no manual deployment was requested.


## Compact desktop minimize example (2026-10-29)

The owner requested improving or removing gui-desktop because it overflowed
its embed and felt janky. Kept it as a compact 340 x 244 note, centered and
scaled only below the normal 376 x 400 viewport. Removed the sidebar, inert
menu/app/delete actions and dock magnification. The fixed Notes icon and
thumbnail slot sit above the host stats corner. Drag placement is clamped to
the available desktop, including after a viewport resize.

The 0.42-second reversible tween feeds a mesh whose rows retain their vertical
order and settle directly onto the thumbnail rectangle. This replaces the
moving dock destination and collapsed-line/thumbnail handoff. The same target
image is frozen during motion and while minimized; widgets are not declared
then, and minimizing clears keyboard focus. Notes restores/reverses at any
point; the settled thumbnail also restores. User docs describe these controls.
No engine/runtime/compiler API or default styling changes.

Native and web-debug example targets compile without warnings. Scripted native
captures cover open/bending/minimized/restored states, title editing and Share,
and dragging far outside the desktop; 320 x 400, 376 x 400 and 960 x 540 layouts
were inspected. The docs runner now exercises actual target widgets and exact
pixel restoration of the edited note through thumbnail restore and in-flight
reversal, excluding the independent FPS counter from comparisons. Both WebGL
and WebGPU pass, including typing while minimized without altering the note.
The browser interaction helper waits for elapsed animation time and rendered
work, and for pointer releases to be processed before moving away; draw-call
counts alone did not reliably settle transitions or clicks on WebGPU.
Production docs build passes with Node 24.22.1 and the existing allowed
unstaged-example 404s. Native and WebGPU captures were visually inspected.
Other operating systems and real-phone testing remain unavailable locally.

Integration retains incoming benchmark and Render3D notes through 16fcf26ea;
the only conflict was concurrent notes prepends. The merged docs production
build and selected desktop interaction checks pass again on WebGL and WebGPU.
Incoming package changes do not affect this example's compiled runtime.

## Public ECS benchmark page (2026-10-29)

`/benchmarks` is an ordinary prerendered docs page, linked from the home page
and Get started sidebar. `src/lib/components/Benchmarks.svelte` presents a
zero-origin workload chart and the complete report table, with medians and
the min/max of process medians. The comparison is scoped to ECS updates;
setup, hashing, snapshots, networking and rendering are excluded. Static
frozen membership and EnTT's explicit dispatch are stated rather than
presented as equivalent engine services. There is no aggregate score.

`src/lib/data/benchmarks.json` is the site's presentation snapshot, schema 1:
repository URL plus independent reports, each with date/hardware, exact Tide
and benchmark revisions, raw-result path, iteration counts, implementations,
workloads, medians/ranges and measurement notes. Benchmark source, runner and
raw evidence belong to the independent public `Tide-Engine/tide-benchmarks`
repository. Reports preserve source/result revisions internally; different
runs are not pooled. The default report compares Tide, Bevy 0.20.0, Flecs
4.1.6 and EnTT 4.0.0 in six serial workloads, using 96 accepted processes (four cyclic
rounds, 200 warmup and 400 measured ticks each). The raw evidence retains one
excluded contended attempt, 75 correctness cases across four native ECS
implementations/C reference/Tide WASI, and 26 passing harness tests. The
initial Tide/Bevy batch remains selectable and retains its tied 50%-frozen
four-thread result and overlapping/noisy churn observations. Both reports
pin benchmark archive revision `810437c0df4cf01b925ea6a6c403eb78925d641c`;
the fresh report's manifest records its pre-measurement source commit too.

`src/lib/benchmarks.ts` validates finite positive timings, ordered ranges,
complete engine coverage and report metadata at build time. The content
pipeline replaces the interactive marker with tables in Markdown/LLM/skill
exports, so exported numbers and Tide revision links match the website and
changes to the dataset participate in the documentation fingerprint. No chart or
other package dependency was added. Native selects, text values, table
headers and a focusable horizontal scroll region support keyboard use and
small screens; the initial report's entire table is server-rendered.

The owner requested that the benchmark repository remain public on GitHub
without being promoted in the docs. The page and Markdown/LLM exports omit
benchmark repository, source and raw-measurement links; the measurements,
methodology and Tide engine revision link remain. The dataset keeps its
repository URL, pinned benchmark revisions and raw-result paths as internal
provenance. The homepage describes the comparison without promising source
links on the benchmark page.

Link-removal validation: the production docs build and both existing
development/isolated-production export tests pass after merging `dev`.
GitHub still reports the benchmark repository as public. No browser rerun
was needed for removing links and prose.

Validation: Svelte check has zero errors/warnings. After merging current
`dev`, the final docs production build and development/isolated-production
Markdown exports plus SEO/HTTP tests pass (5 tests). A temporary ignored
browser check used muted headless Chrome and verified switching between both
reports, all four engine rows/columns, workload selection, 390px page fit,
keyboard table scrolling and zero browser runtime errors. Desktop light/dark,
the complete four-engine table and mobile screenshots were inspected. Owned
browsers and local servers were closed after validation; benchmark timing
did not overlap these checks. Existing unstaged game artifacts remain absent
from this checkout's site build; its pre-existing playable-page 404
diagnostics do not affect the benchmark page or these checks.

## Render3D camera-fitted shadow examples (2026-10-29)

The Render3D guide and package README now document camera-fitted directional
cascades, the separate camera shadow range and upstream caster reach, fixed
volume opt-in, atomic per-light view budgets and normalized tent filtering.
The former unbuilt-cascades limitation is removed. The package's implementation,
regressions and integration validation are recorded in `notes/render3d.md`.

The three Render3D examples use their existing camera/exhibit geometry to set
the shadow range. The base example covers its camera distance plus eight world
units; the materials and effects examples cover the active exhibit's actual
camera-forward depth, its bounding radius and four units of receiver margin.
This keeps shadows within reach when zoomed out in narrow embeds while assigning
more detail to close views. Obsolete fixed center/extent assignments are removed.
Camera controls, framing, source textures, material cutoffs and stats placement
are unchanged. Build and browser results belong with the accompanying Render3D
integration validation; no separate validation run is claimed by this docs edit.

## Material-inspired GUI example (2026-10-29)

The owner requested a different look for the gui-style menu based on Material
Design. The example now uses a light lavender surface, purple primary/tonal
pill actions, translucent hover/press state layers and a focus ring. Settings
replaces the actions with a compact themed sound card, eased vertically; Play
shows an inverse-surface snackbar. Width is bounded by the viewport; the card
and snackbar leave the bottom stats corner clear at the 376 x 400 embed size.
The guide's introduction, theme and custom-button recipe match the new example;
gradients remain documented as an optional technique. This is a Material-inspired
composition using Tide's existing font/widgets, not a full Material component
implementation. No engine, compiler, default theme or language changes.

Validation: native and web-debug example targets compile without warnings.
Native scripted captures at 376 x 400 cover Play feedback, Settings/Done,
keyboard focus/activation, Music off and volume changed from 0.70 to 0.84;
a 960 x 540 menu capture also passes visual inspection. Production docs build
passes with Node 24.22.1 and existing unstaged-example 404s. The first browser
smoke ran against a site built before example staging and reported unavailable;
the site was rebuilt after staging. Final selected docs source/rendering smoke
passes on both WebGL and WebGPU; the WebGPU capture was visually inspected.
Other OS and real-phone coverage remains CI/device work.


## Tide Motion mapped humanoid retargeting (2026-10-27)

The Motion guide now documents offline SOMA-to-character retargeting and the
reverse path for existing clips, reusable mapping files, skeleton inspection,
required/optional bones, reference-pose calibration, root scaling and batch
integration. The target hierarchy binds through ordinary Tide animation APIs;
runtime/engine code is unchanged. Limits include fixed target bone lengths,
reported omission of non-root translations, no automatic bone assignment or
contact IK, and supported static uniform versus unsupported animated/nonuniform
scale. Implementation and validation are recorded in tide-motion's notes.
Production npm build passes with Node 24.22.1 and the existing allowed unstaged
playable-page 404s. No manual docs workflow was dispatched.

## Tide Motion public tool (2026-10-27)

The Tools sidebar includes tools/motion, linked from Animation files. It covers
the independent native CLI/installer, Kimodo generation, MotionBricks transitions,
ordered batches that reuse loaded models, bounded Tide skeleton previews and
ordinary Animation GLB imports. SOMA-30-only output, absent meshes/retargeting,
memory/download requirements and separate source/model licenses are explicit.
Links point to the now-public Tide-Engine/tide-motion repository and releases.
Its release workflow targets Windows x64, Linux x64/ARM64 and macOS Apple Silicon;
platform validation and publishing contracts belong in that repository's notes.

Validation: npm run build passes with Node 24.22.1, including sidebar, page,
anchor and internal-link checks. Existing allowed 404s are unstaged playable
example pages. No engine/package/CLI code changed, and no manual docs workflow
was dispatched; normal dev publishing handles deployment.

## Corner Culling performance contract (2026-10-27)

The guide now describes indexed source lookup, ancestor-only refits and recovery
of missing indices after layout migration, with COW cost qualified separately.
Production npm build passes with the existing unstaged playable-page 404s.
Measurements and native/WASI validation are in notes/corner-culling.md.

## Corner Culling rotated/combined geometry (2026-10-27)

The package guide now documents Occluder, quaternion rotation, boxes/ellipsoids,
joined walls, bounded subdivision and the combined-result source-index contract.
The included Tide example compiles with the package fixture on native/WASI.
Production npm build passes with the existing unstaged playable-page 404s.
No site infrastructure or language spec changes; implementation/visual validation
is recorded in notes/corner-culling.md.

## Exclude CI from CLI usage totals (2026-10-26)

The owner requested that CI not count as CLI usage after the dashboard showed
large failed-run and scratch-install counts. `docs/telemetry.js` now applies
`ci = 0` to every usage aggregate: daily/weekly activity, active installs
(including today and the last week), commands, failures, versions, platforms
and successful-build percentiles. This also excludes previously stored CI
events without deleting data or changing ingestion, retention or event fields.
`totals.ci` remains the separate count of excluded commands in the chosen
period. The admin page labels that count as excluded instead of calculating a
share of usage, and the Usage data page documents the distinction.

Build and Docs also disable telemetry explicitly; see
`notes/releases-and-ci.md`, CI telemetry opt-out. Existing events can only be
distinguished by their recorded `ci` flag; unmarked automation cannot be
identified retrospectively. The corrected historical totals take effect with
the normal docs deployment.

Validation with Node 24.22.1: all seven telemetry tests pass, including exact
comparison of every aggregate before/after mixed CI events across 1/7/30-day
ranges, shared/distinct install IDs, historical events, CI-only days and the
authenticated API. All eleven admin unit/production HTTP tests pass. Svelte
check has zero errors/warnings and the production docs build passes with the
existing allowed unstaged-example/game 404s. No browser or native/web engine
suite was needed for this server-query and wording change; no extra workflow
was dispatched.

## Corner Culling package guide (2026-10-26)

The package overview and sidebar now include Corner Culling. Its guide documents
the optional pure Tide box-query API, half-extents, masks, cached certificates,
immediate update/refit, motion/network horizons, game-owned audiences, performance
and existing physics/projection limitations. The source include is the actual
usage fixture compiled by tide_cornerculling. No example game/browser, website
infrastructure, language spec or renderer behavior changes. Package contracts,
measurements and validation: `notes/corner-culling.md`.

## Render3D skinning, shared deformation and effects (2026-10-25)

The owner requested extending Render3D with skinned models, a shared vertex
hook and post-processing/bloom. The package guide/README now cover local render
pose ownership and authored rest, optional configured Deform bindings, callback
coordinates and normal/tangent responsibilities, bloom defaults/order and the
HDR callback/staged-view interfaces. Existing surface bindings remain valid.

The new render3d-effects example combines an authored nine-vertex/two-bone ribbon,
local clip sampling, derivative-aware shear on static/skinned geometry, bloom
and a custom warm HDR tint. Play freezes its own animation clock; Pose, Deform,
Bloom and tint toggles allow comparisons. Orbit/pinch/zoom and responsive camera
framing follow the mapped-material example. Both open and collapsed controls
reserve 52 pixels above the bottom stats area. The source and self-contained
glTF are part of the example; no external model download is required. All docs
launch paths retain their existing stats defaults.

Native --frames 180 --stats captures at 376x400 and 960x540 were visually checked.
The complete exhibit and controls fit without the stats overlap found in the
first draft. Native and web example targets build warning-free. Svelte check
reports zero errors/warnings and the first production docs build passes. The
written Bend snippet's initial varying-rotation normal error was corrected to
the runnable example's analytic shear Jacobian; fresh review confirms that
correction and the production build passes afterward. All three Render3D
examples pass the repository's muted WebGL/WebGPU source, stats and interaction
runner. The new regression freezes Play before exact camera/pixel comparisons
and exercises real GUI actions for pose, deformation, bloom, tint and collapsed
zoom. Captures were retained under build/render3d-ext-browser-* and native
build/render3d-ext-captures. T3 preview opened/navigated but both snapshot attempts
failed with 'Preview automation snapshot timed out after 15000ms.'; the named
repository runner supplied browser validation. After the compiler/Unity merge
and declaration-bootstrap correction, the whole native/web builds and suites
pass; the freshly staged effects demo repeats all source/stats/camera/GUI checks
successfully on WebGL and WebGPU. Final captures are under
build/render3d-ext-final-browser-*. No example controls changed during the merge.
The final clean 6f3c781e version-pinning merge preserves the Render3D guide and
CLI bootstrap paragraph; its eleven release-service tests pass. It changes no
example/browser runtime files, and no new UI run is claimed for that merge.

## Interactive Render3D materials and docs stats (2026-10-25)

The owner requested transparency/cutout, AO/normal/height and other PBR maps,
interactive examples, movable cameras and stats on all docs play paths.
`docs/examples/render3d.tide` now has drag/swipe orbit, two-finger pinch, zoom
buttons, reset and collapsible controls. Gestures starting in the controls
do not orbit. `render3d-materials.tide` adds three camera-selectable exhibits:
normal/height/ORM/emission maps, double-sided cutout leaves and their shadow,
and overlapping transparent cards around an opaque sphere. Its sliders compare
normal strength, true material height scale, AO, roughness, metallic, emission,
cutoff and opacity; ORM and shadows have toggles. Height uses a targeted
`SetHeight` match command, with a bounded handler, because numeric Material
fields are match data. Local surface/coverage captures drive the other visual
comparisons. The demo explicitly supplies diffuse ambient irradiance so AO
has a lighting term to affect. AO does not modulate direct light or emission.

The six original 128-square PNG maps and quad live in
`docs/examples/assets/render3d/`, reproduced by `make_materials.py` with only
Python's standard library. Color base/emission maps are display sRGB;
normal/ORM/height assets are `[Raw]`. Mask channels are R occlusion,
G roughness, B metallic. All optional maps (normal, mask, emission and height)
default to empty handles in the final package contract; only baseMap defaults
to White. Empty optional maps skip their texture fetches, including emission
when only its numeric value is set. The docs CMake package map includes the new
example; the existing glob/staging path supplies native and web targets. Its displayed
source is the running file, as for other examples.

The package page and README document map/scalar multiplication, diffuse ambient
irradiance, all surface modes, double-sided shading, UV/coverage hooks and
their order, and the package's small C transparent-sorting helper. They
distinguish single-sample UV parallax from displacement,
and object-sorted alpha blending from refraction or per-triangle sorting.
Transparent materials do not cast shadows. The mesh import table and spec
remove the obsolete missing-tangent zeros/unbuilt claim for static layouts
declaring float4 tangent,
describing UV-derivative corner-angle generation, orthogonal normalized tangent
directions, handedness seam splits and finite fallback, without claiming
MikkTSpace bake compatibility or changing the skinned contract. Generated
tangents have normalized orthogonal directions; authored tangents retain
their existing conversion, including authored zero/nonorthogonal values.
Generation and opposite-handedness seam duplicates are restricted to those
static float4 tangent layouts. Layouts without tangent or with float3 tangent,
and all skinned meshes, retain their prior streams, counts, indices, hashes
and v2 LOD cache keys. Metadata-only editor/LSP reads generate no variants.
LOD handedness preservation applies to static float4 tangent layouts only;
no additional XYZ tangent metric is claimed.

Docs launch plumbing requests `?stats` for embedded/standalone examples,
generated Markdown Run links, whole-game frames, Samples, playground,
the Earth docs demo and admin prototype links, retaining existing options and
avoiding a second stats request. Docs commands use `--stats` where applicable.
Browser/export/admin assertions cover these launch URLs. Shared integration adds
the `stats` query-to-`--stats` mapping in `platform/web/tide.js` and standard-host
runtime parsing, enabling stats while preserving the configured drawer state
(`notes/standard-host.md`). The root owns release-runtime regeneration. This
docs task does not deploy Earth; the incoming Earth notes below record its
subsequent stats-enabled published releases.

The merge with origin/dev retains the incoming static homepage and opt-in
`/guide/earth` demo, including Play/Stop/Expand, readiness selection, local
fallback, backend override, focus handling and the incoming terrain/game
changes. `EarthDemo.svelte` initializes its separate-tab link with `?stats`
and sets the stats parameter before saving that link and adding iframe
options. Hosted and fallback playable URLs therefore receive one stats key;
the shared project's base URL stays unchanged for its readiness probe. The
Earth guide and Samples route already lead to that component. Both complete
notes histories are retained. The root owns merged Svelte/build and live
Earth/material validation; no new build or browser result is claimed here.

Markdown export integration replaces the Earth component's standalone prose
placeholder with `[Play Earth](https://tide-engine.dev/earth/?stats)`, using
the stable local build rather than a hosted publication ID. Fenced/indented
code remains outside the transformation, and the marker must occupy its own
prose line. Export assertions distinguish Samples' 14 runtime game links
from its one ordinary Earth guide Markdown link, retaining all 14 distinct
source links and requiring stats exactly once on every runtime URL. Earth
exports must remove the marker and retain one runnable stats-enabled link.
Existing code, link and header checks remain strict. Final Svelte check,
production build and all three export/admin HTTP checks pass after this
correction.

Final integration: the full native and web builds pass. The native full suite
passes 2,773 of 2,774 enabled tests; its sole failure is the unchanged private
CRACKED hash failure, reproduced on the pre-existing baseline. Repository web
checks pass, including 11 scenarios on all three backends. The full web run
passes 2,687 of 2,689 enabled tests; the same CRACKED hash and an optional
InsideOut WebGL exact-text-image comparison fail. Independent attribution
finds one blue-channel step in one unchanged text pixel, with matching move
counts; pre-existing status for this visual failure is not claimed. The
WebGPU playthrough and all other optional browser checks pass. The existing
disabled Microduck fixture remains unchanged. Details and receipts are in
render3d.md. Final Svelte check reports zero errors and warnings, and the
production docs build passes after staging. All three exports/admin HTTP
checks and all 301 grammar checks pass. The latest five-test playground rerun
passes. The procedural asset generator, isolated launch-plumbing syntax
checks and diff checks also pass.

After merging the Transform/Earth changes, both builds and all affected checks
pass: 67 native CPU/compiler/editor/Earth, six native Render3D GPU and 69 web
tests. Live WebGL/WebGPU probes exercise both material demos and the new Earth
guide's local fallback Play, stats-enabled links/runtime, rendering and Stop.
Earth is discovered from Samples' actual prose link, fixing an initially
unreachable harness branch; the fresh follow-up review is clean. Pixel probes
wait for the iframe's fade to complete and disable background pipeline
compilation, retaining exact reset and scene-change assertions.

The owner subsequently approved `[Raw]` Texture fields following existing Raw
grid fields. The compiler child's contract allows Raw assets, Raw texture
fields, Raw Grid2<Color> fields/assets and default into Raw destinations;
ordinary color sources and Raw-to-plain values/draws remain errors. GPU Texture
helpers preserve the original Raw source, and size remains ordinary metadata.
The generic shader/asset/texture docs, package page and README now document
that contract and restore the valid map-binding recipe. The compiler child
owns the matching spec changes. No new resource type or runtime Raw bit is
claimed, and no alpha workaround was used. The final builds include the
integrated Raw-field compiler and material-demo binding recipe.

Node argv/query tests and both WebGL/WebGPU stats tests pass.
Native material-demo runs with `--frames 240 --stats` at 376 x 400 and 960 x 540
pass and visually fit the complete cube above the open controls, with stats
collapsed at bottom right. Captures are
`build/render3d-materials-fit-small.png` and
`build/render3d-materials-fit-wide.png`. The earlier native base-demo capture
also shows the collapsed 60 FPS line. Fresh combined material code/docs
integration review is clean.

Final selected `docs/tests/examples.mjs` runs pass for both demos on WebGL and
WebGPU. Actual scene-pixel witnesses cover orbit, zoom, exact camera Reset
restoration, the height command, cutoff and opacity sliders, and collapsed
zoom above the stats line. Displayed-source and stats-URL deduplication checks
pass. Captures are in `build/material-docs-final-webgl` and
`build/material-docs-final-webgpu`; the WebGL cutout, blend and collapsed shots
were visually inspected. The existing embedded contract reserves the wheel
for page scrolling; the package guide and README distinguish standalone wheel
zoom from embedded zoom buttons/pinch. This implementation child ran no
game/browser, commit or push.

A fresh docs review found that the material demo's collapsed toolbar overlapped
the bottom-right stats line on narrow embeds. Both demos now place their
44-pixel collapsed area 96 pixels above the bottom, reserving a 52-pixel lower
margin. Each camera uses that same 96-pixel exclusion boundary for pointer and
touch gesture starts, so toolbar presses cannot begin an orbit. Open panel
positions and sizes remain unchanged (208 in the base demo; 256/200 for the
material exhibits). This leaves the host's stats input contract intact.
Source/diff checks pass. Fresh independent GUI/stats contract review finds no
actionable issue: collapsed button hit areas lie H-84 through H-56, above the
bottom 40-pixel stats corner, and gesture exclusions match. Final builds and
native captures pass as recorded above. The final WebGL/WebGPU browser runs
also witness collapsed zoom controls above the stats line.

The root's first actual material-demo capture then found the mapped cube's top
cropped at 960 x 540 by the hardcoded open-panel focus height. The materials
camera now fits the active exhibit's known box corners into the space above
the controls, using the screen aspect and the panel's NDC fraction. Its bounds
cover the unit cube at scale 1.8 and its Y rotation, the complete leaf card, and
the union of transparent cards and their sphere. Top/bottom/side constraints
include perspective depth and leave 15% of the visible span as margin. The
focus shift places the exhibit center in the available region, including at
376 x 400. The floor remains a receiver outside the exhibit bounds.

The local distance control is now a zoom multiplier over that fitted distance,
initially/reset to 1. Zoom + scales it by 0.85 and Zoom - by its reciprocal;
it is not clamped back to the fit threshold. Pinch and standalone wheel zoom
use the same multiplier. The base camera and all open/collapsed control
rectangles are unchanged. A fresh independent source/math review finds no
actionable issue with geometry bounds, corner inequalities, focus equations,
the two requested viewport sizes or zoom behavior. Camera source is frozen
after that review. Final native captures at both requested sizes confirm the
framing; final WebGL/WebGPU scene-pixel checks confirm camera and material
interactions as recorded above.

Final one-round integration merges `origin/dev` `56a951d9` after feature
`4c0b27f3`. Its Earth climate cubemap/cache and UI placement changes are
independent of the material/compiler and docs launch-wrapper changes. Both
complete histories and the final validation above are retained. No repeat
tests are claimed for this merge; the root's earlier checks do not claim
coverage of the newest Earth binary. The incoming Earth author's separate
validation and publication record remains below.

## Faster globe material (2026-10-25)

The owner asks to continue optimizing the globe while moving Earth to the
opt-in docs page below. A diagnostic removing the biome fields alone reduced
the iGPU globe's GPU time from about 24.8 to 14.9 ms. The final implementation
keeps the same four broad simplex bands in a packed, immutable 256-pixel
cubemap. R stores forest frequencies 7/19, G dry frequencies 3/11, encoded
from [-1,1] into [0,1], B is zero and alpha 255. The original frequency-61
forest octave stays procedural, retaining fine detail that the first complete
climate bake softened. Snow latitude is still calculated from the direction.
Bilinear/trilinear reconstruction approximates the broad fields; this is not
an exact-pixel-preservation claim. Fine grass, roads, towns, lighting, haze
and relief retain their material formulas and the full framebuffer resolution.
Grain now skips its noise read where the existing coverage is exactly zero.

`examples/earth/tools/climate.py` compiles a bounded helper with the checkout's
Tide noise implementation and strict float flags, then writes the six PNGs
with standard Python. Run it after updating the broad Climate formula. The
regression checks actual imported face bytes/directions and immutable reuse.
Changed output touches terrain.tide so the CMake game target rebuilds its
pack; identical regeneration leaves the files alone. The six PNGs total
952,269 bytes; the cube costs 1.5 MiB at base level / about 2 MiB with mips.
It has no runtime bake or CPU noise-table generation and restores through
ordinary pack-image/device handling. Server builds prune this visual asset.

The globe uses the terrain's existing conservative town hint and road mask,
with the same all-candidates fallback for footprints over 64 m. Minimum tile
level 3 tightens those bounds and improves the distant silhouette: the fixed
globe selects 247 chunks instead of 41. Near selection remains distance driven
beyond that minimum; the bounded 2,048-chunk cache and 32 m movement reuse
remain. `TERRAIN_REVISION = 2` invalidates old retained meshes/plants on reload.
No match fields, inputs, movement, network assertions or pins change.

Two alternating iGPU pairs per backend at 412 x 915, DPR 3 (1236 x 2745)
give GPU medians WebGL 24.82 -> 11.86 ms (52% less), WebGPU 19.53 -> 9.57 ms
(51% less). Both games use O2 strict-float generated C and identical web-debug
libraries; the workload draws the fixed globe/sky without match scenery,
networking or stats. Measurements remain exploratory: no reserved quiet
window or clock control, and ordinary correctness overlapped part of the
runs. They exclude cold generation/shader compilation and are not Pixel FPS.
Frozen file/source hashes, all eight process results and limitations are in
`earth-globe-measurements.json`; scratch pages/captures are in build/globe-perf.

Validation: repeat baking produces identical PNGs. Native and web debug Earth
targets pass all 24 checks and all three benchmark cases (CTest 4/4 each,
110.51/125.83 s), preserving pins `2d4f30cae27728fa` / `77140ad82e885ede`.
Radeon WebGL/WebGPU probes have no shader/validation errors. Both backends
also render opposite cube-corner globe views and the walking view; inspected
captures show no visible cube seams. Native Vulkan validation passes the
globe and scripted landing/walking/driving captures. Other OS/device and Pixel
coverage is unavailable locally. Engine/compiler/runtime source is unchanged.
Published the globe as release `bfdafb77`, then fixed the stats-corner overlap
found in the hosted phone smoke: action buttons, driving speed and the globe
hint move up 44 pixels. All 21 GLSL/WGSL arrays remain byte-identical to the
measured candidate. Rebuilt native/web Earth targets pass all 24 checks and
three benchmark cases again (69.33/76.55 s). No timing rerun was needed for
this CPU-side GUI layout change.

Final release
`832c9712a61510f782836f57b797915d06e62768966f332c20f8a7c39d688ca3`
is live at the same project / room 966ANR/0. Both embedded program and asset
pack match the deployment bundle; the simulation identity remains
`bb14b391a43e4fc37986378cc664b89c32b3427968738d25bcb93ba0fd63a113`.
The raw client HTML is 3,986,232 bytes (previous stats release 1,828,622);
the first globe release's observed Brotli HTTP transfer was 2,080,042 bytes.
This trades a larger opt-in download and fixed texture memory for less
per-frame work. Native/web/browser correctness is not a phone FPS claim.

Downloaded final WebGL/WebGPU clients join the actual hosted room, land,
walk, and click the relocated Car button to drive, with zero reported errors;
inspected 412 x 915 captures show the car, separate action row and FPS/ping
line. One initial smoke wrapper nested a script tag in its diagnostic setup
and was discarded; the corrected wrappers preserve the production program
and pack unchanged. Publication identities/hashes are appended to the JSON.
The docs move is pushed but `/guide/earth` still returns 404 before its normal
site deployment; no CI run was dispatched or awaited.

## Earth moves to an opt-in docs demo (2026-10-25)

The owner elects to remove the live planet from the homepage because mobile
performance remains below expectations, while continuing globe optimization.
The homepage restores its static Tide mark: no Earth readiness request,
iframe, WASM download or game workers. `/guide/earth` has the dedicated demo,
linked from the docs sidebar and Samples page. It loads nothing until Play
Earth is pressed, irrespective of motion/data preferences. Stop removes the
iframe and leaves the match; Expand keeps the same document and reserves its
slot. The prior ready check, hosted project, local fallback, backend override,
keyboard-focus release and separate-tab link remain. Controls and the stats
drawer are documented on that page. Its static planet placeholder stays the
same size through loading. The earlier homepage skeleton is superseded by
this move rather than retained as an autoplay experience.

Validation: production docs build passes; Svelte check has zero errors and
warnings. Muted Chrome checks at phone and desktop widths confirm no game
requests/iframes on the homepage, no iframe before Play on the docs page,
actual hosted loading, Expand preserving the iframe, and Stop removing it
and enabling Play again. Screenshots were inspected. Globe measurements and
changes follow separately; this move changes no engine or game behavior.

## Homepage loading placeholder and Earth stats (2026-10-25)

The owner confirms walking/driving is much faster, with the globe still slow,
and requests a skeleton to prevent the homepage moving during load and the
engine stats display. The square already reserved its size; inserting the
caption after load changed the image column's height and the hero's alignment.
The caption now exists from initial HTML with visibility hidden until ready,
so its exact wrapped height is reserved at every width. A dark planet skeleton
fills the square while loading, with a gentle opacity animation disabled for
reduced motion and stopped once ready. Readers saving motion/data keep the
static placeholder and do not start a game, preserving the existing policy.
Expand retains the same iframe and the slot's original space.

Earth sets `stats = true`: the engine's existing FPS/ping line is present in
hosted, fallback and separate-tab builds. Tap/click the line (or F8) to open
CPU/render, GPU time when supported, draw calls, vertices, networking and
system timings. It starts collapsed, as the public game setting specifies,
so it fits the small homepage frame; profiling begins only when opened.
No new engine API, runtime flag or browser query parameter was added.

Validation: docs production build passes; Svelte check has zero errors and
warnings. Muted Radeon Chrome delayed-ready checks at 412 x 915 and 1440 x
915 compare the demo, caption, words and features rectangles before/after
actual iframe load: all are identical. Both retain the same iframe on Expand.
Inspected phone/desktop skeleton captures and the WebGL stats-open capture.
Native/web Earth targets and all 23 game checks plus three benchmark cases
pass again (CTest 4/4 each, 82.80/85.08 s); simulation pins are unchanged.
Muted Radeon WebGL/WebGPU checks of the bundled client open the drawer with
F8, with zero errors; both captures were inspected. Published release
`7b5b277124e37203aee69323ef4b394fa20b13b2bd07913acff1afcc2fef210c`
to the same hosted project and room. The production program matches the
bundle exactly, and the simulation identity remains
`bb14b391a43e4fc37986378cc664b89c32b3427968738d25bcb93ba0fd63a113`.
Downloaded production WebGL and WebGPU clients join room 966ANR, open the
drawer with a click on the bottom FPS line, and report zero errors; inspected
captures show online status and the detailed stats. These are correctness
checks, not comparative timings. Source is pushed to dev; the placeholder
will reach the site through its normal deployment. The public homepage was
still serving its prior placeholder at the time of the post-push check.
No CI run was dispatched or awaited.

## Earth relief, biomes and cheaper ground shading (2026-10-25)

The owner reports the Pixel still slow after the exact-gradient cache, with
cost increasing with window size, and explicitly permits changing the tiny
ground pattern. This pass also includes requested gentle hills and
biome-specific plants. Animal behavior is a separate feature.

`terrain.tide` replaces the analytic per-pixel ground with cached cube-sphere
mesh tiles. Six face quadtrees select 4x4-cell leaves, capped at level 8
(about 6 m finest spacing), with 6 m skirts and a conservative horizon bound.
A bounded 2,048-chunk LRU uses integer tile keys; a combined visible patch is
rebuilt after the eye travels 32 m, so camera turns normally reuse one mesh.
Height, normals and broad climate fields are calculated at cached corners.
The mesh writes ordinary depth, replacing the sphere-only Underground test
in object shaders. The globe has a separate material root retaining the
original broad procedural fields; the walking root uses interpolated fields.

Road and town calculations keep their original geometry/material formulas.
Each tile supplies a conservative town hint and an 11-bit road-plane mask,
including 64 m of pixel-filter reach. Hints travel as exact float integers and
are rounded in the fragment. Pixels wider than 64 m and the globe use all
candidates. Tests probe actual triangle interiors against every town cap and
road plane to reject false exclusions. This supplied the largest remaining
shader win; splitting whole grass draws did not help and was discarded.

Fine detail is now one filtered world-space value-noise sample: a local
256x256 RGBA grid stores adjacent z slices in R/G, repeats at its boundaries,
and reconstructs smooth 3D noise. Grain uses frequency 6,000, coverage fades
with pixel footprint, and meadow flower flecks reuse that sample. Broad
forest/dry colors and snow remain; exact fine grain changed with approval.
There are no downloaded textures. The earlier 175,616-entry exact-gradient
cache is removed. CPU-backed meshes/textures restore normally after device
loss. `TERRAIN_REVISION` must be bumped when cached formulas/topology change;
it invalidates retained terrain and plant data after a native code reload.

Simulation and presentation share Surface/TerrainHeight: two deterministic
simplex bands (14 m at frequency 12 and 5 m at 31), eased to zero within 128 m of each
town and graded back into the country by 210 m. Walking, jumping, vehicle
routes, local placement, camera clearance, roots and shadows use that same
surface. Occasional pointer picking marches on the CPU inside the expanded
sphere; there is no per-pixel height ray march. The bounds allow 24 m of
terrain relief. No match schema/input fields were added.

`plants.tide` caches stable 16 m latitude/longitude cells within 480 m and moves
the cache after 48 m. Draw fading remains 320-400 m and 200-300 m above ground.
Meadows have sparse broad crowns, woods layered evergreen crowns, dry
regions cacti, and frost sparse rocky scrub. Climate thresholds are shared
with the terrain. The four-biome regression checks actual stored plants and
settles them with the actual movement systems; camera turns keep their roots
and mesh data. Copying an owning LandChunk during every cache search was
found to clone its list repeatedly; lookups now use a Map and plain fields.
Scratch exhaustion in that rejected prototype reached a NULL copy in the
runtime and was reported separately to the architecture coordinator; no
runtime change or general safety fix is claimed here.

The same muted Radeon iGPU diagnostic at 412 x 915, DPR 3 shows WebGL GPU medians
38.83 -> 12.77 ms and WebGPU 32.18 -> 9.76 ms (roughly 67%/70% less). These remain
exploratory, without a reserved quiet window or controlled clocks; they are
terrain-only, not Pixel FPS. Native cached CPU recording is about 0.25 ms,
while first-frame WASM generation is about 123 ms before shader/upload costs.
Initial terrain generation and travel-triggered rebuilds still need a phone
verdict. Frozen page hashes, source hashes, raw summaries and final shader
correspondence are in `earth-terrain-measurements.json`; artifacts are in
`build/earth-perf/`. The final cache-version change leaves all measured shader
texts byte-identical. No timing here is called clean.

Native/web debug Earth targets pass all 23 game checks and three benchmark
cases. Native and web optimized builds confirm the same new pins: ordinary
and diverge `2d4f30cae27728fa`, split `77140ad82e885ede`. These intentionally replace
`642d3bbe3c5fb58c` / `db65d449fe39c077` because match positions now include relief;
client/server verification, recovery and traffic assertions are unchanged.
Native Vulkan validation walking/driving captures and Radeon WebGL/WebGPU
shader checks pass. Android/Pixel hardware and other operating systems were
not available. Engine/compiler/CLI source is unchanged by this pass.
Integration merges dev's independent Transform-default smoothing change
`85aebc66`. The sole notes conflict retains both benchmark records. Earth uses
its custom Walker/Car position fields; rebuilt native/web Earth targets pass
all 23 checks and three pins again (63.29/73.64 s). All 21 merged GLSL/WGSL
texts remain byte-identical to the measured candidate. Optimized CLI/client
builds and deployment staging are refreshed for that compiler dependency.
Published Earth release
`e8b0e6e23fcdc0b82d2ee2a874f6d88004e633053423974644e8ca4ac26c1fa7`
to project `29c727eab929afcbef23455a6bf73125` / room `966ANR/0`.
The downloaded production program matches the deployment bundle exactly.
Muted Radeon WebGL and WebGPU clients join the actual room, land, walk and
drive with zero reported errors at 412 x 915; the actual homepage frames the
hosted project. These are correctness checks, not timing measurements.
The owner subsequently reports the improvement on their phone. The separate
stats follow-up above replaces this release without changing the relief.


## Earth exact biome gradient cache (2026-10-25)

The owner authorized game-side optimization while preserving the visuals,
after the engine shader update remained sluggish on the Pixel 9 Pro.
Earth now caches the fixed road-plane normals in its local Atlas and the
exact seed-zero simplex gradient indices for its four broad biome octaves
(frequencies 3, 7, 11 and 19). A sized local 512 x 343 Grid2<float> holds all
56 cubed lattice points in [-28, 27]. The largest skewed unit-vector
coordinate is 19 * sqrt(2); the offset dry octave is smaller. Point samples
read exact integers 0-15 from the renderer's R16F texture. The shader retains
simplex corner ranking, tie priority, float interpolation and scale 32.5,
with the original Math.Simplex fallback outside the cached cube. The 61,
900, 4000, 20000, flower and star fields keep their original implementation.
This adds about 0.75 MiB of local grid chunks and 343 KiB of GPU data, built
once with no image download. Ordinary CPU-backed texture restoration handles
device loss; rebinding the grid each frame also survives local heap restore.
The road initializer detects missing normals after migration of the old
Atlas layout. These are local presentation data; no match fields, simulation
or benchmark pins changed.

The first dense GPU-generated cache layouts cost more than they saved and
were discarded. Two subsequent CPU-grid probes accidentally omitted their
finite dimensions and therefore bound no texture; their earlier reported
speedups are invalid. The regression now inspects the actual half-float
texture recorded by Planet, checking every index, the dimensions, immutable
reuse, and road-normal reconstruction. The corrected candidate's exploratory
WebGL country GPU median is 38.84 ms against 41.36 ms (about 6% less). A clean
paired timing window was requested but not granted because other threads
were building/testing. No timing here is called clean, and this desktop
proxy does not establish a Pixel frame rate. Frozen before/after HTML hashes
and valid evidence are in `earth-game-measurements.json`.

Native and web Earth targets build and pass all 21 Earth checks and all
three benchmark cases, retaining the existing pins. Twelve-frame native
Vulkan validation and OpenGL captures pass. Seven fixed views (globe,
plaza, country, town edge, road midpoint, near globe, far globe) at 1236 x
2745 pixels match the previous build pixel for pixel in both WebGL and
WebGPU: 14 before/after pairs with fatal GPU diagnostics enabled. These
isolate the terrain with a null match world; hosted walking/driving and
publication are recorded after deployment below. Android hardware was not
available. No engine/compiler or private prototype source was changed.

Published on dev as `56ee43be`, then uploaded Earth release
`9e2e449241882444fede36fd21a29c4531a9d6439be19af67a44cabb6ce178c7`.
The downloaded production program matches the deployment bundle. Its
client/server compatibility identity is `21404e58` (previously `e0be6825`);
all existing exact simulation pins remain unchanged. The managed room is
still 966ANR/0. Muted iGPU WebGL and WebGPU clients join it, land, walk and
drive with zero errors; inspected 412 x 915 DPR 1 captures show the car,
scenery and online status. These are live correctness checks, not new
performance measurements. The optional clean timing request was withdrawn
to finish publication under the ongoing shared-machine load.


## Earth on the Ryzen integrated GPU (2026-10-25)

The owner suggested using the CPU's integrated graphics as a local proxy for
the sluggish Pixel. This machine has an enabled Radeon RDNA 2 iGPU in its
Ryzen 9 7900X, alongside the RTX 4080 SUPER. A disposable muted Chrome process
uses the iGPU's enumerated DXGI LUID through `--use-adapter-luid`; WebGL's
unmasked renderer identifies AMD Radeon Graphics/device 164e and WebGPU's
adapter identifies AMD/RDNA 2 with no software fallback. No Windows graphics
preferences, devices or drivers were changed. The forced AMD-only Vulkan ICD
could not initialize (ERROR_OUT_OF_HOST_MEMORY); browser D3D11/D3D12 paths work.

The downloaded production release `7ae5960b` joins the actual hosted room.
At 412 x 915 CSS pixels and DPR 3 (1236 x 2745 actual pixels), it reproduces
the reported kind of ground-view slowdown. WebGL GPU medians are 48.93 ms
walking and 45.33 ms driving, while host CPU medians are 2.11/2.46 ms and
session updates 0.22/0.25 ms. WebGPU has similar callback intervals,
48.37/43.26 ms, with CPU work 1.63/1.67 ms. WebGL disjoint timer queries
measure game drawing asynchronously, excluding the stats overlay; WebGPU
GPU milliseconds were not collected in the page callback. The same CSS
viewport at DPR 1 is a diagnostic control: WebGL GPU medians fall to
5.96/5.81 ms, while CPU work stays around 1.6–1.8 ms. The iGPU is useful for
finding a graphics bottleneck; its desktop CPU, driver, architecture, clocks
and browser are not a Pixel emulation. One live trajectory per case is not
a controlled before/after performance claim.

Material isolation retains the full 3.39-million-pixel viewport and all
geometry/CPU work. With the warning correction below, the full ground is
48.33/45.72 ms on the GPU. A scratch shader replacing Ground's material with
a constant, while retaining the analytic sphere and atmosphere, takes
3.21/3.49 ms. Replacing only Grass (retaining Grain, roads and towns) takes
27.33/25.67 ms. These material substitutions and DPR 1 are local attribution
probes, never deployed visual changes. They identify the procedural
per-pixel material as the main graphics cost here; the earlier 0.8–0.9 ms
desktop CPU scenery profile does not make scenery generation the dominant
bottleneck on this iGPU. Caching static material work is the next relevant
quality-preserving investigation, rather than assuming geometry or the
sphere intersection is expensive.

The production shader also exposes ANGLE D3D11 X4000 on Ground's early
return, naming its potentially uninitialized return temporary. The game now
keeps one initialized color and one return, with the opaque plaza fast path
in an if/else. The same Radeon shader then compiles without warnings. This
changes no material formula, resolution, geometry or match behavior; all six
native release comparison captures are byte-identical. All 20 Earth checks
and three unchanged benchmark pins pass on native/web debug. Radeon WebGL
and WebGPU fixtures with fatal shader validation pass. Native/web release builds pass;
the corrected game source has not been redeployed as part of this hardware
investigation.

Integration merges dev's independent GUI/local-worker dependency changes,
rebuilds Earth and its benchmark, and passes the same 20 checks and three
pins on native/web debug again. The merged compiler emits byte-identical
GLSL/WGSL to the validated shader, and the merged Radeon WebGL fatal-warning
fixture passes. This integration makes no additional performance claim.

`notes/earth-igpu-measurements.json` retains all seven backend/DPR/material
summaries, the adverse production WebGL warning, sample counts, GPU and CPU
quantiles, adapter identity, caveats and pixel comparisons. Raw frame/query
samples, the bounded scripts and captures remain in `build/earth-perf/`.
Browser callbacks and GPU queries measure work/arrival intervals, not display
scanout or touch-to-display latency. Other desktop applications stayed running;
no clocks were controlled, and some CPU-only tests overlapped low-density runs.

## Earth ground shading without a quality reduction (2026-10-24)

The owner reported lag while walking/driving on a Pixel 9 Pro and requested
cheaper ground rendering with the visuals preserved. `globe.tide` retains the
analytic sphere, full display resolution, procedural frequencies and weights,
flowers, paving, kerbs, road markings, distance coverage, lighting and atmosphere.
The match, geometry and tree placement are unchanged.

The shader rejects distant towns using a conservative squared chord bound
before calculating their curved distance. The ten towns' 130 m ground caps
are disjoint, so it retains the single relevant town instead of carrying all
ten through the material work. `earth_town_ground_regions_do_not_overlap`
checks all 45 pairs in the actual atlas built by the view. A fully covered
plaza pixel finishes with its paving immediately. Roads accumulate their
paint and the remaining meadow coverage before noise is evaluated: fully
opaque asphalt skips the meadow, retaining grain when a town lawn needs it.
Partial coverage and overlapping roads keep their original layer order.

Road planes also have a conservative linear rejection before arc-end and
asin calculations. Along-road atan2/sin run only where a centre stripe can
contribute. Noise octaves whose existing footprint weight is zero, flowers
outside their existing footprint/forest conditions, and sky/stars behind an
opaque ground hit are not evaluated. These are removed calculations, not
coarser textures, reduced density or new distance cutoffs.

Validation: all 20 Earth checks and all three unchanged Earth benchmark pins
pass on native/web debug with Clang 23.1.2 and Node 24.22.1; the native and
web release game builds pass. Native release renders the actual four-region
game on OpenGL/Vulkan, with sampled walking and driving on OpenGL. Comparing those
two full-game captures against the original changes only one/two pixels,
respectively, by one byte step. A bounded custom host
compares the original and revised terrain at 1440 x 900 on OpenGL/Vulkan:
27 viewpoints each (ten town centres, eleven road midpoints, country/town
edge and three globe heights). No detail or region is missing. GPU arithmetic
is not bit-identical: OpenGL changes at most 554 of 1,296,000 pixels in one
capture, with at most six differing by more than one byte step; Vulkan
changes at most 14 pixels, with at most one above one step. Larger isolated
differences are paving grout threshold pixels. Muted Chrome WebGL/WebGPU
checks render plaza, country, road and near/far globe views with fatal shader
validation enabled; their captures were inspected. Actual phone hardware and
Android GPU coverage remain unavailable here.

GPU measurements use that terrain-only host, OpenGL 3.3 on an RTX 4080 SUPER
(Windows 11, driver 617.42), release at 1440 x 900. Three alternating process
pairs per view each discard 60 warmup frames and collect 300 asynchronous
elapsed queries, with no readback in measured frames. Median of the three
process medians, in milliseconds:

| View | Original | Revised | Ratio |
| --- | ---: | ---: | ---: |
| Globe | 0.201728 | 0.081920 | 2.46x |
| Amberhold plaza | 0.569344 | 0.070656 | 8.06x |
| Country | 0.498688 | 0.214016 | 2.33x |
| Road midpoint | 0.491520 | 0.140288 | 3.50x |

These are terrain draw timings, not whole-game frame rates or Pixel results.
Other desktop applications remained running; clocks were not controlled or
normalized. The road's revised process medians are 0.479232/0.140288/0.140288
ms: the slower first run is retained, and no independent cause is established.
`notes/earth-ground-measurements.json` retains all 24 process rows, 54 image
comparisons, source/harness digests and full-game pixel comparison counts.
The bounded harness and captures remain in this checkout's `build/earth-perf/`.
Published source `5bd07774` with a CLI and web platform staged from this
checkout to the existing Earth project as release
`7ae5960b52672cce1392b547457ac608a28e55c2ab249a557878b946ae273ce1`.
The public hosted page's embedded WASM payload matches the deployed bundle
(the hosting service adds the join address to its HTML). Muted Chrome WebGL
and WebGPU clients join room 966ANR, land, walk and become cars without game
or renderer errors. Their final captures show one/two online players on the
hosted shard, rather than the local fallback. The browser checks use the
downloaded production page and its live relay/server; the test enables fatal
renderer validation. Existing homepage tabs need to reload to get the release.

## Render3D example and pure Tide packages (2026-10-24)

docs/examples/render3d.tide uses the optional Render3D package, with exposure,
sunlight/shadow controls and a custom surface callback. Its OBJ assets live beside the
example. docs/examples/CMakeLists.txt accepts pure Tide packages without a dummy
C library, while packages with C sources still require their tide_<name> target.
The example now uses the Mesh3D alias and local directional, point and spot
lights, with a second directional fill. The example has native/web targets and
normal example-page staging. Package
contracts and final validation are in notes/render3d.md.

## City-exit driving and the orbit camera (2026-10-24)

After another report of cities pulling the player back, a fresh production
client walked from Amberhold's fountain into the countryside. The previous
edge test only started 115 m from one town, so coverage now includes the
whole street: all 22 road ends, on foot and in a car, from the square to
at least 160 m from the town centre. Twenty actual server/client trips cover
every city in both
modes, including townsfolk/traffic, 144 Hz clients, 50 ms one-way latency,
10 ms jitter and 1% packet loss; authoritative and predicted positions must
both leave, with continued verification. No remaining walking wall reproduced
in these tests or the refreshed production walking check.

The driving sequence found a further bug: walk backwards, become a car, then
press W. The camera could remain opposite the car because normalizing a
linear blend of opposite directions never rotates it. Driving input also
followed that camera, so W could command reverse or turn back toward town.
The camera now turns by a signed angle around the surface normal, including
a half-turn. W/A/D and the stick follow the car's heading while its camera
turns or looks elsewhere; S remains a brake and walking remains camera-relative.
Tap-to-go keeps its world-space destination. Both the antipodal camera and
sideways/backward driving-input regressions fail before their fixes.

Validation: all 19 Earth checks and its three unchanged benchmark pins pass
on native/web debug; the release web build passes. Native bounded four-region
captures and browser city exits cover the actual views and sampled controls.
Source `c5b26cf2` is published to the existing Earth project as release
`9529611c9a5d54169a59a1ccb23a8596b9564bb9054fc304b70bee187b17ba6c`;
the production client's embedded payload matches its bundle. Two live muted
Chrome clients start in Amberhold (WebGL) and Frostgate (WebGPU), walk backward,
become cars and press W immediately, without waiting for the camera to turn.
After 45 seconds both are in the countryside, moving forward (81/56 km/h),
still in the hosted room and showing two online players on one shard, without
renderer errors. The native four-region capture also exits Amberhold at
115 km/h. No hosting/service code or limits changed.

Final integration merges dev's independent protocol-19 session changes after
publishing this game release. Rebuilt Earth, its tests/benchmark, the complete
engine test executable and the shard-player fixture against that dependency;
all six selected CTests pass on native and web, including all 19 Earth checks
and unchanged simulation pins. The immutable production release above retains
its matching client/server runtime; this task did not redeploy protocol 19.

## Town-edge collision correction (2026-10-24)

The reported invisible boundary also reproduces without a shard border.
`city.tide`'s Local used an orthographic projection while Place used a tangent
plane. Repeated Settle calls pulled positions toward a town; cars treated
that correction as a wall and lost speed. Local now inverts Place, dividing
by the direction's component along the town's up axis (bounded away from
zero). The collision-free town-edge regression starts on foot and in a car
115 m from Pinecrest's centre and requires outward progress, and continued
car acceleration, across the town's collision boundary.

The zero/negative online count was separately reproduced after recovery of a
checkpoint plus newer departure records. The engine fix preserves cookies
and exactly-once logical membership across recovery (`notes/sharding.md`,
Border and recovery audit). The demo's counter is not clamped or replaced
to conceal that lifecycle error.

Published merged engine/game source `2848e7ce` to the existing hosting project
as release `0909a3821941f523d8a6780e213bb0acf310a1333cc003ba0d183a4c7cb0424a`.
The production client payload matches its bundle. Two live clients pass 75
seconds of walking on WebGL/WebGPU without leaving the shared room or renderer
errors, showing two online players on one shard. After both leave and the
idle minute passes, a fresh client walks with one online player on one shard.
Full validation and the distinction between this one-shard production world
and isolated multi-host border tests are in `notes/sharding.md`.

## Earth distance transitions, foundations and braking (2026-10-24)

Country trees now extend to 400 m, beyond the ordinary ground camera's
tree-top horizon, with coverage fading over 320–400 m and camera heights
200–300 m. Enumeration includes every relevant longitude cell, once even
near a pole. World positions and cell IDs stay fixed. The former 170 m
cutoff was in plain sight. Road centre stripes integrate coverage across
their width and fade unresolved dashes continuously rather than switching
them off at a one-metre pixel footprint.

All solid geometry, shadows and glows now test against the same analytic
sphere as the ground shader. The separate low-resolution, sunken depth hull
left objects and shadow cards visible through the actual curved surface.
Buildings extend their foundations below the whole footprint, keeping their
roofs in place; trunks also extend slightly below the surface. Car S/down
and backward stick input now brake independently of camera direction;
walking backward is unchanged. The driving hint names the brake.

All ten Earth checks and its three benchmark pins pass on native/web debug.
New checks exercise sampled S through a moving car until stopped without
turning, actual drawn foundation corners below the sphere, and a moving
240 Hz client with a 60 Hz server, latency and jitter for 65 seconds.
Bounded native four-region country/town/car captures and muted Chrome
WebGL/WebGPU landing/walking checks pass. Preview snapshots timed out twice;
browser checks use the repository's documented Chrome DevTools workflow.

The production server remains alive when the reported local fallback occurs.
A 240 Hz moving client reproduces a timeout with hosting's former 6,000/minute
incoming-packet cutoff. A 144 Hz client produced 6,455 session packets in a
steady minute: input and acknowledgement news can exceed the tick rate even
with redundant sends suppressed. The companion service change replaces the
minute blackout with a bounded, continuously replenished per-route allowance
(`tide-services/notes/managed-hosting.md`). No engine protocol change is needed.

Published source `4d6910dc` as Earth release
`277e6fbb4bac77e03c37fb37d9ddc17d52cb0a77747f6f5cdcdea169a671b08c`;
the production page's embedded client payload matches that bundle. The new
world `20d210d637b4d02d8d143dca09bc0388` runs and checkpoints on this release.
The hosting packet fix is deployed too; clients open before the restart need
to reload. The updated production client passes 75 seconds of continuous
walking on each of WebGL and WebGPU without leaving the hosted room or
reporting renderer errors; their final captures show online players on the
shared shard.

## Node and build dependency security updates (2026-10-23)

The site image pins `node:24.22.1-alpine`, including the October 21 Node
security fixes. Docs CI requests `^24.22.1` with `check-latest: true` so
future 24.x patches are selected instead of an older runner-cached version.
The live website already reported 24.22.1 before this change.

markdown-it advances from 15.0.2 to 15.0.3 (pathological parsing/rendering
denial of service) and Vite from 8.3.2 to 8.3.3 (development-server/editor
security fixes). Existing caret ranges are retained; the lockfile changes
only those packages and markdown-it's required argparse patch. No site content,
server API, language semantics or release-runtime generator dependency changed.

Validation with Node 24.22.1: Svelte check reports zero errors/warnings;
production build passes, retaining the allowed unstaged-example 404s; all 49
access/release/analytics/admin/telemetry/export/SEO/production HTTP tests pass.
The dependency audit reports zero vulnerabilities. The production Docker image
builds and reports v24.22.1. Workflow structural comparison and whitespace
checks pass. Browser/grammar coverage runs in the full native/web suites
recorded in `notes/testing.md`; no separate docs workflow was dispatched.

## Example startup smoke and late scrolling (2026-10-22)

Build run 39790751086 built the site and passed exports/SEO/HTTP checks, then
timed out at draw3d's "starts in view" assertion. Its log contains no example
status or frame geometry, so the hosted cause is not established. The unchanged
smoke passes locally on Windows and Linux Chrome 155, including a one-CPU Linux
run and a Windows run with 12x CPU throttling.

The test now reselects the example and keeps its viewport on screen while waiting
for automatic startup, covering late layout changes or scroll restoration after
the original single scroll. It still requires iframe.shown and actual draw calls
within the existing guards. An unavailable example fails immediately; a timeout
reports scroll position, viewport bounds, visible status and each frame's source,
document readiness, start function and draw count. No site/runtime behavior or
timeout changed.

A controlled delayed scroll-to-top reproduces the old exact 20-second draw3d
timeout with scrollY=0, its viewport below the screen and no frames; the revised
check passes the same probe. This demonstrates the test race, not proof of the
original hosted cause. The revised complete WebGL examples/gallery/playground
smoke, all five playground compiler integration tests, focused draw3d WebGPU
smoke and all seven exports/SEO/access/admin HTTP tests pass (Node 24.19.0).
The production build passes and Svelte check reports no errors or warnings.

Integration with origin/dev 3a880ea7 is clean. Its shader/math dependency change
was rebuilt into all staged docs examples, samples and standalone games before
rebuilding the production site. All seven HTTP checks pass again. The first
merged browser run passed every rendering/playground assertion but failed at
Windows profile removal (EPERM). Teardown now waits for the child's close event,
including inherited pipes, and awaits asynchronous profile removal with the
same five retries and 200 ms retry delay. Its five-second shutdown fallback is
unchanged. The final full WebGL smoke and five compiler integration tests pass
with that teardown. This task changes only the docs runner and plugin packaging;
full native/web engine suites were not rerun and no workflow was dispatched.

## Schedule display grouped by stage (2026-10-22)

The schedule guide groups Steer and Expire together in stage 1 and separates
successive stage groups, matching the CLI. It explains stable within-stage tick
order and Fire starting after Steer even while Expire runs. No language or
runtime behavior changes. Implementation and validation: schedule-and-threads.md.

## Simpler navigation and sample source links (2026-10-22)

Package sidebar entries now use just Box2D, Box3D, Newton, Rooms, Lobby,
Steam and Voice chat. Removed the Live examples index and the separate Duel,
Towers and Sumo walkthrough pages; the examples remain on their subject pages.
Every Samples card has a separate Source link to its game folder on GitHub's
`dev` branch, including Sand's `bench/sand` and the two distinct Sumo games.
References to removed walkthroughs now link directly to source. Markdown exports
retain all fourteen source links, with export coverage checking that none vanish.

Validation: production docs build and both development/production HTTP export
tests pass, including page/sidebar/link/anchor checks (Node 24.22.0). Unstaged
playable pages still produce the build's existing allowed 404s. Muted headless
Chrome checks at 1440 and 390 pixels confirm fourteen visible source links,
no horizontal overflow, and no page exceptions; screenshots were inspected.
The collaborative preview snapshot timed out twice, so these layout checks
used the repository's Chrome DevTools workflow. Game code is unchanged.

## Optional Opus voice package (2026-10-22)

Packages now lists `voice` as the sixth optional package, with its own sidebar
page for setup, push-to-talk, receive gain/mute, optional cost, platform and
global-audience limits. Audio links to it instead of deferring voice; the spec
separates the approved feature from provisional APIs/limits. The production
build passes; the documented sample is also compiled by an installed checkout
CLI. Implementation, validation and remaining device coverage are recorded in
`notes/voice-package.md`. No live demo or site infrastructure changes.

## Bundled JetBrains editor setup (2026-10-21)

Install, Editor setup, CLI and README now describe automatic installation into
existing standard JetBrains profiles, the plugin bundled with the CLI version,
missing LSP4IJ installation, restart/locked-file guidance and first launch for
new IDEs. Custom configuration/plugin paths remain manual and Marketplace
updates retain their independent channel. No site navigation, spec or product
UI changed. Production npm build passes on Node 24.21.0 with existing allowed
unstaged-example 404s. CLI/package and full native/web validation are recorded
in notes/cli-and-packages.md, Bundled JetBrains installation.

## CLI usage data, admin tab and privacy page (2026-10-21)

The site receives the tide CLI's anonymous usage data (CLI side:
`notes/cli-and-packages.md`, Usage data).

- **`docs/telemetry.js`** (`createTelemetry({file, now})`): SQLite through
  Node's built-in `node:sqlite` (`DatabaseSync`; no dependency). Checked in
  `node:24-alpine` (Node 24.22.0, SQLite 3.53.4) and locally on 24.21.0, with
  no experimental warning. `TIDE_TELEMETRY_FILE` (`/data/telemetry.db` in
  `fly.toml`, on the existing `access_requests` volume; `.svelte-kit/telemetry/`
  locally) names the database; WAL journal. One `events` table, `STRICT`:
  `hour` (receipt time as hours since 1970, so truncated to the hour), `install`,
  `command`, `target`, `version`, `os`, `arch`, `ci` (0/1), `ms`, `outcome`,
  `error`, `files`, `packages`, indexed by `hour`. No address, user agent or
  any other request data is stored.
- **`POST /telemetry`** (`handle`, before admin and releases in `server.js`
  and the Vite dev middleware): `application/json` only (415), body at most
  64 KiB (413, by header and while reading), `{"events": [...]}` of at most 100
  (400), 30 requests a minute per address (`Fly-Client-IP` on Fly, the socket
  locally; in memory, 10,000 addresses at most) (429). `validEvent` keeps an
  event only if every field is from the CLI's sets (`allowed`, the version
  pattern, a 32-hex ID, a boolean `ci`, an integer `ms` up to a day, `error`
  exactly when `failed`) and drops unknown fields; a batch with none valid is
  400 (the CLI's curl `-f` then drops it), otherwise 204, `no-store`.
- **Retention**: `prune` deletes rows before 13 calendar months back
  (`setUTCMonth`); `start()` prunes at once and every six hours (unref'd
  timer); `stop()` closes the database at shutdown.
- **Admin**: `createAdmin` takes `telemetry`; `/admin/api/telemetry?days=1|7|30|90`
  behind the same session (401 anonymous, 503 without a store or password).
  `summary(days)`: daily commands, active installs and failures; weekly
  (seven-day windows back from today) distinct installs; totals (installs in
  range, today, last 7 days; CI share); per-command runs, failures and
  installs; failures by command and kind; versions and OS/arch by distinct
  installs; successful `build` times by target at the nearest-rank median, p90
  and p99. `/admin/telemetry` ("CLI usage") follows the Analytics page's
  layout, refreshes every minute and sits between Analytics and Prototypes in
  all three pages' tabs.
- **Pages**: `docs/tools/telemetry.md` ("Usage data", in Tools) lists every
  field and value, the notice, opt-outs, the dev-build/`TIDE_HIDDEN` rules,
  queueing, the endpoint, retention and the settings folder. `/privacy`
  (`src/routes/privacy`, prerendered, in the sitemap with its own social card
  and SEO checks) covers the site's aggregate counts and the access form, CLI
  usage data, and the relay: checked against `relay/`, which keeps addresses
  only in memory (per-address connection counts while connected, lobby rate
  buckets for about a minute), never writes them to disk or logs, and passes
  ICE candidates so players connect directly or through Cloudflare TURN. A
  small "Privacy" link is in the docs pages' footer (under the pager) and at
  the bottom of the home page; the site had no global footer. `tools/cli.md`
  has a `telemetry` row and section; README has a Usage data section.
- `Dockerfile`'s COPY list, `.dockerignore`'s allowlist, and the deployment
  copies in `admin-http`, `seo` and `exports` tests include `telemetry.js`
  (the latter two also gained `prototypes.js`, which `server.js` imports).

Tests: `tests/telemetry.test.mjs` (in `npm run test:analytics`): field
validation for every allowed value and 26 invalid shapes; a summary over two
installs and two ranges with exact daily/weekly/totals/commands/failures/
versions/platforms/percentiles; hour truncation, 13-month pruning by `prune`
and `start`, and the table's columns; the HTTP handler's 405/415/400/413/204/
429/404 answers with no address or unknown-field text in the database or its
WAL; admin API sign-in, ranges and 503 without a store. `admin-http.test.mjs`
posts an event to the production `server.js`, reads it back through the admin
API and `/admin/telemetry`, and checks the stored bytes have no address.
A muted headless Chrome pass over the built site (scratch script, not kept)
checked the admin tab with 60 events at desktop and 390-pixel widths, the
privacy page, the docs page and the home footer, with no page exceptions.

Validation (Node 24.21.0): `npm run check` with no errors or warnings, the
production build (existing allowed unstaged-example 404s), `test:analytics`
25/25, `test:admin-http` 1/1, `test:seo` 3/3, `test:exports` 2/2,
`test:access` 8/8, `test:access-http` 1/1, `test:releases` 9/9.

Making it live needs a site deploy (the Docs workflow on `dev`) and a release
containing the new CLI; the volume needs nothing new.

## Prototype catalog from its own repository (2026-10-21)

The prototypes moved to `Tide-Engine/tide-prototypes` (`notes/repository.md`,
Other repositories), with their notes, cards and thumbnails. The site no longer
names any: `docs/prototypes.js` reads `prototypes.json` beside the server,
which that repository's `private_games` stages with the thumbnails and pages
under `static/prototypes/<id>/` (all ignored by git). Its ids make the public
roots `admin.js` lets through and the retired-alias patterns that `admin.js`
and the build's asset check refuse; the catalog page reads the cards at request
time and still keeps them out of client bundles, search and the sitemap.
Without the file the catalog is empty and `/prototypes/<id>/` is an ordinary
path. The Docker image takes the file when present (`prototypes.jso[n]`). The
Docs workflow checks out the repository with `PROTOTYPES_DEPLOY_KEY` and
refuses to deploy without it. Earlier entries below name game notes that are
now in that repository, and their fixed id lists are history.

Tests: `admin.test.mjs` and `admin-http.test.mjs` use stand-in cards
(`two-forks`, `paper-boat`, `lantern`), or the staged catalog's real games and
thumbnails when `docs/prototypes.json` exists, generating every retired alias
from the ids; a new case covers reading/validating the file and the patterns,
including none.

## AI game-author onboarding and Markdown exports (2026-10-21)

Added `/guide/ai` (setup, copy prompt and download controls) and
`/guide/ai-context` (compact agent overview), linked from Get started, the
introduction, first-game page and README. Project AGENTS.md/CLAUDE.md starters
and a plain starter prompt are served under `/ai/`; these describe game authoring,
not engine contributor ownership or merge rules. A portable `tide` skill is authored
under `docs/static/ai/tide`; `/ai/tide-skill.zip` adds the generated overview reference
and optional agents/openai.yaml. The UI prompt is read by the prerendered server
loader from the same static source, avoiding Vite's public-asset import warning.

`content.ts` exposes expanded page sources. `exports.ts` generates all 63 public
page Markdown downloads (`/index.md`, `/guide.md`, `/game/commands.md`, etc.),
`/llms.txt` from navigation, `/llms-full.txt` excluding the spec, and
`/llms-full-with-spec.txt` preserving its decided/provisional/open distinctions.
Sources/code are shared with HTML; includes expand to real code, website controls
are removed, page anchors remain valid and bundles have unique internal anchors.
Metadata identifies the Git revision, clean/modified/unknown state and a content
fingerprint; downloads explicitly are website-source docs, not a release archive.
No CLI release bundling or automatic update of a game's pinned files is implied.

Exports and ZIP prerender at build time and serve from a copied adapter-node
deployment without Git, repository sources or node_modules. Unknown export pages
return 404. Vite intercepts known Markdown downloads before its raw-source file
middleware. HTML normalizes `.md` only for known documentation routes, preserving
static AGENTS.md/CLAUDE.md download names and query strings. Public HTML advertises
its Markdown alternate and llms index. No MCP service or new dependency was added.

Five fresh Luna/Claude game trials informed narrow guide corrections for screen
axes, player identity versus UI seats, filters, test sizes and evidence checks.
Inputs, output sources, reports, parent corrections and native/WebGL/WebGPU probes
are recorded in `notes/ai-onboarding.md` and its evidence folder. The overview download
uses `TIDE.md`, matching the starter instructions' local lookup; server.js restores
that attachment header for the prerendered file because adapter-node does not retain
the endpoint's custom download headers. The reusable skill
passes quick_validate.py. The exact published bounded input script was executed
with this checkout's starter game after correcting its first frame to one.

Validation uses Node 24.21.0 and LLVM 23.1.2: Svelte check has zero warnings/errors;
the production build passes with existing allowed unstaged-game/example 404s.
`test:exports` tests development and a source-free production deployment, every
page/code block/inline code/link/anchor, both offline bundles, ZIP membership/CRC,
static starters, and rejection of unknown exports. Its Windows teardown stops the
server before removing its working directory. Production desktop/mobile Chrome
checks verify clipboard contents, downloads, layout and no JS exceptions. All seven
export/SEO/access-form/admin production HTTP checks pass.
The Docs workflow now runs test:exports after its production build. No CI or site
deployment is dispatched by this task; hosted/other-platform checks remain separate.


## Empty scene shorthand (2026-10-20)

The Scenes page and decided spec document `scene Name;` and `local scene Name;`
as complete empty declarations equivalent to braces. The Main example uses the
short form. Production docs/grammar validation is recorded in notes/language.md.

## Double Position correction documentation (2026-10-20)

Views and the spec document Position on double scalars/vectors, add a custom
large-world position example, retain float rendering and describe correction
precision without changing Rotation or the existing smoothing rules.
Production build/grammar validation: notes/language.md.

## Double math and matrix completion (2026-10-20)

Basics, Math and the spec now describe complete existing component-wise double
math, binary64 constants, double matrix types/builders/conversions, CPU/GPU
boundaries and accuracy limits. Prior deferrals of trig/matrices are superseded;
double noise, double quaternions and automatic camera-relative rendering remain
separate. Production/docs grammar validation: notes/language.md.

## Double numeric documentation (2026-10-20)

Basics, Math, Text and lists, JSON, Input, Determinism and the spec document the new
binary64 scalar/vector values. They keep defaults and float rendering APIs clear,
show subtract-before-narrowing for large coordinates, describe full precision
text/JSON/input and distinguish the owner-approved types from first-build
conversion/wire choices and the deferred double math/rendering work. Production
build and all 268 shared grammar cases pass; no site deployment or CI dispatch.
Compiler/runtime validation: notes/language.md.

## Shared player ceiling documentation (2026-10-20)

The language settings table, Matches player-count section and spec report the
owner-approved 65,536 maxPlayers ceiling, shared with dedicated connections.
Matches distinguishes per-match capacity from the host's aggregate capacity;
defaults and the existing layout/restart and workload-scaling guidance remain.
Compiler help agrees. Validation: production docs build passes; networking
and compiler validation are recorded in notes/netcode.md.

Recorded containers (2026-10-19): Events, Functions and the spec describe
read-driven capture, ordinary copy/borrow rules, event-turn/tick-end/confirmed
timing and current attached local state. The old omission/error and open-item
statements are removed. Provisional codec/identity details remain distinguished
from the owner's decided behavior. No navigation or deployment changes.
Validation: notes/language.md.

Query local fields (2026-10-19): the decided spec and Views, Functions, Events
and Systems describe current attached local reads, mutable bindings, helper
capabilities and verified/recorded match timing. Views includes the approved
MarkDead example. Remaining local-world component/query lifetime restrictions
stay explicit. No navigation/deployment change. Validation: language.md.

Recorded-owner event filters (2026-10-19): Events replaces the manual Owner /
Session guard workaround with with/without ownership, including verified,
replay and Shown/Hidden endpoint behavior. The decided spec records the owner's
event-turn rule and the remaining local-world/query restrictions. No navigation
or deployment changes. Validation is in notes/verified-and-local-handlers.md.

Mutable World.Set overlap (2026-10-19): Systems, Functions, Events and the
decided spec describe owner-approved active-binding replacement through
helpers, captured read-only/copy values and ordinary subsequent write-back.
The stale helper-overlap sentence on Systems is corrected too. No site
navigation or deployment changed. Validation is recorded in notes/language.md.

Editor setup discovery (2026-10-18): moved the single Editors sidebar entry
into Get started, between Install and Your first game, labelled Editor setup.
The route stays /tools/editors for existing links. Its opening table links
each editor's instructions, shows tide ide commands alongside package-manager
choices and names the official public repositories. The introduction explains
copying the generated configuration, choosing one install method, the terminal
plugins' MIT licensing, separate tidels installation and current non-MELPA
availability. The detailed configuration examples remain in their sections.
Install now has an editor-setup section and accurately limits automatic
extension installation to the VS Code family. Your first game and README
also link directly to setup. No plugin, CLI, language or licensing behavior
changed; no public plugin export needs updating.

Validation: production npm run build passes with Node 24.21.0, including the
existing link/anchor/sidebar checks and allowed unstaged-example 404s. One-off
checks of generated HTML, navigation and search.json confirm the sidebar order,
unique editor route, links to both terminal-editor sections/public repositories,
visible MELPA status, introductory setup links and searchable chooser section.
git diff --check passes. No persistent text-mirroring test, CI dispatch or
deployment was added.

Standalone editor distribution (2026-10-18): README and Editors
now have package-manager examples for the public MIT tide-emacs and
tide-vim repositories, including package-vc-install, vim-plug and lazy.nvim.
They distinguish direct Git installation from the prepared, not-yet-submitted
MELPA recipe and the archive's one-month/public-maintenance and human-review
requirements. The owner approved editor-only MIT; both standalone repositories
are published and their package-manager installs verified. Bundled-mode links
also point to the public copies rather than private engine source paths.
The merged production docs build passes on Node 24.21.0 with existing allowed
unstaged-example 404s. No deployment or CI was dispatched. Implementation and
validation are recorded in notes/editors.md.

Installed terminal editor setup (2026-10-18): the CLI page has an ide section
and command-table entry. The Emacs and Vim/Neovim sections now start with
`tide ide <editor>`, explain where to copy its output, matching bundled server
paths, automatic/manual connections and moving the installation. README and
the tool READMEs point to the same helper; manual source-checkout instructions
remain in the tool READMEs for contributors. No navigation or language-spec
change is needed. The production docs build passes with Node 24.21.0 and the
existing allowed unstaged-example 404s. CLI/editor/packaging validation is in
cli-and-packages.md. No deployment or CI was dispatched.

Terminal editor setup (2026-10-18): Editors and the repository README now link
the new manually installed Emacs mode and Vim/Neovim runtime, with copyable
configuration and tidels selection. The page distinguishes LSP client support,
unadapted clickable lenses and IDE-only embedding from basic terminal editing.
No release installation or tide editors behavior changes. The production docs
build passes on Node 24.21.0 with the existing allowed unstaged-example 404s;
editor-host checks and remaining coverage are in notes/editors.md. No deployment
or CI was requested.

Fly host loss (2026-10-17): the site was down. Its one machine (82d1990b071698,
release 291) sat on a fra host Fly reported unreachable after its 05:15 UTC
host-restart incident ("a small number of hosts remain degraded or offline").
A deploy at about 10:00 (v292, Docs run 39023241585) failed at its Deploy step
on that host. A machine on a dead host can't be cloned, and its volume can't
be attached elsewhere. Recovery: a new `access_requests` volume
(vol_4m3mm6odj5eo97gv, fra) from the latest daily snapshot
(vs_yGmLzgNyzwn9U19bZabym, about 18 hours old); the dead machine destroyed
(`machine destroy --force`); a machine run from v291's image on the new volume,
with fly.toml's env and the `app` process-group metadata. The Docs workflow
then deployed dev (run 39040810696, release 293) onto it in place, with one
machine and a passing health check. Its first attempt timed out in the docs
browser test (`draw3d: starts in view`, 20 s); the rerun of the failed job
passed. The old volume (vol_4qle7yl3xx90wd6r) is kept: access requests and
analytics written after the snapshot exist only on it, if the host comes
back. Delete it once that's settled. The local `fly.exe` points to a
`flyctl.exe` that a self-upgrade left renamed to `flyctl.exe.old`.

Focused CLI help (2026-10-17): tools/cli.md and the README now describe the
compact command overview, command/argument topics, scoped lookup and --help/-h
command aliases. CLI behavior and validation are recorded in cli-and-packages.md.
No language semantics, site navigation or deployment changed.

Scene visibility unification (2026-10-15): Scenes, State visibility, language
basics and the spec use ordinary root Visibility groups for scene audiences.
They describe scene/entity/component intersection, live shared updates,
server-only scenes with Audience.None, local placement and root policy present
before initialization. Separate SceneVisibility and scene player-membership
APIs are removed. Spec Decided records the approved scope model; Provisional
retains the API/loading details. This supersedes older scene-membership API
descriptions below. Production docs and 244 shared grammar checks pass with
Node 24.21.0. No deployment or CI was requested.

Subscription hosting guide (2026-10-15): managed hosting now documents the
approved monthly included allowance, separate purchased credit, opt-in prepaid
extra usage, shared purchase cap, cancellation and billing controls. Public
launch pricing remains undecided; the configured EUR 20 plan is sandbox-only.
The production docs build passes; console/provider checks are in managed-hosting.md.

Folder deployment guide (2026-10-15): the CLI/managed-hosting pages now start
with `tide deploy`, explain automatic folder-named project creation and the
portable `tide.deploy.json` target, explicit relinking and failed target checks.
The credit guide points to Add credit beside the balance and explains sandbox
labels and unavailable payments. Console implementation/validation is recorded
in managed-hosting.md; no docs UI or routing changes.

## Visibility language documentation (2026-10-15)

Added `/game/visibility` to the Simulation sidebar with practical shared-group,
entity, whole-component and live-audience examples; chunk/player/deck use
cases, including public Time.seed/default Random versus an authoritative private
shuffle seed; local availability versus true lifetime; and current custom-event,
public-singleton, task and Resident limits. Scenes and Networking now describe
per-recipient projection rather than the previous whole-world-only warning.
Events, Local state and C hosts document Shown/Hidden, frame endpoint
reconciliation (including transient add/remove/re-add coalescing and canceled
prediction restoration), rebuild-safe resource preparation, arrival initialization,
per-listener transitions and recipient lifecycle journal callbacks. The spec
keeps owner-agreed scope/lifecycle separate from provisional API names and
implementation choices. Ordinary Transform parenting does not inherit policy. Scoped derived placement
anchors preserve permitted Transform subtrees across hidden parents; nonspatial
subtrees receive no blanket placement disclosure. Networking, Matches and Commands
qualify full-world page snapshots/host migration/command replay, and document
recipient logical baselines, server-only commands, normalized remote input history
and refused partial-world host promotion. The practical FPS guidance explicitly
identifies Box2D/Box3D public Physics collider/rewind lists as requiring
visibility-aware package integration; omitting Resident does not protect those
ordinary public copies.

`npm ci` installed pinned docs dependencies. Node 24.21.0 runs the shared
grammar tests (244/244), production docs build and SEO checks (3/3)
successfully, including the new visibility route, sitemap and social image. Prerender
prints expected 404s for unstaged example pages in this checkout; the build
still exits successfully. Native/web engine integration validation is tracked
in the lifecycle/netcode notes. No docs deployment or CI was requested.

Final integration with `origin/dev` `2c6de193` preserves the visibility guide,
managed-hosting guide, both sidebar entries and their separate spec contracts.
The merged production docs build and all three SEO checks pass with Node
24.21.0, including page/link/anchor validation, both routes' metadata, sitemap
entries and social images. The existing allowed unstaged-example 404s remain.

## Hosting console navigation and DNS (2026-10-15)

The owner requested a Console menu entry on tide-engine.dev, clarifying that
the homepage itself remains the engine site. Header.svelte links Console to
https://console.tide-engine.dev/ in both desktop navigation and the mobile menu.
No homepage redirect or apex DNS change was made. Validation: Node 24.16.0,
Svelte check with zero errors/warnings, production build and all three SEO tests
pass. Desktop and 390-pixel mobile browser checks confirm the link target and
visible menu entry with no horizontal overflow. The collaborative preview
became unavailable during resizing, so the mobile check used muted headless
Chrome. No new persistent test was added for the two navigation anchors.

Using the installed synced Cloudflare skill and the owner's browser OAuth,
registered the official Cloudflare API MCP with DNS read/write and account/zone
lookup scopes. The active tide-engine.dev zone had no console/play records.
Created DNS-only A/AAAA records for both subdomains pointing to tide-hosting
(66.241.125.185 and 2a09:8280:1::1b8:4b3a:0), TTL 300, and registered both Fly
managed certificates. Added the Fly-provided console ACME CNAME for independent
DNS validation. Existing apex/www records are unchanged. Play HTTPS is verified;
console issuance subsequently completed with an active Let's Encrypt certificate.
Both custom-domain `/health` requests return HTTPS 200 with `{"ok":true}`, and
the console homepage returns 200 with GitHub sign-in. No provider login/payment
was performed during these probes.

Source 2ca71d1d deployed directly to tide-website as release 282, image
deployment-01M501F063DS5S441CCCWYX27T, with its existing machine/volume and a
passing health check. The public homepage now has the Console link; muted
headless Chrome verifies the live desktop and mobile menu target with no
horizontal overflow. No CI workflow was dispatched for this navigation change.

Managed hosting guide (2026-10-15): multiplayer/hosting.md and the docs sidebar
describe login/deploy, server-only bundles, Simulation ID admission and lifetime/
save controls. The account dashboard is served by hosting/ on a separate origin
from game pages and the existing docs app. GitHub OAuth/Stripe integration and
Fly configuration do not deploy or add billing to the docs server. No extra
main-site header navigation or fake account data was added. Contracts, screenshot
validation and launch requirements are recorded in managed-hosting.md.
The browser compiler receives the same source toolchain identity through CMake
as native tools, rather than using the fallback unidentified-toolchain value.

## Playground compiler ABI and Docs toolchain (2026-10-14)

Run 38555232799 exposed the cause hidden by the earlier generic timeout:
`WebAssembly.instantiate` rejects the compiler's env.saveSetjmp function import.
Docs installed Ubuntu's Clang 18.1.3, whose Wasm setjmp lowering still requires
Emscripten helpers. The local Clang 23.1.2 build used WASI libsetjmp without
those imports. Startup time was not the demonstrated cause of either hosted
failure; the preceding readiness/diagnostic change made this error visible.

Docs now reads TIDE_LLVM_VERSION from cmake/LLVM.cmake and installs the same
LLVM major through apt.llvm.org as the main Build job, setting LLVM_ROOT for
both the web build and its native tidec host. Installation uses Bash pipefail
and logs the selected compiler version. Triggers, suite/deploy gates and
publication behavior are unchanged.

Staging compiles and inspects each tool's actual Wasm imports against the
pinned browser WASI shim: callable wasi_snapshot_preview1 functions, plus only
env.memory for tidec. Unsupported imports fail with the tool/name/kind and
the LLVM setup fix. The locally built tidec is checked before downloads or
asset writes; downloaded Clang/LLD are checked before packaging. No guessed
JavaScript setjmp implementation or new runtime function is supplied.

The new integration regression submits a valid module importing env.saveSetjmp
to the real staging process and pins its early rejection. A separate two-file
setjmp/longjmp program compiled with installed Clang 18.1.8 reproduces that
actual unsupported import and is rejected too. LLVM 23's release compiler,
Clang and LLD pass staging; all five compiler/staging tests pass.

Validation: Windows Clang 23.1.2 and Node 24.19.0; all 2,286 native debug tests
and 2,249 web debug tests pass, including native GPU and WebGL/WebGPU. Actionlint
1.7.12, exact LLVM setup comparison with the main workflow, extracted Bash
syntax checks, the production docs build and `git diff --check` pass. The build
retains its existing allowed unstaged-example placeholders. The owner requested a new Docs
workflow after merge to validate Linux setup, all staged examples and deployment.

Hosted confirmation: requested [Docs run 38557265795](https://github.com/Tide-Engine/tide-engine/actions/runs/38557265795)
on 7333e64c passed and deployed successfully. Both web and native-host CMake
configuration select Clang 23.1.2. The full grammar/access/release/analytics,
SEO/HTTP and examples/gallery checks pass, including the playground's complete
WebGL smoke and all five compiler/staging tests. Compiler tools were ready in
3.3 seconds; compilation, preserved state/new defaults, syntax recovery, reset
and phone layout all pass. Fly deployment completed successfully. This confirms
the Linux toolchain correction; no failed-job retry or extra workflow was needed.

## Playground startup test guard (2026-10-14)

Run 38552733008 built the site and passed its SEO/HTTP and preceding game
checks, but the first playground edit hit the browser smoke's generic 20-second
guard. The log omitted the page's status and handled compiler diagnostics, so
it does not establish whether startup was slow or a compile/load error occurred.

The playground smoke now gives the initial compiler-tool download,
decompression and Wasm-module compilation a separate 120-second readiness
guard. Once the worker reports checking/compiling/linking, the existing
20-second build/apply guard starts. Later builds keep their original bounds.
Unexpected compiler/preview failures end successful-build waits immediately
with the page's status and diagnostics; timeout reports include those too.
Repair waits ignore the old error still visible during the input debounce.
Expected syntax errors still exercise diagnostics and last-good rendering.
Startup elapsed time is logged. No assertions, game/runtime behavior, workflow
gates or automatic retries changed. The guide explains first-build startup.

Validation: this checkout's release playground is staged with Clang 23.1.2;
Node 24.19.0 passes all four real compiler integration tests. The focused
production browser smoke passes on WebGL and WebGPU, including state migration,
syntax errors/recovery, focus, reset and phone layout. An isolated server probe
delaying compiler payloads by 21 seconds reproduces the old 20-second timeout
with status Loading compiler; the revised smoke passes with tools ready after
22.7 seconds and the unchanged build guard. An injected clang.bin HTTP 404
fails immediately with its diagnostic instead of timing out. Probe files are
removed. Svelte check has zero errors/warnings; the production build and
`git diff --check` pass, with existing allowed unstaged-example placeholders.
The whole examples/gallery smoke and other host platforms were not rerun;
the original hosted failure's cause still requires its next diagnostic log.
No CI was dispatched or site deployed.

## Browser playground (2026-10-14)

The owner requested a docs page for editing a running game and hot reloading
entirely in the browser. `/guide/playground` is in Get started and linked from
the introduction. Its Markdown explains the experiment and current limits;
`Playground.svelte` supplies the editor/preview at its explicit marker. Source
comes directly from `docs/playground/demo.tide`, the same file compiled into
the initial preview. The page starts that small build immediately and downloads
the compiler only on the first edit/Compile request. Auto reload waits 700 ms
after typing. Ctrl/Cmd+Enter compiles, Restart runs the last successful build
fresh, and Reset code restores the original source and starts it fresh. Reset
also returns the editor to the top. Builds do not take keyboard focus away
from the editor. Stale compilation results are discarded and subsequent edits
are queued; errors leave the last successful game running. Leaving the page
terminates the compiler worker and disposes its frame through the keyed page.

The compiler is the checked-in Tide transpiler compiled to WASI, with its normal
parser/checker/codegen, shaders, layout metadata and importers. The parser uses
WASI's libsetjmp with native Wasm exception handling. Browser-only host glue
provides a failing popen/pclose rather than starting curl. The worker's pinned
WASI filesystem shim hosts it and Clang/LLD 22.1.8 (CppStudio's wasm-clang-runtime
v0.1.0, SHA-256 checked). Generated game C and the standard reload host compile
with strict float contraction disabled and ordinary Wasm SIMD/atomics, then
link the checkout's release engine/platform archives and pinned wasi-sdk 24 C
runtime. This introduces no interpreted Tide subset, game/runtime ABI change,
compiler language change, remote build endpoint or build-service dependency.

`cmake --preset web-release -DTIDE_DOC_PLAYGROUND=ON`, then
`cmake --build --preset web-release --target docs_playground` builds/stages the
bundle in ignored `docs/static/playground/generated/`. Run `npm ci --prefix docs`
first for the shim license. TIDE_DOC_PLAYGROUND defaults to TIDE_DOC_EXAMPLES,
and docs_examples depends on docs_playground on web, so the existing requested
Docs workflow stages it and runs its checks without a separate deployment job.
On native, the option builds only tide_playground_demo for ordinary hidden
captures. The script caches hash-checked third-party tools in build/playground-tools,
packages the Tide/WASI and matching Clang headers and libraries, and ships the
toolchain/importer/shim notices. Generated payloads use explicit gzip inside
`.bin`, avoiding static hosts' automatic Content-Encoding treatment of `.gz`.
The worker verifies the exact compressed bytes against its manifest before
decompression. The compressed payload total is about 25.2 MiB (13.04 compiler,
7.34 linker, 1.04 transpiler, 3.80 headers/libraries); the initial game is separate.
Local warmed small-game compilation takes roughly 1–2 seconds, excluding this
first download and module compilation; this is not a cross-device timing promise.

Scope: one editable Tide file and a solo match; no asset upload, package resolver,
native-only integrations or full IDE/LSP. The actual compiler supports the normal
language and procedural drawing/shaders. Asset filenames must exist in the
virtual filesystem. The preview has noindex and uses the site's existing
cross-origin isolation, with WebGL/WebGPU selection passed from backend=.
Multiplayer web reload still closes connections, as before. Product-wide
hosted-match tick budgets remain unimplemented, not a playground guarantee.

Validation: Node 24.16.0; full native debug 2,286/2,286 and web debug
2,249/2,249, including GPU backends and the existing reload checks. The browser
pipeline's four Node integration tests compile a real game, inspect its reload
exports, recover from a source syntax error, change a component layout and
report missing assets. `test:examples` now runs those after its browser smoke.
Its focused playground fixture on WebGL and WebGPU compiles source locally,
restarts a counter at 37, retains 37 through adding a field defaulted to 7,
checks editor focus, verifies source diagnostics while rendering continues,
repairs the source and resets it. It also checks the phone layout. The
collaborative browser independently retained 56 bounces and initialized the
new field to 7, with syntax errors leaving that build active. Native hidden
390×350 capture verifies the same source. Svelte check is warning/error-free
and the production build passes with existing allowed missing-example pages.
All three production SEO checks pass, including the new page's metadata and
social image. Final desktop/390-pixel phone test captures were visually checked;
the phone capture waits for the existing sidebar's closing transition.
Real phones, Safari/Firefox, other OS builds and Android are not exercised;
no CI dispatch or site deployment is part of this task.

Removal (2026-10-15): the owner deleted Elsewhere, Copper & Coil, HOT SWAP,
DEADWEIGHT and SWINDLE. Their sources, assets, tests, game notes, build
targets, catalog cards and public-id registrations are removed. Their
implementation and validation records remain in git history. Former public
pages and assets are ordinary unknown paths; no compatibility routes remain.
Validation: native/web debug configuration with prototypes enabled succeeds;
the removed games have no targets or registered tests. Node 24.21.0 passes
the production docs build, zero-warning Svelte check and all nineteen
analytics/admin/production HTTP checks. Former pages, thumbnails, WASM,
packs and publisher PDFs return 404, including encoded ids; the five
remaining catalog cards and their public assets retain their serving tests.
Source, static and packaged directories are absent; note references and
`git diff --check` pass. No engine/compiler/runtime changes, CI or deployment.

NIGHT ROUTE removal (2026-10-13): the owner scrapped the delivery prototype
after playtesting. Its source, tests, build targets, game note, catalog card,
public id, asset-gate entries and thumbnail are removed, including the local
staged page. Production HTTP checks require its former page and thumbnail
to return 404. The five remaining prototypes keep their existing serving
contract. No site deployment or CI dispatch is requested.
Validation: the production build and all nineteen analytics/admin/production
HTTP checks pass with Node 24.16.0; the former NIGHT ROUTE page and thumbnail
return 404, and no catalog card or staged copy remains.

SKYWORKS removal (2026-10-13): the owner scrapped the prototype. Its catalog card,
public id, asset-gate entries, thumbnail and test registrations are removed;
its source/build targets and game note are removed too. The existing catalog
remains unchanged. No deployment or CI dispatch is requested.
The production build and eighteen analytics/admin tests pass; the production
HTTP test checks the removed SKYWORKS page and thumbnail return 404.

## Input prediction controls (2026-10-13)

Input documents owner-approved Predict()/[DontPredict] with action-reset and
computed-fade examples. The spec separates their agreed availability from
first-build ordering, capabilities, attribute placement/conflicts and client-only
semantics. Functions, Tasks and Editors include the new input body. Docs explain
normal bool .down history, guessed-edge suppression, immediate real actions and
the unchanged authoritative missing-input rule and 0.15-second guess cutoff.
No site deployment is part of this task.

Validation: full native/web suites, grammar and production docs build pass;
counts and remaining platform coverage are in notes/language.md.

FOLDLINE catalog addition (2026-10-12): the new first-person 3D cooperative
portal prototype adds `foldline` to the server-only catalog, public root and
outside-root asset gates. Its page stages at `/prototypes/foldline/` through
`foldline_page`, collected by `private_games`. The authenticated catalog
describes its luminous atrium, linked portal views and resonance-cube puzzles.
Admin and production HTTP checks include its public HTML/assets, encoded
paths, stale outside-root copies and omission from public discovery. Game
contracts and completed validation are recorded in `notes/foldline.md`.
The analytics/admin unit suite passes 18/18 with Node 24.21.0; Svelte check
reports zero errors or warnings after restoring the declared dependencies.
The production docs build passes with the existing allowed 404s for unstaged
example and game HTML. Rebuilding with the final FOLDLINE page and gameplay
thumbnail passes; the production HTTP prototype check passes for all five
catalog ids. Staged and packaged FOLDLINE HTML and thumbnail bytes agree.

Inside Out 3D revision (2026-10-12): the existing catalog now describes
miniature 3D rooms with low walls and soft shadows. The fixed orthographic
view, its layouts (nine since 2026-10-12), online two-seat rules, recursive passages
and audio are preserved. Game-only geometry, shadow mapping and SSAO use
existing rendering APIs. Public routes and catalog authentication are unchanged.
Current validation and deployment evidence are recorded in `notes/inside-out.md`.

Source `d2da43a1` deployed to the existing Fly site as release 264, image
`deployment-01M4PHAKNDKRHZZ2MGVTEA16JV`, with passing machine health checks.
All four public prototype pages and thumbnails match the production package.
Inside Out uses the final 3D renderer and refreshed gameplay thumbnail.
Local two-browser WebGL/WebGPU play, site build and HTTP checks pass; no CI
was dispatched. The downloaded public 3D page also passes the full two-player
WebGPU fixture through the production relay in 99.6 seconds; the collaborative
preview reloads its title screen without console errors.

Inside Out nested-box revision (2026-10-11; 2D presentation superseded): the existing catalog now describes
starting inside nested rooms, varied shapes and offset doors, spatial planning
and movable self-containing boxes. Its gameplay treatment is a painted tabletop model
with two small robots (`notes/inside-out.md`). Public serving and catalog
authentication remain unchanged; Underfoot, Inside Out, CRACKED and Two Forks
are retained. Game-specific contracts and evidence are in `notes/inside-out.md`.

Integrated through `origin/dev` `c70a0c22`: all 64 playable release pages were
rebuilt/restaged and agree with the production package, as do all four
prototype thumbnails. Check has zero errors/warnings; 227 grammar, eighteen
analytics/admin and five production HTTP/SEO/access tests pass. Production
build and full WebGL example/gallery smoke pass. Inside Out native/WASI and
both two-browser GPU backends pass; exact asset hashes are in its notes.
No CI was dispatched.

Source `8c5bdf6d` deployed directly to the existing Fly site as release 263,
image `deployment-01M4PF2HHN71TH2ZJ2C4S8M4XF`, with passing health checks.
All four public prototype pages/thumbnails match the package. Inside Out's
downloaded page passes two-player WebGPU play through the production relay
in 47.7 seconds. The collaborative preview displays its updated title screen.

Inside Out catalog addition (2026-10-11): the owner's two-player online puzzle
prototype adds an eighth server-loaded card, `inside-out`, with a warm miniature
workshop description. `inside_out_page` stages at
`static/prototypes/inside-out/`, collected by `private_games` when
`TIDE_PRIVATE_PROTOTYPES` is enabled. Its public URL is
`/prototypes/inside-out/`; the catalog retains admin authentication.
The public-root/retired-alias patterns, build asset gate and existing admin/HTTP
tests include the id, with public game/assets and omission from Samples, search
and sitemap. Encoded public HTML checks now cover all eight games. Game rules,
content and gameplay validation belong in `notes/inside-out.md`.
Validation: all 18 analytics/admin unit checks and five production
SEO/access-form/admin HTTP checks pass with Node 24.21. Svelte check reports
no errors or warnings; the production site build and complete WebGL
example/gallery rendering smoke pass with all games staged, including the
initial isometric Inside Out page and gameplay thumbnail. The browser
gameplay tests are recorded in `notes/inside-out.md`; deployment is a separate
step using the existing Fly site.
After merging `origin/dev`'s confirmed-frame/compiler and user-documentation
changes, every release page was rebuilt and restaged. Site check/build, the
five production HTTP/SEO tests and complete WebGL example/gallery smoke pass
again with the merged docs and current prototype.

Delayed initialization and switch expressions (2026-10-11): Basics explains
explicitly typed delayed locals, read-before-assignment and once-only
initialization, when mut is needed, switch value syntax, final fallback,
compatible/contextual arm types, scopes and precedence. The spec separates
the owner's approved design from implemented provisional details and the
unbuilt patterns/guards. All 219 grammar checks and the production docs build
pass, using the existing allowed placeholders for unstaged game/example
pages. Compiler/editor/GPU validation stays in their subsystem notes.

Enum count and cast guidance (2026-10-11): Basics documents `EnumType.Count()`
as the compile-time number of declarations, including aliases and a member named
`Count`, and shows explicit conversions plus advancing/wrapping with `%` for
valid, consecutive zero-based enum values. It explains why sparse/negative/aliased
values need a different traversal. Editors documents count completion/hover and
the replacement spelling in parenthesized-cast diagnostics. The spec marks the
owner's count/conversion decisions as decided; `Values()` remains an open,
unimplemented proposal. `npm run build` passes with the existing allowed
missing-example 404s. No site deployment was requested.

Contextual enums (2026-10-11): Language basics and the spec document the
owner-approved `.Idle` spelling, expected-type contexts and qualified spelling
for missing context or ambiguous overloads. Editors documents expected enum
preselection and leading-dot member completion. The shared grammar recognizes
shorthand without changing leading-point floats or ordinary member scopes;
all 217 grammar tests and the production docs build pass after merging dev.
No deployment.

Automatic texture compression (2026-10-11): Assets, Meshes and textures, and the spec explain automatic eligible color BC1/BC3 assets, lossiness, exact Raw/RGBA fallback, prepared mips and bounded whole-image GPU residency. They distinguish GPU savings from the current pack-size increase and unbuilt mip streaming. Implementation evidence and final validation are in `notes/textures.md`.

Sample playback hints (2026-10-11): Editors clarifies that inlay parameter
labels describe written literals; omitted defaults and named arguments have no
label. The production docs build passes with the existing allowed missing-example
placeholders. Checker and editor regression details are in `notes/editors.md`.

Editor review (2026-10-11): the Editors page clarifies Restricted Mode's user
setting and PATH exclusions, including symlinks/junctions. The docs production
build and all 215 shared grammar checks pass; implementation, regressions and
remaining editor UI coverage are recorded in `notes/editors.md`.

Editor host follow-up (2026-10-11): Editors now explains that replacement runs
wait for process cleanup, terminal close stops a run, and unconfirmed cleanup
reports a corrective error. The production docs build passes with the existing
allowed missing-example placeholders. Actual editor-host evidence and remaining
cross-platform coverage are in `notes/editors.md`.

Skinned draw batching (2026-10-10): Animation and the spec clarify that each draw captures its current pose and consecutive compatible imported-model draws can batch even with different poses. Later pose edits and samples preserve prior captures. The proposed explicit independent-pose instance-list API remains unbuilt; no syntax changed. Renderer and shader implementation details stay in their subsystem notes. The production docs build passed with the existing allowed missing-example placeholders; no deployment was requested.

Web release payloads (2026-10-10): CLI and Assets explain compression inside a self-contained release page, built-in decoding, unchanged decoded asset values and readable/raw debug or watched pages. The implementation and generation/freshness requirements are in `notes/web.md`.

Release size (2026-10-10): Assets and the spec explain conservative omission of unreferenced asset declarations from standalone Tide-only release builds, including retained helper/type-default references, whole glob collections, unchanged validation and C/C++/prebuilt/custom-host/hot-reload exclusions. The CLI page describes native linker removal of unreachable code/data and stripped debug symbols, with runtime references and required exports preserved. The production docs build passed; missing generated game/example pages used the existing allowed placeholders. No deployment was requested.

Media formats (2026-10-10): Assets has a format/representation table covering images, models, audio, text and bytes, with build-time imports separated from runtime Decode. Assets, Audio, Editors and the spec document JPEG/TGA/BMP and MP3/FLAC, variant/budget limits, unsupported alternatives, required glTF extensions and optional uncompressed fallbacks. MP3/FLAC conversion explicitly trades compressed source size for PCM pack/RAM use; Vorbis remains the streaming choice. The audio spec's stale 48kHz conversion and built Clip.length claims are corrected to the implemented source-rate behavior and absent property. No site deployment was requested.

Degree literals (2026-10-10): Basics, Math and the spec document lowercase
decimal `deg` literals as ordinary float radians, converted at compile time
after reading their binary32 degree value. They cover fractions, exponents,
underscores, unary minus and `quaternion.Euler(0, 180deg, 0)`. The shared
TextMate grammar gives the entire literal the float scope, including in docs
code fences. The grammar suite and production docs build passed.

Quaternion Euler overload (2026-10-10): the Math page and spec document both
`quaternion.Euler(float3 radians)` and `quaternion.Euler(x, y, z)`. Each scalar
angle is in radians; the scalar form equals `quaternion.Euler(float3(x, y, z))`
with the same Z-X-Y rotation order. Existing examples keep their current form.
The production docs build passed; no site deployment was requested.

Prototype catalog reset (2026-10-11): the owner asked for every prototype but
Two Forks to be deleted and for CRACKED, a port of their Unity game
(`prototypes/cracked/`), to be registered the same way. The catalog's server
load has two cards, `cracked` first and `two-forks`; the six removed cards
(The Last Light, Cabin Nine, Dead Signal, Deadbell, Afterburn, Aerial) and
their checked-in thumbnails are gone. The public-root and outside-root
patterns in `admin.js` and the build's asset gate in `vite.config.ts` hold
exactly `two-forks` and `cracked`, so a deleted game's address is an unknown
path with no compatibility handling. `cracked` is an ordinary word, so the
sitemap, Samples and search checks look for `prototypes/cracked` and the
title `CRACKED`, not the bare word, and a public path with a segment
`cracked` outside `/prototypes/` is refused. The card's unused `horror` flag
and the candle fallback drawn for a card without a picture were removed with
the last cards that used them; every card has a thumbnail.
`static/prototypes/cracked/thumbnail.png` is checked in beside the staged
page. The admin and production HTTP tests go through both ids, and the
production test also asks for an id outside the catalog and expects 404.
Validation on Windows with Node 24.15 (below the 24.16 that
`notes/testing.md` asks for; no newer Node was installed): `npm run check`
with no errors or warnings, `npm run build` with the existing allowed
missing-example 404s, `test:analytics` 18/18, `test:admin-http` 1/1,
`test:seo` 3/3, `test:access` 8/8 and `test:access-http` 1/1, using fixture
pages as no game was staged. The manual docs workflow needs no change;
nothing was deployed. Catalog and staging: `notes/private-prototypes.md`.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Building

### Docs site

- `docs/` is the docs site, https://tide-engine.dev: SvelteKit (`docs/src/`), with every page prerendered from the Markdown files beside it. It needs Node: `npm ci`, then `npm run dev` in `docs/` serves it, `npm run check` checks its types, and `npm run build` builds it. The build fails on a dead link, a link to an anchor that isn't there, a Svelte warning, or a Markdown file missing from the sidebar (`docs/src/lib/nav.ts`, which lists every page in reading order).
- The site calls the product Tide Engine: its logo, the home page's name and pages' titles (`| Tide Engine`). The language and the command stay Tide, there as everywhere else.
- Every Markdown page has a `description` in its front matter for search results and sharing; `docs/src/lib/components/Seo.svelte` supplies canonical URLs, Open Graph and large Twitter cards, and WebSite/WebPage structured data with docs breadcrumbs. Each public page has its own 1200 × 630 PNG at `/social/<page>.png` (`home.png` for `/`), built ahead of time by `docs/src/lib/server/social-image.ts`, with the Tide logo, amber waves and the page's title. `/sitemap.xml` lists the home page, every sidebar page and `/request-access`; `/robots.txt` points to it and leaves pages and preview images crawlable. Error pages say `noindex`. `npm run test:seo` checks the built HTML, images, sitemap and production HTTP responses, and runs in the docs workflow after the build.
  - **SEO follow-up, 2026-10-08:** the home's `title` front matter supplies its search/sharing title through `Home.title`, independently of the hero. It names deterministic multiplayer explicitly; its description names rollback, the ECS language and native/WebAssembly builds. The existing home `WebSite` node names `Tide Engine`, with `Tide` as `alternateName`. Google selects the displayed site name itself; this is a preference, not a guaranteed display change. The live homepage already had the primary site-name markup when the owner's screenshot still showed an older title and HTTP/www address.
  - `server.js` permanently redirects www and the Fly hostname (`tide-website.fly.dev`), plus HTTP requests for the public apex, to the same HTTPS origin, preserving paths and queries. Case and explicit ports on these hostnames are recognized; local previews stay local. It sends `X-Robots-Tag: noindex` on raw playable HTML (`examples/<id>`, `samples/<id>`, Sand, Duel, Towers and Sumo, with their directory and `index.html` forms). Search results should land on the gallery or explanatory docs rather than a canvas with a generic title. These pages remain crawlable so the header can be read; assets and thumbnails are unaffected. SEO tests require the home `WebSite` node and check redirects and the raw-page headers using tiny deployment fixtures, without compiled games.
  - Validation passed on Windows with Node 24.19: `npm run check` (no errors or warnings), `npm run build`, all three SEO tests, and the production access-form and admin HTTP tests. Host probes use `node:http` to send the desired Host explicitly; static fixtures are registered in the temporary deployment's adapter-node asset table, since it serves the closed set recorded at build time.
- The site doesn't present Tide as C#-like (the owner, 2026-10-06: "we are our own language"): it's about how people find Tide, who shouldn't expect a C# clone and then see a different language. So nothing that says what Tide is calls it C#-like or measures it against C#: the home page, the introduction, a page's opening, the README, an editor extension's description. Saying what inspired it is fine, and so is a rule that names C# where it follows it, as `docs/spec.md`'s do. The pages for users state such rules themselves (operators' precedence, what a shift does), which reads better to someone who doesn't know C#.
- The header links Docs (`docs` in `docs/src/lib/nav.ts`) to the guide, Console to https://console.tide-engine.dev/ and Discord to the community invite. All three appear in the desktop and mobile menus; documentation categories belong in the sidebar.
- A page is in the folder of its subject, and the sidebar's groups follow the folders:
  - `guide/` (Get started): what a newcomer reads first, and the demos.
  - `game/`: what a game is made of, in two groups: Simulation, the match (components, systems and their schedule, events, scenes, tasks, input), and Presentation, what one machine shows of it (views and the six other pages about drawing, below, then frags and verts, audio, local state, files, the GUI).
    - **Drawing is seven pages, cut from one** (the owner, 2026-10-08: `views.md` was 110 KB, the agents of the 2026-10-06 trial had said it was too long for a 2D game, and the session that wrote Tag grepped it for signatures where it should have read it; "split it into pages by subject, each short enough to read whole, with the first one enough for a 2D game". The owner named what the first page has and the others' subjects, and left the cut: which page each section is on, the pages' names and their order in the sidebar are Claude's picks). A section about drawing goes on the page of its subject, and a subject none of them has gets a page, so that `views.md` doesn't grow back:
      - `views.md`, Views and drawing (30 KB): what a view is, the draw functions' table, colors, smooth shapes, the screen, text, what a view sees between ticks, `Frame.dt`, devices. It's what a 2D game draws with, and it lists the other six before its first section.
      - `views-and-the-match.md` (11 KB): queries in a view, `with ownership`, `verified`.
      - `draw-settings.md` (21 KB): the two forms, blending, alpha, tints, stencil, transforms, clipping, and transparency, which is a recipe of them.
      - `meshes-and-textures.md` (14 KB): the 2D mesh, and everything about textures.
      - `3d.md`, Drawing in 3D (12 KB): 3D meshes, the primitives, big scenes, and depth and which side draws, which are settings for 3D meshes alone and so are here, where the owner's outline had every setting on one page: a 2D game reads 6 KB less, and a 3D one finds on its page the two things that go wrong first.
      - `cameras.md`, Cameras and coordinates (10 KB): screen and world coordinates, the cursor's lock, projections, a camera as matrices.
      - `render-targets.md`, Render targets and post-processing (16 KB): making one, `Draw.Blit`, formats, samples, several colors, depth.
    - Every section's text moved as it was, with its live example. What changed beside where things are: each new page has a title and a description, and a sentence or two to open it where its first section didn't; the headings Draw settings, 3D and Targets and post-processing became their pages' titles, and the sections under them went up a level; and what had ended up under a heading it isn't about, as sections were added above it, is back where it belongs: the Blit example and its text, which were under A target's depth, have a heading of their own (Post-processing, the one new heading), a target of depth alone is under What a target holds again, and the two paragraphs on what a view changes and on its `World` are in `views.md`'s opening and under Other entities.
    - **Old addresses.** `/game/views` is still a page, so no address is dead, and the anchors of what stayed still land. An anchor of a section that left, `/game/views#stencil`, goes to the page that has it now. A browser never sends an anchor to the server, so it's the page that does it (`movedSections` in the docs' `+page.svelte`: when the page loads and at `hashchange`, `goto` with `replaceState`), from a table the build makes: `split` in `docs/src/lib/server/content.ts` names the pages that took a page's sections, and `gone` the anchors whose heading became a page's title (`#_3d`, `#targets-and-post-processing`), and `moved()` takes every heading's anchor on those pages that the old page hasn't got (`ids`, which `render` returns). So nothing is listed by hand, a section added to one of the six later is covered too, and the build fails when `split` names something that isn't a page, or a `gone` anchor that's a heading of the old page again. A reader without JavaScript lands at the top of Views and drawing, which lists the pages. It was checked by hand, on the built site in a browser (`#stencil`, `#_3d`, `#targets-and-post-processing`, `#which-side-draws` typed on the open page, and `#smooth-shapes`, which stays); no test drives it. A page that's split later gets a line in `split`.
  - `packages/` (Packages, after Presentation): an overview of optional bundled packages and how to find external package docs; using and writing packages; and one API page each for `box2d`, `box3d`, `rooms`, `lobby` and `steam`. Package names lead the sidebar entries. Physics and service integrations live here; engine session and networking features remain under Multiplayer. A change to a package's components, events or rules updates its page.
  - `multiplayer/`: matches, and how machines stay in step (networking, determinism).
  - `language/`: the language those are written in (types, functions, errors, math, collections, namespaces).
  - `tools/`: `tide`, the editors and debug views.
  - `c/`: calling C, and C that runs a game.
  - A page about how something works is with the pages about using it (the schedule with systems, networking with matches), not in a section of its own.
- Pages are Markdown as GitHub shows it, plus what VitePress had and the docs use (`docs/src/lib/server/markdown.ts`): links between pages by file name (`./systems.md#order`), `::: tip`, `info`, `warning`, `danger` and `details`, `::: code-group` over fences labeled `[name]`, and, in `content.ts` beside it, `<<< @/../demo/demo.tide` for a file of the repo and the home page's hero and features in `docs/index.md`'s front matter. Anchors are made as VitePress made them, so old links still land. Search looks through an index the build makes (`/search.json`). The Windows install line is written `Invoke-RestMethod ... | Invoke-Expression`, never `irm ... | iex` (the owner, 2026-10-07): uBlock Origin blocks a page's copy button that puts the short form on the clipboard and warns of a "ClickFix" attack (its `prevent-clipboard-write` rule in `filters.txt`, since September 2026: text that starts `irm` and has `iex`; `github.com` is among the sites it exempts, so the README never showed it). The long form matches nothing of the rule as it was that day, which can change: the lasting way is an exemption, asked of uBlock's maintainers (`uBlockOrigin/uAssets`), as other tools' sites have.
- It runs on Fly.io as `tide-website`, one machine in `fra` (`docs/fly.toml`): `docs/server.js` serves the build with SvelteKit's handler, and sends www.tide-engine.dev to the name without it. In the domain's DNS on Cloudflare, not proxied, the name has A and AAAA records to the app's addresses and www a CNAME to `tide-website.fly.dev`; certificates come from Fly (`fly certs`). The image takes what the build made (`docs/Dockerfile`), as the pages need the rest of the repo.
- **One private analytics dashboard** (the owner, 2026-10-08: "some admin dashboard ... on the website that I can just see things at a glance", then "Build it now with a small built-in analytics system"): `/admin` combines public pageviews, package download requests and relay snapshots, with Today, 7, 30 and 90 UTC-day ranges. It belongs to the existing site, with no analytics vendor, separate account, tracking cookie or browser fingerprint.
  - `docs/admin.js` guards the page, its SvelteKit data routes and `/admin/api` before the built handler; it decodes paths before checking them, so encoded admin names are guarded too. `TIDE_ADMIN_PASSWORD`, a Fly secret, is required: without it all admin routes fail closed. Sign-in is an ordinary same-origin form at `/admin/login`, with bounded attempts; the session is a signed 12-hour HttpOnly, SameSite=Strict cookie, Secure on HTTPS. Changing the password invalidates sessions. Logout clears the cookie. Responses are private/no-store and noindex; admin is absent from the sitemap and disallowed in robots. The Vite preview uses the same guard. Keep the secret out of client settings and build output.
  - The shared layout sends one same-origin `/analytics/pageview` POST after initial load and each client navigation, for home and known docs routes only. Development runs, embedded frames, admin, probes and prefetched pages don't count; common bot user agents are ignored. Paths are allowlisted from the built sitemap in production and the navigation in development. An external referring hostname is sent only on the first page; paths and query strings of referrers never leave the browser. Counts are pageviews, not unique visitors or completed reading; script blockers can omit them.
  - `docs/analytics.js` serializes atomic replacements of `TIDE_ANALYTICS_FILE` (`/data/analytics.json` on the existing Fly volume), fsyncs the replacement, retains 400 UTC days and bounds referrer and version dimensions. There are no saved IP addresses, user agents or visitor identities. A failed write keeps the previous committed state; an unreadable file is reported rather than replaced with empty data. Shutdown waits for sampling and queued download writes. One website process owns this file; several processes would need a different store. Both backend modules are required by `server.js`: keep `Dockerfile`'s COPY list and `.dockerignore`'s file allowlist together when adding runtime files.
  - `docs/releases.js` records only successful GET redirects for recognized package archives, including installers and upgrades. Metadata, HEAD, checksums and failed requests don't count. Each request has its release version, platform and channel; retries can count again, and a redirect doesn't prove completion or installation. Recording runs independently of the download response, so analytics cannot delay or break a download. History starts when this version is deployed; it does not import older GitHub totals.
  - The website samples the relay every minute through Fly private networking at `TIDE_RELAY_STATS_URL` (`http://purrengine-relay.internal:8080/admin/stats`), with a shared Fly secret `TIDE_RELAY_STATS_TOKEN` in both apps. Both apps must belong to the same Fly organization. Requests have a four-second timeout and a 16 KiB response cap. Private sampling doesn't start an idle relay. Missing reports are unavailable/stale, never invented zero counts; the previous report and its time remain visible. Daily averages and peaks are of the samples, so short-lived activity between samples can be missed. Relay connections are signaling sockets, not players in matches (see `webrtc-and-rooms.md`); no player reporting protocol is added.
  - Tests: `npm run test:analytics` covers persistent counts, retention, bounds, failed writes, draining writes, auth, sessions, CSRF, encoded paths and relay failures; `npm run test:admin-http` checks the actual production handler and collector. Both run in the existing manually requested Docs workflow, alongside its release, SEO and access tests. The UI was checked with headless Chrome at desktop and phone widths, including range changes, logout, empty states and relay status. The dashboard refreshes each minute and exposes exact daily totals beneath the charts.
- **Shareable prototypes, 2026-10-09:** the owner first requested a private admin catalog, then asked for public game URLs so other players need no admin access. `/admin/prototypes` stays beside Analytics and lists Underfoot, Inside Out, CRACKED and Two Forks (2026-10-11; the six deleted games are recorded in the entry at the top of this file). Catalog data stays in its server load, absent from public Samples, search and sitemap. Cards open public games in a new tab; a build without that game's HTML says In development. The catalog explains that Play links can be shared with anyone and that hosting/joining uses the normal room flow. The catalog and staging contract is in `notes/private-prototypes.md`.
  - Every game's HTML and files stage beneath `docs/static/prototypes/<id>/`, served publicly as `/prototypes/<id>/`, including thumbnails and future external wasm, packs, sounds and textures. Self-contained web pages stage as `index.html`. `private_games` retains its target name and stages the games; the Docs workflow builds it alongside the public examples. Games under `prototypes/` are opt-in through `TIDE_PRIVATE_PROTOTYPES=ON`, which the manually requested Docs workflow enables; ordinary builds keep them off. Generated HTML stays ignored; authored assets can be checked in under the public prototype directory.
  - `admin.js` lets the public game roots (`two-forks`, `cracked`, and since 2026-10-11 `inside-out` and `underfoot`) through before checking admin configuration or sessions. Bare game, directory and `index.html` URLs have `X-Robots-Tag: noindex`, including encoded spellings; assets use ordinary static caching, HEAD, ranges and conditional requests. Old game URLs are unsupported: the owner explicitly declined compatibility redirects. The `/admin/prototypes` catalog and data routes, analytics and all other admin routes keep their existing password/session guard and private/no-store/noindex headers. Without `TIDE_ADMIN_PASSWORD`, admin fails closed while games remain available. Development uses the same routing.
  - A catalog id anywhere outside `/prototypes/` (`/samples/<id>/`, a thumbnail, a raw executable name) still returns 404 even if a stale deployment contains those bytes. The site build rejects files named for a catalog game outside `static/prototypes/` or the legacy admin root, so new builds have one public game address. Both patterns hold the current catalog ids only. The games are public to anyone with the URL; omission from the gallery, search and sitemap and the noindex header are discovery choices, not access control.
  - Validation of the original sharing change (2026-10-09, Node 24.19, the five games of that day): `npm run check`, the site build and the analytics/admin, production prototype HTTP, SEO and access-form HTTP checks passed, with full native/web suites (2,016/2,016 and 1,993/1,993). They covered anonymous HTML/assets, missing admin configuration, encoded paths, HEAD/ranges/conditional requests and retained admin/catalog protection. Removing the unwanted compatibility redirects also removed their dedicated test. The same tests now go through all four current ids.
- Every response has `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp` (`docs/headers.js`, in `npm run dev` too), so pages are cross-origin isolated and the demos in them run on threads. A page in a frame is only isolated when the page around it is, and moving between pages loads no new one, so every page has them: everything a page loads comes from the site itself (fonts included), or has to say it may be embedded (CORP or CORS).
- `.github/workflows/docs.yml` is part of every run of the Build workflow, whose `Docs` job calls it (`workflow_call`; the owner, 2026-10-08, who kept having to start both: "can the docs be part of this?"), so `gh workflow run build.yml --ref dev` is the release and the site. It still runs alone when asked to, for a change to the docs only: `gh workflow run docs.yml --ref dev`. Either way a run on `dev` builds and deploys it (the `FLY_API_TOKEN` secret, a deploy token for the app, which the Build workflow hands it), and a run on another ref builds without deploying. Pushes and pull requests start nothing.
  - In a Build run the site is beside the release, not part of it: neither waits for the other, so the site deploys whatever the packages and suites do, and a nightly is published whether or not the site built. A failure of either fails the run.
  - One docs job at a time for a ref, whichever workflow asked (`docs-<ref>`, with `cancel-in-progress: false`): a request made while the site deploys waits for it. It cancelled the one before it while pushes started it; that would now stop a job of a release's run.
- The workflow builds sand, Duel, Towers and Sumo for the web (`web-release`, targets `sand`, `duel`, `towers` and `sumo`) and puts them at `sand/`, `duel/`, `towers/` and `sumo/`, linked by the Samples gallery. The dedicated Duel, Towers and Sumo docs explain their implementation. Sand also serves as a benchmark (see Benchmarks); Duel is a standalone game in `examples/duel/`, and Towers and Sumo are the physics games in `examples/towers/` and `examples/sumo/` (see The physics games). To see them locally, copy each `build/web-release/bin/<game>.html` to `docs/static/<game>/index.html`; a build without them still works: the prerender lets a link to one of those four pages pass (`docs/vite.config.ts`), as nothing serves `static/` while it runs.
- **Earth on the home page** (2026-10-24; the owner: "lets maybe do some fun experience on the homepage, maybe a earth scale thing where everyone can travel and see others or something"; everything below is Claude's pick, Provisional). The hero's logo gives way to a live planet, `examples/earth/`: a sharded game where everyone who opens the page is a little walker on one little planet, 3 km in radius, with ten towns, the roads between them, their townsfolk and their traffic. Walk anywhere, or turn into a car and drive.
  - **Walking/camera follow-up, the same day:** country trees use each latitude row's fixed spacing and wrapped longitude cell IDs, rather than recomputing every tree's longitude from the moving eye's latitude. The camera blend stops at its target: at 1 it previously stepped backwards, then forwards over three frames forever, moving the camera and toggling whole-globe Watch/Unwatch. Pending landings retain globe rotation, zoom and destination selection. A disconnected player continuing in their own world lands at their last shown position, with a fresh request count, rather than back at their first destination; the counter calls it a local world. Tests exercise actual views/Sample, a delayed landing, stationary tree positions across movement and the longitude seam, stable settled camera and fallback position. All seven Earth checks and three benchmark pins pass on native/web; muted WebGL/WebGPU smoke lands and walks without errors. Native four-region captures cover 96 seconds of continuous walking without resetting. The hosted world was failed and refused admission; its saved checkpoint/journal reproduces missing private shard effects, fixed in the engine (notes/netcode.md). New deployment starts a fresh world; missing old journal effects cannot be recovered.
  - **Published follow-up:** engine source `18a6bc3f` deployed to the same project as release `52176ec898ccbeec49c953ff0aab0b7a230ed93da3ff60919df903ee7669fe07`. Its fresh world runs and checkpoints. Two muted Chrome instances of the downloaded released client, WebGL and WebGPU, walked for 70 seconds through the production relay and ended on the ground showing two online players on one shard. Their only stderr line was the expected dedicated-match join notice; a corrected smoke runner additionally asserts the hosted room remains connected. A copy of the new live checkpoint and journal loads, replays all 1,888 following records and begins its shard successfully. Raw live saves stay in ignored build storage, outside the commit. Preview screenshots repeatedly timed out, so browser checks used the repository's Chrome DevTools workflow. No service code, hosting limits, account policy or manual CI dispatch changed.
  - **How it got here**, all the same day. The first version flew paper planes over the real Earth, lighting lanterns. The owner played it: "dragging globe is inverted ... the flying with the plane feels bad ... a player counter ... make it little walking guys instead? ... npcs or cars driving around ... reduce the size", then "just use noise to generate a fantasy world": the second was walkers in twelve towns on an Earth-sized world of noise, gone between by clicking the globe. Then "make it clear which are npcs and which are real players", "easy to join other players", "instead of flying maybe we can transform into a fast car ... transformers style ... fun animations" and "we can't walk from city to city? i was expecting an open world thing"; asked, the owner picked the small planet over keeping the Earth's size ("Small planet (Recommended)"), as at the Earth's size towns are thousands of kilometres apart.
  - **The match** (`game.tide`, `city.tide`, `layout.tide`): `Walker` (`[Position] float3` from the planet's center, a `forward` along the ground, a velocity, a jump's height; `driving` and its `speed`; a player's `tag`, which names them), `Person` (a townsperson's town and goal), `Car` (a townsperson's, along a road between two towns, turning round at the squares), `Roster` (the root's: players to walkers, `online`). Positions are floats: at 3 km they're good to a fraction of a millimetre. A walker moves along the ground and is carried round the planet (`Move`: the position by the velocity, settled out of buildings and the fountain, then the velocity and the facing turned into the ground where it now is). On foot (`Step`) it accelerates toward the input; as a car (`Drive`) it steers toward the input at up to 2.6 radians a second, faster on a road (55 m/s, round the planet in six minutes) than across country (32), reverses when asked straight back, and slows against a wall. `input.car.down` turns it into a car or back. A player's walker waits over the north pole, unseen, until their input asks for a place (`drop`, a direction, and `moves`, a counter that's taken only when newer: a shard that has the walker before its player's input guesses zeros). It lands a step or two from where it was asked (so two asking for one place don't land in each other), facing the nearest town's middle. `Bump` pushes walkers apart (a car hardly gives way to someone on foot, who gets out of its way), out of the townsfolk's cars and back out of walls, and gives two on foot waving within 2.2 m a high five each (`HighFive`, for confetti). Townsfolk stroll round their town and wave back at a player who waves near them. The traffic goes up and down the roads in its lane and stops for anyone or any car in front of it. The towns' places and their 214 buildings are tables (`layout.tide`, made by `tools/towns.mjs`, which places each building round its town clear of the roads that leave it and of the others): worked out in the game, they made the tests 20 times slower, as every walker's collision placed every building again.
  - **Drawing** (`globe.tide`, `shapes.tide`, `show.tide`): everything is placed around the eye. The planet is no mesh: the frag `Planet` runs on a ball around the eye (`this.world` is a pixel's ray) and finds the sphere from the eye's height, kept as `h(2R + h)` rather than the difference of two large squares; it paints meadows, forests, dry grass and snow toward the poles from noise, the roads (each a great-circle arc between two towns, from the local `Atlas`) with kerbs and a dashed line, each town's mown lawns, ring road and paved square, all as sharp as a pixel at any height. A finer ball 1.2 m under the ground (`Unseen`: black, added) writes depth alone, so what's past the horizon, which is about 100 m off for a walker, is hidden. Buildings (`Wall`: rows of windows), the fountains and trees are drawn for towns near the eye; trees out in the country are cells of a latitude and longitude grid near the eye, more in the forests, never on a road or in a town, the same on every machine. A walker is eight parts; a car is a body, a cabin, two lamps and four wheels; turning from one to the other, each part leaps, spins and lands where it goes in the other (body to chassis, head to cabin, eyes to lamps, hands and feet to wheels, each a little after the one before; `Part`), with sparks, as `local float morph` goes from 0 to 1 in 0.8 s. **Shards** paints walkers and cars by `Shards.Of`.
  - **Who has what** (the owner: "maybe we should use visibility since most things are out of my visibility", then "yeah lets give the same treatment for players"): a player's machine has the players within 300 m (`SIGHT`) and the townsfolk and traffic within 340 m (`FURTHER`, so whatever a player it has bumps into or waves at is there too), and none of the rest: 6 of the 60 townsfolk in a town. Each townsperson and car has a visibility group of its own, whose audience the server sets from who's near (`SeeTownsfolk`, `SeeTraffic`, kept in `Seen`, which is the server's alone: `Grouped` restricts it to no one). A player's walker is everyone's, but its `Walker` only its own player's and those within 300 m (`SeePlayers`: `visibility.Set<Walker>` on the walker's own `Visibility`, set every look, keeping nothing); what everyone has is its `Beacon` (where it is, zero until it lands, its color and tag), which follows it every 3 s when it's 20 m stale (`BEACON`, `STALE`). Everything is looked at on one tick every 30 (`LOOK`) and beacons move on one: a machine can't work out what it doesn't have, so each change is a correction from the server, and together they're one. The globe's dots, the towns' counts, the crowds for Join and the other-player list come from beacons (the `Beacons` view; this machine's own is left out by entity), and `People` draws only walkers it has. `reach` is 320 m, so a shard has every player near its border to count. As first built, clients worked out audiences and beacons themselves from walkers they didn't have, and every machine fell a second behind with 32 players; `bench_earth` found it (`notes/benchmarks.md`, Earth under load, which also has what's left and the numbers). `earth_tests` checks the player's machine has the 6 of its town in each of two towns on two shards, and, with a second player in town 4 on the same shard 2.7 km off, their Beacon and not their Walker, then both once they come to town 3. That found an engine bug: a `Visibility`'s overrides were lost when its entity changed shards (`notes/sharding.md`).
  - **Telling players from townsfolk, and finding them**: a player wears one of eight bright colors and has a name over their head (`Called`: two words from their `tag`, "Swift Otter"; "You" over this machine's), drawn over walls so they're found; townsfolk wear quiet colors, are a little smaller and have none. **Join N players** (on the globe and on the ground, whenever there are other players) goes to where most of them are together. On the globe, players are dots and each town's name says how many are in it.
  - **Controls**: on the globe, a drag turns it the way the pointer goes, and it coasts after; a click goes there, to a town's square when it's near one. On the ground, WASD or the arrows (as the camera looks), a finger's tap on the ground walks or drives there (a mouse's click doesn't: the owner kept being "pushed slowly", as the click that gives the frame the keyboard walked the walker off toward it, and a car, never within the 0.8 m that ended a walk, circled it; a car's arrives within 5 m now, and turning into one or out drops it), a drag looks round, Space jumps (a car hops), E or **Wave** waves, C or **Car** / **Walk** turns into a car or back, Escape or **Globe** goes back; two fingers zoom. A car's camera swings in behind it, the view widens with its speed and a speedometer shows it; a car turns at least 60% as hard when crawling, so it gets off a wall it's driven into. On a screen under 600 pixels wide, where it is and a short hint are at the top, clear of the buttons along the bottom. Jump, Wave and Car show only once the camera is on the ground; on the way the globe says "Going there...". The page's place requests go on from the walker's count (a page reloaded or put back in its frame comes back to its walker within 20 seconds) and ask again after 6 seconds of not getting there. The camera goes between the globe and the walker by height, as a log, and across as far as it has come down. The HUD's text is on dark pills (`Backed`). A walker's facing is a vector now, so nothing blends an angle the long way round.
  - **Size**: the page is 647 KB (it was 1.3 MB with the first version's 2,048 × 1,024 land texture, 8 MB raw in the pack, half a megabyte deflated in the page; the world is noise now, and nothing is stored for it). What's left is the engine: its program (860 KB of code, 280 KB of data, of which the Tuffy font is 172 KB), deflated and in base64 in the page, and `tide.js`. The hosted page is 623 KB.
  - **Where it runs.** Its page (`examples/earth/page.html`, `tide_add_game`'s `SHELL`) gives the program `--shards 4 --shard-width 1600`: four regions along x across the planet, all in the reader's browser. Given `join=ROOMID/0` (which `tide.js` now passes with its slash), it joins that world instead, and a world that isn't there, or goes, starts its own (`local event(Disconnected)` → `Session.Start()`).
  - **The shared world** (deployed 2026-10-24, the owner: "deploy it yes"): the owner's hosting project `earth` (`examples/earth/tide.deploy.json`, project `29c727eab929afcbef23455a6bf73125`, room `966ANR/0`), deployed with `tide deploy examples/earth` from a CLI staged from the tree (`build/dist/tide`). The test is in `test/` with its own `tide.packages`, as Sumo's is, so a deploy of the folder leaves its C out. The home page frames the hosted page, `https://play.tide-engine.dev/g/<project>/?embedded`, not this site's `/earth/`: a release's client and server are one build, while a client this site builds would stop matching the release's simulation identity at the next change to the engine's runtime (the identity has the version and a hash of the runtime's sources). So the hosted world changes only when it's deployed again, which nothing does by itself: run `tide deploy examples/earth` after a change to the game (or the engine, to carry it there). A world that's running keeps its release until it stops, 60 seconds after its last player leaves, and the page gives its players that release's client meanwhile (until the service's fix of the same day, it gave the newest, which the running world turned away, so a home page that kept the world busy would have kept newcomers out of it). The hosting service sends `Cross-Origin-Resource-Policy: cross-origin` for a game's page, so this site's isolated pages can frame it, and answers `/g/<project>/ready` (CORS) when it can be played (`Tide-Engine/tide-services`, `hosting/README.md`). On the service it's one shard (no host machines; the split thresholds are out of reach there), a Small match while anyone is in it, on the owner's account, which is a house account (2026-10-24, the owner: "its using my plan credits lol; maybe we should have some admin account"): hosted without a plan or credit, within the usual limits (`Tide-Engine/tide-services`, `notes/managed-hosting.md`, House accounts). Empty, it stops after 60 seconds, and the next visitor starts it again from its checkpoint; it stays one shard there until host machines are provisioned and the project may have more matches, as splitting by load is built but needs somewhere to put a second shard. The hosted page is built with the default shell, so a reader who falls back to their own world there has it in one region.
  - **The page** (`docs/src/routes/+page.svelte`): for a reader who didn't ask for less motion or data (`eager` from `examples.ts`), once the hero is within a screen of the view, it asks the hosted world's `ready` (4 seconds at most). Ready: it frames the hosted page (`allow="cross-origin-isolated; fullscreen"`), which starts as it loads and, being another site's, says nothing of when it has drawn, so the frame fades in 1.5 seconds after it loaded. Not ready, unreachable or refused (no CORS header, so the fetch fails): it frames `/earth/?embedded&wait`, starts it with `Tide.start()`, and fades it in once it has drawn: this machine's own world with its townsfolk. Either way the frame goes over the logo; more than a screen away it's removed (`IntersectionObserver`, `rootMargin: 100%`). A build without the game keeps the logo. A caption under it has **Expand** (the owner: "can we add a way to go bigger without a new window?"): the same frame over the whole page (`position: fixed`, 4% of the window round it, all of a phone's), with a dimmed page behind and **Close** over its top; a press on the page around, the button or Escape (while the page has the keyboard: the game takes its own Escape) puts it back. The frame isn't moved in the document, so the game isn't loaded again and goes on where it was. And **New tab**, its page on its own. At phone width it's the hero's width, up to 420 pixels.
  - **Staging**: the Docs workflow builds `earth` with the four games and copies it to `docs/static/earth/index.html` (ignored); `server.js` sends noindex for it, which `test:seo` checks with the others; `vite.config.ts` lets a link to `/earth/` pass the prerender.
  - **Validation**: `earth_tests` natively and on the web: in one world, the townsfolk and traffic, two players landing by a town's fountain (out of it), walking about 5 m in a second on the ground, turning into a car and driving across country to over 15 m/s, and back, a townsperson's car stopping short of a player standing in front of it and going on, two players high-fiving once, a leaving player's walker gone; and in four regions, a player going to a town on one shard then one on another, owned once all along, gone 25 seconds after leaving. Scripted native captures and the web-release page over WebGL and WebGPU in headless Chrome: the globe, a town, the country, the transform half done, driving. Not tried: a phone, a slow GPU (the planet's frag loops over eleven roads and ten towns a pixel), many players at once.
- A whole game is one frame on its page (the owner, 2026-10-06, of Siege, which Towers has since taken the place of, and of Alley, the game Sumo took the place of, which were two frames in one match: "make it only one game instance with a lobby setup"): an iframe in the page's Markdown, `<iframe class="demo-frame" src="/<name>/?embedded" ...>`, as Duel's is, and the game's own lobby is how a reader gets other machines in. `roomy` beside `demo-frame` (`docs/src/app.css`) gives a game that opens on a lobby the height it needs at narrow widths, as `duel` gives Duel. Nothing shows two frames of a whole game any more: `::: tide-game` is gone, with its CSS and its part of the test. A frame that was in the page as it came, and clicked before the page's script ran, shows its focus all the same (`showsFocus` in `docs/src/lib/examples.ts` looks at `document.activeElement`).
- Pages have live examples beside their code, wherever a small game says it better (`docs/guide/examples.md` lists them all, and a page that explains something a game can show gets one). Each is a standalone game in `docs/examples/<id>.tide`, included as code with `<<< @/examples/<id>.tide` inside `::: tide-example <id> <title>`. Code and the running game come from the same source, and a page shows the source of every example it runs.
  - An example starts by itself once it's in view, and stops once it's more than a screen away, so a page runs what its reader is looking at and nothing else (agreed: the owner asked why they'd have to start each one). In view is half of where it draws on screen, and still there a moment later, so scrolling past starts nothing. Stop holds until the reader presses Run, Restart starts it over, and leaving the page disposes its frames. A reader who asked their system for less motion or less data starts each one themselves. (`backend=` in a docs page's address went on to its games until 2026-11-05, when the web's one backend became WebGPU.)
  - One comes up in one step, with nothing to watch load (the owner, 2026-10-05: the placeholder, then an empty frame, then the game was slow and distracting; about 800 ms on the live site, of which 450 an empty frame). It loads within a screen of the view, its program waiting (`wait`, see Web builds), so that once it has been in view a moment, starting it is all that's left: about 30 ms. Its frame is there unseen until its game has drawn (`Tide.start()`'s promise, then the `shown` class), over the background the examples draw on, and what it says while it loads only shows after most of a second (`.example-status.loading` in `docs/src/app.css`). A match loads its first player so, and the second once the first has its room's code. What loads in a docs build without compiled examples isn't a game (it has no `Tide.start`), which is how the page tells: no request asks first.
  - A page downloads all its examples once it has loaded and has nothing else to do (the owner, 2026-10-05: "why dont we pre-download it"), nearest the view first and one at a time, each after the examples near the view have loaded theirs (a frame's download takes no `fetchpriority`: Chrome gives every one its highest), each in a frame nobody sees with `#download` after its address (see Web builds), which is removed once it loaded (`download` in `docs/src/lib/examples.ts`). So an example the reader jumps to, or scrolls to faster than a screen ahead, has no download left: its frame asks whether its page changed (a few hundred bytes) and has it from the cache. The site sends no freshness for these pages, only an ETag, so nothing is ever stale after a deploy. Not for a reader who asked for less data or motion, nor a match's second player, whose address has the room's code; and the example in view as a page opens has no head start.
  - The page scrolls over them (`embedded`, see Web builds): the wheel always, and a finger until it taps the game, from when a swipe on the game is the game's until a tap elsewhere. A frame whose game has the focus, and so the keyboard and those swipes, shows it with an outline (`focused`, which `showsFocus` in `docs/src/lib/examples.ts` sets from the frame's own focus and blur: CSS's `:focus` isn't an iframe's whose page has the focus), and a press on the page elsewhere takes the focus back from the frame, as not every browser does that for a press on text. Sand's and Duel's frames, in their pages' Markdown, say `?embedded` in their address and show the focus the same way.
  - They're drawn for a frame about 375 pixels wide and 400 tall (360 with two players), and for a pointer first: a mouse or a finger. The keyboard is the frame's only after a click on it, which the page's text says.
  - They wear the site's colors (agreed: the owner asked for them to match), which are the dark theme's in `docs/src/app.css` (the console's near-black since 2026-12-03, the section at the top), written out in each example as it has no file to share: the code background `Color(0.039, 0.043, 0.051)` behind everything, `Color(0.2, 0.21, 0.25)` for lines and `Color(0.6, 0.61, 0.65)` for quiet text, and for what stands out, the brand's amber `Color(0.98, 0.75, 0.14)` first, then the callouts' teal `Color(0.18, 0.83, 0.75)` and rose `Color(0.98, 0.44, 0.52)`. The GUI's own look is already that gray and amber, so an example with widgets only rounds them, `GUI.SetTheme(GUITheme { radius = 6 });`, but for the three whose lesson is the GUI's look. The first tutorial's two keep the tutorial's own colors.
  - Two players are two frames of one example, each a machine of its own (`docs/src/lib/examples.ts`, `docs/src/lib/server/markdown.ts`). `::: tide-players <id> <title>` starts both as they are, for the reader to bring together, like `rooms`, whose lobby is the lesson. `::: tide-match <id> [lag=<ms>] <title>` puts them in one match itself: the first frame's address says `?host`, the page waits for its room's code (the frame's `Tide.room`), and the second's says `?join=<code>` (see Web builds), so those games have a match `Main` and no lobby. A match has a slider, Ping, which sets both frames' `Tide.lag` (`lag=<ms>` is where it starts): the round trip the player who joined is to have, which that frame's game shows as its ping; the host's page adds nothing (see Web builds). Beside the slider the page writes the least it can be, "min 1 ms" (the frames' `Tide.minLag`, looked at twice a second while the match runs, and written again once two looks in a row say the same other number, as it can move by a millisecond), in the brand's color while the slider is under it. That's measured with nothing added, so a match starts with no lag, and the slider's ping starts once the least is known (`floor` in `docs/src/lib/examples.ts`), within a second of the second player joining. A container with nothing inside shows no source, for a page that has it beside another frame of the same example. They meet through the relay we host, as players anywhere do.
  - A position that a two-player example draws is `[Position]` (agreed 2026-10-05: the owner saw the other player's body jump in the first game's match), so a wrong guess about the other player glides in. Untagged, the first game's body moved 50 units in one frame at 75 ms each way, each time the other player started or stopped; tagged, 11 at most. An example one machine plays alone has nothing to correct, and stays plain; the first tutorial adds the tag where it adds the second machine.
  - One example draws a model from a file (2026-10-08): `model`, on the Assets page, whose `art/rocket.glb` `art/make_rocket.mjs` writes, a glTF as a tool exports one (five meshes, a material's color each, three nodes of one fin, no normals), in the site's colors, which the script turns into the light a material's color is. Looked at with no window (`docs_example_model --frames 90 --capture`); the Samples' 3D games are still shapes made in code.
  - The Assets page also documents PSD imports (2026-10-08): a saved RGB 8/16-bit composite as `Texture`, `Grid2<Color>` or a cubemap face, with Photoshop's Maximize Compatibility for saving and no Photoshop installation for builds. The spec and Editors page name both PNG and PSD image assets and completion formats. Runtime `grid.Decode` remains PNG-only. The docs build passed; decoding and asset behavior are checked by compiler tests rather than another live sprite example.
  - Two examples are built with a package that comes with tide: `physics-2d` with Box2D and `physics-3d` with Box3D, on the pages of `docs/packages/`. `tide_add_game` reads no `tide.packages`, so `docs/examples/CMakeLists.txt` names each with its package's folder (`TIDE_DOC_PACKAGE_<id>`) and builds it as tide builds a game that lists the package: the package's `.tide` files as `PACKAGES`, so they compile first and its systems run before the example's, its `bridge.c` with the example's C, and the library's own sources as `tide_box2d` or `tide_box3d`, which `packages/CMakeLists.txt` builds for its tests. So the top `CMakeLists.txt` adds `docs/examples` after `packages`. It's the same natively and on the web, and `docs_examples` builds them with the rest, so the docs workflow builds what it did.
  - The 2D example draws a ball's spoke and each crate's turn. Box2D's `Body.angle` is now tagged `[Rotation]`, so a view blends the shortest way across the ±π wrap. The physics pages describe the current package limits (what's lost, asleep or not sent, each checked with a game), where they apply or under Not there yet: a line goes from its page when its package no longer does it.
- To build these locally: `cmake --preset web-release -DTIDE_DOC_EXAMPLES=ON`, then `cmake --build --preset web-release --target docs_examples`. The target stages their self-contained pages at `docs/static/examples/<id>/index.html`; these generated files are ignored. The docs workflow builds them and runs `npm run test:examples` after the site build (`docs/tests/examples.mjs`): headless Chrome or Edge finds every example in the Markdown and checks that each shows its source and draws once it's scrolled into view (of two players, the first frame; the second joins through a relay in the test's process, which nothing checks), that the frame of each whole game that opens on a lobby (Towers, Sumo: the frames the Markdown marks `demo-frame roomy`) draws on its page, and that each game the Samples gallery links to draws on its own page. That's all, on purpose (the owner, 2026-10-07: "its not that deep, just get the damn docs up"): the test used to drive the pages' scrolling, two players meeting through the relay, the lobbies' buttons and the phone layout in the browser, six minutes of the flakiest kind of test there is, between a docs change and the site; what a page does around a game is the platform tests' (`web_embedded`, `web_lag`, `web_rooms`) and the games' own. It lists a page's examples, and the gallery's cards, once the page's document is parsed (`document.readyState`), never as soon as the first one is there: the views page was over a megabyte of HTML then (the frags' page still is), and listed at first sight it came up short of its last example, which failed a run on CI (2026-10-07; made to happen here with the page's own check in a loop, and on a slow connection nearly every time). `TIDE_BROWSER` selects a browser; the examples draw on its software WebGPU (since 2026-11-05 the only backend; `TIDE_EXAMPLE_BACKEND`, which chose WebGL or WebGPU, is gone). `TIDE_EXAMPLES=<id>,<id>` runs only those (a game's name like an example's), and `TIDE_DOCS_SCREENSHOTS=<folder>` saves a picture of each as it runs in its page, to look at. A game whose page isn't in `docs/static/` fails there, so the workflow builds them first.
  - The quick way to look at one while writing it is the native build, with no browser: `cmake --preset debug -DTIDE_DOC_EXAMPLES=ON`, `cmake --build --preset debug --target docs_example_<id>` (dashes as underscores), then `build/debug/bin/docs_example_<id> --frames 40 --capture x.png --size 376 400`, or a `--script` for its clicks.
- The docs' Markdown fences Tide as `csharp`, which GitHub highlights; the site highlights it with the editors' grammar (`tools/tide-syntax`). The workflow tests the grammar first, through the site's Shiki: `npm run test:grammar` in `docs/` checks the scopes of `tools/tide-syntax/test/probe.tide`'s cases and of the compiler's test programs.

- **Skinned meshes and animation** (2026-10-08): `docs/game/animation.md` is the new presentation page, next to Drawing in 3D in the sidebar, linked from that page and Assets. It explains import/drawing, inferred names and optional contracts, dynamic lookup, explicit CPU sampling/blending, local bone edits, sockets and runtime GLB decoding with the match/local boundary. `docs/spec.md` now separates the agreed design, implemented provisional API details and remaining animation proposals. No automatic controller, root-motion extraction, IK or morph animation is presented as built. The shared grammar recognizes `SkinnedMesh<V, Contract>` without treating every unparameterized `SkinnedMesh` identifier as a builtin. The site build and all 202 grammar tests passed after merging the current `dev`.
  - **Rest poses and separate clips** (2026-10-10): the animation page starts with drawing a model without clips, explains `defaultPose` and an omitted `Draw.SkinnedMesh` pose, and documents `asset Animations` with direct checked clip members. Its separate-file example samples into the character's default pose so edits and sockets use the character's bone references; direct sampled-source drawing and matching-rig binding are explained alongside the retargeting limitation. Sampling binds the selected clip's targets, while a drawn source pose requires all its source asset's animation targets and edited nodes. `Pose.Blend` stays strict, so the page explains sampling both clips into target poses first. Assets and Drawing in 3D link to these workflows; Editors describes catalog completion and metadata diagnostics.

- **FBX imports** (2026-10-10): Assets, Drawing in 3D, Animation, Editors and the spec now document binary/ASCII `.fbx` for static and skinned build-time imports. They explain axis/unit conversion, animation baking, helper bones and separate textures, while runtime `SkinnedMesh.Decode` remains self-contained GLB only. The production docs build passed; missing generated example pages use the existing build's allowed placeholders. No site deployment was requested.

- **Docs audit, 2026-10-08:** checked the user pages against the spec, subsystem notes and current code. Corrected nested collection and in-place field rules, default values, explicit World helpers, parallel lists, GPU random ordering and async limits; inputs versus commands; Android touch support and phone suspension; current full-world delivery despite private-scene metadata; profiler timings, CMake/host options and presentation ordering; and misleading 3D upload/culling claims. Audio now uses separate stereo filter histories, per-frame bus settings, frame-separated restarts and a delay line that reads before overwriting. The spec's obsolete World/array statements and Audio's unbuilt status are corrected; the original Audio proposals are labeled as historical rather than changing agreed design.
  - Three new standalone examples use the existing CMake glob and source inclusion: `pointer` on Input (pointer/button edges, individual fingers and their ten slots), `maps` on Text and lists (insertion order, TryGet, set deduplication and removal), and `audio` on Audio (an asset-free sine source, frequency/volume controls and a waveform preview). All are in Live examples. They fit the usual 376 × 400 viewport; `audio` starts silent and only plays after its Play sound button is pressed. None changes the engine or compiler.
  - Checked native and web-debug builds for the three; native scripted captures checked two fingers and release, adding/tagging twice/removing a map entry, and audio play/stop. The one-second audio capture has initial and final silence and a quiet tone while playing (16-bit stereo, 48 kHz). These are manual authoring checks, not new test targets; browser rendering uses the existing docs example test.
  - Site validation passed: `npm run check` (no errors or warnings), `npm run build` (including page/link/anchor checks), all 200 grammar checks and all three SEO tests. The existing example test passed for `TIDE_EXAMPLES=pointer,maps,audio` on both WebGL and WebGPU; screenshots of the examples beside their source were inspected.
  - Further demo opportunities are fixed arrays with nested collection copies, and a room whose host leaves while another machine continues. Selective visibility has no demo because it isn't implemented. The existing rooms, prediction and physics examples already cover their current features.

- Whole games are collected on `docs/guide/samples.md` (the owner, 2026-10-06: "a big samples page where they have a thumbnail and it opens the game in a full window", with the same room flow so people can play together). Its thumbnails open the game's own page in a new tab; the gallery starts no games. The smaller teaching examples stay in their docs pages.
  - (Since 2026-11-29 Two Forks is in the gallery again, as a public card of the prototypes' catalog, at the same address: see the entry at the top of this file.) Two Forks left the Samples gallery on 2026-10-08 while the owner considered a standalone release. After briefly requiring admin sign-in on 2026-10-09, the owner's sharing request makes its game public at `https://tide-engine.dev/prototypes/two-forks/`. Old game addresses are unsupported. `sample_games` still builds it, staging beneath the public prototype path. See Shareable prototypes above for the serving contract and validation.
  - A sample has a dedicated docs page only when it includes a tutorial, guide or code walkthrough (the owner's follow-up, 2026-10-06). Play-only examples belong in Samples. Duel has a code tour; Towers and Sumo have walkthroughs. Sand's former dedicated page was mostly play instructions and source listings, so it was removed.
  - (Removed on 2026-11-29 with their cards: see the entry at the top of this file.) Nine games from the docs-driven trial lived in `examples/samples/<name>/`, each a `game.tide` and a `tide.packages` that lists `rooms` (the menu that comes with tide: see Rooms, under Packaging and releases), so its folder works with `tide run`, and a game opens on Play, Host a room and Join a room with no code of its own for it. Until 2026-10-07 each carried a copy of one lobby file. Their original source and the earlier public draft remain in git's history; the owner's room-flow request authorizes adapting those samples.
  - Tag (`examples/samples/tag/`) is a tenth, and not one of the trial's: playground tag for up to eight, with bots, made to show Tide to people who build game makers (the owner, 2026-10-08, for Google Labs' Playground, which had launched the day before with every game in its showcase single-player: "a demo game specifically for them", then "3D and impressive looking", "msaa", and "sound... textures, shaders can be much more complicated"). Claude wrote it in that session, from the docs and the other samples; its rules, its look and its place in the gallery (after Sumo arena) are picks the owner hasn't confirmed.
    - It's five files, where the other samples are one, and `examples/samples/CMakeLists.txt` builds every `.tide` file of a sample's folder for it, in the order of their names, as tide compiles a folder's: `game.tide` is the match, `light.tide` the light, the materials and every frag, `shapes.tide` how meshes are made and the meshes of what moves, `yard.tide` what stands still, and `show.tide` the views, the sounds and the scores.
    - Its match is flat, a kid a `float2` in a square yard, and what's drawn of it is 3D with the yard's `y` as the world's `z`, on the pattern of Sumo's `light.tide`: a frag lights each pixel and paints it by what it's made of (wood, stone, leaves, brick, tiles, glass, clouds, all from noise), with a 2,048 pixel shadow map, 7,000 blades of grass a vert bends, the frame in a `RenderTarget.Window(samples: 4)`, and nine Blits to the window (half and quarter size blurs for the tilt-shift and the glow).
    - Nothing in it is a primitive drawn as it is (the owner, 2026-10-08, of the first version, which was boxes, balls and rolls: "I wonder if we could try and make meshes for them to make them look more like what they are meant to"). Every mesh in this sample is made in code as the game starts, from `shapes.tide`'s shapes: `PutLathe` (a profile swept round: trunks, the bell, a kid's shirt and cap, lamps), `PutBlob` (a ball sculpted by noise, smooth for leaves and clouds, cut in facets for rock), `PutTube`, `PutBox`, `PutRoof` and `PutPyramid`. Static glTF/OBJ imports have since been added (see the Assets page and `model` example); Tag still uses its procedural meshes. `PutTriangle` takes which way a face looks and winds it to match, which is what keeps a shape from being inside out. What stands still is added to one mesh with each corner's own paint (`Scenery.mesh`, drawn by `Baked` in one draw); what moves is a mesh of its own, drawn from a list of instances made again each frame (`Fx`): a kid's body is one mesh, tinted, and its arms, legs, hands and shoes are instances beside it.
    - Who's it is the `Recess` singleton's (`it`, `tagger`, `since`), not a field of a kid's: whoever was just caught stands for `COUNT` seconds, whoever caught them can't be caught back for `NO_BACK`, and one kid is it for `TOO_LONG` (15 seconds) at most before it moves on by itself, so a player who sits in the menu, whose kid is in the match all the while, holds nobody up.
    - It's the one sample with assets: seven clips in `sfx/`, which `sfx/make_sounds.py` makes from arithmetic alone (no recording is in them, so there's nobody's license), packed into its page. They were checked as far as a run's `--capture-audio` being sound and not silence: nobody had listened to them when this was written, Claude can't.
    - Checked by hand, with no test of its own: scripted runs with no window at 960 by 540, 1280 by 720 and 390 by 780 (touch), and two pages of the web-debug build in headless Chrome on this machine's GPU, one hosting and one joining through the relay we host, on WebGL and on WebGPU: both in the room in about two seconds, the same match in both, 144 frames a second. Not checked: a phone, a GPU that's slow, more than two players. The thumbnail is frame 700 of the 960 by 540 run, in 256 colors.
  - Two Forks (`examples/samples/two-forks/`) started as an eleventh sample: a co-op puzzle for two after Stephen's Sausage Roll (the owner, 2026-10-08: "a co-op version of Stephen's Sausage Roll that enforces teamwork in the puzzle design", then of its first, smooth look, "try to play into Stephen's Sausage Roll's graphical style too, almost like a PSX thing"). The owner has played the original eight and asked to preserve them. It is now a prototype outside the Samples gallery, with a public shareable game address above. The current game has 24 kitchens, six per region, direct kitchen-to-kitchen progression and mostly in-world feedback. The owner rejected the selection yards and explicitly chose to remove the selector for now (2026-10-09), while retaining the new puzzles and regional mechanics.
    - **The core rules** (`game.tide`): a chef is a body and a fork, a tile each; a step forward pushes with the fork, a step back with the chef's back, and a turn sweeps the fork through the corner (it pushes the way it turns) onto the chef's side (it pushes back the way it came from). A sausage is two tiles: pushed across its length it rolls onto its other side, along it it slides, and it pushes the next. What lands on a grill is cooked on the side that's down; twice is burnt, and one with no land under either half sinks. Every side of every sausage once is the level. Each chef blocks the other and the sausages with its body and fork. A gas grill is out while either chef stands on a pedal, and cooks what's lying on it when it lights again. A move is all or nothing; the chefs move the first one first in a tick, so concurrent input is an order of single moves. There's no requirement to return to the kitchen's initial chef positions.
    - **Regional mechanics:** Saltwater Coast focuses on handoffs, landings and deliveries over water; Golden Fields develops gas-valve timing and changing jobs. Highland Pass introduces `Tile.Ice` (plan `i`, walkable): after a forced shove, sausages wholly on ice glide until either half reaches a non-ice tile or a rock, the partner's body/fork or a resting sausage stops them. Every crossed tile counts as a roll where applicable. Chains glide together; iteratively removing blocked gliders makes the result independent of sausage array order. Later blockage stops the glide, while an initially blocked shove rejects the whole move. A failed turn's second push restores the first push and every glide. Cooking is checked at final landing; the first non-ice half stops a glide, so no intermediate grill contact is lost. Ember Crater introduces `Tile.Ember` (plan `+`, a non-walkable grill): `BellowsOn` is true only while both chef bodies stand on pedals. It cooks on arrival while hot, or on the transition from off to on; lighting the same side again burns it. All eleven established plans and names remain unchanged.
    - **A player alone has both chefs**, one at a time (`Kitchen.lead`, changed with Space), and a second player takes the other chef. Whoever stays when one leaves has both again. The match takes two players (`maxPlayers = 2`).
    - **State and undo:** `Board` is fixed-array data in `Kitchen`, without entities. A move is a function on the struct; `List<Past>` keeps 256 moves, restoring both chefs and all sausages. Completion bits and layout revision are match state and participate in snapshots/networking. `Scenery.layout` is local presentation only. Restart remains an undoable move. The removed selector has no state, commands, rendering or solver left in the game.
    - **Progression** (`journey.tide`, `game.tide`): the match begins in the first kitchen behind the original Rooms Play/Host/Join menu. Play goes straight into that kitchen. Cooking awards its completion bit, then after `CHEER` ticks `NextKitchen` opens the next puzzle automatically, with no selector between them. Each region has six consecutive kitchens; stable level ids remain coast 0,1,2,11,12,13; fields 3,4,8,14,15,16; highlands 5,6,9,17,18,19; crater 7,10,20,21,22,23. Completing the last wraps to the first. The meatball yards, selection pans, plate gates, travel/shortcut commands and M return action have been removed. Cross-session saves and a low-gravity region are not built.
    - **Testing skips:** N opens `NextKitchen` immediately, in the same regional order as normal progression, wrapping to the first. The on-demand guide (H, gamepad West, or touch ?) has a deliberately revealed Testing shortcuts toggle and Skip kitchen control. `Goto` synchronizes both players, resets undo/movement and gives no cooking credit. Skip is absent from ordinary play's HUD.
    - **The kitchens** (`levels.tide`): the original first three teach sliding over water, rolling to cook, and holding the gas. The other established levels retain their original state graphs. Thirteen additions develop each region: The landing / Around the pier / Double delivery (11/14/19 minimum moves); Cold storage / Valve courtyard / Trading shifts (15/16/20); First frost / The chute / Human brake (12/16/19); Two bellows / Hot corners / Pressure dance / Chimney work (7/17/23/29). Human brake has an actual partner-stopper move: a chef parked at (0,2) stops a southward glide on (0,1); without that body the sausage continues and presents the opposite side. The miner's ice and bellows modes and the shared JS rules design candidates, rejecting bounded searches that gave up. `node examples/samples/two-forks/tools/levels.mjs --ways` reproduces the paths and every pin.
    - **Solvability:** `two_forks_tests` exhausts the actual match's reachable states for all 24 kitchens, pinning shortest completion, total positions and both solo frontiers. Every kitchen is solvable together; neither chef alone can complete any of them. The C match and JS solver agree on all pins. The largest added graph is 22,920 positions. The rule/input/command/exhaustive tests remain; progression integrations cover direct boot, actual cooking and automatic advancement through every kitchen, Goto authorization/reset/credit, and snapshot restore. The obsolete map tests and `tools/map.mjs` were removed with the selector.
    - **The look:** the PSX treatment is retained: about 270 vertical pixels, flat faces, corners snapped to frame pixels, texel materials, hard shadows, color quantization and ordered dithering. No blur, glow post-process or MSAA. `shapes.tide` keeps copied procedural builders so the game stands alone. `light.tide`, `island.tide` and `environment.tide` give the coast moorings and original surf, fields trees/wheat, highlands snowy peaks/pines and the crater flowing lava/ash. Ice has cyan frost/cracks; bellows hearths visually follow the same both-pedal state as the match. Lava carries coherent crust rafts, glowing currents/fissures, cooled banks and moving vent smoke/embers; the coast water shader's math stays unchanged. Dressing stays outside playable footprints.
    - **UI** (`ui.tide`, `show.tide`): ordinary play has no header, progress dashboard, crest or button tray. Room connection/pause keeps a quiet GUI and the original package flow. Touch keeps translucent arrows, chef swap and ?. H/West/? opens a guide with controls, wrapped puzzle hints and Undo/Reset actions; it can reveal the testing skip. Map labels, pan numbers, meatball graphics and all map controls have been removed.
    - Sounds are made as Tag's are (`sfx/make_sounds.py`, arithmetic alone), and nobody had listened to them when this was written. Surf is quieter inland and silent at the crater.
    - **Validation:** all fifteen tests pass after merging the latest compiler work, natively (6.9 seconds) and under WASI (9.0). The new progression test cooks all 24 kitchens with actual two-chef inputs and verifies completion credit, automatic region-order advancement and wrap. Native two-process captures checked direct puzzle boot, shared movement/undo and a skip from one player, with both views agreeing. Muted headless Chrome checked WebGL/WebGPU direct Play, all 24 N skips/wrap, keyboard recovery/help, and phone touch movement, chef swap, guide Undo/Reset/Skip. Fresh rebuilt-artifact smoke repeated direct boot, the first region boundary and phone controls/help without runtime/rendering errors. Its subsequent move to private admin serving is validated separately above. A real phone and two machines through the relay remain untested.
  - `sample_games` builds them natively, and on the web stages public pages at `docs/static/samples/<name>/index.html`, beside the gallery's checked-in screenshots in `docs/static/samples/thumbnails/`. Two Forks stages only under `docs/static/prototypes/two-forks/`. The source globs use `LIST_DIRECTORIES false`: the CLI's hidden `.tide` cache directory must not be mistaken for a `.tide` source file. The Docs workflow builds them, and the docs' test opens each game the public gallery links to and checks it draws (see Docs site); prototype URLs and admin catalog protection have the separate HTTP tests above.

- **Rooms volume settings, 2026-10-09:** the Matches page documents the title/room Settings buttons, the volume slider and `Page.Settings`, and the local `Lobby.volume` range/default and lifetime. Back/Escape returns to the menu that opened Settings. The package README describes the same behavior. `npm run build` passed.

Confirmed presentation/physics rewind (2026-10-11): Views, confirmed-state guidance, networking, input and both physics package pages describe confirmed interpolation, opt-in read-only rewind queries and timestamp trust boundaries. C hosts forward both intervals before marking presentation. Singleton methods and the changed frame ABI are documented with the spec; the production docs build passes. Implementation and full native/web validation are in the subsystem notes.

Inside Out shared-world revision (2026-10-11): the existing public prototype
and authenticated catalog now describe two freely travelling makers, nested
rooms and canonical recursive doorways. Its gameplay thumbnail uses the
new flat workshop capture. Site check/build and all 23 analytics/admin,
production HTTP/SEO/access checks pass; staged and production HTML matches
the web-release game. Game-specific contracts and validation are recorded in
`notes/inside-out.md`. The public URL and catalog access boundaries are retained.

The revision was deployed to the existing `tide-website` Fly app directly
from `09b68b4b` (release 255); its health checks passed. Anonymous Inside Out
HTML/thumbnail requests return 200 and match the tested release bytes. A
two-browser check of those downloaded bytes with the production relay passed.
The packaged catalog retains the incoming CRACKED, Inside Out and Two Forks
entries, with no stale HTML from removed prototypes. No CI was dispatched.

Inside Out focused-view revision (2026-10-11): the catalog description and
gameplay thumbnail now show the per-maker dimension and its containing world.
The public URL and authentication/discovery rules are unchanged. The final
web-release page is restaged; Svelte check has zero errors/warnings, the
production build passes, and all 23 analytics/admin and production HTTP/SEO/
access checks pass. Camera, audio and gameplay evidence belongs in
`notes/inside-out.md`.

That focused-view revision deployed directly from `c298c929` to the existing
Fly site (release 256); health checks passed. Anonymous game and thumbnail
requests return 200 and match the validated release hashes. The packaged
catalog still contains only Inside Out, CRACKED and Two Forks.
Two-browser WebGPU gameplay of the downloaded page with the production relay
passes, including the focused-camera and recursion checks. No CI was dispatched.

Inside Out spatial-zoom revision (2026-10-11): the authenticated catalog
description now explains automatic pushing followed by blocked doorway entry.
Its new gameplay thumbnail shows Peach nested in Mint with the partner outside.
The public URL and discovery/authentication boundaries remain the same.
Svelte check reports zero errors/warnings, the production build passes, and
all eighteen analytics/admin plus five production HTTP/SEO/access tests pass.
Release, staged and packaged Inside Out HTML are byte-identical. Game-specific
camera, movement, campaign and audio evidence is in `notes/inside-out.md`.

The maker-passage follow-up retains that public serving contract. After the
clean integration through `origin/dev` `6adfbae9`, all 64 staged pages match
their release artifacts, including the incoming Underfoot and CRACKED pages.
The authenticated catalog retains Underfoot, Inside Out, CRACKED and Two
Forks. All 225 grammar checks and the full WebGL docs/gallery smoke pass;
Svelte check has zero errors/warnings, eighteen analytics/admin checks pass,
and the final production build and five HTTP/SEO/access checks pass.
Inside Out's final packaged HTML hash is recorded in `notes/inside-out.md`.

Final integration through `origin/dev` `4df2b647` brought unrelated CRACKED
and Underfoot updates, which were rebuilt/restaged before deployment. All
64 playable pages and four prototype thumbnails match the final package;
the production build and five HTTP/SEO/access checks pass again. Source
`a701de03` deployed directly to the existing Fly app as release 258 and passed
health checks. Anonymous Inside Out HTML/thumbnail requests return 200 with
the tested final hashes, and two-browser gameplay of those downloaded bytes
through the production relay passes. No CI was dispatched.

Inside Out local-camera revision (2026-10-11): its catalog description and
gameplay thumbnail now show the whole current room with one tile of outside
context. Camera targets no longer follow the partner. Public serving,
catalog authentication and the other three prototypes are unchanged. The
site check has zero errors/warnings; its production build and all eighteen
analytics/admin plus five production HTTP/SEO/access tests pass. Release,
staged and packaged Inside Out page/thumbnail bytes match; their hashes and
game-specific camera validation are in `notes/inside-out.md`.

The clean merge through `origin/dev` `39fe3e4f` brought shared compiler,
platform/web and docs updates plus current Underfoot changes. All 64 playable
pages were rebuilt/restaged and match their production-package copies; all
four prototype thumbnails match as well. Docs check has zero errors/warnings,
226 grammar tests pass, and the production build plus five HTTP/SEO/access
checks pass again. The integrated Inside Out hash is in `notes/inside-out.md`.

Source `ff775a99` deployed directly to the existing Fly site as release 259
and passed health checks. Public Inside Out HTML and thumbnail return 200
with the tested integrated hashes; the catalog retains all four prototypes.
Two-browser gameplay of the downloaded page through the production relay
passes, including fixed local framing while the partner goes off-screen.
No CI was dispatched.

Inside Out nearby-maker/icon revision (2026-10-11): its catalog description
now explains the glimpse of a partner beside the current room. The refreshed
gameplay thumbnail shows the wider fixed containing-world context and box/
player goal icons. Public serving and catalog authentication remain unchanged;
Underfoot, Inside Out, CRACKED and Two Forks are retained. Svelte check has
zero errors/warnings, the production build passes, and eighteen analytics/
admin plus five HTTP/SEO/access tests pass. All 64 playable pages and four
prototype thumbnails match their release/staged/packaged copies. Final
hashes and game-specific evidence are recorded in `notes/inside-out.md`.

Integration through `origin/dev` `430961d7` brought compiler/shared asset
runtime and Underfoot updates. All 64 playable pages were rebuilt/restaged;
their release, static and production-package bytes agree, as do all four
thumbnails. The site check stays clean, 227 grammar checks pass, and the final
production build plus five HTTP/SEO/access tests pass. The final Inside Out
hash is in `notes/inside-out.md`. No CI was dispatched.

Source `421f1f25` deployed directly to the existing Fly site as release 260
and passed health checks. Public Inside Out page/thumbnail requests return
200 with the tested final hashes. Two-player WebGPU gameplay of the downloaded
page through the production relay passes, including the nearby partner glimpse
with fixed local framing and recursive doorway travel. The collaborative
preview navigates to the public URL. No CI was dispatched.

## Shared components and Transform (2026-10-12)

Entities and Local state now document shared component definitions, explicit
local placement/access, built-in local TRS, deferred parenting and descendant
lifetime. The spec separates approved architecture from first-build API/details
and remaining prefab/editor and presentation work. Existing Transform examples
use its built-in localPosition/localScale fields. The local-state live example
and shared grammar probe use the new placement syntax. Final docs/grammar build
results are recorded in notes/language.md. Nothing is deployed by this task.

## Package documentation navigation (2026-10-12)

The owner's package-discovery request replaces the Physics sidebar group and
scattered package entries with one Packages section. `docs/packages/index.md`
lists all five bundled packages by dependency name and namespace, links their
API pages, distinguishes optional packages from built-in engine features and
explains how to find README/docs/examples for git and local packages, including
documentation at a pinned commit. README guidance is an authoring recommendation;
no documentation metadata, registry or new CLI command is implemented.

Existing physics pages, Lobby, Steam and the package usage/authoring guide move
under `docs/packages/`. Rooms' menu/API/customization sections move intact from
Matches to their own package page; Matches keeps the engine session/room guide
and links to both optional menus. The existing split-section mechanism forwards
its moved customization anchors. Internal links, bundled package README URLs and
current layout notes follow the new routes. Former whole-page routes are no
longer in navigation, search or the sitemap; no route aliases were added.
Package APIs, gameplay examples and language semantics are unchanged.

Validation: `npm run build` passes with page/sidebar, link and anchor checks;
`npm run check` reports zero errors/warnings; `git diff --check` passes. Existing
allowed 404s cover unstaged game/example HTML. Node is 24.15.0 in this shell;
no Node test suite or game was run. The collaborative browser confirms the new
overview, catalogue and navigation on the local development site. No site
deployment or CI dispatch was requested.

## Box3D component completion (2026-10-22)

The package page now documents all nine joint settings, HullCollider, static
HeightFieldCollider, BodySettings, collision/query filters, live geometry and
material edits, and deferred component removal. Its obsolete read-once and
missing-feature claims are removed. Contracts, validation, determinism and
measurements live in notes/box3d.md; the README has the same public API.
`npm run build` passes, including link/anchor checks. Expected 404s are the
unstaged playable examples in this fresh checkout. No site deployment.
