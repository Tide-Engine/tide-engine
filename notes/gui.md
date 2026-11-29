# The GUI

## The gaps closed (2026-11-29, later)

The owner, of the gaps "Every finger" and the demos' phone work had left: "go over your gaps, lets clean it up and
make it proper". Every pick below is Claude's (Provisional in the spec).

- **A second finger works every widget.** While the pointer's finger is the game's (`games` in `tide_gui_begin`: it
  landed on the game), a finger that lands on the GUI after it stands in as the GUI's pointer (`tide_gui.stand_in`,
  its touch's id; `tide_gui_finger.stands_in`): `g->mouse`, `mouse_held`, `mouse_pressed`, `mouse_released` are its,
  so sliders, fields, scroll drags and hover follow it through the code the pointer takes. It stays the stand-in
  until it lifts (the frame of its lift included, for the click). `finger_on` skips it, so a third finger still
  presses buttons and controls. `frame_fingers` now runs before the pointer is worked out, which this needs. `hide`
  hides the pointer for `active` only when no stand-in holds it: the stand-in's widget is its finger's, and the
  pointer's finger, a thumb on a stick, is the game's all the while (found by the second-finger test, which the
  first version broke). `gui_a_second_finger_drags_a_slider_while_the_first_is_the_games`; the second-finger tests
  now find the stand-in holding Quit (`gui.active`), not the finger list.
- **Fingers in a `GUI.Target`:** `finger_place` maps a finger as `begin_target` maps the pointer (through
  `space.origin` and `space.scale`, nowhere when unshown), for the clip test, the hit and a control's `position`;
  the landing widget was already right, as places are remembered on the screen.
  `gui_a_second_finger_presses_a_button_in_a_target`.
- **Round controls:** `GUI.Control(rect, focus, round)` (`tide_gui_control_shape`; generated
  `tide_gui_control_value_shape`). A round widget's place keeps its oval (`tide_gui_rect.round`, `.oval`: the rect
  before `tide_gui_end` cuts it to a scroll's clip), and every hit on a place goes through `place_contains`
  (`on_top`, `place_on_gui`, so a finger's landing and whose a press is too); `hovered` and a finger's hit use
  `in_shape`, while the control is being placed (`shaping_round`). `gui_round_controls_are_pressed_in_their_ovals`.
- **The safe area:** `tide_gui.safe_area`, which a host sets before `tide_gui_begin` (both of tide's do, from
  `tide_platform_safe_area`), sanitized into `tide_gui.safe` (cut to the screen; anything not a number, empty or
  zero is the whole screen). `place` puts anchored areas, and so modals, inside it; `tide_gui_safe_area` is
  `Screen.safeArea` (the whole target in a Target block). The stats drawer keeps inside its corner
  (`tide_stats.corner`, set by the host from the same rect). `gui_anchored_areas_keep_to_the_safe_area`, and
  `tidec_e2e_gui_custom`'s `gui_custom_reads_the_safe_area_and_presses_a_round_control`. Where it comes from is
  the platform's (`notes/standard-host.md`, `notes/web.md`, `notes/android-and-mingw.md`).
- **`Screen` in an input's `Sample`** stays refused, as every frame value is (a sample isn't a frame); its note now
  says to keep what's needed in a local singleton the `Sample` takes (`tidec_error_screen_in_sample`).
- **A view that plays with the arrows keeps them** (the owner, 2026-11-29: "go", on the recommendation that a game
  whose play is in its views, as Underfoot's, shouldn't have to make every HUD button take no focus). The checker
  marks code that reads the arrows, the d-pad or the left stick (`decl.steers`: `note_steering` from
  `note_device_member` and `note_device_value`, whatever machine's devices; a whole `Dpad` counts, a whole keyboard
  or gamepad doesn't, but what's read of its copy does), and `check_steering_calls` passes it to callers. A view
  with it calls `tide_gui_game_steers(tide_ui)` (sets `game_input`, as `tide_gui_hide` does), after the
  `if (<test>) return;` statements it starts with whose tests read alone and read no devices (`view_steers_from`,
  `row_lanes_codegen.inc`), so a play view turned away while a menu's up leaves the arrows to it. `GUI.Navigate()`
  and Tab as before. `tidec_e2e_gui`'s `gui_a_view_that_walks_with_the_arrows_keeps_them`. The Rooms package reads
  none of them.
- Still not for a second finger: nothing. Not for anyone yet: a GUI widget's own round shape beside a control's
  (buttons are rects), and hover by a finger that isn't the pointer or the stand-in, which a finger doesn't have.

## Every finger (2026-11-29)

Five prototypes were made playable on phones that day, and each worked around
the same gaps; the owner then asked: "fix any mobile issues at the engine
level". The rules below are Claude's picks (Provisional in the spec, GUI).

- **The gap:** the GUI followed one pointer, the mouse or the primary touch
  (`tide_pointer_poll`). A second thumb's press on a button or a
  `GUI.Control` was nobody's: the games read `touches` themselves beside their
  controls, and the rooms package's Menu button couldn't be tapped while a
  thumb rested on a game's stick.
- **Fingers that aren't the pointer** (`tide_gui_finger`, `tide_gui.fingers`,
  by their touch's slot; `frame_fingers` in `engine/src/gui.c`, from
  `tide_gui_begin`): a finger that lands is on the widget on top there
  (`on_top`, by the last frame's places, as the pointer's is), which takes its
  press as it runs (`finger_on`, called by `clicked` and `tide_gui_control`
  after `hovered` remembered the widget's place) and holds it until the finger
  lifts. So buttons, toggles and controls answer every finger; a control's
  `pressed`, `down`, `up`, `clicked`, `hovered` and `position` are its
  finger's, and the pointer's where both hold it. A control disabled or put
  under a modal lets its finger go, `cancelled` once. `tide_gui_end` lets go
  of a finger whose widget wasn't drawn, or that lifted.
  - A lift whose slot a sample emptied before the frame (`tide_devices_consume`,
    every tick of a match) is still the frame the widget is clicked in:
    `frame_fingers` keeps a held finger whose touch is gone for that frame, as
    `frame_touch` does for views.
  - A finger that was already down when it stopped being the pointer's (the
    mouse moved on a laptop with a touchscreen) presses nothing.
  - Not for them: hover without a press, sliders, fields, scroll drags, the
    focus (a second finger's press doesn't end keyboard navigation), anything
    inside a `GUI.Target` (only the pointer is mapped into a target), and
    widgets past `TIDE_GUI_MAX_RECTS` (`on_top` has no place for them).
