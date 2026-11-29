## The reveal waits only for what a frame drew with (2026-11-24)

Owner, on Firefox loading the docs' Render3D examples very slowly: "go with A", the loader waiting only for the
pipelines the first frames draw with (rendering.md left it open, 2026-11-10). Before, `tide.js` revealed a page
once every live required pipeline had settled, and that included `tide_platform_prewarm`'s guesses for shaders never
drawn (`kind_keys`). On a page there are no remembered keys, so every shader the game's table has gets a guess as
soon as one of its kind draws, in that kind's most common configuration. In the Render3D example that's depth only
(the shadow passes outnumber the HDR pass), so four big lit shaders (the other Lit, the impostor program and their
skinned twins, 34-46 KB of WGSL, about 1.4 s each cold on Chrome D3D12) were compiled into a setup no lit draw ever
uses, and the reveal waited for them.

- **The frame says what it left out.** `frame_left_out` (platform.c) counts, from the start of each
  `tide_web_frame`, draws left out because their pipeline is still being made (`pipeline_made`; its planning calls
  in cull.inc count the same steps again, which only matters as zero or not) and game compute dispatches left out for
  their own or the engine's list kernels (`pipeline_pending`, compute.inc). A pipeline that failed is never waited
  for, as before. The new export `tide_web_frame_left_out` reads it. Natively nothing reads it, so `leave_out` is a
  no-op there and the count is web-only (clang 23's `-Wunused-but-set-global` refuses a global only written).
- **The page reveals** a fresh drawn frame that left none out, with the standard host's
  `tide_web_startup_ready` as before. Guesses and anything else not drawn with go on compiling after it. A program
  without the export keeps the old rule (every required pipeline). The `shaders` progress still counts every
  required pipeline, so `done` can come before `loaded` reaches `total` (docs/tools/cli.md says so).
- Not covered by the count, as before: draws left out for a mesh not uploaded yet, and dispatches waiting for their
  images. Native is unchanged: the standard host's loader still waits for `tide_platform_prewarm_waiting`, guesses
  included.

Measured on this machine (RTX 4080 SUPER, headless Chrome 158 on D3D12, fresh profile each run, ms from `start` to
the reveal). Firefox 160 gives headless runs no WebGPU adapter, so its one-pipeline-at-a-time compiling was imitated
by chaining Chrome's `createRenderPipelineAsync` calls:

| Render3D example | Before | After |
|---|---|---|
| Pipelines in parallel | 2027, 2090 | 1926, 1801 |
| One at a time | 7189, 7440 | 2271, 2186 |

`notes/repro/shader_startup.mjs` against the rebuilt `render3d` and `render3d-materials` pages (three runs each)
passes its check that the reveal comes after the scene's material pipeline first draws: it reveals on that frame,
with two to four guesses still compiling. Tests: `tide_web_runtime`'s new case (a frame that left a draw out isn't
revealed; pending guesses don't hold one that left none out), and the existing reveal case, which keeps the old rule
without the export. `tide.release.js` regenerated.

Validation: web-release `tide_web_runtime`, `tide_platform_host_wait`, `_draw`, `_compute`, `_prewarm`,
`_web_first_tick`, `tide_render3d_pixels` and `_material_pixels` pass (software WebGPU); native sanitize
`tide_platform_draw`, `_compute` and `_prewarm` pass (configured with `TIDE_EXTERNAL_DIRS` empty: the prototypes'
`fresh-coat` names a `test/test.c` that isn't there); the docs build passes. Firefox itself is unmeasured.

## The page's safe area, and presses on an unseen game (2026-11-29, later)

- `tide.js` measures the page's safe area: an unseen element of its own (`#tide-safe-area`, fixed, zero-sized) has
  `env(safe-area-inset-*)` as its padding, which is the only way a script reads them, and the canvas's insets are
  how far each reaches over its rect (`measureSafe`, in canvas pixels), when the page resizes or turns or the canvas
  changes size. `canvas_safe_inset(edge)` gives them to `tide_window_safe_insets`. The browser says none unless the
  page asks to reach under a notch, so the default shell now has `viewport-fit=cover`: a game draws to the edges and
  keeps what matters in `Screen.safeArea`, as on Android 15. Chrome's DevTools emulate a notch
  (`Emulation.setSafeAreaInsetsOverride`), which is how it was looked at; `tide_platform_web_safe_area`
  (`platform/tests/web_safe_area.c`) sets the element's padding as the browser would and checks what the program
  reads with the canvas in the page's top left corner, its bottom right corner, and with none.
- **No press reaches a game that isn't shown** (the gap the reveal left): from its first draw until `reveal()`, a key
  going down, a mouse button going down and a finger landing are dropped (`unseen()`); what's let go is heard, so
  nothing stays held. A program that hasn't drawn takes every press, so the platform's tests, which draw nothing, and a
  game's very first frames are as before. What the page's own script sends (`isTrusted` false: a test's or an
  embedding page's made-up events) is heard all the same: it's no player's, and the platform's tests that draw and
  send keys raced the reveal on CI's macOS, whose software WebGPU makes the first whole frame late
  (`tide_platform_web_stats`, run 46278466969). `tide_web_runtime` pins it.

## The game is unseen until its first whole frame (2026-11-29)

The owner, of GRAVEWAKE's public page with its menu drawn and "Compiling shaders 10 / 27" over it: "the compiling
shaders is present while the game is rendering which looks unprofessional; ideally the game should only show/initialize
once this compiling shaders stage is done no?". The loader (`#tide-loading`) is over the canvas, and the canvas showed
every frame from the first: a game's menu shaders are ready before its scene's, so the menu drew, half laid out (its
buttons at their words' width until a frame remembered the column), over a black scene, with the loader's words on
top. `frame()` already waited for the first whole frame (no draw left out for a pipeline still being made) to resolve
`Tide.start()` and say `done`; only the canvas didn't wait.

- `tide.js` sets the canvas's `opacity` to 0 as the page starts, and `reveal()` takes it away when the first frame
  settles (`firstFrame`, as `progress('done')`; also for a program that ended before it drew, never for one that
  failed, where the loader says why). Once: a hot reload's `begin` goes on in the running build's place and never
  hides it again. Still drawn and still taking input meanwhile (opacity, not `display` or `visibility`), so nothing
  about frames, WebGPU's canvas or events changes, and a tap there during loading reaches the game as before.
- The loader goes at once (`transition: none`), so none of its words are ever over the game, and on a page of its own
  (a loader, and not `embedded`) the canvas fades in over 0.3 s where the loader was. In a frame (`?embedded` or
  `Tide.embedded`) it's at once: the page around shows the frame itself on `Tide.start()`'s promise, and the docs'
  camera examples compare pictures once their frame's opacity is 1.
- A custom shell with no `#tide-loading` shows its background until the game is whole. The prototypes' Underfoot and
  Inside Out shells had none and got the engine shell's loader in their own colors (tide-prototypes, 2026-11-29).
- Test: `tide_web_runtime`'s "web pages keep the canvas unseen until the first whole frame, and fade it in only on
  their own" (the slice of `tide.js` run in a VM: unseen, revealed; fade on its own page, at once embedded by option
  or address and with no loader; the loader made to go at once). Looked at in muted headless Chrome on this machine's
  GPU, a picture every 0.4 s: GRAVEWAKE showed the loader alone through "Compiling shaders 53 / 64", then the whole
  menu over its scene, and Underfoot its new loader, then the game. `tide.release.js` regenerated (84,342 bytes).
- Passed: `tide_web_runtime`, `tide_platform_web_keys`, `_web_touch`, `_web_embedded`, `_web_lag`, `_readback`,
  `_readback_depth_fallback`; the prototypes' `underfoot_play_webgpu` and `inside_out_materials_webgpu`, which
  screenshot pages; the docs build, `test:admin-http` and `test:exports`; and `docs/tests/examples.mjs` whole
  (`TIDE_DOC_EXAMPLES` and `TIDE_DOC_PLAYGROUND` on): every teaching example, the gallery's eleven, Earth, the
  playground and the graph playground, with `test:playground` 19 of 19.

## A held finger on the canvas (2026-11-29)

For the demos made playable on phones that day. `tide.js` sets the canvas's own style as the page starts:
`user-select` and `-webkit-user-select` none, `-webkit-touch-callout` none and a transparent
`-webkit-tap-highlight-color`. A thumb held on a game's button is a long press to a phone's browser, which answered
it by selecting, by its menu or by a flash, and two of the prototypes' own shells had the rules where the default
shell hadn't. In the runtime it's every shell's. `touch-action` was the runtime's already (`followGestures`).
`tide.release.js` regenerated (84,146 bytes). The default shell still doesn't ask for `viewport-fit=cover`: the
browser keeps the page inside a notch's safe area, and nothing gives a game the insets yet (`notes/gui.md`, Every
finger, gaps).

## Checkpoints on a page (2026-11-17)

`tide.js` gives every program `checkpoint_save`, `checkpoint_saved`, `checkpoint_fetch`, `checkpoint_copy` and
`checkpoint_list` (stubs keep nothing); the `tide run` block replaces them with requests to tide's server, with the
X-Tide header, and fetches a `--from` checkpoint before the first build starts. `tide.release.js` regenerated.
Each takes a kind first (0 a checkpoint, 1 a recording, 2026-11-17), with a list per kind.
notes/standard-host.md, Checkpoints.

## [Linear] images (2026-11-14)

WebGPU uploads `TIDE_GPU_SRGBA8` as rgba8unorm-srgb; private GPU color 10 is the same sRGB attachment format
for converted target sources only. Public target formats and screen behavior do not change. BC1/BC3 and
RGBA authored chains carry a transient `TIDE_BLOCKS_SRGB` bit and select the corresponding unorm-srgb format;
unsupported BC uses the existing whole-chain decoded RGBA fallback with the bit retained. Mip passes sample
linear values and write sRGB attachments, so averaging occurs in linear light. Grid arrays use the sRGB
format in the same partial-write path. The release runtime is regenerated with cmake/web_runtime.mjs.
Private target-copy lifetimes and static capture roles are in rendering.md. Integrated pass 33's 16 marked-image
cases pass web-debug SwiftShader WebGPU, including prewarming/device loss, changed target colors and copied
mips, as well as native ASan Vulkan with validation. Runtime audit confirms that unsupported BC whole-chain
RGBA fallback retains its sRGB upload flag; GPU-none reaches its existing no-op RGBA fallback safely.
No hardware-WebGPU or other-device coverage is claimed here.

# Fixed-frame GPU reads (2026-11-14)

Hidden fixed-size canvases (init_canvas resizable=false, used by headless fixtures) defer the next WASM frame
until outstanding buffer map promises settle. No browser thread blocks; ordinary resizable pages keep polling
asynchronously. Vulkan uses buffer_read_wait at the same boundary. Release runtime regenerated. Pixel-read
and kernel fixtures cover exact frame counts, RGBA16f and resolved colors; contracts: render-targets.md.

## Storage images and Texture3D (2026-11-14)

Backend contracts and validation are in rendering.md, Storage images and volumes. `tide.js` creates `dimension:'3d'`
textures with one mip level and three-axis sampler wrap. `gpu_volume_write` reads a checked box from the whole
volume's rows/slices. Invalid dimensions, device-limit extents and more than 128 MiB are refused before allocation.
Volumes additionally use validation and out-of-memory error scopes: optional `texture_status(id)` reports pending
(0), ready (1), or failed (-1), and the renderer exposes no pending/failed image to a binding. Pending CPU uploads
keep only a packed copy of their box until the scopes succeed, so heap growth, game writes, device replacement or
resource release cannot turn them into borrowed/stale bytes. Failure discards them. Ordinary textures report ready.
`gpu_web.c` preserves the existing three-bit read banks, overriding a volume's read through
`gpu_pipeline_image_read(slot,8)`; `gpu_pipeline_images(writes,formatsLow,formatsHigh)` carries storage formats as
nibbles. Layout keys include storage formats and dimensions, and sampled/storage views reuse binding `1+2i`.
Storage-image bindings are write-only and have no sampler. The existing queue submissions preserve pass/dispatch
order. Offscreen RGBA8 and preferred-format window pipelines are distinguished by the internal WINDOW target bit.

`cmake/web_runtime.test.mjs` adds storage-image format/dimension/layout checks and allocation/partial-upload bounds
checks (including mocked OOM, pending state and owned upload bytes); all 15 tests pass on Node 24.22.1. The release runtime and source manifest are regenerated. The web-debug
compute page passes through device loss; targets, kernels and shaders pass, followed by draw and images after the
window stand-in kind was corrected. Prewarm's expected new variant is documented in rendering.md. Real-GPU web
lanes, other operating systems and Android remain separate validation.

Final current-source validation (after the HDR round-trip witness was moved inside the frag, preserving exact
sample comparisons without depending on UNORM half rounding): the web-debug `tide_platform_images`,
`tidec_e2e_texture3d` and `tide_tests` targets build without warnings. All 30 focused CTests pass: the image and
volume diagnostics, WGSL golden, SPIR-V validation, reload/resource E2E and WebGPU image fixture. Node 24.22.1
WASI passes all 117 `tide_tests draw_` cases, including volume size/lifetime/recreation and Grid3 depth/change
coverage. The WebGPU fixture includes conditional initialization by contentRevision, runtime image-alias rejection,
RGBA16F 2D writes, exact image ordering, volume filtering, and device loss. HLSL/FXC validation is native coverage.

## Shared modules and host readiness (2026-11-07)

`tide.js` now shares a `GPUShaderModule` by exact WGSL source among live
pipelines, with reference-counted release and clearing on device loss. Source
changes and fail-pipeline injections cannot alias. Runtime tests pin reuse,
release, changed sources and replacement-device creation. The shipping runtime
is regenerated. Renderer warmup heuristics and local timing evidence are in
rendering.md, Smaller speculative shader warmup.

Correction to the first-frame fix below: a draw with all currently known
required pipelines ready can still be the standard host's own loading screen.
The game had not begun, so it had not requested the scene's shaders yet.
The standard host now reports startup readiness via the platform's web-only
`tide_platform_startup_ready` and exported `tide_web_startup_ready`: false during
host loading, then true for local Main or once the first match view exists.
Terminal initial connection failures release it too, for local error/retry UI.
The page additionally requires this signal before resolving `Tide.start()`.
Custom hosts default to ready; pages lacking the export keep their previous
draw-based behavior. Frames and progress continue while waiting. No generated
game ABI or simulation code changes. The local real-GPU startup probe verifies
the ready promise comes after the examples' actual material draws; the Node
regression independently rejects a controls-only frame while the host waits.
Focused native/software/hardware/docs checks are recorded in rendering.md.

## Shader compilation progress on the web (2026-11-07)

Initial pipeline readiness now reports `Tide.onProgress` stage `shaders`, with
settled/live required pipeline counts in `loaded`/`total`. Optional acceleration
pipelines are excluded; failed required pipelines count as settled. The standard
shell says “Compiling shaders X / Y” with a determinate bar. Identical progress
events are suppressed, and a finished shader wait returns to `start` until a
frame actually draws. The game frame loop keeps running without awaiting pipeline
promises. This does not move synchronous WASM setup or driver work off-thread.
The docs embed relays this status outside its still-hidden iframe. Runtime tests
cover counts, continued frame execution, deduplication, terminal progress and the
embed's callback restoration/abort handling. The release runtime is regenerated.
Validation: all 12 Node 24.22.1 runtime tests, the docs type check (zero errors
or warnings), and the production docs build pass. Actual browser/GPU timing is
not measured; the continued-frame guarantee is checked with delayed promises.

## First-frame readiness waits for scene pipelines (2026-11-07)

The docs' Render3D examples could reveal their controls over a black scene:
`Tide.start()` resolved on any draw, while required scene pipelines were still
compiling asynchronously. `tide.js` now waits until every live required pipeline
has either compiled or failed, and a fresh frame has drawn. The draw flag resets
each frame so a controls-only draw from an earlier frame cannot satisfy readiness.
Optional acceleration pipelines do not delay startup; freed pipelines and entries
discarded on device loss do not hold it. This changes only initial reveal/loader
readiness, not compilation speed, rendering order or simulation. The shipping
runtime and source manifest are regenerated, and the CLI page documents readiness.

The Node regression executes production frame and pipeline functions with delayed
render/compute promises, optional pipelines, rejection, freeing and device loss.
It fails against the previous runtime on the premature controls-only reveal;
all ten web-runtime tests and the production docs build pass with the fix on
Node 24.22.1 (the usual allowed unstaged-game 404s). No actual browser/GPU
startup timing or reproduction of the owner's exact delay is claimed. This fresh
checkout has no compiled game pages; native code is unchanged.

## Bounded generated view lookups (2026-11-07)

Foldline exposed a V8 module-compilation failure: a large partial-field view
query forced an all-archetype previous-state lookup into each query branch,
exceeding the function-local limit before instantiation. Codegen now outlines
large previous-field lookups while retaining the small inline path. No WASM
imports, runtime JavaScript, browser flags or view ordering change. The
`view_lookup_size` regression reproduces the old failure without prototype
assets; interpolation and unchanged-match checks run on native/WASI. Exact
heuristic, negative proof and focused validation: language.md, Bounded view
interpolation lookup expansion.

# Web builds

## Deterministic scene preparation (2026-11-05)

Scene prepare blocks use the existing WASM background worker provider on isolated/threaded pages; main-thread
networking and views read retained observational snapshots. The same generated deterministic code and readiness
commands run on native/web. A host/page without background workers falls back synchronously, as local workers do.
No JavaScript protocol or loader change. Contracts/fixtures and validation: language.md, Deterministic scene preparation.

## GPU lists in pools, on WebGPU (2026-11-05)

A shader's GPU lists are ranges of two pools (`notes/compute.md`, GPU lists in pools): `MAX_STORAGE` in `tide.js` is 4
(`TIDE_GPU_MAX_STORAGE`), and a pipeline binds the two pools (and a kernel its run record), so a bind group holds 3
storage buffers at the most, within WebGPU's default 8 a stage. `requestDevice` now asks for the adapter's
`maxStorageBufferBindingSize` and `maxBufferSize` (`requiredLimits`, those the adapter has, in every request it makes; still no descriptor where nothing is asked), as the pools grow to
what one binding reaches (`gpu_storage_most`, the least of the two, which `gpu_web.c` takes as a double: a JavaScript
number). A pool made again bigger frees its old buffer after the copy's submit (each pass and copy is submitted as it
ends, so a buffer destroyed then is one no unsubmitted work names). Each pool is bound whole; a kernel that writes
one binds it once, as `storage`, so no binding aliases another (Dawn's writable-aliasing check). Tests (web-debug,
SwiftShader): `tide_platform_kernels` through its lost device, `_compute`, `_cull`, `_cull_fallback`, `_occlusion`,
`_draw`. The real-GPU lanes (`web-hardware`, `web-hardware-d3d11`) weren't run (optional). After Textures and
samplers apart (below), a bind group is the uniforms, 16 textures, 16 samplers and 3 storage buffers at the most.

## Texture arrays (2026-11-05)

Imports `gpu_array`, `gpu_array_depth`, `gpu_array_layer`, and since the gaps were closed `gpu_array_blocks` (BC
layers, each a whole chain), `gpu_array_of` and `gpu_array_write` (a `Grid3`'s: `writeTexture` at `[x, y, layer]`,
dropping the bind groups that read its smaller images, made again when next read); reads 6 and 7 are `'2d-array'` in a
layout. A cube's and an
array's per-layer views are `layered`. Details: notes/textures.md, Texture arrays: built.

## Textures and samplers apart (2026-11-05)

`gpu_image(slot, id)` and `gpu_sampler(slot, filter, wrap)` replace `gpu_sample`; `gpu_pipeline_samplers(count, low,
high)` gives each sampler's read, 3 bits each, where a pipeline's samplers aren't its textures' own (`ownSamplers`).
Layout keys are `reads/samplerReads`. Details: notes/rendering.md, One image a texture.

## Pipelines the browser can't make, and Dawn's Direct3D 11 (2026-11-05)

`tide.js`: a pipeline made at once is made inside `validation` and `internal` error scopes, and one whose scopes
catch an error or whose background promise rejects is `failed` (`gpu_pipeline_failed`, gpu_web.c's
`pipeline_failed`), let go and said once; `gpu_pipeline_optional` marks one the renderer can do without (the GPU
culling's and the depth pyramid's kernels), made in the background whatever `gpu_background` says. `fail-pipeline=`
in the address makes the named pipelines fail as they're made, for tests. The test runners' adapter probe
(`cmake/web_gpu.mjs`) also reports `backend`, and `TIDE_WEB_HARDWARE=d3d11` (`ctest --preset web-hardware-d3d11`) runs
the hardware lane on Dawn's D3D11. The release runtime was regenerated. notes/drawing.md, A culling kernel that can't be
made; notes/shaders.md, Kernels on Dawn's Direct3D 11; notes/testing.md, The hardware web lane on Direct3D 11.

## Occlusion culling's depth on WebGPU, its samples read (2026-11-05)

`gpu_depth_far` became `gpu_depth_now` with `gpu_depth_samples` (`depth_now` in gpu_web.c): a multisampled target's
depth is its samples' own texture, wrapped once as a texture of the program's (`t.samples`, let go with its bind
groups when the target goes), which occlusion's pyramid kernel loads sample by sample (`READ_SAMPLES`, a
`multisampled` depth binding in `layoutFor`); `depthFarthest` and `t.far` are gone. The release runtime was
regenerated. drawing.md, Occlusion's measure made cheaper.

