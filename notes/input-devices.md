# Input devices and pixels in the platform layer

## Touchscreens on Linux (2026-11-05)

For the Steam Deck, at the owner's ask. `platform/src/touch_x11.c` (`touch_x11.h`, beside `touch_win32.c`) takes the GLFW window's touches through XInput 2.2 on a connection of its own (`XOpenDisplay`), since GLFW's connection drops every XInput event but raw motion and has no hook for them. `XISelectEvents` for `XI_TouchBegin`/`Update`/`End` on GLFW's window (`glfwGetX11Window`, declared by hand as `glfwGetWin32Window` is), for `XIAllMasterDevices`. A client that selects a window's touches takes them: the X server makes no pointer of them for that window, so a finger is the touchscreen's alone, as on Windows. Another client that already took them (`BadAccess`), or no XInput 2.2, leaves the window with none. Errors on our connection are caught by a handler set around the selection and its `XSync` alone; others' go to the handler that was there (GLFW's, or Xlib's). `touchscreen` is any device with an `XIDirectTouch` touch class (a touchpad's is dependent, and isn't one).

libX11 and libXi are `dlopen`ed (`libX11.so.6`, `libXi.so.6`) as GLFW loads them, so programs link nothing new; the headers are the ones GLFW's X11 build needs already (`libxi-dev` in CI). Events are drained at each `tide_window_take_touch`, into a queue of 256 like Windows'. A touch's place is its `event_x`/`event_y` over GLFW's window size (X11's pixels), then times the window's logical size, as Windows' fraction is. The touch's `detail` is its id. Detached before the window is destroyed. Wayland itself isn't built (GLFW's Wayland is off): XWayland passes touches through as these events.

**Not verified:** there's no Linux machine with a touchscreen here, CI has none, and nothing can make touches there (XTest has none). It compiles in CI's Linux builds and runs on every Linux window (attach, the device query, the empty drain). **On a Steam Deck**, gamescope may turn the screen's touches into a mouse itself (Steam's per-game touch setting) before XWayland sees them; the game would then see a mouse, as before. That's for the first run on a Deck to find.


## Hidden desktop windows cannot lock the cursor (2026-10-29)

The owner reported intermittent mouse confinement, possibly from an unseen
browser, while checking Bannerlord duel's gaps. Its web checker does leave a
foreground test tab open; that is a separate tool issue. The original incident
was not reproduced or attributed to a process.

Desktop cursor locking previously trusted GLFW_FOCUSED alone. It now also
requires GLFW_VISIBLE, a non-iconified window and no TIDE_HIDDEN quiet run.
Hidden window creation explicitly disables GLFW's focus hint. The guard is
checked on every lock request and mouse poll, so an existing lock is released
when those conditions cease to hold. Escape and normal visible-window focus
behavior keep their existing rules. No language, host ABI or simulation changes.

The pure cursor regression covers a hidden window reporting focus, attempts to
reacquire with a click/key, and Escape across visibility changes. The real hidden
window test also checks GLFW's actual cursor mode remains normal. Validation:
Windows debug build and all four focused CTests (cursor, cursor_rules, hidden,
hidden_runs) pass; the cursor fixture also passes on OpenGL. This is a desktop
patch, with no changed web code. Other desktop operating systems remain CI
coverage; no test deliberately steals the owner's mouse or focus.

## GUI editing and browser IME commits (2026-10-25)

The hidden browser typing field preserves active composition instead of clearing
its value on every intermediate input. Preedit stays out of the committed text
queue. compositionend commits once; a duplicate final input is suppressed, and
isComposing/keyCode 229 keys do not submit the GUI. deleteContentForward maps
to Delete. Synthetic web_keys cases cover preedit, candidate Enter, duplicate
commit and forward deletion. No real phone/IME session was exercised. Device
layouts and match input sampling are unchanged. GUI-local caret/editing-key
repeat and the standard host's optional clipboard callback are in gui.md.

## Input borrowing through helpers (2026-10-18)

Ordinary synchronous functions/methods now take the caller's input parameter
explicitly, forwarding const current/previous pointers. Owner/server selection,
button edges (including nested bools), prediction suppression and engine-stamped
ViewTime stay with the source. Sampling, device pruning and wire packing are
unchanged; custom input fields are already all serialized. No platform/runtime
API or input layout changes. Borrowed inputs cannot be stored or kept by tasks;
ordinary field values can. Contracts, regressions and validation are recorded
in language.md, Borrowed input parameters.