- **A finger does what it landed on until it lifts** (`finger_on_gui`,
  `pointer_on_gui`, both asked by `hide`): one that landed on a widget or an
  area, where the last frame drew them, or under a modal, is hidden from
  samples and views wherever it slides (`tide_gui_finger.ours`,
  `tide_gui.touch_ours` for the pointer's, set by the frame that first sees
  the touch's id); one that landed on the game is the game's though it slides
  over a widget. A sample that comes before that frame goes by where the
  finger is now. Under a modal `hide` releases every finger's press.
  - **This changed the pointer's finger too,** which was the GUI's wherever
    it was over a widget, as the mouse still is: a thumb on a game's own stick
    lost it for as long as it crossed a button. One existing test pinned the
    old rule for an area that comes up under a held finger
    (`gui_a_finger_on_an_area_or_a_disabled_widget_is_never_the_games`): by
    the new one that finger is the game's until it lifts, and the next one
    there is the GUI's, which the test now says.
  - **A finger that landed on the game is on no widget** from the frame after
    (`games` in `tide_gui_begin`: `g->mouse` nowhere and not held, as for a
    locked cursor). FOLDLINE's cleanup found its list of stops lighting the row
    under a thumb that rested on the game as the list opened: the pointer
    follows the primary touch, and the GUI hovered by it though the finger
    was the game's. In the frame it lands (`touch_landing`) a widget drawn
    there for the first time still takes the press, as tests that begin with a
    press rely on, and `tide_gui_end` then makes the finger the GUI's.
    `gui_a_finger_that_landed_on_the_game_hovers_nothing`.
- **A view's own widgets** (`GUI.ClaimPointer(rect)`): a finger other than the
  pointer that landed on a claimed rect is hidden from the game and from every
  view but the claimer (`hide_claimed_fingers`, beside `hide_claimed` in
  `tide_gui_begin`, `tide_gui_hide` and `tide_gui_view`). Fingers go by where
  they came down here too (`tide_touch.startPosition`, in `claimed_from` for
  the pointer's finger and in `hide_claimed_fingers`), which two of the
  prototypes' cleanups asked for: a thumb that rolled past its pad's claimed
  edge became everyone's. The mouse still goes by where it is.
  `gui_a_press_on_a_views_own_widget_is_the_views` pinned the old rule for a
  finger that slides off, and says the new one;
  `gui_a_finger_is_a_views_by_where_it_landed` has both fingers. A claim with
  no rect is the pointer's alone.
- **A control that takes no focus:** `GUI.Control(rect, false)`
  (`tide_gui_control_focus`, a second version of the builtin in
  `compiler/src/builtins.c`, `tide_gui_control_value_focus` in generated C).
  It skips `focusable`, so it's in no navigation order and never has the
  keyboard. Touch buttons over a match needed it: as plain controls they
  became stops for Tab and a gamepad's d-pad, and a widget with the focus
  takes the keyboard from the game (GRAVEWAKE's buttons and the rooms
  package's Menu button handed the focus back with `GUI.ClearFocus()`, and
  Underfoot's couldn't become controls at all). Both use it now.
  `gui_a_control_without_focus_is_passed_by`.
- **`devices.pointer.touch`** is Tide's now (`record_field` in
  `compiler/src/check.c`; the C field was there): the pointer is a finger,
  from a touch until the mouse is used, and `hide_pointer` never clears it,
  so a HUD knows the player is on touch though their first tap was a menu's
  button. The games had gone by a touch slot's `id`.
- Tests (`tests/test_gui.c`, in the host's order, with samples that empty
  slots): `gui_a_second_finger_presses_a_button_while_the_first_is_the_games`
  (hidden from the sample it lands in, held, a click after the sample emptied
  its slot, a tap shorter than a frame), `gui_a_second_finger_keeps_to_what_it_landed_on`,
  `gui_the_first_finger_keeps_to_what_it_landed_on` (onto a button from the
  game, off an area's panel), `gui_two_fingers_hold_a_control_each` (edges,
  positions, sliding off, a click and a lift that isn't one, cancelled once
  when disabled), `gui_a_modal_hides_every_finger` and
  `gui_a_second_finger_on_a_views_widget_is_that_views`;
  `devices_views_receive_this_machines_frame` (`compiler/tests/e2e`) reads
  `pointer.touch` in a view with a finger on a button and after the mouse
  moves.
- Validation (Windows): `tide_tests` 817 of 817 on native debug, under ASan
  (`sanitize`) and under WASI (`web-release`); `tidec_e2e_devices`,
  `tidec_e2e_gui`, `tidec_e2e_gui_custom`, `tidec_e2e_claims`,
  `tide_rooms_lobby` and `tide_rooms_pages` on the same three; `tidels_tests`
  291 of 291 natively; on the web `tide_web_runtime`, `tide_platform_web_keys`,
  `tide_platform_web_touch` and `tide_platform_web_embedded`; the docs build.
  Not run: a phone, whose browser's fingers these are for.
- The four prototypes' phone-pass scripts replayed to the same pictures byte
  for byte on the new runtime before any of them was changed for it (Inside
  Out with two players, Underfoot, GRAVEWAKE; FOLDLINE's but for a two-pixel
  move of two buttons its own code had made since).
- Gaps: hover, sliders, fields and scrolling by a second finger; fingers in a
  `GUI.Target`; a control is a rect, so round buttons whose squares overlap
  can't be exact (Underfoot's HANDS and SWAP stay read from `touches` for
  that); a safe area (a notch's insets) for `Screen`, which is the
  owner's to decide and which the default web shell sidesteps by not asking
  for `viewport-fit=cover`; the screen's size in an input's `Sample`, which
  the checker refuses as it does every frame value (a view puts it in local
  state the `Sample` takes); a script's run says no touchscreen is connected
  until its first `touch` line.

## Widget listing (2026-11-04)

The owner noticed agents missing clicks because they guessed pixels from a picture taken at a size or scale other than the one assumed. Agreed: an interactive run lists the widgets and clicks one by number or label (`notes/standard-host.md`, Clicking widgets by name). The GUI's part:

- **Descriptions ride on the places a frame already remembers** (`remember_place`). A public widget call says its kind and label first (`describe(g, id, kind, label)`, into `tide_gui.describing*`). A pending description belongs to one id: an inner call for the same widget (a layout call's `tide_gui_slider(..., "", ...)`) keeps the first one, another widget's call replaces it, and a place takes it only if the ids match. Under a modal, `hovered` remembers no place and drops the pending description. `float_parts` describes each box by its seeded id with the field's label, so a vector field lists a `number` per box.
- **Only a GUI with a listing copies anything** (`tide_gui_listing`, about 136 KiB, borrowed in `tide_gui.listing`): kind, disabled flag and label for each place, parallel to `rects_next`, with labels in a 64 KiB buffer. Past the buffer, labels are empty; places past `TIDE_GUI_MAX_RECTS` aren't remembered at all, as before. `tide_gui_end` copies them beside `rects` after the scroll clips resolve, and sets `listed`. Without a listing, a widget costs two stores more.
- **`tide_gui_controls(g, out, capacity)`** returns the last frame's widgets in draw order. It leaves out areas, undescribed places and places a clip hides completely, and returns how many there were, beyond `capacity` too. It returns 0 for a GUI without a listing, or before a frame drew with one. `at` is a point where `on_top` (the rule the next frame's `tide_gui_begin` applies) gives the widget: its center, or else the first point of a 5×5 grid. When no point works the widget is `covered`, with `at` its center. `focused` compares against `g->focus`.
- Kinds: button, control (`GUI.Control`, no label), toggle, slider, number (int/float/vector/color boxes), text. Labels are the widget's own text, from the layout call where there's one.
- Tests (`tests/test_gui.c`): `gui_lists_its_widgets_with_where_a_click_is_theirs` (no listing and the first listed frame give 0; the stacked frame's control, button on it, button under an area's panel covered, the panel's own button; the area left out; count beyond capacity; finger presses at `at` reach the widget) and `gui_lists_each_kind_of_widget_and_none_under_a_modal` (layout toggle, slider, a float3's three boxes, a disabled int field, and only a modal's own button once it's up, with an escaped quote in its label). All 102 GUI runtime tests pass on native ASan and WASI.
- Gaps: `GUI.Control` takes no label (a Tide `GUI.Control(rect, "name")` would be a language change, so the owner's call); a game's own `Devices`-read buttons can't be listed; areas aren't listed, so a modal's backdrop can't be clicked by name.

## The theme's font (2026-11-03)

The owner: "yeah themes now need a font", reversing the theme's "no fonts". `tide_gui_theme.font` (`const tide_font *`, `TIDE_FONT_REGULAR` by default) and Tide's `GUITheme.font` (`Font`, its last field, no written default) are the font every widget's text is measured and drawn in (`text_width` and `text_at` in `engine/src/gui.c`); generated `tide_gui_theme_value` turns the Font into its registry font with `tide_font_file`. One font for all the widgets, as the text size is one (Provisional). Checked by `tidec_e2e_fonts`. See `notes/rendering.md`, Fonts of a game's own.

## Looks: fills, animation and a fuller theme (2026-10-29)

The owner found agents struggling to make good-looking UI: transitions were
hard and gradients came out as stacks of fading rectangles (Gradients existed,
as `Shape.color2`, but only on the views page and only top to bottom). Agreed:
the GUI holds animation state; fills are functions given to the SDF shapes,
with 2-4 color gradients built in (the owner's idea); the theme's scope was
delegated to Claude's recommendation. The API details are Provisional in the
spec (GUI, and Smooth shapes' Fills); users' docs are `docs/game/gui.md`
(Themes, Animation, GUIControl), `docs/game/views.md#fills` and the new
`docs/game/ui-style.md` page with its `gui-style` example.

- **Animation** (`engine/src/gui.c`, Animated values): `tide_gui.motions` is
  an open-addressed table of `TIDE_GUI_MAX_MOTIONS` (1,024) four-float values,
  keyed by GUI ids. A slot not asked for this frame or the last is free, the
  oldest first; a lookup stops at a never-used slot, so chains survive stale
  entries. A value skipped for a frame, or new, starts at its target or at
  `from`. Easing is `1 - exp(-dt * ln(100) / seconds)` of what's left, snapping
  within 1e-4 relative, so fade-outs reach exactly 0. `tide_gui.seconds` is
  the frame's length: generated `tide_frame` sets it from
  `local->tide_frame_seconds` (every game's C gained that line); 0, as a
  zeroed GUI or a custom host without frame time has, jumps to targets.
  Nonfinite values are never stored. `GUI.Animate` has float, float2 and Color
  forms, each with `from` (`tide_gui_animate[_float2|_color][_from]`), as
  GUI_ID builtins.
- **Controls** (`tide_control.hover/press/focus`): three lanes of one motion
  keyed `tide_gui_seed(id, 0xB0D1)`, over the theme's transition. The stock
  widgets' bodies (button, toggle box, slider rail, number and text fields)
  fade their color through the same key (`body`); focus outlines, checks and
  slider fills don't animate.
- **Theme** (`tide_gui_theme`, `GUITheme`, `fitted_theme`): border/borderWidth,
  shading (color2 = darker by it), shadow/shadowSize (a soft smooth shape
  recorded before an area's panel, resized and moved at close with it, a
  quarter of its size lower), transition, textSize (FONT; LINE is +12; a
  toggle's box is the text size; a slider's thumb LINE - 4), padding (areas)
  and spacing (a group records the spacing its last widget used, so a Theme
  block inside a row closes it right). Themes are sanitized as set. A part
  with a border or shading is a `tide_shape`; without, the old rect/round
  rect, so defaults draw as before but for the new panel shadow and fades.
  The wheel step is its own 28 px (`WHEEL_LINE`). Both defaults (`gui.c`,
  `add_builtins` in check.c) were extended together.
- **Showcase gaps** (2026-10-29, after four showcase screens; the owner: "lets deal with the gaps you found"): `Color.WithAlpha` and `Rect.MoveInside` are value methods (builtins owned "Color"/"Rect", checked like text's and generated as `CALL_TEXT`, `tide_color_with_alpha` in color.h and `tide_rect_move_inside` in draw.h; shader.c emits WithAlpha as `vec4(c.rgb, float(a))`, the alpha through `ex_as` since WGSL has no vec4(vec3, i32)). `Screen.rect` is a builtin member. `Draw.Shadow` is `tide_draw_shadow_area[_default]` (draw.c), a soft `tide_shape`. `Label(text, size)` lends the theme its text size for the call (`tide_gui_[layout_]label_sized`). A toggle lends the theme a radius of at most a quarter of its box. Fills of `Func<float2, float2, Color>` get the shape's size: the prelude's item has a second callable, `sized`, and `bySize`; `check_fill_draw` routes by the lambda's or the Func's argument count to `TideFillRectSized`/`TideFillShapeSized`, and `draw_prelude_wanted` knows the type. Docs give patterns rather than API for the other two gaps: a tooltip that keeps its last item while it fades, and a theme changed through a copy. Tests: the fills e2e (a sized fill joins the run, `WithAlpha` on the GPU and CPU, `MoveInside`, a shadow's place), `gui_headings_and_checkboxes_under_a_round_theme`, the theme radius test's toggle expectations, and `tide_platform_fills` (a sized fill with `WithAlpha` on every backend).
- **Anchored areas ease** (the owner's ask after the showcases): `close_area` shows `area_shown`, a motion keyed `tide_gui_seed(id, 0xA4EA)` easing toward the measured size over 2 x transition, places the panel, shadow and content by it, and remembers it as the size the next frame places by. Lanes 2-3 keep the measured size, so `area_moving` (a lookup that inserts nothing) tells the next open whether to push a clip at the guessed rect; close patches it to the shown rect, only when the list made it new (clips equal to the one in use are shared), and pops it. So a still area records no clip, and the first frame of a change can spill once. No frame time (zeroed GUI, tests) snaps, as before. `gui_an_anchored_area_eases_to_its_new_size` covers easing, centering, the clip's appearance and size, settling and the snap.
- **Desktop demo gaps** (2026-10-29: a macOS-style window minimized with a genie into the dock, `docs/examples/gui-desktop.tide`; the owner: "let's close those gaps"). Widgets could not be bent with the window, a fixed-length eased animation needed hand-stepped state, targets took no fill and "made yet?" needed a flag:
  - `GUI.Target(target, shown)` / `GUI.Target(target)` (GUI_CONTAINER | GUI_SKIPS builtins, `tide_gui_begin_target[_unshown]`). The GUI list switches destination to the target (`gui_destination` is what `GUI.Draw` restores to; `tide_draw_restore_to`, `tide_draw_move_gui_in` generalize the window-only helpers, and areas/scrolls record their `home` so a closing area moves its commands within the target). `tide_gui.space` holds the target, origin, scale and the screen mouse: the mouse is mapped into target pixels (outside `shown`, or with no rect, it's nowhere), width/height become the target's logical size, and close restores all of it. `on_screen`/`from_screen` keep remembered places, hover, claims and focus navigation in screen pixels, so input hiding, `GUI.Remember` and gamepad navigation agree with what's shown; area and scroll shifts are scaled. A nested block, the window or an invalid target skips its content. Ordering: the GUI list is appended over the world, so what shows the target must be drawn after the block in `GUI.Draw` for the frame's widgets; a world draw of it shows the previous frame.
  - `GUI.Tween(target, seconds[, from])` (`tide_gui_tween[_from]`): a motion with lanes value/target/speed; a change from rest sets speed = distance / seconds, a change while moving keeps the speed (turning back takes as long as it went); it arrives within 1e-5 relative slack so rounding can't add a frame. No frame time or no seconds snaps.
  - `Math.EaseIn/EaseOut/EaseInOut` (cubic) and `EaseInBack/EaseOutBack` (c1 1.70158): `tide_ease_*_f` in math.h, saturated first (NaN 0); shader.c's `H_EASE` helper (if-based for WGSL and ANGLE) gives the same arithmetic on the GPU.
  - Value helpers the prototypes kept rewriting (2026-11-14, from a review of Mount & Rifle and the other prototypes; Provisional):
    - `color.rgb` (float3) and `rect.position`/`size`/`center` (float2) are read-only computed members: check.c's member checks give the type, codegen.c's E_MEMBER case calls `tide_color_rgb` / `tide_rect_<member>` (color.h, draw.h), and the assignment check refuses them as targets (errors `color_rgb_assigned`, `rect_center_assigned`). They have no `field`, so the lane, gather and pointer paths treat them as any computed read. On the GPU `.rgb` is the vec4's own swizzle; a Rect isn't a GPU value.
    - `rect.Contains(float2)` (left/top in, right/bottom out, NaN in nothing) and `rect.Inset(float)` (never a negative size; a rect too small is left at its middle) are methods beside `MoveInside`.
    - `Math.MoveTowards` (float, float2, float3), `Math.Damp(current, target, rate, dt)` (the same three; share `saturate(1 - Exp(-rate * dt))`, so a NaN or negative product leaves `current`), `Math.DeltaAngle`, `Math.WrapAngle` (over -PI, up to PI; non-finite gives 0) and `Math.MoveTowardsAngle` (not wrapped): math.h, and shader.c's `H_TOWARDS` helper for the GPU, single-return and if-based like `H_EASE`. `Damp`'s fourth parameter is set on the signature after `add`, which takes three. `MAX_SIGNATURES` went 448 -> 512.
    - Tests: `math_towards_angles_and_damp` (test_math.c), the fills e2e's probes, `compiler/tests/shaders/math.tide`'s `Towards` frag (WGSL, SPIR-V, HLSL), and `platform/tests/shaders.tide`, which compares the GPU's results with the CPU's on Vulkan and WebGPU.
    - Not built, from the same review, each the owner's to decide: `==` on vectors, vectors in JSON (built 2026-11-14: `notes/language.md`), several textures to a frag, an in-place edit of another entity's component, valued `--define`s (built 2026-11-14: `notes/language.md`).
  - Render targets: `size` (`tide_render_target_logical`, from the shared state so a resize shows) and `valid` (`tide_render_target_valid_id`) members; a target's `Rect`/`Shape` with a fill routes through `check_fill_draw(..., on_target)` to the prelude's RenderTarget overloads, whose `TideFillScreen(target)` uses the target's size for the pixel size. The prelude trigger became `.Rect(`/`.Shape(` with a callable last argument.
  - Tests: `gui_target_draws_into_a_target_and_maps_the_pointer` (test_gui.c), the gui_animate e2e's tween steps (0.2/0.6, back from 0.6 in 0.3 s, zero frame time) and a button pressed through a shown target, the fills e2e (a target's two fills one run, `valid` before/after making and for the window, `size`, every ease's values) and `tide_platform_fills` with `Math.EaseOut` on the GPU. The demo was checked by script: typing, a slider drag, a toggle and Share through the target, then the widgets bent by the genie.
  - Not done: shadows don't follow a mesh (`Draw.Shadow` is a rect; recommended leaving it to the game), no OS window minimize/fullscreen API (the owner's call; fullscreen recommended first), no `Math.Damp`, and GUI targets weren't captured in a browser by hand (the e2e and fills browser runs cover the code paths).
- **Fills** (`draw_prelude` in `compiler/src/builtins.c`, `<tide>/draw.tide`):
  Tide code compiled with a game whose files, together, show a fill
  (`draw_prelude_wanted`: `Gradient.` or `Func<float2, Color>` anywhere, or a
  `Draw.Rect(`/`Draw.Shape(` whose last top-level argument is a lambda or the
  name of a `Color Name(float2 ...)` function). Including it unconditionally
  added ~200 KB of C and a prewarmed pipeline to a small GUI game; a first
  trigger on any `(float2 p) =>` lambda or `Color F(float2 uv)` helper pulled
  it into shader fixtures that had no fill, hence looking at the call. `check_fill_draw` (check.c) routes `Draw.Rect(rect, r|radii, f)`
  and `Draw.Shape(shape, f)` to `TideFillRect`/`TideFillShape` when the last
  argument is callable; it checks that argument once (`expr.prechecked` makes
  a later check return its type), and a lambda is left for the overload's
  want. The prelude draws one instance per call with `Draw.Instanced` over
  scratch lists: the quad's mesh slot is found by content, instances append
  contiguously, so consecutive fills merge into one run, whatever their
  functions (the callable's tag and captures are instance data). The vert
  reads `this.clip` at the center and a step along each axis to find the
  display's pixel size in shape units (screen size and scale come in the
  instance), giving AA and soft edges in device pixels through any transform
  and camera, and a step up the world to keep a y-up camera's top on top.
  The frag mirrors the built-in smooth shape's box/corners SDF, soft and
  outline math, with an ellipse by its first-order distance. Gradients are one
  captured lambda target (`TideGradient`, a float3 setup and four colors), so
  the Func payload stays 20 floats however many Gradient forms a game uses.
- **Overload fix** (check.c `check_overloaded_args`): a lambda or a named
  function given to an overloaded function was checked with `checked = true`,
  which skipped binding it to its Func (`check_callable_value`), so its
  captures were never read and their locals warned "never used". It's bound
  now; lists keep the checked path.

Tests: `compiler/tests/e2e/fills` (four fills one run of four instances,
including corners, a capturing lambda, a named function and a Shape; empty
and NaN sizes draw nothing; CPU values of every Gradient form, clear fades
without darkening, NaN uv); `e2e/gui_animate` (easing steps for each type,
loop turns apart, exact settling, zero frame time, `from`, restart after a
skipped frame, a control's hover and press); `tide_platform_fills`
(`platform/tests/fills.*`: a gradient's and a lambda's colors, a round
corner's outside, and one GPU draw for both, on Vulkan, OpenGL, WebGL, ANGLE
D3D11 and WebGPU); `gui_a_themes_sizes_lay_out_and_bad_numbers_are_fitted`
and the updated theme tests in `tests/test_gui.c`. The prelude keeps one
return per function and picks colors by assignment, not nested `?:`: ANGLE's
D3D11 warned X4000 for both, as it did for callables' dispatch. With no
screen size known (a GUI that never began a frame), a fill takes one unit per
pixel; its pixel size is capped by the shape's size. Captured by hand on
Vulkan as well: gradients, stripes, per-corner radii, a rotated outline, a
soft ellipse, a fill in GUI.Draw, a y-up world camera, and the `gui-style`
example. Validation: the full native suite before the last trigger and
prelude fixes (all failures were the shader goldens the first trigger moved
and the GUI command counts the panel shadow moved, both fixed), then 125
affected native tests, and on web the six GUI/fill/callable e2e tests and the
three browser pixel runs; `npm run build` in docs passed.

Gaps: no fill for `RoundRect`,
`Ellipse` and the wire shapes (use `Draw.Shape`); the ellipse distance is
approximate for very flat ellipses; `Math.Damp` not built; the theme has no per-widget sizes beyond text size.

## Rectangles, scrolling, focus and editing (2026-10-25)

The owner requested the proposed priorities plus a performance pass. This
follow-up implements Rect-based SDF drawing, independent corner radii, scrolling,
spatial focus, and bounded single-line editing. The API details remain
provisional in docs/spec.md; docs/game/gui.md and views.md show the calls.

- Draw.Rect(rect, color), (rect, radius, color), and (rect, float4 radii, color)
  need no theme. Zero radius still uses target-pixel AA. Four corners are TL,
  TR, BR, BL, individually capped at half the smaller side. Ordinary center/size
  rects retain whole-pixel coverage. Uniform-radius Rect wrappers inline into
  the existing rounded-box recorder. Equal four-radii values use that path too.
- GUI.Scroll(rect, mut offset) and GUILayout.Scroll(size, mut offset) coordinate
  layout, drawing clips and pointer hits. Geometry is measured once; close
  clamps the offset and relocates recorded content. The first measurement uses
  zero placement, so FLT_MAX requests cannot erase layout precision. Clip chains
  resolve after scrolling and anchored placement, before retaining hit rects.
  Wheel residuals bubble from the innermost hovered viewport at an edge. Touch
  drags on scrollable axes take the gesture after six logical pixels, cancel a
  child's held control once, and retain it through release. Non-scrolling content
  never steals the child's gesture. The standard host's existing input claims
  remain in effect; no match input or state changes.
- Generated scroll calls stage offset values in C locals and checked-write back
  on every close, return, break or continue. Indexed paths freeze indices once
  and resolve current list/map/grid/array storage at writeback; removing a
  list element makes the write a no-op; maps/grids use ordinary assignment semantics. No game-heap pointer crosses a block.
  C callers supply a pointer valid through their matching close. At the nesting
  ceiling scroll blocks skip; the existing depth and cache limits remain.
- Arrows/d-pad/stick search last-frame placed geometry on an input edge. The
  score prefers nearby controls along the requested axis and penalizes cross-axis
  gaps. A control wholly past the focused one's edge in that direction comes
  before any that only has its middle further that way (2026-11-29): under a
  wide button, right from the first of a row of three went up to the wide
  button, whose middle was nearer than the second's, so the Rooms menu's short
  room page couldn't reach Settings by arrows
  (`gui_spatial_focus_stays_in_a_row_under_a_wide_control`). With none wholly
  past, the old choice stands. At an edge focus stays; Tab/Shift+Tab retain cyclic declaration order.
  GUI.FocusNext requests the next enabled control; GUI.ClearFocus clears it.
  Scrolls reveal navigation/requested focus, without undoing pointer wheel input.
  Shift turns a wheel with no sideways part sideways (2026-11-17, for the dev menu's tree), as browsers have it.
  `tide_gui_layout_next` says where the next laid-out widget goes, for a caller laying out only what shows.
  `tide_gui_describe` gives a `tide_gui_control` a kind and label in the listing, for host-drawn rows and tabs.
- Fields share the active 255-byte UTF-8 edit buffer. Caret/anchor are byte
  boundaries; pointer placement uses binary search over code-point boundaries.
  Shift selection, Home/End, Ctrl word motion/select-all/copy/cut, Backspace/
  Delete and 15 undo steps are supported for text and numeric fields. Numeric
  parsing, commit, Escape and entered contracts are preserved. Selection and
  caret draw inside the field clip; horizontal scrolling keeps the caret visible.
  Editing arrows/deletion repeat locally after 450 ms at 50 ms intervals, at most
  one step per frame. Undo/history work is skipped on an idle editing frame.
  GUI.copy is an optional clipboard callback, bound by the standard host.
- The browser ignores composition preedit in the committed character stream,
  commits once, and does not treat candidate Enter as submission. Forward
  deletion from a phone keyboard maps to Delete. Native committed characters
  retain their existing platform path. Inline preedit/candidate positioning,
  grapheme/bidirectional editing and macOS Command shortcuts remain gaps.

Performance implementation: navigation returns before searching on idle frames;
its geometry buffer is read at begin and reused for the current frame, avoiding
an extra 8 KiB buffer/copy at the default 512-control ceiling. Drawing snapshots
remain limited to GUI.Draw. Per-corner boxes reuse the existing shape record and
32-byte flexible GPU extra; the ordinary 24-byte plain/4-byte solid-radius GPU
streams are unchanged. No UI replay, extra shape instance or new rendering pass
is introduced. Timings and validation are recorded below when complete.

### Follow-up validation and performance provenance

Windows/Clang 23.1.2 and Node 24.22.1: all 2,720 enabled native and 2,615 enabled
web CTest cases passed across the full suites and focused corrections. The
existing disabled Microduck right-turn test remains disabled. Native's first
full run exposed the scene editor's old Ctrl+A buffer-reset shim; removing it
made both unchanged scripted inspector/UI cases pass. Web's first run exposed
a stale Enter edge in the new IME test; it now consumes the prior edge and
asserts both held and down are clear. Final focused checks passed six native
and seven web CTest targets, including full runtime/LSP, gui_custom, native
Vulkan/OpenGL, browser WebGL/WebGPU/RGBA fallbacks and IME input. The GUI filter
passes 96 runtime/profile cases; gui_custom passes seven end-to-end cases.
The production docs build passed, retaining the existing examples/lists/maps/
grids 404 reports. No test guard, hash pin or timeout was weakened.

Integration with origin/dev through a21a81a8 retained the incoming task/worker
cleanup and the scroll writeback hook in gen_open/closing. The single C conflict
was the GUI container initializer; the notes' concurrent prepend sections were
both retained. GUI.worker_limits is kept as the incoming optional borrowed
pointer. Overlap validation passes 101 native and 97 web cases across the
selected compiler/runtime/editor/GPU checks and the newly built worker quick
checks. The initial overlap selection found three unbuilt worker executables
on each backend; they were built and all three checks passed. The merged docs
build passed. No GUI behavior or simulation conflict required repeating the
unrelated full suites.

Other operating systems, Android/real phones and sanitizers were not run on this
Windows machine. The Vulkan validation layer is unavailable; actual Vulkan and
OpenGL functional rendering passed. No workflow was manually dispatched.

notes/gui-priority-measurements.json records the new frozen source/binary
identities, identical untimed output digests and CPU method. The earlier
build/gui-bench executables were absent when this follow-up began; their hashes
are not reused. The new pair lives in build/gui-pass and compares baseline GUI
at a21a81a8 with merged candidate 27d75edb, both against the same optimized drawing/runtime
library. The --check path takes no timings. notes/gui-measurement.ps1 runs only
three alternating pairs under the shared benchmark mutex, five-second quiet
preflight, strict process gate/detector and an absolute whole-batch deadline; any observed contention invalidates the batch. Isolated
CPU samples and GPU timings remain pending unless a clean run is recorded in
that manifest; structural parity alone establishes no speedup.
The architecture coordinator subsequently explicitly deferred the optional
20-second attempt: no hold, GO or late window is reserved. No timing process
started. The frozen pair and matching digests are preserved; a future run needs
a NEW explicit coordinated GO after inspected quiet inventory. This probe does
not block the validated GUI merge or ongoing P1 correctness work.

Remaining scope: scrollbars, list virtualization, kinetic scrolling, explicit
navigation links and general navigation key repeat; composed SDF scenes/masks;
native pointer-capture-loss notification. Drawing themes remain the deliberately
small stock-widget API. This does not add a retained UI tree or copy Now-UI's
Unity hosts/measurement replay.

## Custom control composition (2026-10-24)

The owner requested capability inspired by `D:/wkspaces/unity/Now-UI`, then
delegated implementation and design with performance and API as the priorities.
This implementation completes the custom-control composition boundary. A larger
SDF scene library, spatial navigation and text editing remain work ahead.
Detailed picks are provisional in the spec's GUI section and in `docs/game/gui.md`.

- `GUILayout.Reserve(size)` allocates a fixed layout rect; its
  `(size, minWidth, expandWidth)` form uses existing width fitting/stretching.
  Heights are explicit. Negative/nonfinite dimensions become zero; minimum
  width cannot exceed natural width. Reserving adds no hit/focus target.
- `GUI.Draw() { ... }` routes Draw calls and helpers into the existing GUI list
  in declaration order, restoring GUI window settings on every exit, including
  Set changes. Only draw scopes copy drawing settings. No separate rendering
  pass or UI replay is added; game UI code executes once per frame.
- Anchored placement moves screen-space shapes/text, sprites, indexed vertices,
  2D shader-run transforms and clips. State command unions are not positions.
  Target content, explicit world cameras and 3D retain their own coordinates.
  Shared mesh indices/clip ancestors move once using append's existing scratch;
  shape-only areas allocate none. Stable-sized areas need no relocation. C code
  should capture its own vertices, not share mutable geometry across areas.
- `GUI.Key(int/long/string)` adds a scoped data key through helper chains. Its
  site is not occurrence-salted; child occurrence counters use the keyed path.
  Unkeyed IDs stay unchanged. Keys must be unique among same-site siblings;
  zero/empty text are valid. Runtime IDs remain bounded 32-bit hashes and the
  existing ID/cache/depth ceilings apply.
- GUIControl adds pointer `down`, `up`, `cancelled`, and GUI-space `position`.
  `pressed` remains held; keyboard/gamepad submission remains `clicked`.
  Disabling/modal coverage aborts an active declared control once. Removal has
  no callback; native capture loss has no separate signal yet.
- Codegen captures each Draw setting's list and unwinds in reverse order, so
  early exits restore both GUI and enclosing world drawing scopes. Generated
  type adapters keep padding zeroed. Editor completion/signatures/field hovers
  expose the API through the common catalog.

Regressions: `tests/test_gui.c` covers pointer edges/release outside/cancellation,
reservation sanitization, nested scope restoration, and first-frame anchored
indexed meshes, sprite quads and clips. `compiler/tests/e2e/gui_custom` covers
helpers, draw order, focus through row reorder/removal, nested numeric/text keys,
once-per-frame execution and cross-list early exits. `lsp_gui` covers catalog
completion, snippets and fields. Final validation/measurements follow below.

### Validation (2026-10-25)

Windows, clang 23.1.2 and Node 24.22.1: all 2,640 enabled engine native tests
and all 2,535 enabled engine web tests passed, including native GPU and browser
WebGL/D3D11/WebGPU coverage. The pre-existing disabled Microduck right-turn
case was not enabled. Focused GUI checks passed 88 runtime/profile cases,
five new end-to-end cases and the editor checks. The production docs build
passed. After merging origin/dev's worker fixes and Earth optimization, the
notes-only prepend conflict retained both sections; all 32 native and 31 web
overlap checks passed, including full runtime/LSP and worker/GUI/shader/order
fixtures. The merged docs build also passed. No GUI source conflict occurred.

The machine's TIDE_EXTERNAL_DIRS also configured private prototype checks.
Eleven of twelve native extras passed; seventeen web extras passed. Cracked's
fixed match-hash assertion fails on both native and WASI: expected
`0a216d532fa6445c`, actual `bf53c0610c47764e` (816 bullets, one round). An original
pre-GUI compiler rebuilt from `1807aa3b` generated a baseline Cracked executable
that reproduced the identical hash/failure; no simulation runtime path changed
here. The prototype pin was not modified. Once every engine web check had
finished, the remaining fourteen optional prototype browser/render checks were
stopped rather than running their up-to-25-minute playtests. Engine/prototype
classification used CTest backtrace ownership, including the unlabeled Foldline
render checks. Other OSes, Android, MinGW and sanitizers were not run locally;
the Vulkan validation layer is unavailable. No workflow was manually dispatched.

### CPU measurement method

`notes/gui-measurement.c` is a standalone recording probe, not a GPU/frame-rate
benchmark. It warms 64 frames, then takes nine samples of 2,000 frames, with
256 controls in 32 rows, layout, GUI begin/end and append included. Its stock
mode compares the original GUI at `1807aa3b` with this implementation, using the
same optimized drawing/runtime library. Its custom mode uses one Key and Draw
scope per control; direct mode draws the same output through ordinary C GUI/Draw
calls with precomputed IDs. Expanded commands and text are hashed for equality.
One Draw scope around the whole custom group avoids the per-control snapshot
cost, so the custom workload is deliberately the more expensive usage pattern.

Reproduce on Windows after building `tide` with the release preset (platform may
be off): compile the probe with `CURRENT=1`, `engine/include` and the release
`engine/tide.lib`. For baseline, put `git show 1807aa3b:engine/src/gui.c` and the
matching `engine/include/tide/gui.h` in a scratch directory, compile those with
that header directory before `engine/include`, omit CURRENT, and link the same
library. Both use clang `-O2 -std=c17 -fno-fast-math -ffp-contract=off`, the same
MSVC DLL runtime flags as the release build, and `TIDE_HIDDEN=1`. Run stock on
both executables and `custom`/`direct` only on CURRENT. Sorted sample times are
printed after the median/best time and output digest. No GUI timing claim is
made from runs concurrent with builds/tests.

### Timing status and frozen artifacts (2026-10-25)

Timings are pending. The architecture parent confirmed that ongoing native and
child correctness builds prevent a clean window and requested finishing this
validated merge without waiting. No speedup, no-regression or GPU timing claim
is made. `notes/gui-measurements.json` records the frozen executable/source
identities and contains no measurement samples. The native executables remain
under `build/gui-bench/` for a later measurement-only follow-up. GUI code is
unchanged by the incoming worker merge.

A nonisolated structural preflight verified exact expanded-command/text digests:
baseline/candidate stock both `83ce5d69b9060b3f`; direct/scoped custom controls
both `5436392dbf1abd0b`. Its timings were discarded. These digests establish
equivalent recorded work, not a rendering-time result. The implementation adds
no UI replay or separate renderer pass, reuses warmed draw-list buffers and
keeps drawing snapshots out of ordinary layout records.

## Host pool on a frame (2026-10-24)

tide_gui.jobs is an optional borrowed tide_jobs provider for generated local
worker calls during a frame. It is not available to Tide GUI code. The standard
host sets it before frame; zeroed/custom hosts keep the synchronous fallback.
GUI interaction/layout behavior is unchanged. Hosts/games rebuild for the C
layout addition. Worker ownership/lifecycle contracts: notes/language.md.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Rendering and platform

- The GUI (`GUI` and `GUILayout` in Tide, `tide/gui.h` in C) is immediate mode, like drawing, and local: widgets change local state, never the match. It records into a list of its own, which `tide_gui_end` adds after the world's, in pixels (from the top left, y down), so widgets keep their size when the window changes. It measures text with the platform's font (`tide_platform_measure_text`). Views read the devices through a `Devices devices` parameter: `tide_gui_begin` works out what changed since last frame and hides what the GUI uses.
- A host samples the game's input before the frame's GUI runs, and views read the devices before its widgets do, so what the GUI hides can't wait for the GUI to see a press. Whether the pointer is the GUI's is where it is now against where the last frame drew its widgets and areas (`on_gui` in `engine/src/gui.c`, which `tide_gui_hide` and `tide_gui_begin` both ask), never where the GUI last saw it: a finger that touches a button is hidden from the sample of the frame it lands in. A widget that first appears under the pointer takes it a frame later. Tests of hiding go in the host's order, sample then frame (`finger_sample`, `mouse_sample` in `tests/test_gui.c`).
- Which widget the pointer is on goes by the same places (the owner's card, 2026-10-08: a finger's tap on Play was lost while the mouse rested on the Rooms menu): where the pointer is now against where the last frame drew its widgets and areas, never where the GUI last saw it. A press is in one frame's `mouse_pressed`, so the widget under it has to be known in that frame, for a pointer that wasn't there the frame before: every finger's first touch, a finger that lands while the mouse rests elsewhere (a laptop or a desktop with a touchscreen), a mouse that moves and clicks between two frames. What's built, and what code relies on:
  - **Where widgets are over one another, one is on top:** the one drawn last of those at a place, and of an area and its content, the area only where none of its content is (its panel is under its widgets, and over what was drawn before it). `g->hot` is that one's id, and only it is hovered (`hovered` in `engine/src/gui.c`); with none there, a widget the pointer is on is hovered at once.
  - **It was a frame late, by where that frame saw the pointer,** and a pointer that had moved since found the old one on top wherever the old one's rect still held it. The mouse on a menu's title has the menu's panel on top; a tap on a button of that menu is inside the panel's rect, so the button wasn't hovered in the frame of the press, and nothing was pressed. Not which pointer the press came from: the mouse alone lost the click the same way when it went from the title to the button and pressed within one frame, and the tap worked with the mouse on another button, or off the menu. A finger with nothing before it had none on top (`hot` 0), and then every widget under it was hovered and the first one called took the press: the one at the bottom, and a button under an area's panel.
  - **A frame begins by working it out again where the pointer is now** (`on_top`, in `tide_gui_begin`), from the places the last frame remembered: each has its widget's or area's id, and an area's says how many places came before its content's (`tide_gui_rect` in `tide/gui.h`; `remember_place`). It's the rule a frame applies as it draws (`hovered` setting `hot_next`, `close_area` taking it where it's unchanged since the area opened), over again, and the frame still applies it: what it found is `hot` until the next frame begins, which tests read.
  - **Past `TIDE_GUI_MAX_RECTS` places it's as it was,** a frame late (`rects_full`): a widget whose place isn't remembered can't be found on top of one whose place is, so working it out from the places alone would give its press to the one under it for good.
  - A widget that first appears where another was takes the pointer a frame later, as before: the last frame drew the other there.
  - Tests (`tests/test_gui.c`, all in the host's order): `gui_a_finger_presses_a_button_of_the_menu_the_mouse_rests_on` (a tap, a tap shorter than a frame, and the mouse's own jump), `gui_a_finger_presses_the_widget_on_top` (a button on a view's control, a button under an area's panel, the panel's own button, with taps a frame apart) and `gui_a_widget_past_those_remembered_is_on_top_a_frame_late`, which fails without the fallback. `rooms_a_finger_presses_play_with_the_mouse_on_the_title` (`packages/rooms/test/rooms_test.c`) is the card's case on the package's own page.
  - A script's `mouse` line was checked and isn't part of it: it moves the mouse and says no button (`apply` in `platform/src/script.c`), and a headless window's mouse is outside the window until a line puts it somewhere, which is why a script with no `mouse` line never showed this.
- A key or a gamepad's button is the GUI's by when its press began, as the pointer on the stats' drawer is by where (the owner, 2026-10-06, of the bug it was: "yeah sounds like a bug"): one that goes down while the keyboard and the gamepad are the GUI's (a widget has the focus, a field is typed into, a modal is up) stays the GUI's until it's let go, whatever became of the widget. Before, the keyboard was the game's again the frame after nothing had the focus, with the key that clicked still down: Space on a lobby's Play, which closes the lobby, fired the game's cannon too.
  - A frame notes each press as it sees the key go down (`keep_presses` in `engine/src/gui.c`, from the platform's devices against last frame's: `tide_gui.kept_keys`, `kept_pad`). A new press of a key is the GUI's or the game's afresh, and a key that was down before the GUI took the keyboard is never kept: it's the game's again as soon as the GUI lets go.
  - It's hidden from views until a frame has seen it up, that frame included (`hide_kept_from_views`), and from samples until one has (`hide_kept_from_sample`, in `tide_gui_hide`), apart, as a key's `pressed` and `up` stay in the platform's devices until a sample consumes them, which can be frames after it was let go. Where nothing samples and the host clears the devices itself, a frame that finds the key up with nothing left to read lets it go.
  - Both go by which keys are still down, so they run before the rest is hidden (`hide`).
  - Sticks and triggers aren't kept, nor what a view claimed (`GUI.ClaimKeyboard`): a claim that ends with a key down gives the key back at once.
  - `gui_a_key_that_clicked_a_widget_is_the_guis_until_its_let_go` and the two tests after it (`tests/test_gui.c`) check it in the host's order, with samples every frame, rarer than frames, and never. Siege's lobby (which is Towers' since), and the one Sumo's came from, waited a frame of their own for this, and don't any more.
- A field says when the player entered what they typed, through an `out` parameter (agreed 2026-10-06: "yeah im ok with that", of `GUILayout.TextField("Code", lobby.code, out var entered)`, with what it returns staying whether the value changed, `entered` true in the frame Enter ends the typing, and the number fields and both of `GUI` and `GUILayout` having it). A view couldn't tell before: Enter ends the typing and the next one starts it again, and the keyboard is the GUI's while a widget has the focus, so `devices.keyboard.enter.down` is never true there. The rest is picks (Provisional in `docs/spec.md`, GUI). What's built, and what code relies on:
  - **Two things in the owner's sketch aren't Tide,** and the docs show what is: an argument for a `mut` parameter is written as it is, with no `mut` (the parser says so now, where it said "expected an expression": `parse_args`), and a widget can't be on the right of `||`, so it's `if (GUILayout.Button("Join") || entered)`, the button first.
  - **Runtime** (`engine/src/gui.c`, `tide/gui.h`): `tide_gui_text_field_entered`, `tide_gui_int_field_entered`, `tide_gui_float_field_entered` and their `tide_gui_layout_` twins take a `bool *entered` last, which every call assigns, and the functions there always were call them. It's true when the field is typed into, has the focus and Enter went down this frame (`KEY_ENTER`, the numpad's too; for a number field `PAD_ACCEPT` as well, which ends its typing as it always did, and not a text field's), and false for anything else that ends the typing: Escape, the focus moving on, a click elsewhere, a Disabled block, a modal over it.
  - **What's typed in the frame Enter comes in is entered with it** (`type_text` and `type_into` run before the typing ends), in every field, with `entered` or not: it was dropped, which a script's `text` and `key enter` on one frame, or a slow frame, would have joined a room with.
  - **Opening and closing a float field keeps every bit** (fixed 2026-10-08): `start_typing` writes `FLT_DECIMAL_DIG` significant digits into the edit buffer for floats and color channels; the compact text outside editing still uses `%g`. Six digits in the buffer formerly changed values when Enter, Tab or a click elsewhere kept a number nobody typed. `NUMBER_FLOAT` parses with `strtof`, rounding once to the field's float before rejecting infinity or NaN, so decimal text that rounds to `FLT_MAX` remains valid even when its double interpretation is slightly larger. Color channels still parse as doubles and clamp to `[0,1]`. `gui_float_fields_keep_untouched_values`, `gui_float_fields_accept_full_precision_numbers` and `gui_vector_and_color_fields_keep_untouched_values` (`tests/test_gui.c`) cover both signs, full-precision decimals, both finite extremes, normal and subnormal minima, signed zero, Enter/Tab/click exits, and vector/color fields in either call order, on native and web builds.
  - **tidec:** a built-in signature has `out` parameters (`signature.out` in `compiler/src/builtins.c`, a bit each, with its bit in `mut` set, so generated code passes the address as for a `mut` argument and the call counts as one that writes: nothing in `codegen.c` changed). `add_gui` reads `out bool entered` in a widget's parameters, and the three fields are registered a second time, as `tide_gui_<field>_entered`, after every first version, so completion still leads with the one there always was.
  - **An `out` argument of one of the engine's functions goes through the code a function's does,** not a copy of it: where a version of the name has an `out` parameter (`builtin_takes_out`), the argument is begun as any (`begin_out_arg`, in `check_method`'s built-in branch), `resolve_builtin_call` picks the version by the arguments' count and lets an `out` argument go to the parameter in its place whatever that is (`fits`), and `check_gui_call` then finishes it and checks it against its parameter (`finish_out_arg`, `check_out_param`, with the parameter's own name from `builtin_param_name`). So the word missing, the word before another argument, a type that isn't `bool`, a read-only variable, a list's element and the match's state in a view are the errors, notes and quick fixes they are for a function. An argument with no `out` that isn't a `bool` variable gets "no version of ... takes", which lists both. `out` on a widget with no such version (`GUILayout.Float2Field(..., out var entered)`) says so, and which widgets have one, from the table (`refuse_entered_arg`, `builtin_out_versions`): the note `out` gets where nothing takes one, to declare the variable first, wouldn't help there.
  - A program that calls no such version generates the C it did, byte for byte: checked by running old and new tidec over every game's source list, with `--layout` and without.
  - **Editors:** signature help and hovers have each version from the same table. Completion offers `out var entered` where the argument goes (`out_argument_at` in `compiler/lsp/analysis.c` reads the engine's versions' signatures, `visit_builtin_out`), and a function of the engine's with several versions says so in its item's detail, ` (+1 version)`, with the others under its doc (`builtin_list_members`): that's every such function's, not only the fields'.
  - **A phone's keyboard:** its Enter is the GUI's Enter. On the web the page takes a key event that names Enter with no position, and a line break typed into its hidden field (`platform/web/tide.js`: `onKey`, the field's `input`), which `tide_platform_web_keys` checks with made-up events; on Android the system's keyboard sends the key itself to the input queue (`AKEYCODE_ENTER` in `platform/android/activity.c`). No phone was tried.
  - Tests: `gui_a_field_says_when_its_typing_is_entered` and the five after it (`tests/test_gui.c`), in the host's order, for the three fields; `compiler/tests/e2e/gui_entered` (each way to write the argument, both forms, by name, through a function that passes its own `out` parameter on, and a statement that reads the variable before and after the call); `compiler/tests/errors/gui_entered_*.tide` and `call_argument_mut.tide`; `lsp_gui_entered`. Duel's menu, Sand's panel and the docs' `rooms` example join with Enter.
  - **A number is kept whichever field the player goes to** (it was dropped when they clicked a field that a frame calls before the number's). The GUI has one buffer for what's typed (`tide_gui.edit`), which a field that starts its typing takes: by a click, or with the focus and something typed, as after Shift+Tab in a slow frame. Text is its field's as it's typed, so a text field never lost any. A number isn't until its field keeps it, and the field it was typed into has yet to run in that frame (having run, it would have ended its typing itself, without the focus), so before the buffer goes, a valid number in it is left for that field (`leave_typing` in `engine/src/gui.c`: `tide_gui.edit_left` and `edit_left_value`, read as the kind of number the typing started as, `edit_kind`). The field keeps it as it runs (`number_box`) and says it changed, with `entered` false. What code relies on:
    - The first one left in a frame stands: a field that took the buffer from it and is left in turn has run already, and was only typed into in that frame.
    - What no field took by the frame's end is dropped (`tide_gui_end`): a field that isn't called any more has nowhere to keep a number, and none is kept for a later frame.
    - Escape drops the number, as ever, and so does a field in a Disabled block, left for or not.
    - A modal that comes up doesn't end the typing where it takes the focus any more (`focusable`): the field under it ends its own as it runs, which keeps a number wherever the frame calls the modal. It was dropped when the modal was called first.
    - `gui_a_number_is_kept_when_the_player_clicks_another_field` and the eight tests after it (`tests/test_gui.c`) have fields at rects of their own, so a frame calls them in either order: an int and a float field left for a text field, two number fields, a number and a text field and back, a vector's and a color's boxes, Escape, Tab and Shift+Tab (with something typed in that frame too), a field that goes, one that's disabled, and a modal.
- A view's own widgets are controls (agreed: the GUI stays bare, and games bring their own controls). `GUI.Control(rect)` (`tide_gui_control`) is a widget the view draws itself: the GUI handles its input as a button's and draws nothing, so showing hover and focus is the view's.
  - It's a button's code without the drawing (`clicked` in `engine/src/gui.c`): its rect is one of the places a frame remembers, so a press on it is the GUI's from the sample it lands in (`on_gui`), it's in the focus's order with the other widgets, and a Disabled block or a modal over it stops it.
  - It gives a `tide_control` (`hovered`, `pressed`, `focused`, `clicked`), which generated C makes Tide's `GUIControl` of in a helper (`tide_gui_control_value`), as the two are different C types. `pressed` is the pointer holding it, wherever it goes meanwhile, as a `Devices` button's `pressed` is held.
  - While a control has the focus, the view that called it goes on reading the keyboard and the gamepad, less what moves the focus and clicks (`focus_view`, `hide_navigation`, `tide_gui_view`): the game and the other views read neither, as with any focus. So a menu's own shortcuts work with one of its controls focused.
  - Controls a loop makes come from one call, and are told apart as the GUI's own widgets in a loop are, by their turn (`tide_gui_id` counts the calls from a site in a frame): one left out gives its turn to the next.
  - The original API had no layout bridge and ordinary view drawing stayed under panels. The composition work above supersedes that restriction with `GUILayout.Reserve` and `GUI.Draw`; ordinary drawing outside the block stays beneath the GUI.
- The focus moves in the order widgets are called: down and right go on, up and left go back (`navigate`). A widget that steps its value with left and right keeps those (`focusable`'s `steps`: sliders and number fields), and the press that brought the focus to one doesn't step it too. The arrows, the d-pad and the left stick only start the focus while the game isn't reading the devices, or while a view says a menu is up, frame by frame (`GUI.Navigate()`, `tide_gui_navigate`), as a menu over a running match needs: a HUD's button never takes the d-pad.
- Container sizes use a bounded probing cache (fixed 2026-10-08). IDs with the same low bits previously overwrote each other every frame, so vertical groups never stretched their narrow widgets to their widest one and rows lost their fitted widths. `remembered` and `remember` resolve collisions; only a full cache evicts a container, choosing the oldest frame stamp. No GUI layout or memory limit changes. `gui_colliding_containers_keep_their_layout_sizes` checks independent widths across frames, and `gui_size_cache_reuses_old_containers_when_full` checks replacement and the root's retained width.
- Slider normalization and interpolation are double-width internally (fixed 2026-10-08): finite float endpoints can span more than a float holds, and nearby large ints can be the same float. Pointer coordinates and the drawing stay floats. An int slider applies keyboard and gamepad steps directly to its clamped integer in `int64_t`, exactly one toward the appropriate end, then clamps again; a reversed range reverses the step. Right still wins over Left, and a key's step over a held pointer. Idle widgets leave values unchanged, including values outside the range; a degenerate range clamps to its one value on interaction. A NaN pointer fraction is ignored. `gui_int_sliders_step_by_one_across_the_int_range`, `gui_int_sliders_place_large_values_on_the_track` and `gui_int_slider_steps_keep_their_input_precedence` (`tests/test_gui.c`) cover narrow ranges near both int limits, the full range, reversed and degenerate ranges, out-of-range values, keyboard/gamepad steps, pointer positions and precedence. `gui_float_sliders_keep_finite_ranges_finite` and `gui_float_sliders_step_with_extreme_finite_bounds` cover finite extremes, both range directions, endpoints, quarters, midpoint, and keyboard steps, natively and on the web.
- The GUI's own widgets have one look, and a simple theme for it (agreed: no styles for single widgets, no text sizes, no fonts; text sizes and, 2026-11-03, a font were added since). `tide_gui_theme`, Tide's `GUITheme`, is the colors the widgets use and their corners' radius, and nothing else.
  - Its defaults are the look the widgets always had, in two places: `tide_gui_theme_default` in `gui.c`, and the built-in struct's fields in `add_builtins` (`compiler/src/check.c`). A change to one goes to the other, and `gui_set_themes_hold_for_the_views_after` (`compiler/tests/e2e/gui_test.c`) checks they agree.
  - It follows the rule for a frame's settings: the plain name wraps a block and puts back what it found (`GUI.Theme(theme) { }`, `tide_gui_begin_theme`: a block that lays out nothing, like a Disabled one, `open_scope`), the `Set` name stays for the views that follow until it's set again or the frame ends (`GUI.SetTheme`), and every frame starts from the defaults (`tide_gui_begin`). Each form's misuse names the other (`check_gui_call` and `check_stmt` in `compiler/src/check.c`).
  - With a radius of 0 a part is the plain rect it always was (`paint`), so a game with no theme draws the commands it did. With one it's `Draw`'s round rect, and an area's panel, a shape then, is sized when its area closes like the plain one (`panel`, `close_area`).
  - The stats' drawer and the profiler's panel draw into lists of their own, never through the GUI, so they keep their look (`profiler_keeps_its_look_whatever_the_guis_theme` in `tests/test_profile.c`).
- A view with widgets that read the devices themselves, like a C library's, claims what they use, with the effect the GUI's own use has: `GUI.ClaimPointer()` and `GUI.ClaimKeyboard()` (`tide_gui_claim_pointer`, `tide_gui_claim_keyboard`). A claim lasts a frame and is made again each frame: it stands from the end of its frame to the end of the next, hiding the device from the samples taken meanwhile (`tide_gui_hide`) and from the other views, while the view that claimed it goes on reading it. So generated code says which view runs (`tide_gui_view`, before each), and `tide_gui.devices` is that view's. `GUI.ClaimPointer(rect)` (`tide_gui_claim_pointer_at`) says where a view's widget is each frame, and the pointer on it is the view's by where it is now, as on the GUI's own widgets: a claim with no rect can only hide a frame late, which a finger's first touch gets past. The GUI's own use comes first: no view reads what the GUI is using. `GUI.ShowKeyboard()` is apart from the keyboard's claim, as a widget's shortcuts don't want a phone's keyboard up. What's typed (`devices.keyboard.text`, `tide_keyboard.text`) is a frame's: views read it, and it's never in a sample or the input.