## Occlusion culling's depth on WebGPU (2026-11-05)

`gpu_depth_far` (tide.js, `depth_far` in gpu_web.c): a target's depth texture; a multisampled target's every sample's
farthest, written by a pass of its own (`depthFarthest`) into a texture kept with it (`t.far`, freed with it); the
canvas's depth, now made `TEXTURE_BINDING` too, as a texture of the program's (`windowTarget.far`, let go, with its
bind groups, when the canvas's depth is made again; 0 after a lost device). The release runtime was regenerated.
`tide_platform_occlusion` runs on WebGPU (`pixels`). drawing.md, Occlusion culling from a depth pyramid.

## WebGL removed (2026-11-05)

WebGL 2 went with the other GL backends (`notes/rendering.md`, GL backends removed): compute is guaranteed, and WebGL can't compute. Claude's, Provisional:

- **`tide.js`** has no GL half: no GL functions by C name (the program's `env` imports are its memory alone), no `glGetError` wrapper under `checkGL` (which now means WebGPU validation errors and shader warnings stop a test page), no `forgetGL`, no `KHR_parallel_shader_compile`/`EXT_color_buffer_float`/`WEBGL_compressed_texture_s3tc`. `backend=` in the address and `Tide.backend` are gone; the test shell no longer strips `backend=` or checks `expect-angle=`.
- **Any adapter will do:** `findDevice` takes whatever adapter the browser gives, its software (fallback) one too, which used to be refused in favour of WebGL on a GPU. Why there's none is kept (`noDevice`: no `navigator.gpu`, no adapter, or the request's error).
- **`tide_web_init_canvas` returns a `bool`:** true once WebGPU is configured on the canvas with the device found before the program started (the old 0/1/2 of `TIDE_WEB_NO_CANVAS`/`WEBGL`/`WEBGPU` is gone). False: the page hides the canvas and puts a note in its place (`#tide-needs-webgpu`, `role="alert"`) saying the game needs WebGPU (a current Chrome, Edge or Safari, or Firefox where WebGPU is on) and why; the shell's loader (`#tide-loading`) shows the same text as its error, and it's printed. `canvas.c`'s `tide_window_open` then fails, saying so on stderr. `tide_window_gpu` is always `tide_gpu_webgpu`.
- **Tests:** every `tide_add_web_test` is served (`cmake/run_web_served_test.mjs`) on the browser's software WebGPU; the file-page runner (`cmake/run_web_test.cmake`, `cmake/browser_dump.mjs`) and virtual time are gone. The arrangement, its `pixels` label and what CI runs where are in `notes/testing.md`, GL backends removed. `tide_platform_compute`'s WebGL run (which printed `SKIPPED:`) and every `_d3d11` (ANGLE WARP) run are gone. Custom runners (`web_threads.mjs`, `web_rooms.mjs`, `docs/tests/examples.mjs`) launch with the WebGPU software flags instead of SwiftShader WebGL's.

## Counted indirect draws on WebGPU (2026-11-05)

`gpu_draw_indexed_indirect_count` (gpu.h's `draw_indexed_indirect_count`; notes/drawing.md, Culled runs drawn by a
count, joined) and `gpu_indirect`. The device asks for `indirect-first-instance`,
`chromium-experimental-multi-draw-indirect` and `multi-draw-indirect` where the adapter has them (also on the retry
without timestamps). With multi-draw (and `GPURenderPassEncoder.prototype.multiDrawIndexedIndirect` there) it's one
`multiDrawIndexedIndirect` with the count buffer; otherwise a `drawIndexedIndirect` per record up to `most`, those past
the count of no instances. Index buffers gained `COPY_SRC` (the culling's family index buffers are copied from them).
`Tide.gpuIndirect()` gives the bits. `tide.release.js` regenerated.

## Meshes over GPU lists on WebGPU (2026-11-05)

No page change: a pulled-vertex pipeline's vertex slot has `arrayStride` 0 and no attributes (WebGPU then checks
nothing of the bound buffer's size), and GPU indices draw `drawIndirect`. `tide_platform_kernels` (label `pixels`)
passes on Chrome's software WebGPU with them, before and after a lost device: notes/compute.md, Meshes over GPU lists.

## WebGPU compute (2026-11-05)

All of `gpu.h`'s compute (notes/compute.md) on WebGPU: `gpu_web.c` hands each
function to a `tide.js` import of the same name (`gpu_storage`,
`gpu_compute_begin`/`end`, `gpu_dispatch`, `gpu_dispatch_indirect`,
`gpu_draw_indirect`, `gpu_draw_indexed_indirect`, `gpu_buffer_copy`,
`gpu_buffer_read`, `gpu_buffer_read_done`); `buffer_read_wait` is NULL.

- **Buffers.** `TIDE_GPU_STORAGE` (kind 2) is made with STORAGE | VERTEX | INDEX
  | INDIRECT | COPY_SRC | COPY_DST; WebGPU zeroes a buffer made without data.
  Vertex and index buffers keep their old usages.
- **Layouts.** A pipeline's storage reaches the page through one more import
  between `gpu_pipeline_begin` and `gpu_pipeline_end`,
  `gpu_pipeline_storage(count, writes, compute)`, called only for a pipeline
  with storage or a compute one, so `gpu_pipeline_begin` kept its arguments.
  `layoutFor(reads, through, storage, compute)` (`through`: which sampler each texture is read through, since
  2026-11-05: notes/rendering.md, Sixteen textures a draw) adds buffer entries at 33 + i (25 + i before)
  (`STORAGE_BINDING`), `storage` for one written and `read-only-storage`
  otherwise. Only compute pipelines write: the C side sends no write bits for
  a render pipeline and the page ignores any it gets (WebGPU has no written
  storage in a vertex stage). A compute pipeline's entries, its uniforms and
  textures too, are visible to COMPUTE; a render pipeline's to VERTEX |
  FRAGMENT, as before. A pipeline without storage has the same layout key and
  entries as before. Layouts were already explicit (never `'auto'`), so
  bindings a shader leaves unused still bind.
- **Bind groups** add each storage buffer (all of it) to their key, `s<id>`.
  `storageGroups` maps a buffer's number to the keys of the groups it's in,
  which `gpu_buffer_free` deletes, as `gpu_texture_free` does for textures;
  it's cleared with the groups when the uniform buffer grows and on device
  loss.
- **Compute pipelines** (`desc.compute`): `createComputePipeline` with entry
  point `compute`, or `createComputePipelineAsync` while background pipelines
  are on; `addPipeline` is now shared by render and compute pipelines, and
  `gpu_pipeline_ready` is unchanged.
- **Passes and order.** A compute pass is its own encoder and `submit`, as a
  render pass already was; `buffer_copy` and `buffer_read`'s copy are their
  own submits too. Uniforms go into the shared uniform buffer with
  `queue.writeBuffer` as they do in a render pass (`uniformsUsed` restarts at
  each pass's begin). Queue order is then gpu.h's order: everything recorded
  before a compute pass was submitted or written before it, and WebGPU places
  the barriers between passes and between dispatches in a pass. Retired
  uniform buffers are freed at `compute_end` as at `end`. Compute passes are
  not timed (`gpu_time_*` and pass tokens are render passes').
- **Draws and dispatches** bind as draws did (`bind()`, which `beforeDraw`
  now calls). `draw_indirect`/`draw_indexed_indirect` use `drawIndirect` and
  `drawIndexedIndirect`; `dispatch` `dispatchWorkgroups` (a count of 0 runs
  nothing, which WebGPU allows).
- **Reads.** `gpu_buffer_read` copies into a new MAP_READ buffer, submits and
  calls `mapAsync`; its token counts from 1, skipping 0 and tokens still held.
  The mapped bytes are copied out and the buffer destroyed as the promise
  settles, so `gpu_buffer_read_done` only copies them into the program's
  memory (1), says 0 before that, and -1 for a read whose map failed, an
  unknown token, or a read pending when the device was lost (`deviceLost`
  marks those). A read that landed before the loss still gives its bytes.
  Nothing waits; a page's frames see a read land a frame or more later. A
  read nobody polls is kept until the page goes.
- **Device loss.** Pipelines, buffers, bind groups and `storageGroups` go with
  the tables as before; the renderer makes them again on the next epoch.

Tests: `tide_platform_compute_webgpu` (since 2026-11-05 `tide_platform_compute`; `platform/tests/compute.c`, WGSL by
hand) passes on Chrome 156's software WebGPU: two compute passes with four
pipelines (storage read and written in one pass, workgroup memory and its
barrier, every atomic on storage and workgroup memory, 3D workgroups and
`num_workgroups`), an indirect dispatch whose size a dispatch wrote, a zero
dispatch, `buffer_copy` at offsets, `draw_indirect` and
`draw_indexed_indirect` whose numbers, indices (a storage buffer as indices)
and corners compute wrote, storage read in vertex and fragment stages, a
storage buffer as vertices, and six asynchronous reads. On WebGPU it then
begins a read, loses the device (`Tide.loseDevice()`), checks that read gives
-1, waits for the next epoch and does everything again with background
pipelines on (`createComputePipelineAsync`, waiting on `pipeline_ready`),
with every result zeroed between. Its WebGL test printed `SKIPPED:` (WebGL 2
couldn't compute; it went 2026-11-05). `cmake/web_runtime.test.mjs`
gained a layout check (storage bindings, their types and stages, compute
visibility, unchanged layouts without storage). The release runtime was
regenerated (76,179 bytes). The other platform WebGPU tests (draw, targets,
shaders, prewarm, gpu_time, texture capacity, GPU functions, fills, float
bits, camera precision, skinned, baked, web stats) pass unchanged.

## Memory grown in big steps (2026-11-04)

Mount & Rifle's web build froze for ~25 s going on foot: wasi-libc's dlmalloc
asks `sbrk` for only what it lacks, in 64 KiB steps, holding its one lock (a spin
lock: `sched_yield` is `() => 0` in `tide.js`), and a grow of Chrome's shared
memory costs time with the memory's size, not the step's (0.25 ms at 62 MB,
1.5-2.2 ms at 1 GB, 4.5-5 ms at 2.8 GB). A gigabyte taken in small blocks was
thousands of grows with every other thread, the page's among them, spinning.

The engine's `sbrk` (`engine/src/page.c`) now hands out from a break of its own,
starting at wasm-ld's `__heap_end` (where dlmalloc's first segment ends), and
grows the memory by a quarter of its size, 16 MiB at least and 256 MiB at most,
or what's lacking if more; near the 4 GiB limit, where the big step fails, only
what's lacking. What's grown and not handed out is untouched. A negative `sbrk`
(dlmalloc giving back a contiguous extension it couldn't use) moves the break
back, where it used to abort. `sbrk` has its own small spin lock (dlmalloc
already calls it under its global lock). Where it hands out memory another
thread grew, it brings its own thread's view up to date first (`memory.grow(0)`),
since dlmalloc writes its headers there at once. `grown`/`tide_memory_sync` are
unchanged. Memory a page made bigger than the program's initial size would now
be used from `__heap_end` without growing, but no page option sets that (not
added: the big steps make it unnecessary).

The malloc lock still spins: the page's thread can't block, and with grows rare
it's held only briefly. Not changed.

Measured in headless Chrome 156 (cross-origin isolated, 24 threads, web-release),
with a scratch C page (not kept): a held 1.5 GB block, then 23 workers taking
1 GB in 4-64 KiB blocks (freeing one in eight) while the page's thread runs
frames with 64 small mallocs each. Before: 79.6 s, 14,414 grows, worst frame gap
585 ms. After: 104/125/111 ms (three runs), 4 grows, worst gap 10-14 ms; memory
ends at 2,561 MiB against 2,478 (the last step's unused part).

`page_memory_grows_in_big_steps` (`tests/test_page.c`, WASI only) takes 64 MiB
in 32 KiB blocks and checks the memory grew at most 6 times; it fails on the old
`sbrk`. Validation: web-release `tide_tests`, all `tidec_e2e_*`, safety, versus
and quick benchmarks (335), threads, jobs, Box2D/Box3D and draw tests pass.
Native is unchanged (the code is WASI only).

## GPU pass timing identities (2026-11-03)

WebGPU's existing pass timestamp readback now optionally retains renderer
uint32 tokens and queues their completed durations independently of the newest
frame-total result. C imports reserve/end/read/reset pass observations; the
reader writes a uint32 token through the supplied current WASM-memory view.
A 1,024-token budget includes unresolved and unread results. Generation guards
cancel reset/device-loss callbacks, and invalid/backwards timestamps release
accepted tokens with an invalid observation rather than invented zero cost.
No extra pass, query resolve, submission or map is needed for detailed timing.
JSON --profile export is still desktop-only; custom hosts can use the collector.

The checked-in release runtime is regenerated. Existing WebGPU mocks plus
attributed-token delay/order/pressure/reset/invalid-result checks pass, and the
web-debug timing/draw/targets fixtures pass on WebGL and WebGPU. Report tests
pass under WASI. Contracts and limits are in rendering.md and standard-host.md.


## Bounded WebGPU upload views (2026-11-03)

Mount & Rifle reported Firefox's `GPUQueue.writeBuffer` rejection of an
ArrayBufferView larger than 2 GB (Mozilla bug 2022805). `memoryBytes` now
constructs a view of just the upload's bytes, with source offset zero, instead
of passing a view of the entire WASM heap. The view shares the backing memory;
no additional byte copy or per-upload view allocation is introduced. The
shared-write capability probe likewise passes a four-byte view, so heap size
does not cause it to select the copying fallback. Browsers that actually reject
shared writes retain that fallback. Imported signed i32 pointers are converted
to unsigned addresses before constructing the view. Buffers, uniforms, textures,
partial rows, compressed mip levels and cubemap faces already use this helper.
No GPU import, renderer ABI or game-facing behavior changes. The generated
release runtime and source manifest were regenerated (72,885 bytes).

Validation: all six `cmake/web_runtime.test.mjs` tests pass on Node 24.22.1.
The new regression uses real ordinary/shared WASM heaps above 2 GiB and covers
low addresses, a range crossing 2 GiB, signed upper-half pointers, heap growth,
aliasing without copying, bounded/cached capability probing and the unsupported
shared-write fallback. It fails against the previous helper's whole-heap view.
A scratch headless Chrome 156 WebGPU check uploads and reads back exact buffer
and RGBA texture bytes at all three address ranges, with both ordinary and
shared heaps; both retain the original backing memory without copying. Firefox
159 returns no WebGPU adapter in headless mode on this machine, including with
WebGPU explicitly enabled and its blocklist bypassed in the isolated test
profile, so actual Firefox GPU execution remains unverified. Native and WebGL
paths are unchanged; no game rebuild or prototype playtest was run.

CLI build-mode correction (2026-10-30): --release retains readable tide.js,
raw embedded payloads and WASM debug symbols. --distribution selects the former
shipping runtime/compression/stripping policy; watched pages keep their existing
policy. Historical CLI release references below now mean distribution; CMake
Release/MinSizeRel and the tide.release.js filename are unchanged. Three-mode
native/web artifact and debug/release watch validation: cli-and-packages.md.

## Split pages and the loader (2026-10-27)

The owner asked for feedback while a web game loads, and decided that pages
are split into files by default, for caching and real progress, keeping a
self-contained page as an option.

- **Two page forms.** `tide build --web` writes `.build/web/index.html`
  with `index.wasm` and `index.pack` beside it (`make_page` in
  `compiler/cli/build.c`; with `-o x.html`, `x.wasm`/`x.pack`). The page
  declares `const TIDE_FILES = { program: { url, size }, pack: { url, size } }`
  in place of `TIDE_PROGRAM`/`TIDE_PACK`; `pack` is absent for a game without
  assets, and a stale sibling pack is removed. Each url carries the first 8
  bytes of the file's SHA-256 as `?v=`, so a browser caches the files until a
  build changes them; only the small HTML is fetched again. The files are raw,
  never gzipped by tide: hosts compress them over HTTP (and brotli beats our
  gzip). `--single-file` (build only) keeps the old self-contained page at
  `.build/<name>.html`, with release gzip as before. CMake's `tide_web_page`
  and `cmake/web_page.mjs` are unchanged: tests, docs examples and prototype
  pages stay single files, as many open from `file://` and the docs' frames
  rely on `#download` filling the cache with the whole game. `tide deploy`
  keeps `client.html` single (`opts.single_file` in `bundle`), as the hosting
  service's bundle has one client file; splitting it there is tide-services
  work.
- **Downloading** (`download` in `tide.js`): both files are fetched at once
  and read as streams, counting bytes against the sizes the page names
  (not Content-Length, which is the compressed size where a host
  compresses). A `fetch` that throws on a `file:` page fails with a message
  saying to serve the folder or use `--single-file`. The program still
  compiles from its whole bytes after downloading, not with
  `compileStreaming`: `instantiate` may clear the memory import's shared flag
  in the bytes (a page without cross-origin isolation, or a phone refusing
  shared memory), which a streamed compile can't do. That remains possible
  when the flag is known in time.
- **Progress** (`progress` in `tide.js`): stages `download` (loaded/total),
  `compile`, `waiting` (loaded, for `Tide.start()`), `start` (running until
  it draws), `done` (the first frame that drew, the existing `firstFrame`)
  and `error` (from `fail`). `Tide.onProgress({ stage, loaded, total, error })`
  hears each (a throw in it is printed, not fatal), and the shell's
  `#tide-loading` shows them: `#tide-loading-bar` (first child's width while
  downloading, an indeterminate animation otherwise), `#tide-loading-text`
  and `#tide-loading-logo`. `done` fades the loader and removes it. A
  program that ends before drawing without a mistake also removes it; a
  failure keeps it, with the error's message. Hot-reload pages start at
  `start`. Shells without `#tide-loading` (the test shells, `demo/`, docs
  frames) show nothing and behave as before.
- **Customizing** (my picks, Provisional): a game's `icon.png`, the
  Android icon's convention, is put in a small `<script>` before the game's
  as a data URL: the loader's logo and the tab's icon (`page_logo`; a file
  that isn't a PNG fails the build, as on Android). A game's `shell.html`
  replaces the package's shell for `tide build --web` and `tide run --web`
  (`page_shell`; one without `{{{ SCRIPT }}}` fails the build with where to
  put it): that's the way to restyle, replace or drop the loader.
- Not done: the `title` setting still doesn't reach the page's `<title>`
  (spec Settings, Open); no loader on desktop, where starting is fast.
- The release runtime was regenerated (72,595 bytes).

## Twelve texture bindings (2026-10-25)

The existing gpu_pipeline_begin bridge carries two eight-slot banks of three-bit
read kinds, as two uint32 arguments. JavaScript decodes each bank with shifts
below thirty-two; no BigInt or retained WASM pointer crosses the call. WebGPU's
bound arrays hold twelve slots (sixteen since 2026-11-05) while layouts/bind groups use the actual count.
The runtime fixture exercises every read kind independently in slots 8..11;
the texture-capacity pixel fixture compares high-slot sampling against low-slot
references and repeats after device loss. The release runtime was regenerated
with Node 24.22.1, and all five runtime tests passed, including the independent
high-slot bridge/layout fixture. WebGL2, Direct3D11 ANGLE and WebGPU pixel/read-kind
checks passed; WebGPU repeated them after forced device loss and recreation.
The WASI capture test and all 82 draw-filter tests passed. The embed target
compiled for WASM; its packet test ran natively, as no web embed runner exists.

## Started tasks and worker controls (2026-10-25)

Task registries, tracing and cached typed results use the same generated C
and owned containers under WASI. Cancellation safe points and soft worker
admission/transfer budgets need no JavaScript import or browser flag.
The existing wasi-threads provider still publishes completion before release;
unthreaded hosts retain synchronous polling. The sharded positive worker
fixture keeps local handles valid while match handle ownership is deferred.
Contracts and complete validation: language.md, schedule-and-threads.md.

## Local background workers (2026-10-24)

The existing wasi-threads pool also consumes the local-worker queue. Foreground
round invitations have a separate counter from background wakeups, preventing
a queue notification from joining a tick round twice. Helpers have queue
priority, and waiting workers help them without needing another available
thread. Queue/result acquisitions call memory_sync for pages another thread
grew. Captures are detached before dispatch; workers use private heaps/scratch.
Where the page has no threads/provider, polling runs a worker synchronously.
No JavaScript import, browser flags or deployment requirements changed.
Ownership, language limits and validation: language.md, schedule-and-threads.md.
The served web_threads regression also runs a background job and its parallel
loop between frames beside the existing deterministic tick comparison; the
final browser run passes. Typed nested/optional/error results run through both
the serial fallback and the actual platform pool under WASI.

The approved grid-input extension uses the same publication/heap synchronization
contract. Generated capture materializes source directory/chunks before queueing,
including packed images. worker_grids exercises source/pack changes, restore,
shared-pool readers and ordinary foreach order without changing JavaScript APIs.

Invite readiness (2026-10-22): a built-in web host's `Session.invite` stays
empty until the relay confirms registration, preventing a fast copied-link
join from exhausting missing-room retries before its host is registered.
The internal `room_invite` import returns bytes including the NUL so an empty
replacement succeeds without falling back to the raw code. The release runtime
and manifest were regenerated. Reproduction, contracts and validation are in
`notes/webrtc-and-rooms.md`, Web invites wait for registration.

Prewarmed pipelines (2026-10-22): a page prewarms the game's shaders as
desktop does (`notes/rendering.md`, Pipelines made before they're drawn),
in the background where background pipelines are on, so its first frame
isn't held. It has no temporary cache folder, so it keeps no `pipelines.keys`
between visits: a shader is made the ways its kind drew once one has. WebGL
shares a program between pipelines of the same sources (`gpu_gl.c`). No
`tide.js` change.

Invite links (2026-10-21): `tide.js` gained the `room_invite` import, the link
that joins a room: `location.href` cut at its query or fragment, `?join=` and
the URI-encoded room, 0 on a page that isn't `http:`, `https:` or `file:` and
for one that doesn't fit. It's `Session.invite` on the web
(`notes/webrtc-and-rooms.md`); `?join=` itself is unchanged. `tide.release.js`
was regenerated (69,935 bytes).

A page's own program running the frames (2026-10-20): `Tide.pageFrames` makes
frames while the page is shown come only from `Tide.frame()`, which the page's
other program calls from its own frame (a Unity WebGL player, through
com.tide.unity's Tide.jslib); hidden, the worker runs them as before, so a match
never waits on it. `Tide.exports()` and `Tide.memory()` give that program the
Tide program's exports and memory. `tide.release.js` was regenerated. Used by
`tide unity --web` (notes/unity.md, Web as built); every other page is as it was.

Managed deployment (2026-10-15): normal players retain wasm32-wasip1-threads;
the new server artifact is a separate single-threaded wasm32-wasip1 reactor,
without platform/render/audio libraries or Node WASI. Its bounded host ABI,
guest imports, memory/CPU interruption and actual browser-to-server test are in
managed-hosting.md and hosting/README.md (both in tide-services). No web hot-update behavior changes.

Browser playground (2026-10-14): `Tide.reload = 'manual'` opts the docs preview
into supplied builds. After device setup, `Tide.ready()` is called with
`Tide.replace(bytes, pack, fresh = false)` and `Tide.restart()` installed.
These provisional JS host properties reuse the watching page's replace/save/
migration path, serialize replacements and restarts, copy submitted bytes and
retain the last successfully installed program for restart. The first install
is fresh; later ones migrate unless explicitly reset. A module that fails to
instantiate leaves the running program, room, assets and restart cache intact.
There is no /build poll in manual mode. Existing watched and standalone paths
are unchanged; all new lines are inside the excluded `tide run` markers.
`tide.release.js` remains 68,931 bytes; its source fingerprint was regenerated.
The docs compiler worker/bundle and integration checks are in notes/docs-site.md.

Background pipelines (2026-10-20): `tide.js` adds the `gpu_background` and
`gpu_pipeline_ready` imports. WebGPU uses `createRenderPipelineAsync` while
background is on. WebGL enables `KHR_parallel_shader_compile`; `glCompileShader`
and `glLinkProgram` no longer query status, whose warnings moved to
`glGetShaderiv`/`glGetProgramiv`, and `COMPLETION_STATUS_KHR` answers true
without the extension. `Tide.backgroundPipelines = false` (or
`?background-pipelines=off`) keeps pipelines synchronous on both backends. The
four prototype fixtures that step frames and compare screenshots (GRAVEWAKE,
Inside Out, SUNDAY SUPPER, Underfoot) set it. Without it,
`underfoot_play_webgpu` failed once under full-suite load: one player's frame
was screenshotted before a new puzzle's pipeline was made. Release runtime
regenerated: 69,585 bytes. Design and tests are in `notes/rendering.md`.

Texture compression (2026-10-11): WebGL enables `WEBGL_compressed_texture_s3tc` before querying supported formats; WebGPU requests `texture-compression-bc` only when advertised, alongside optional timestamps. Timestamp failure retains BC support on a fresh adapter; an adapter without requested optional features still gets a plain device request. BC uploads include physical block extents for tail mips. Missing format support uses the existing RGBA upload path. Test pages can disable compression with `?texture-compression=off` (or `Tide.textureCompression = false`); renderer fallback checks run on both web backends and repeat after WebGPU device loss. The checked-in release runtime was regenerated with the pinned toolchain (66,519 bytes). Contracts and final validation are in `notes/textures.md`.

Multisampled depth (2026-10-13): `gpu_resolve_depth` in `tide.js` and its import in `gpu_web.c` make a multisampled WebGPU target's depth a texture a shader reads (`notes/render-targets.md`). WebGL 2 goes through `gpu_gl.c`'s blit with functions the page already had. The checked-in release runtime was regenerated with `node cmake/web_runtime.mjs --write` (68,931 bytes).

A request's time limit (2026-10-11): `startFetch` in `tide.js` takes the seconds a request may take and aborts it with a timer (`AbortController`), ending it as `timedOut` (11, `TIDE_IO_TIMED_OUT`); `io_request_begin` gained the parameter, and `io_fetch_forget` clears the timer. The checked-in release runtime was regenerated with `node cmake/web_runtime.mjs --write` (67,144 bytes). Contracts and tests are in `notes/assets-and-files.md`.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Building

### Web builds

A page's own program running the frames (2026-10-20): `Tide.pageFrames` makes
frames while the page is shown come only from `Tide.frame()`, which the page's
other program calls from its own frame (a Unity WebGL player, through
com.tide.unity's Tide.jslib); hidden, the worker runs them as before, so a match
never waits on it. `Tide.exports()` and `Tide.memory()` give that program the
Tide program's exports and memory. `tide.release.js` was regenerated. Used by
`tide unity --web` (notes/unity.md, Web as built); every other page is as it was.

- Standalone release pages use checked-in `platform/web/tide.release.js` and gzip program/pack payloads only when smaller (2026-10-10). The runtime detects gzip magic after base64 decoding and inflates synchronously before WASM instantiation or asset loading, checking the output length and CRC32; raw payloads still work. Debug and watched pages keep `tide.js` and raw bytes. CMake Release/MinSizeRel selects the generated runtime; CLI release builds select the installed copy, with embedded clang's existing zlib supplying compression. The gzip header fixes mtime to zero and OS to 255 for reproducible output. No engine ABI, WASM import, worker-message or public page property is renamed.
  - `cmake/web_runtime.mjs --write` is a maintainer step after `npm ci --prefix docs`, pinned to the existing Rolldown 1.2.12. It tree-shakes only synchronous gunzip from fflate 0.8.3 (upstream commit `a661bab4c135c368b6e68af3be1904f89ed070cf`), then removes comments/whitespace and mangles local identifiers with compression and property mangling disabled. Keeping scope boundaries matters because `threadMain` is serialized for workers. fflate's MIT notice is included in every generated page and installed under `licenses/fflate/`.
  - `tide.release.json` records normalized source/generator/vendor hashes and the generated output hash. `cmake/WebRuntime.cmake` validates them with CMake alone, including on fresh checkouts without npm dependencies; `--check` does the same with Node's built-ins. Only regeneration needs docs dependencies. Paths are canonical before entering `CMAKE_CONFIGURE_DEPENDS`, to avoid Ninja seeing the included verification file under two spellings. The checked-in runtime is 65,134 bytes with its decoder, checksum checks and full license notice, versus the previous shipped readable runtime's 148,672 bytes on this checkout.
  - Matched controls using the same final decoded WASM/pack and shell measured minimal HTML at 953,958 -> 394,619 bytes (-58.63%), Duel at 1,531,082 -> 609,187 (-60.21%) and the retained-image fixture at 1,056,344 -> 424,189 (-59.84%), before HTTP compression. The final CLI supplied the 65,134-byte runtime in each page. The final decoder, including CRC validation, took approximately 6.0/10.5/6.8 ms for minimal/Duel/retained-image WASM under warmed Node/V8. These local startup measurements exclude base64 decoding and WASM compilation, and are not browser or cold-start guarantees. No DecompressionStream API or new browser baseline is required.
  - `tide_web_runtime` passed its three checks of generated-source freshness without loading minifier dependencies, inline license/hot-reload exclusion, exact bytes across gzip levels, empty/tiny payloads, corruption/CRC/ISIZE errors and debug/raw versus release/compressed page generation. The generated runtime passed 240 identical thread-test ticks and 24 skinning pixel checks on both file-page WebGL and served WebGPU. A staged CLI release page passed on served WebGL and WebGPU with separately compressed WASM (672,172 -> 271,538 bytes) and BMP pack (16,560 -> 205 bytes), asserting decoded dimensions and exact RGBA values. All browsers were muted. CMake tracks the page writer itself in `LINK_DEPENDS`, so compression/paging changes regenerate existing pages.
- The `web-debug` and `web-release` presets build everything as WebAssembly with clang's own wasm target and wasi-libc, not Emscripten: `cmake --workflow --preset web-debug` (see `cmake/wasi-toolchain.cmake`). They need clang with `wasm-ld` (LLVM's releases have it; on Linux, the distribution's `lld`) and Node. wasi-sdk's C library is downloaded once into `build/wasi-sdk-<version>`, pinned.
- Tests run under Node's WASI through CTest (`cmake/run_wasi.mjs`), so the determinism hashes cover exactly what ships. Games generate their C with a native tidec, which web builds build first in `<build>/host` (`cmake/HostTidec.cmake`), with the same `TIDE_VERSION`, which `#if TIDE_0_3_OR_NEWER` reads (`compiler/src/version.c`).
- In the browser, `platform/web/tide.js` runs the program: the canvas, input and frame loop (`platform/web/tide_web.h`), what the renderer draws with (WebGPU: see Rendering and platform; WebGL 2's GL functions went 2026-11-05), and the few WASI functions wasi-libc needs. The platform layer's window there is the page's canvas (`platform/web/canvas.c`). A web page is one self-contained `.html` with the program inside (`cmake/web_page.mjs`, or `tide build --web --single-file`), or since 2026-10-27, by default under `tide build --web`, a page that downloads the program and pack beside it (Split pages and the loader, above).
- A page's address says a few of the things a command line does (`tide.js`, where it makes the program's arguments): `debug-views` is `--debug-views`, and `host` and `join=<code>` are `--host` and `--join <code>` (letters, digits and a slash, so `join=K7QF2M/0` asks for a server's match, as a sharded world's front is), unless the page's own `Tide.arguments` say which match; so a link can be an invitation, and a page that shows games in frames can put them in one match (the docs' examples do: see Docs site). For such a page, `Tide.room` is the code of the room the program hosts or joined, `""` for none, read as it is at that moment. `Tide.lag`, or `lag=<ms>` in the address, is the round trip to its match's server the page's player is to have (2 seconds at most), which the page can change as the game runs: latency to look at with both players at one desk, since nothing else gives a page any. These three are Provisional: picks of the docs' examples' that the owner hasn't confirmed, but for what a lag means (below). `latency=`, `jitter=` and `loss=` (2026-10-27) are `--latency`, `--jitter` and `--loss` in the program's arguments, unless the page's own say them: a fixed delay each way added in the program (`tide_net_conditioned`), not a target ping; see notes/standard-host.md, A slow network to play on.
  - A lag is a ping (agreed 2026-10-05): the session's, the network's whole round trip to the match's server (see Networking), with what the network takes already in it. A lag of 100 reads as a ping of 100: not 100 each way, and not 100 more than the player had.
  - So the page has to know the ping. The session measures it, and a host says it every frame: `tide_platform_room_ping(ping_ms, answer_ms)` (`platform/src/rooms.c`; nothing on desktop), which `tide/host.h` calls with its client's `ping_ms` and `answer_ms`, the ping -1 (none) for a machine that runs the server and for one not in the match yet: the round trips of joining aren't like a match's. A host that never says gets the lag on top of its ping.
  - The page adds what's missing (`added` in `tide.js`: the lag less `rest`, what the ping is with nothing added), half to what it sends and half to what it receives, so each way is late by as much. What it holds back arrives, to the program, when it's let go: the datagram's arrival, which the ping is measured to (`room_arrived`), is noted then.
  - A ping less what's added is what it is by itself only if all of its trip went under what's added now, so only trips that set out after that last changed count (`room_ping`: `answer_ms` ago, which is by the program's frames, a frame's work behind the page's clock, so not within 50 ms of the change), and never one said again with nothing heard since. The page's timers fire a little late, so `rest` is what's left on the whole (a moving mean).
  - A page that hosts adds nothing (a pick): its machine runs the server, so it has no trip, and each player who joined says its own. Every page of a match can then be told the same lag, whoever hosts, after a host migration too.
  - `Tide.minLag` is the least a lag can make the ping, for the page around the game (the owner asked for the least to be shown, 2026-10-05; the name is a pick): the pings while the page added nothing (`least`: their mean, of the last 32 or so, as it's there to be read), `undefined` until 8 were measured so and on a page that hosts. So a page that wants it starts with no lag. With both players in one page it's next to nothing (measured: 0.6 ms), as a ping is.
  - `tide_platform_web_lag` (`platform/tests/web_lag.c`) checks it in the web tests' virtual time, the page standing in for the relay and for WebRTC with an other end that sends back what it's sent, and the program measuring as a session does, by the room's clock: that a ping is the network's time and an answer takes a frame longer, then a lag untold and told, changed, on a network that got slower, shorter than the ping (where the least lag is known), and on a page that hosts.
- Two more are for a game shown in a frame of a page that scrolls, and Provisional the same way (the owner asked for what they do, 2026-10-05: demos that come up at once, and a page that scrolls over them, on a phone too; the names and the rules are picks):
  - `Tide.wait`, or `wait` in the address: the program loads (its bytes, its compile, its GPU device, its files) and starts when the page calls `Tide.start()`, so a page loads a game before it shows it. `Tide.start()` gives a promise of the program's first frame that drew something (a draw call, `drew` in `tide.js`), with `wait` or without, which a program that stopped before one breaks: that's when the canvas has something to show. Not its first frame: a game whose views read the match draws nothing until this machine is in it, a few frames after it started, and a frame that draws nothing is black.
  - `Tide.embedded`, or `embedded` in the address, which the page can change as the game runs: the page keeps its scrolling. The wheel is the page's, always (no game reads it yet; one that does needs a rule for when it's the game's). A finger that swipes up or down on the canvas scrolls the page (`touch-action: pan-y pinch-zoom`, and its touch events keep their defaults) until the player taps the game: from then every touch is the game's as it lands, as without `embedded`, until the frame loses the focus (a press on the page elsewhere). Before that tap the browser may still take a finger to scroll with, which it says with a pointercancel, so the program hears of a finger once it lifted, all at once, a tap, and never of one the page scrolled with: a swipe down a page presses no game it starts on. Nothing about it is timed.
  - `#download` after the address: the page is only being downloaded, and nothing in it runs (`tide.js` returns at its first line). It's how a page has the browser download a game before a frame shows it: browsers keep a frame's page apart in their cache from what a script fetches or a link prefetches (measured in Chrome: after `fetch()` or `<link rel="prefetch">` of the same address, the frame downloaded all of it again), so only a frame's load puts it where a frame finds it, and a frame that may run no script (`sandbox`) logs an error for each script it didn't run. It's after the `#` because that's no part of the address a cache goes by, where one more word in the query would make it another page.
  - The program's bytes load while the page waits to hear about its GPU (`Uint8Array.fromBase64` where the browser has it), and it starts once both are there. The canvas takes the focus without scrolling the page around it (`preventScroll`).
  - `tide_platform_web_embedded` (`platform/tests/web_embedded.c`, with `embedded` in its page's address) checks the wheel, a finger the page scrolled with, a tap, the fingers after it, the focus lost, and the page saying it's embedded no more.
- Web builds have threads: the target is `wasm32-wasip1-threads`, and programs import their memory (`--import-memory`, up to 4 GiB). A cross-origin isolated page (served with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`) makes it shared, and each thread the program starts (`pthread_create`, through wasi-threads' `thread-spawn`) is a worker running the same program on it (`tide.js`). Browsers won't share memory with other pages, so there the page gives the program memory of its own, changing the flag in its import to match, and it runs on one thread (`tide_web_threads` says 1), with the same results. The page's main thread can never block, so the web's pool (`platform/src/jobs.c`) only spins there and wakes workers with atomics, and wasi-libc's `malloc` spins too (`sched_yield`); its workers sleep when they have nothing to do (below). Browsers won't take views of shared memory for some calls (`TextDecoder`, `crypto.getRandomValues`, data channels): copy out first. When one thread grows the memory, V8 (Node 24's, at least) lets the others use what was added only once they hear of it, so memcpy and memset into memory another thread's growth made trap until then: engine code that runs on threads allocates with `tide_alloc`, `tide_alloc_zeroed` and `tide_realloc` (`tide/page.h`), never calloc or realloc, and calls `tide_memory_sync` where it picks up what other threads made (tasks, settling, a system's finish, the end of a tick's threads). The engine's `sbrk` notes how far the memory grew, so that's a comparison until it did. A worker's crash ends the program under Node (`run_wasi.mjs`), where it would leave the main thread spinning. The pool makes its workers the first time a tick has enough work for them (about three times desktop's threshold, since waking a worker costs more), as each costs a page far more than a thread does. Node runs tests the same way (`cmake/run_wasi.mjs`, with `worker_threads`), and `tide_platform_web_threads` ticks on threads in a cross-origin isolated page in headless Chrome, against one thread. `tide run --web` serves its page isolated; pages made to ship need a host that sends those headers (itch.io's SharedArrayBuffer option does) to run on threads.
- The web's C library compares memory a byte at a time (wasi-libc's `memcmp`, in wasi-sdk 24: a load, a compare and a branch for each byte; its `memcpy` is `memory.copy`), and a tick compares megabytes: each page a system wrote apart against the one a snapshot shares, each chunk of a list C filled against what the list held, a parallel loop's copies against the grid or the list, a delta's pages against its base's. Those go through `tide_same_bytes` (`tide/page.h`): `memcmp(...) == 0` natively, inline, so native code is what it was, and on the web the engine's own loop (`engine/src/page.c`), 64 bytes a round with no way out inside it, which the compiler makes SIMD loads of. Found with Sumo (2026-10-06), whose physics state was a 4 MB list that C wrote every tick before resident state on 2026-10-07: under Node, the list's write-back after a whole image went from 0.59 ms to 0.15 and after an image in parts from 0.19 to 0.09, and a tick with four bots at a full ring from 1.13 ms to 0.96 (see What Sumo costs). It's every web game's: a system that takes a component `mut` has its pages compared this way each tick on a client. Engine code that compares more than a few hundred bytes for equality, where web builds run it, calls it and not `memcmp`. `tests/test_page.c` checks it against `memcmp` at every length around its rounds, wherever the two runs start and wherever the byte that differs is, natively and under Node.
- A page's pool has a thread for each processor the browser says the machine has (`navigator.hardwareConcurrency`, through `tide_web_threads`): both threads of a core that runs two, where desktop's pool counts cores, as a browser says nothing else, and half as many would be too few where cores run one thread (Apple's, most phones'). So a page's worker gives up a processor it has had no work for (the owner, 2026-10-05: cheaper waiters before another count). WebAssembly has no instruction that tells a CPU a loop only waits, and a page can't yield, so a loop that waits takes a core, or half of one, from a thread with work; and with one on every processor, the system takes a processor from a thread with work to run whatever else the machine has, and everything that waits for that thread waits a time slice. A hint to the CPU (`Atomics.pause`, tried) changes nothing: it's the processors being taken, not what the loops do on them. How:
  - A worker that looks for something to do in a tick 256 times in a row and finds nothing leaves the tick: the work returns on it (`IDLE_LOOKS`, `work` in `engine/src/jobs.c`), and it sleeps on the pool's count of calls (`calls` in `platform/src/jobs.c`, with `memory.atomic.wait32`). The caller's thread stays: the tick is its to finish, and a page's own thread can't sleep.
  - Whatever makes work for more threads than are at it asks for them: `tide_jobs.more(self, count)`, which a pool has when its threads can sleep (the platform layer's, on the web and on desktop; NULL for a host's own pool that has none, whose threads then stay in a tick, with the CPU's pause and the system's yield), through `ask` in `engine/src/jobs.c`. A system's end asks for the tasks it lets start, less the one its own thread goes on to, so a chain of systems of one task each wakes nobody. A parallel loop asks for its tasks less its own share. C's jobs ask for one thread at the first of a run, and each thread that takes one asks for those still there (`help_task`), so C that starts 23 pays for one call.
  - Nothing waits for a sleeper to wake: what nobody came for, the threads that are there do. And no call is lost: it's counted before the caller looks for sleepers, and a sleeper counts itself before it looks at the calls, so one of the two sees the other (`more` and `worker`; `tide_job_sleep` and `tide_job_wake` the same way).
  - Waking costs, which is why a thread looks a while before it sleeps and why what's known to be needed is asked for in one call (measured under V8, on Windows): the caller pays 2 to 6 µs to wake one thread and 7 to 12 for 23 at once, and the last of 23 is awake 60 to 90 µs later.
  - C whose tasks wait for each other inside their work (a solver's workers, for each stage it gives them) has `tide_job_sleep(word, seen)` and `tide_job_wake(word)` for a wait that has gone on long (`tide/jobs.h`; see Language, jobs). Box2D's and Box3D's solvers use them.
  - Measured (2026-10-05, 12 cores of two threads each, web-release under Node, each number the least of several runs taken in turn with the code before; the two libraries were on their scalar paths on the web then, a day before they had WebAssembly's SIMD, which takes a quarter off a step on one thread and next to nothing off a shared one: see Box2D and Box3D): 2,400 crates moving, Box3D's tick takes 3.3 ms on one thread, and on 24 went from 4.4 to 2.4 (on 12, from 2.4 to 2.1); Box2D's takes 1.5 on one, and on 24 went from 3.8 to 1.7 (on 12, from 1.5 to 1.2). With four other busy threads on the machine, as a player's has something else going on: Box3D's on 24 from 8.3 to 2.7, Box2D's from 6.2 to 1.75, and of ticks with no C, `versus_particles`' from 0.51 to 0.31 and the median of `versus_life`'s from 0.61 to 0.42 (on a quiet machine those were no slower before). In headless Chrome, which gives a page the same 24 (a scratch page of the same match, before spare pages made every tick shorter): Box3D's from 4.0 to 2.7, Box2D's from 2.4 to 1.7.
  - What's left is the count's own, and it stays (decided 2026-10-05: the pool keeps a thread for each processor the browser counts, and the solvers a worker for each of the pool's threads; no smaller pool and no fewer workers): on that machine 12 threads are still quicker than 24 for the physics packages, by a seventh for Box3D's tick and by two fifths for Box2D's, which on 24 is no quicker than on one thread. Their solvers gain nothing from a core's second thread, and a tick with every processor at work has none to spare for the rest of the machine. Fewer workers for the solvers alone, on a pool of 24, gets about half of that back (Box2D's tick 1.4 with 6 or 8 workers, Box3D's 2.2 to 2.3 with 8 to 16): the rest is in the tick's other work, which is slower on the bigger pool too, and not for the threads woken as a tick starts (waking only as many as its first tasks need was tried, and changed nothing).
  - `TIDE_THREADS=<n>` tells a program under `cmake/run_wasi.mjs` the machine has that many, for measuring. Desktop's pool had the same cost in a smaller measure, and its workers leave a tick and sleep the same way (see Determinism, Systems that touch the same data: the tick runs on threads).
  - `jobs_threads_come_back` (`platform/tests/jobs.c`, where a pool has `more`: on desktop and under Node) runs a system until the other threads have left the tick, then sixteen tasks, and checks threads that had left ran some. `jobs_threads_change_nothing` and `tide_platform_web_threads` run C that works in stages (`stage_out` in `platform/tests/jobs_tasks.c`), whose workers sleep between them where they can: in a page, a wait on its own thread would stop the program.
- Games keep running where nobody sees them, so a match goes on for the other players when its host switches tabs or minimizes. Browsers stop a hidden page's animation frames and slow its timers to about one a second, so while the page is hidden, frames come from a worker's timers (`tide.js`). Desktop windows keep running while minimized, waiting between frames on GLFW's events (`glfwWaitEventsTimeout`), so a window restored or closed goes on at once. Either way, each frame comes when the host says it next has work (`tide_platform_next_frame`), which for `tide/host.h` is its match's next tick (`tide_session_until_tick`), so frames follow the tick rate; a host that doesn't say gets 60 a second. Neither draws meanwhile (`tide_platform_draw`). `tide_platform_web_rooms` hides the host's page past the players' timeout, with its own timers and animation frames stopped (stricter than browsers, which slow them), and the match has to go on, with frames never faster than its tick rate. Like every test, it can't rest on how fast the machine is: a flaky test is a broken test, fixed rather than loosened or skipped.
- Web tests are served to the browser in real time (`cmake/run_web_served_test.mjs`): since 2026-11-05 every `tide_add_web_test`, and `tidec_e2e_fetch_web` and `tide_platform_web_io`, the files test, which goes through seven pages in one browser, a phase each (`platform/tests/web_io.html`). The page's shell sends each line the program prints, and its result, to the runner's server, in order.
  - **A served test that fails ends with an account**, each line with when: the pages the server was asked for, and what the browser itself said of the page, which the runner hears over DevTools (`--remote-debugging-pipe`, as `rooms.mjs` has it; the browser opens on an empty page and is sent to the test's once DevTools listens, so nothing goes unheard): where the page went, what it threw, its console's errors, what it couldn't load and why, its process crashing. A crash, or the browser ending, fails the test at once.
  - **A page that gives no result is asked before the test gives up** (`where` and `tries` in the runner). Where it is: its address, how far it loaded, whether it's shown, and `window.tideSteps`, the steps its shell noted as it went (the page started, the program's first line, its exit, a line that couldn't be sent, the page hidden or frozen; `web_io.html` also what IndexedDB was asked and what it answered, as a program that keeps files starts once they're read, so a page that waits there prints nothing). And whether a timer, IndexedDB and a request to the server still come to it, read back 3 seconds later. So "no result" says which it was: a page that never loaded, one that waits for something that never came (and what), one whose thread is busy (no answer at all), one that's frozen (it answers, and none of the three comes), or one that's gone.
  - **A page never ends with nothing said.** The shells (`platform/web/test_shell.html`, `demo/shell.html`, `web_io.html`, and `platform/tests/web_threads.html`, whose runner is its own) send lines one after another in a chain of promises, and one fetch that failed left the chain rejected: no line after it, no next phase and no result. A line that can't be sent is the test's result now, and each answer is read to its end, which is when the browser has a request as done.
  - The browser closes itself (`Browser.close`), so its scratch folder is let go of: killed from outside, the processes it started kept the folder for a moment, and a run right after in the same folder failed to clear it. These tests' limit in CTest is 150 seconds: the guard around the runner's own 100 and what it asks after them.
  - That account is there for a failure it would have explained (CI's Macs, 2026-10-06, run 37464860319, once: `tide_platform_web_io` printed its `write` and `other` phases whole, then nothing of `read`, and "no result within 100 seconds"). Its cause isn't known: every way above leaves that same log. What didn't bring it back, on Windows: 841 runs of the test, 12 at a time, and 14,400 page loads of its first three phases in a loop. What was ruled out there, each made to happen: a server that closes idle connections as the page's posts reuse them fails no post (Chrome sends again; 3,000 posts over 462 connections), and a hidden page's posts don't stall on answers nobody read (which the browser does keep as unfinished requests until the page goes). The next one says what it was: read its account first.
  - Found in that account's steps since, and fixed (2026-10-06; see Tech stack, local files), not shown to be its cause: each phase that changed files and flushed wrote them in two transactions, and went to the next page once the first was done, the second made a moment before. The page's steps showed both complete before the program's exit in every run that was looked at.
- What's tested before a change goes to `dev`, and what isn't tested again after a merge, is in Testing and merging.