Build notes, moved here from `AGENTS.md` as they were: what's built, what code relies on, the tests and the measurements. `AGENTS.md` has the rules every session needs and the index of these files. The headings below are that file's sections as they were, and "see <Section>" names one of them: the index says which files each is in. What a note calls "below" or "above" may be in another of these files now: search `notes/` for its name.

## Layout

### Runtime written by Claude for now

- `platform/` (the platform layer), `demo/`, `bench/`, `relay/` and `packages/` are Claude's too, on the same terms.
  - The platform layer reads keys by physical position everywhere. On the web, the page reads the DOM's `code`, never the typed character, which follows the keyboard layout. `platform/tests/web_keys.c` guards this with AZERTY-style events. Hosts and views should read input from `Devices` too, never the window's own (GLFW's key functions).
  - The characters typed, which do follow the layout, are a separate channel (`tide_devices.keyboard.text`, since the last poll) that the GUI and views read (`devices.keyboard.text`), and samples never. A poll takes up to `TIDE_TEXT_MAX` (32) of them, and the platform keeps the rest for the next polls, so a long paste comes over a few frames.
  - A key or mouse button pressed and released between two frames reads as held for one, on every platform, so taps aren't lost when frames are slow: each window keeps what's held and what was pressed since it was last asked (not GLFW's sticky keys, which also hold every key a frame past its release). A finger that touches and lifts between two polls does too (`engine/src/devices.c`).
  - A finger is the touchscreen's, never the mouse's, as in Unity's Input System. Platforms report fingers as events (`tide_touch_event`), and the engine keeps their slots and ids. On the web, the page reads the canvas's pointer events and cancels its touch events' defaults, so the browser makes no mouse of them (`platform/tests/web_touch.c`); a game in a page that scrolls leaves that page a finger's swipes until a tap (`embedded`, see Web builds). On Windows, the window's `WM_POINTER` messages for touch are handled before GLFW's (`platform/src/touch_win32.c`), so the system makes no mouse of them either. GLFW has no touch: on Linux they're X11's touch events (`platform/src/touch_x11.c`, Touchscreens on Linux above), and a Mac has none.
  - A finger keeps its slot while it touches, and once it lifted, until a sample cleared it (`tide_devices_consume`), so the next sample reads a tap that came and went between two. No finger is left out for that: one that touches with no slot free takes the slot of the finger that lifted longest ago (`free_slot` in `engine/src/devices.c`, by `tide_touch.rested`, the polls since it lifted, so a finger that lifted in the same poll is the last to go), whose lift the next sample then doesn't see. That's every touch past the tenth in a host that never consumes: a touchscreen stopped answering after ten taps in a game with no input and outside a match, before the standard host cleared the devices there itself. A finger is only left out while ten still touch. `devices_fingers_keep_coming_where_nothing_samples` and its neighbors in `tests/test_devices.c` check the slots, `gui_buttons_answer_every_tap_where_nothing_samples` in `tests/test_gui.c` the GUI's buttons, and `platform/tests/web_touch.c` ends with 25 taps that nothing samples.
  - Since 2026-11-29 the GUI's buttons and controls answer every finger, and a finger keeps to what it landed on until it lifts (`notes/gui.md`, Every finger); `tide_pointer.touch` is `devices.pointer.touch` in Tide.
  - The pointer (`tide_pointer_poll`) follows the mouse or the primary touch, whichever was used last, as Unity's `Pointer.current`, and the GUI follows the pointer. A host that fills the devices itself calls it, or the GUI sees no mouse. On a machine with both, the pointer goes from where the mouse rests to where a finger lands with nothing between, and presses in the frame it arrives: the GUI finds the widget under it by where it is now (`on_top`, see `notes/gui.md`).
  - A finger that lifted leaves the pointer where it lifted: the primary touch is empty once a sample saw the lift, which is no place, so the pointer keeps its own until another finger touches or the mouse is used (`devices_pointer_stays_where_a_finger_lifted`). It read (0, 0) from then on, and a view that followed `devices.pointer.position` jumped to the screen's corner.
  - A view reads a finger's `press.up` in the frame it lifts, with its id and where it was, whether a sample emptied its slot before the frame's GUI began (a tick every frame) or none did (`frame_touch` in `engine/src/gui.c`; `gui_views_see_a_finger_lift_whenever_the_game_samples`). With a sample between, the lift was never true for a view: at 60 ticks a second, never at all.
  - The cursor's lock (`Cursor.Lock()`, `Cursor.locked`) is asked for frame by frame and read back, never assumed (agreed). The GUI collects the frame's ask (`tide_gui_lock_cursor`, as `GUI.ShowKeyboard`'s), a host passes it on every frame (`tide_platform_cursor_lock(tide_gui_cursor_lock(gui))`), and the next poll says whether the window holds the cursor: `tide_devices.mouse.locked`, platform state like `poll_delta`, which `Cursor.locked` reads (the match never: `tide_keep_devices` leaves it zero). There's no unlock: a frame that doesn't ask lets the cursor go. While it's locked, the window says the position it had when it was locked, and what the mouse itself moved (`tide_window_mouse.moved_x`, `moved_y`), which is the delta; a mouse whose cursor is locked is on no widget (`cursor_hidden` in `engine/src/gui.c`), so nothing hovers, a click is the game's, and a button still held as the cursor comes back presses nothing. A finger isn't the mouse, and still presses what it touches. What each system does is its own, and none of it is worked around with a timer:
    - The web (`platform/web/tide.js`): a browser only gives the lock when it's asked from a click or a key press, so the page asks at the next one on the canvas while the game wants it, and at once when the game starts wanting it if one still counts (`navigator.userActivation`), as after a Resume button's click. The browser takes the lock back when the player presses Escape, which the page can't prevent and may never see the key of (so Escape never asks, nor a held key's repeats), and when the page loses the focus or is hidden, and for a moment after Escape it refuses. The page says what the browser says (`pointerlockchange`, `pointerlockerror`) and never asks again on its own: a lock refused or taken back waits for the next click or key press. It asks for the mouse's own movement (`unadjustedMovement`), and for the usual kind where the system has none. Locked, movement is the events' `movementX` and `movementY`, as positions stop changing. A hot reload keeps the canvas and the page's state, so the new build reads it. `tide_platform_web_cursor` stands in for the browser, which gives a script's events no lock, and checks all of this.
    - Desktop (`platform/desktop/glfw.c`): GLFW's disabled cursor, with raw motion where the system supports it. Only a visible, non-minimized window with the focus holds the cursor; quiet runs never do: Alt+Tab lets it go (`Cursor.locked` is false meanwhile), and coming back takes it again while the game still asks (`follow_lock`, at every poll and every ask). Escape gives the cursor back to the player, as a browser does (agreed), though the game still asks and still gets the key: the player's next click on the window, or press of another key (not one still held, repeating), takes it again, and Escape never does. A game that stops asking starts over, so one whose Escape is its pause menu holds the cursor at once when it asks again (Resume, or Escape once more): a browser's wait for a click isn't copied. When the window holds the cursor is `platform/desktop/cursor.h`, apart from GLFW, so `tide_platform_cursor_rules` checks it with no window. A test's window is hidden and never has the focus, so `tide_platform_cursor` (label `gpu`) only checks that side; nothing checks GLFW's part of a held lock without taking the screen and the mouse.
    - Android never locks it, yet: NativeActivity has no view to capture the pointer with.
  - A game's C can register a keyboard of its own (`tide/screen_keyboard.h`), which the standard host tells when typing starts and stops: Steam's on a Steam Deck (`notes/lobby-steam-package.md`, `notes/standard-host.md`).
  - Phones show their keyboard while the player types into the GUI, or into what a view said shows it, `GUI.ShowKeyboard()` (`tide_platform_typing(tide_gui_typing(gui))`, once a frame). On the web, the page focuses a hidden field of its own, whose input comes as characters typed and its deletions as Backspace, as phones' keyboards say no key positions (`platform/tests/web_keys.c`). On Android, NativeActivity's view can't take the focus, so the window's view takes it, on Android's main thread, which the program reaches through a pipe on that thread's looper; the keyboard's keys still come to the input queue, and Java's `KeyEvent` says the character each types.
  - Pixels (the window's size, the mouse, what's drawn) are the display's logical pixels, as a browser's CSS pixels are, and rendering is at the display's full resolution: on desktop the window's framebuffer, as many times its logical size as GLFW says its contents are scaled (`GLFW_SCALE_TO_MONITOR`), and on the web a canvas `devicePixelRatio` times its CSS size. Render targets are the same: sized in logical pixels, with the display's pixels in each unless they say otherwise (see Rendering and platform).
  - `tide_platform_run` never returns (on the web, the browser drives the frames), so hosts do all their work in the frame function.

## Presented confirmed input timestamp (2026-10-11)

Positive settings.maxRewind adds engine-owned ViewTime viewTime to the input. Sample remains readonly with respect to match state and cannot write that field or its members; the session stamps it after sampling from the last marked-presented confirmed interval. Server validation invalidates malformed/future/pre-join/stale claims while preserving ordinary input. Device sampling/delta behavior is unchanged. `view_time` uses a malicious wire writer to cover the trust boundary and verifies Sample cannot replace the stamp.
