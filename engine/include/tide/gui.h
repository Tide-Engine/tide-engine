#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "tide/color.h"
#include "tide/devices.h"
#include "tide/draw.h"
#include "tide/math.h"
#include "tide/profile.h"

typedef struct tide_textref tide_textref;

// Immediate-mode GUI, as Tide's GUI and GUILayout see it: widgets are
// function calls made every frame from views, which draw themselves and say
// what the player did with them. Nothing is kept between frames but which
// widget is hovered, pressed, focused or being typed into.
//
// Generated code calls the tide_gui_* functions below.
//
// Positions and sizes are in the window's pixels, from the top left with y
// down, as in Unity's GUI. Widgets keep their size when the window changes
// size, as a web page's do, until there isn't room for them: then laid out
// widgets shrink, as far as each can, to fit the width they have.
//
// A frame of a host:
//
//     tide_draw_reset(&draw);
//     tide_draw_screen_size(&draw, tide_platform_screen_size()); // What meshes' levels of detail are picked by
//     tide_gui_begin(&gui, &devices, tide_platform_screen_size(), tide_platform_measure_text);
//     tide_frame(match, previous, alpha, verified, NULL, 1.0f, &local, &draw, &gui);
//     tide_gui_end(&gui, &draw); // The GUI's commands go last, over the world
//     tide_platform_draw(&draw);
//
// and before sampling input, it hides what the GUI is using from the game:
//
//     tide_devices sampled = devices;
//     tide_gui_hide(&gui, &sampled);
//     const tide_input input = tide_input_sample(&sampled, &local);
//
// Views read the devices once per frame (`Devices` in Tide), through the
// GUI: tide_gui_begin works out what changed since last frame, and hides what
// the GUI is using from them too.
//
// A view's own widgets are controls (GUI.Control): the view draws one however
// it likes, and the GUI says what the player does with it, as it would for a
// button of its own. The GUI draws nothing for it. GUILayout.Reserve supplies
// a custom layout rect; GUI.Draw records its visuals among the GUI's widgets.
// GUI.Key scopes repeated controls by application identity instead of loop order.
//
// A view with widgets that read the devices themselves, like a library's,
// claims what they use (GUI.ClaimPointer, GUI.ClaimKeyboard), each frame it
// uses it: from the end of that frame to the end of the next, it's hidden from
// the game and from the other views as what the GUI uses is, and the view that
// claimed it goes on reading it. A view that says where its widget is
// (GUI.ClaimPointer(rect)) has the pointer wherever it's on it, from the frame
// it comes there. The GUI's own use comes first: a view never reads what the
// GUI is using, whatever it claimed.
//
// A modal (GUILayout.Modal) takes the whole screen while it's up: the widgets
// outside it stop working, the focus goes to its first widget, the game and
// the views get nothing from the devices, and back (Escape, or the east
// button) closes it.
//
// A view that wants the mouse for itself, like a camera that looks around,
// asks for the cursor's lock (Cursor.Lock) each frame it does. The host passes
// the frame's ask on to the platform (tide_gui_cursor_lock), and the devices
// say whether the window holds the cursor (tide_mouse.locked, Cursor.locked),
// which the system decides. While it does, the cursor is hidden and points at
// nothing: the mouse hovers and presses no widget, and all of it is the
// game's. A finger still presses what it touches.
//
// Widgets in a Disabled block (GUI.Disabled) are drawn faded and don't work,
// as with Unity's GUI.enabled: a menu stays up, grayed out, while it waits.
//
// Widgets have IDs, which generated code derives from where they're called
// (see tide_gui_id). Keyboard and gamepad navigation are built in: Tab, the
// arrows or the d-pad move by screen position; Tab moves in declaration
// order. Enter, Space or the south button press, Escape or the east button
// let go. Left and right step a slider's or a number field's value, and move
// the focus from the other widgets.
//
// The GUI's own widgets look as its theme says (tide_gui_theme: their colors
// and their corners), which every frame starts as the default
// (GUI.SetTheme, GUI.Theme).

#ifndef TIDE_GUI_MAX_DEPTH
#define TIDE_GUI_MAX_DEPTH 32 // Containers and Disabled blocks open at once
#endif
#ifndef TIDE_GUI_MAX_NAV
#define TIDE_GUI_MAX_NAV 512 // Widgets the focus can move between, per frame
#endif
#ifndef TIDE_GUI_MAX_IDS
#define TIDE_GUI_MAX_IDS 2048 // Distinct call sites per frame; a power of two
#endif
#ifndef TIDE_GUI_MAX_SIZES
#define TIDE_GUI_MAX_SIZES 256 // Containers whose size is remembered; a power of two
#endif
#ifndef TIDE_GUI_MAX_RECTS
#define TIDE_GUI_MAX_RECTS 1024 // Widgets and areas whose place a frame remembers: the pointer there is the GUI's
#endif
#ifndef TIDE_GUI_MAX_CLAIMS
#define TIDE_GUI_MAX_CLAIMS 16 // Views that claim devices in one frame and go on reading them
#endif
#ifndef TIDE_GUI_MAX_CLAIM_RECTS
#define TIDE_GUI_MAX_CLAIM_RECTS 256 // Places views claim the pointer at, per frame
#endif
#ifndef TIDE_GUI_MAX_MOTIONS
#define TIDE_GUI_MAX_MOTIONS 1024 // Animated values kept between frames (GUI.Animate, widgets' fades); a power of two
#endif

// How the GUI's own widgets look: their colors, and how round their corners
// are. Tide's GUITheme has the same fields. Every frame starts with the
// default (tide_gui_theme_default), and a theme is that with what it changes.
// The stats overlay and the debug views aren't the GUI's widgets: they keep
// their own look.
typedef struct tide_gui_theme {
    tide_color text;      // Text, and a slider's thumb
    tide_color panel;     // An area's background
    tide_color control;   // A button, a toggle's box, a slider's rail and a color's frame
    tide_color hot;       // ...with the pointer on it
    tide_color pressed;   // ...held down
    tide_color field;     // A field to type into
    tide_color field_hot; // ...with the pointer on it
    tide_color accent;    // The focus's outline, a toggle's check and a slider's filled part
    float radius;         // Their corners', in pixels: 0 for square ones. No rounder than half a part's smaller side
    tide_color border;    // An outline inside each part's edge...
    float border_width;   // ...this wide, in pixels: 0 for none
    float shading;        // How much darker a part's bottom is than its top, from 0 (flat) to 1 (black)
    tide_color shadow;    // A shadow under an area's panel...
    float shadow_size;    // ...fading out over this many pixels: 0 for none
    float transition;     // Seconds a widget takes to change color between its states: 0 changes at once
    float text_size;      // Text's size, in pixels; a widget's height follows it
    float padding;        // Inside an area, around its content, and inside a button, from its sides
    float spacing;        // Between widgets
    const tide_font *font; // Its text's (tide/draw.h): TIDE_FONT_REGULAR, the default, or any other
} tide_gui_theme;

// What the player is doing with a control (GUI.Control). Tide's GUIControl
// has the same fields.
typedef struct tide_control {
    bool hovered; // The pointer is on it, with nothing of the GUI's over it
    bool pressed; // The pointer holds it: from a press on it until it lets go, wherever it goes meanwhile
    bool focused; // The keyboard and the gamepad are on it
    bool clicked; // A press on it let go on it, or Enter, Space or the south button went down with the focus on it
    bool down;    // This frame's pointer press belongs to this control
    bool up;      // Its pointer was released this frame, on or off the rect
    bool cancelled; // Its held gesture ended: disabled, under a modal, or taken by touch scrolling
    tide_float2 position; // Pointer position in GUI pixels, including while held outside the rect
    // Each of hovered, pressed and focused as an amount from 0 to 1 that eases
    // toward it over the theme's transition: what a control fades its look by
    float hover;
    float press;
    float focus;
} tide_control;

// A value the GUI animates (GUI.Animate, and widgets' fades): up to four
// floats, eased toward their target, kept while something asks for them
// every frame.
typedef struct tide_gui_motion {
    uint32_t id;
    uint32_t frame; // The frame it was last asked for; 0 for a slot never used
    float value[4];
} tide_gui_motion;

// Where the GUI's widgets go and how the pointer reaches them: the window, or
// a render target (GUI.Target) shown on the screen at a rect.
typedef struct tide_gui_space {
    tide_render_target dest; // Zeroed for the window
    bool mapped;             // The pointer reaches it: the screen's pointer at `origin`, `scale` times smaller
    tide_float2 origin;
    tide_float2 scale;       // Screen pixels per target pixel
    tide_float2 mouse;       // The screen's pointer, while the GUI's is the target's
    float width, height;     // The screen's, while the GUI's are the target's
} tide_gui_space;

typedef struct tide_gui_group {
    uint32_t id;
    uint32_t kind;            // Vertical, horizontal or area
    tide_float2 origin;       // Where its content starts
    tide_float2 cursor;       // Where the next widget goes
    tide_float2 size;         // Its content's size so far
    float natural;            // Its content's width with room: its widest widget, or a row's widgets and spacing
    float least;              // ...and squeezed as far as it goes
    float room;               // The width its content has
    float squeeze;            // A row: how far its widgets shrink from natural to least (0 to 1), from last frame
    float stretch;            // In a vertical group: the width widgets stretch to, from last frame
    tide_float2 guess;        // An anchored area: its top left, from last frame's size
    int32_t anchor;           // An area: its tide_anchor, or -1 when it's at a rect
    uint32_t panel;           // An area: its background's command, a smooth shape's, or UINT32_MAX
    uint32_t panel_plain;     // ...or 1 + its plain shape in the list's (tide_draw_list.plains), or 0
    uint32_t commands_from;   // ...and where the list's commands and plain shapes were as it began: what's
    uint32_t plains_from;     // moved with it once it's placed
    tide_rect rect;           // An area at a rect: the rect
    uint32_t hot_before;      // An area: what was under the mouse before its content
    uint32_t rects_before;    // An area: how many places were remembered before its content
    uint32_t in_modal_before; // The modal it's in, back when it closes
    float radius;             // An area: its background's corners, as the theme had them when it opened
    bool disabled;            // Its widgets are grayed out and don't work: it's in a Disabled block
    bool scope;               // A Disabled or Theme block: the container around it, carried on, and handed back when it closes
    bool themed;              // A Theme block...
    tide_gui_theme before;    // ...and the theme it found, which is back when it closes
    uint32_t key_before;
    bool keyed;
    bool drawing;
    uint32_t clips_from;
    uint32_t nav_from;
    float spacing;            // Between its widgets: the theme's as it took its last one
    uint32_t shadow;          // An area: its shadow's command, a smooth shape's, or UINT32_MAX
    float border;             // An area: its background's border, as the theme had it when it opened
    uint32_t own_clip;        // An anchored area that's changing size: 1 + its clip in the list, or 0
    uint32_t clip_mark;       // ...and what puts the clip around it back
    uint32_t home;            // An area or a scroll: the GUI list's destination it opened in (tide_draw_list.target)
    bool targeted;            // A Target block: what it found, back when it closes...
    tide_gui_space space_before;
} tide_gui_group;

typedef struct tide_gui_scroll_state {
    tide_float2 *offset; // Borrowed only until the synchronous block closes
    tide_float2 before;
    tide_rect viewport, clip_before;
    uint32_t clip, clip_before_id, parent, mark;
} tide_gui_scroll_state;

typedef struct tide_gui_edit_state {
    char text[256];
    uint32_t length, caret, anchor;
} tide_gui_edit_state;

typedef struct tide_gui_draw_state {
    tide_draw_place before;
    uint32_t mark;
} tide_gui_draw_state;

// A container's size last frame, which lays out the next.
typedef struct tide_gui_size {
    uint32_t id;
    uint32_t frame;
    tide_float2 size;
    float natural;
    float least;
} tide_gui_size;

// How many widgets came from one call site this frame, which tells apart the
// ones a loop makes.
typedef struct tide_gui_seen {
    uint32_t key;
    uint32_t frame;
    uint32_t count;
} tide_gui_seen;

// What a view claims (GUI.ClaimPointer, GUI.ClaimKeyboard).
#define TIDE_GUI_POINTER 1u  // The mouse's buttons and scroll, the pointer's press and its finger
#define TIDE_GUI_KEYBOARD 2u // The keys and what's typed

// What one view claimed in a frame.
typedef struct tide_gui_claim {
    uint32_t view;
    uint32_t what;
} tide_gui_claim;

// Where a view claimed the pointer (GUI.ClaimPointer(rect)): a widget of its own.
typedef struct tide_gui_claim_rect {
    tide_rect rect;
    uint32_t view;
} tide_gui_claim_rect;

// A finger that isn't the pointer (tide_pointer_poll follows one, the primary
// touch): it presses buttons and controls as the pointer does, so two thumbs
// each have a button, and a menu's button answers while a thumb rests on the
// game. A finger does what it landed on until it lifts.
typedef struct tide_gui_finger {
    int32_t touch;    // The touch's id (tide_touch.id), 0 for none
    uint32_t hot;     // The widget on top where it landed, as the last frame drew them
    uint32_t active;  // The widget it's pressing
    tide_float2 at;   // Where it is, in the GUI's pixels
    bool held;        // It touches
    bool pressed;     // ...since this frame
    bool released;    // It lifted this frame
    bool ours;        // It landed on the GUI: the game and the views read nothing of it
    bool seen;        // The widget it presses was drawn this frame
    bool stands_in;   // It's the GUI's pointer this frame, as the pointer's finger is the game's
    uint8_t tide_pad[2];
} tide_gui_finger;

// Where a frame drew a widget or an area, and which one.
typedef struct tide_gui_rect {
    tide_rect rect;
    uint32_t id;
    // An area: how many places the frame had before its content's, which come
    // before its own. A widget: UINT32_MAX.
    uint32_t content;
    uint32_t clip; // This frame's GUI scroll clip; resolved before retaining the rect
    uint32_t scroll; // Innermost scroll container for wheel routing
    uint32_t round;  // A round control's: the pointer is on it inside the oval `oval` (its whole rect) too
    tide_rect oval;
} tide_gui_rect;

// What kind of widget a remembered place is, for a tool that lists them
// (tide_gui_controls). 0 is a place nothing described: an area, or a widget
// of a kind without a name here.
typedef enum tide_gui_kind {
    TIDE_GUI_KIND_NONE,
    TIDE_GUI_KIND_BUTTON,
    TIDE_GUI_KIND_CONTROL, // GUI.Control: a widget its view draws itself
    TIDE_GUI_KIND_TOGGLE,
    TIDE_GUI_KIND_SLIDER,
    TIDE_GUI_KIND_NUMBER, // An int or float field, or one box of a vector's or a color's
    TIDE_GUI_KIND_TEXT,
} tide_gui_kind;

#define TIDE_GUI_LABELS 65536 // Bytes of a frame's labels a listing keeps: past them, labels are empty

// A place's description, beside tide_gui.rects: what it is and its label.
typedef struct tide_gui_described {
    uint8_t kind; // tide_gui_kind
    bool disabled;
    uint16_t label_length;
    uint32_t label; // Where its label starts in the listing's labels
} tide_gui_described;

// What a frame's widgets were, kept by a GUI whose host gives it one
// (tide_gui.listing): an agent's interactive run lists them, so it can click
// one by its number or label rather than by guessing pixels from a picture.
// Nothing describes a widget without one.
typedef struct tide_gui_listing {
    tide_gui_described places[TIDE_GUI_MAX_RECTS], places_next[TIDE_GUI_MAX_RECTS];
    char labels[TIDE_GUI_LABELS], labels_next[TIDE_GUI_LABELS];
    uint32_t label_size, label_size_next;
} tide_gui_listing;

// One of a frame's widgets, as tide_gui_controls gives it.
typedef struct tide_gui_listed {
    tide_rect rect;  // Where it is on the screen, in logical pixels, less what a scroll's clip hides
    tide_float2 at;  // A point on it where it's on top: a click there is its; its rect's center when covered
    tide_gui_kind kind;
    const char *label; // The listing's copy, label_length bytes, not terminated
    uint32_t label_length;
    uint32_t id;
    bool disabled; // In a Disabled block: it takes no clicks
    bool covered;  // Another widget or an area is over every part of it
    bool focused;
} tide_gui_listed;

// A key or a gamepad's button that went down while the keyboard and the
// gamepad were the GUI's: it's the GUI's until it's let go, whatever became of
// the widget meanwhile. From views until a frame has seen it up, and from the
// game's samples until one has.
typedef struct tide_gui_kept {
    bool views, samples;
} tide_gui_kept;

#define TIDE_GUI_KEPT(name) tide_gui_kept name;

typedef struct tide_gui {
    const struct tide_jobs *jobs; // Optional host pool for local calculations
    const struct tide_worker_limits *worker_limits; // Optional local-worker admission limits
    // The screen this frame (Screen in Tide).
    float width;
    float height;
    // This frame's length in seconds, which animations move by (Frame.dt in
    // Tide: generated tide_frame sets it). 0, as a zeroed tide_gui has it,
    // puts every animated value at its target at once.
    float seconds;
    // The part of the screen nothing of the system's covers (a camera's notch,
    // rounded corners, a phone's bars drawn over the game), in the screen's
    // pixels from the top left: the host's, set before tide_gui_begin
    // (tide_platform_safe_area). Zero, as a zeroed tide_gui has it, is the
    // whole screen. Anchored areas and modals are placed inside it, and
    // Screen.safeArea is it (tide_gui_safe_area).
    tide_rect safe_area;
    tide_rect safe; // ...as this frame has it: inside the screen, never empty
    bool shaping_round; // The widget being placed is a round control (tide_gui_control_shape)

    // Input this frame
    tide_measure_fn measure;
    void (*copy)(const char *text); // Optional host clipboard, for selection copy/cut
    tide_float2 mouse;
    bool mouse_held, mouse_pressed, mouse_released;
    bool mouse_was_held;
    bool press_was_held;   // The pointer's press last frame, whether the GUI saw it or the cursor was locked
    uint32_t keys;         // Navigation keys held (see gui.c)
    uint32_t keys_pressed; // ...that went down this frame
    tide_typed text;
    bool game_input; // tide_gui_hide or tide_gui_game_steers ran since the last frame: the game reads the devices
    bool nav_arrows; // The arrows and d-pad can move the focus this frame
    bool back;       // Escape or the east button went down, and didn't stop typing
    // As the view that's running reads them: what changed since last frame,
    // less what the GUI uses and what the other views claimed
    tide_devices devices;
    tide_devices unclaimed; // ...less what the GUI uses alone
    tide_devices last;      // The devices last frame, as the platform had them

    // What views claimed, kept from the end of a frame to the end of the next
    uint32_t view;                                   // The view that's running, from 1; 0 for none
    uint32_t taken, taken_next;                      // What any view claimed last frame, and so far this frame
    tide_gui_claim claims[TIDE_GUI_MAX_CLAIMS];      // Who claimed what last frame
    tide_gui_claim claims_next[TIDE_GUI_MAX_CLAIMS]; // ...and so far this frame
    uint32_t claim_count, claim_count_next;
    // Where views' own widgets were last frame, and this frame so far: the
    // pointer there is the view's from the frame it comes, as on the GUI's own
    tide_gui_claim_rect claim_rects[TIDE_GUI_MAX_CLAIM_RECTS];
    tide_gui_claim_rect claim_rects_next[TIDE_GUI_MAX_CLAIM_RECTS];
    uint32_t claim_rect_count, claim_rect_count_next;
    bool keyboard_shown, keyboard_shown_next; // A view asked for the phone's keyboard (GUI.ShowKeyboard)
    bool navigate, navigate_next;             // A view said a menu is up (GUI.Navigate)
    bool cursor_lock, cursor_lock_next;       // A view asked for the cursor's lock (Cursor.Lock)
    // Where the frame's views say how long each took (tide/profile.h), or
    // NULL: nothing is measured. The host's, set before each tide_frame.
    tide_profile *profile;
    // Where the frame's widgets are described (tide_gui_controls), or NULL:
    // nothing is. The host's, set before each tide_frame.
    tide_gui_listing *listing;
    bool listed; // The last frame had one: its places are described
    // The description the next widget's place takes (describe in gui.c)
    uint8_t describing;
    uint32_t describing_id;
    const char *describing_label;

    // Kept between frames
    uint32_t frame;
    // The widget under the mouse, drawn last of those there: where the mouse
    // is now, as the last frame drew them (see rects), and so far this frame
    uint32_t hot, hot_next;
    tide_rect hot_rect, hot_rect_next; // ...and where it is
    uint32_t active;                  // The widget the mouse is pressing
    bool active_seen, claimed;
    // The fingers that aren't the pointer, by their touch's slot
    tide_gui_finger fingers[TIDE_TOUCHES];
    // The pointer's finger: its touch's id, and whether it landed on the GUI,
    // which it's then the GUI's or the game's by until it lifts
    int32_t touch_id;
    // A finger that isn't the pointer's, which is the GUI's pointer while the
    // pointer's finger is the game's (a thumb on a game's stick): its touch's id
    int32_t stand_in;
    bool touch_ours;
    bool touch_landing; // This frame is the first to see it
    uint32_t focus;                   // The widget the keyboard and gamepad are on
    bool focus_seen;
    // The control that has the focus and the view that called it, which goes
    // on reading the keyboard and the gamepad, less the keys that move the
    // focus and click
    uint32_t focus_control, focus_view;
    bool focus_reads;                 // ...this frame, as these have them
    tide_keyboard focus_keyboard;
    tide_gamepad focus_gamepad;
    // The keys and buttons that are the GUI's until they're let go
    struct {
        TIDE_KEYBOARD_KEYS(TIDE_GUI_KEPT)
    } kept_keys;
    struct {
        TIDE_GAMEPAD_BUTTONS(TIDE_GUI_KEPT)
        struct {
            TIDE_DPAD_BUTTONS(TIDE_GUI_KEPT)
        } dpad;
    } kept_pad;
    uint32_t editing;                 // The field being typed into
    bool editing_seen;
    uint32_t edit_len;
    char edit[256];                   // What's typed so far
    bool edit_fresh;                  // Nothing typed yet: the first character replaces the value
    uint32_t edit_caret, edit_anchor;
    float edit_scroll;
    tide_gui_edit_state edit_history[16]; // Bounded undo/redo for the active field
    uint32_t edit_history_count, edit_history_at;
    uint32_t edit_repeat;
    uint64_t edit_repeat_at;
    uint8_t edit_kind;                // The kind of number that's typed, or that it's text
    // A number field whose typing another field ended this frame, before it
    // ran, and the number it had: the field's to keep as it runs
    uint32_t edit_left;
    double edit_left_value;
    bool over, over_next;             // The mouse was over the GUI as the frame drew it
    // Where the last frame drew its widgets and areas, and this frame so far.
    // The game and views read the devices before a frame's GUI does, so the
    // pointer is the GUI's where it's on one of these now. A frame's own
    // widgets go by them too: the one the pointer is on is the last of these
    // it's on now, wherever the last frame saw it.
    tide_gui_rect rects[TIDE_GUI_MAX_RECTS];
    tide_gui_rect rects_next[TIDE_GUI_MAX_RECTS];
    uint32_t rect_count, rect_count_next;
    bool rects_full, rects_full_next; // More than fit: past them, `over` and `hot` say, a frame late
    uint32_t modal, modal_next;       // The modal on top, last frame's and this frame's
    uint32_t in_modal;                // The modal whose content is being drawn
    uint32_t grab;                    // A modal just came on top: its first widget takes the focus
    uint32_t nav[TIDE_GUI_MAX_NAV];   // This frame's widgets, in order
    bool nav_steps[TIDE_GUI_MAX_NAV]; // ...and whether each steps its value with left and right
    uint32_t nav_count;
    uint32_t nav_last[TIDE_GUI_MAX_NAV]; // Last frame's
    bool nav_steps_last[TIDE_GUI_MAX_NAV];
    uint32_t nav_last_count;
    tide_rect nav_rects[TIDE_GUI_MAX_NAV]; // Read at begin, then reused for this frame
    tide_rect focus_rect;
    bool focus_next;
    bool reveal_focus;
    tide_rect input_clip;
    uint32_t scroll_clip, scroll_id, wheel_owner;
    tide_float2 wheel;
    uint32_t drag_scroll, drag_axes, gesture_cancel;
    bool scroll_dragging;
    tide_float2 drag_start, drag_last, drag_delta;
    tide_gui_scroll_state scrolling[TIDE_GUI_MAX_DEPTH];
    uint32_t scrolling_count;

    tide_gui_theme theme; // How widgets drawn now look (GUI.SetTheme, GUI.Theme)
    tide_gui_space space; // Where widgets drawn now go (GUI.Target)
    bool in_target;       // ...a render target's

    tide_gui_group groups[TIDE_GUI_MAX_DEPTH + 1]; // [0] is the screen's own
    int depth;
    uint32_t key; // Explicit identity scopes, independent of layout and loop order
    tide_gui_draw_state drawing[TIDE_GUI_MAX_DEPTH]; // Only GUI.Draw scopes copy drawing settings
    uint32_t drawing_count;
    tide_gui_size sizes[TIDE_GUI_MAX_SIZES];
    tide_gui_seen seen[TIDE_GUI_MAX_IDS];
    tide_gui_motion motions[TIDE_GUI_MAX_MOTIONS];
    tide_draw_list list; // This frame's commands, drawn over the world at the end
} tide_gui;

// Starts a frame. `screen` is the window's size in pixels, and `measure` how
// big the renderer draws text (tide/draw.h: tide_platform_measure_text), or
// NULL to guess. A zeroed tide_gui is ready to use.
void tide_gui_begin(tide_gui *g, const tide_devices *devices, tide_float2 screen, tide_measure_fn measure);

// Ends the frame: closes what's still open and adds the GUI's commands to the
// end of `draw`, over everything else.
void tide_gui_end(tide_gui *g, tide_draw_list *draw);

// Whether the player is typing: into a field of the GUI's, or into what a
// view said shows the keyboard (GUI.ShowKeyboard) in the frame that just
// ended. Phones show their keyboard meanwhile (tide_platform_typing).
bool tide_gui_typing(const tide_gui *g);
// The widgets the last frame drew, in the order it drew them, into `out`, up
// to `capacity`; returns how many there were. A place nothing described
// (an area) isn't one; nor is a widget under a modal, which takes no clicks.
// Only a GUI with a listing describes its widgets: 0 without one.
uint32_t tide_gui_controls(const tide_gui *g, tide_gui_listed *out, uint32_t capacity);

// Whether the game wants the cursor locked: a view asked (Cursor.Lock) in the
// frame that just ended, and no modal is up, whose widgets need the pointer.
// The host passes it on once a frame (tide_platform_cursor_lock). Whether the
// window then holds the cursor is the system's to say, and the devices have
// it (tide_mouse.locked).
bool tide_gui_cursor_lock(const tide_gui *g);

// Hides what the GUI is using from `devices`, a copy about to be sampled as
// the game's input: the keyboard and gamepad while a widget has the focus,
// the mouse's buttons and the primary touch while the pointer is over the GUI
// or pressing a widget, every other finger that landed on the GUI, until it
// lifts, and everything while a modal is up. What views claimed in the last
// frame is hidden too, and what's typed always: it's a frame's.
// A mouse whose cursor is locked is on no widget, so its buttons are the game's.
//
// The pointer is over the GUI where `devices` has it on a widget or an area as
// the last frame drew them, so a press there is the GUI's from the sample it
// lands in, before the GUI's own frame sees it: a finger that touches a
// button, or a click the mouse made as it came. Fill the pointer first
// (tide_pointer_poll). A widget that first appears under the pointer takes it
// a frame later.
void tide_gui_hide(tide_gui *g, tide_devices *devices);

// ---------------------------------------------------------------------------
// For generated code

// A view that reads the arrows, the d-pad or the left stick (itself or through
// the functions it calls) ran: the game plays with them, as when the match
// reads the devices (tide_gui_hide), so they don't start moving the focus next
// frame. Tab still does, and GUI.Navigate() lets them that frame.
void tide_gui_game_steers(tide_gui *g);

// Before each view runs: `view` tells the views apart, from 1. The devices it
// reads are the frame's, less what the GUI uses and what the other views
// claimed last frame: what it claimed itself, it goes on reading.
void tide_gui_view(tide_gui *g, uint32_t view);

// GUI.ClaimPointer and GUI.ClaimKeyboard: the view that's running is using
// the pointer or the keyboard, for widgets of its own. Called every frame it
// does: a claim lasts until the end of the next frame.
void tide_gui_claim_pointer(tide_gui *g);
void tide_gui_claim_keyboard(tide_gui *g);

// GUI.ClaimPointer(rect): the view that's running has a widget of its own at
// `rect`, in the GUI's pixels. Called every frame the widget is there. The
// pointer on it is the view's, as it's the GUI's on the GUI's own widgets:
// from the frame it comes there, with no claim before it, so a finger that
// touches the widget never reaches the game. Past TIDE_GUI_MAX_CLAIM_RECTS
// places in a frame, it claims the pointer while the pointer is on the rect,
// which hides a frame late.
void tide_gui_claim_pointer_at(tide_gui *g, tide_rect rect);

// GUI.ShowKeyboard: the player is typing into something of the view's, so
// phones show their keyboard. Called every frame they are.
void tide_gui_show_keyboard(tide_gui *g);

// GUI.Navigate: a menu is up, so the arrows, the d-pad and the left stick can
// start moving the focus though the game reads the devices. Without it they
// only move a focus that's there, so they never take a HUD's button away from
// the game. Called every frame the menu is up. Once a widget has the focus,
// the keyboard and the gamepad are hidden from the game, as ever.
void tide_gui_navigate(tide_gui *g);
// Give the next enabled control focus. Call conditionally, before the control.
void tide_gui_focus_next(tide_gui *g);
void tide_gui_clear_focus(tide_gui *g);

// Cursor.Lock: a view wants the mouse for itself, so the window holds the
// cursor, hidden (see tide_gui_cursor_lock). Called every frame it does: the
// cursor comes back once a frame goes by without it.
void tide_gui_lock_cursor(tide_gui *g);

// Mixes two numbers into an ID. Never 0, which means no widget.
uint32_t tide_gui_seed(uint32_t a, uint32_t b);

// A widget's ID: `site` is where it's called from, and `seed` tells apart the
// entities a view runs for and the places a function is called from. Calls
// from the same site with the same seed, as in a loop, count up.
uint32_t tide_gui_id(tide_gui *g, uint32_t seed, uint32_t site);

// The look every frame starts with.
tide_gui_theme tide_gui_theme_default(void);

// GUI.SetTheme: the GUI's widgets look as `theme` says from here on, in this
// view and the ones after it, until it's set again or the frame ends.
void tide_gui_set_theme(tide_gui *g, tide_gui_theme theme);

// GUI.Control: a widget the caller draws itself, at `rect`. The GUI draws
// nothing for it, and handles its input as a button's: the pointer on it is
// the GUI's, so a press there never reaches the game or the views, from the
// frame it lands in; the focus moves to it and from it with the other widgets,
// by Tab order or screen direction; and a Disabled block or a modal over it stops
// it as it stops any widget: then nothing of it is true. While it has the
// focus, the view that called it goes on reading the keyboard and the
// gamepad, but for what moves the focus and clicks: the arrows, Tab, Enter,
// Space and Escape, and the d-pad, the left stick and the south and east
// buttons.
tide_control tide_gui_control(tide_gui *g, uint32_t id, tide_rect rect);
// The same, and whether the keyboard and the gamepad can be on it. With
// `focus` false it's the pointer's and the fingers' alone: Tab, the arrows and
// a d-pad pass it by, it never has the focus, and so never takes the keyboard
// from the game. A touch button over a match, which has a key of its own.
tide_control tide_gui_control_focus(tide_gui *g, uint32_t id, tide_rect rect, bool focus);
// The same, round with `round`: the pointer and the fingers are on it inside
// the oval its rect bounds, so round buttons whose squares overlap are each
// pressed where they're drawn.
tide_control tide_gui_control_shape(tide_gui *g, uint32_t id, tide_rect rect, bool focus, bool round);

// The part of the screen nothing of the system's covers (tide_gui.safe_area),
// as the frame has it, in the GUI's pixels: the whole target in a Target block.
tide_rect tide_gui_safe_area(const tide_gui *g);
// What the GUI's listing (tide_gui_controls) says widget `id` is, and its label, which scripts click it by: said just
// before the call that makes it, for a GUI.Control that stands for a button or a tab, which has none of its own
void tide_gui_describe(tide_gui *g, uint32_t id, tide_gui_kind kind, const char *label);

// GUI.Animate: `target`, eased toward from where it was last frame, so a
// value that jumps (a menu's open state, a bar's fill, a color) moves there
// smoothly instead, by about 99% of the way in `seconds`. `id` tells the
// animated values apart, as a widget's does. A value asked for the first
// time, or not asked last frame, starts at `from` (the plain forms: at the
// target). Past TIDE_GUI_MAX_MOTIONS at once, a new one is at its target.
// Nonfinite numbers aren't kept: a value that was one starts over.
float tide_gui_animate(tide_gui *g, uint32_t id, float target, float seconds);
// GUI.Tween: `target`, reached at a constant speed, each change of it taking
// exactly `seconds` from where the value was then, so an ease shapes it
// (Math.EaseInOut). Starts at the target, or at `from`; a frame away starts it
// over; no frame time or no seconds is at the target at once.
float tide_gui_tween(tide_gui *g, uint32_t id, float target, float seconds);
float tide_gui_tween_from(tide_gui *g, uint32_t id, float target, float seconds, float from);
float tide_gui_animate_from(tide_gui *g, uint32_t id, float target, float seconds, float from);
tide_float2 tide_gui_animate_float2(tide_gui *g, uint32_t id, tide_float2 target, float seconds);
tide_float2 tide_gui_animate_float2_from(tide_gui *g, uint32_t id, tide_float2 target, float seconds, tide_float2 from);
tide_color tide_gui_animate_color(tide_gui *g, uint32_t id, tide_color target, float seconds);
tide_color tide_gui_animate_color_from(tide_gui *g, uint32_t id, tide_color target, float seconds, tide_color from);

// GUI.Target(target, shown) { ... }: the widgets in the block draw into
// `target`, laid out in its logical pixels, its size the screen's for them
// (anchors, modals). `shown` is where the game shows the target on the
// screen: the pointer reaches the widgets through it, and their places are
// remembered there, so a press on one is the GUI's as on any widget.
// tide_gui_begin_target_unshown has no pointer: keyboard and gamepad only.
// Draw what shows the target after the block, in a GUI.Draw block: the GUI's
// list goes over the world, so a world draw of it shows the frame before.
// Returns the depth to close, or -1 where it's skipped (nesting, an invalid target).
int tide_gui_begin_target(tide_gui *g, tide_render_target target, tide_rect shown);
int tide_gui_begin_target_unshown(tide_gui *g, tide_render_target target);

// Custom visuals use this list inside a GUI.Draw block. Its close restores
// the window's drawing settings, including settings changed with Set calls.
// At the container nesting ceiling returns -1; generated code skips the block.
int tide_gui_begin_draw(tide_gui *g);
int tide_gui_begin_key(tide_gui *g, uint32_t site, int32_t key);
int tide_gui_begin_key_long(tide_gui *g, uint32_t site, int64_t key);
int tide_gui_begin_key_text(tide_gui *g, uint32_t site, const char *key);

// Reserve layout space without drawing or registering an interactive widget.
tide_rect tide_gui_layout_reserve(tide_gui *g, tide_float2 size);
tide_rect tide_gui_layout_reserve_flexible(tide_gui *g, tide_float2 size, float min_width, bool expand_width);
// Where the next widget laid out goes (its top left), taking nothing: so a long list lays out only what shows
tide_float2 tide_gui_layout_next(const tide_gui *g);

// Widgets at a rect (GUI). The ones with a value change it, and return whether
// they did; a button returns whether it was pressed.
void tide_gui_label(tide_gui *g, tide_rect rect, const char *text);
bool tide_gui_button(tide_gui *g, uint32_t id, tide_rect rect, const char *text);
bool tide_gui_toggle(tide_gui *g, uint32_t id, tide_rect rect, const char *text, bool *value);
bool tide_gui_slider(tide_gui *g, uint32_t id, tide_rect rect, const char *label, float *value, float min, float max);
bool tide_gui_int_slider(tide_gui *g, uint32_t id, tide_rect rect, const char *label, int32_t *value, int32_t min,
                         int32_t max);
bool tide_gui_int_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, int32_t *value);
bool tide_gui_float_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, float *value);
bool tide_gui_float2_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_float2 *value);
bool tide_gui_float3_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_float3 *value);
bool tide_gui_float4_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_float4 *value);
bool tide_gui_color_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_color *value);
bool tide_gui_text_field(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_textref value);

// The fields that are typed into, saying whether the player entered what they
// typed (TextField(rect, label, value, out entered)): `entered` is true in the
// frame Enter ends the typing in this field (the numpad's too, and for a
// number field the south button, which ends its typing as well), with what
// was typed before it in that frame in the value, and false in every other:
// while it's typed into, when Enter starts the typing, and when the typing
// ends another way (Escape, the focus moving on, a click elsewhere, the field
// disabled or under a modal). What they return is as ever: whether the value
// changed, which a number field's does as it's entered.
bool tide_gui_int_field_entered(tide_gui *g, uint32_t id, tide_rect rect, const char *label, int32_t *value, bool *entered);
bool tide_gui_float_field_entered(tide_gui *g, uint32_t id, tide_rect rect, const char *label, float *value, bool *entered);
bool tide_gui_text_field_entered(tide_gui *g, uint32_t id, tide_rect rect, const char *label, tide_textref value,
                                 bool *entered);

// The same, laid out automatically (GUILayout).
void tide_gui_layout_label(tide_gui *g, const char *text);
// Label(text, size): a label at a text size of its own, like a heading, its
// line as tall as a widget of that size is.
void tide_gui_label_sized(tide_gui *g, tide_rect rect, const char *text, float size);
void tide_gui_layout_label_sized(tide_gui *g, const char *text, float size);
bool tide_gui_layout_button(tide_gui *g, uint32_t id, const char *text);
bool tide_gui_layout_toggle(tide_gui *g, uint32_t id, const char *text, bool *value);
bool tide_gui_layout_slider(tide_gui *g, uint32_t id, const char *label, float *value, float min, float max);
bool tide_gui_layout_int_slider(tide_gui *g, uint32_t id, const char *label, int32_t *value, int32_t min, int32_t max);
bool tide_gui_layout_int_field(tide_gui *g, uint32_t id, const char *label, int32_t *value);
bool tide_gui_layout_float_field(tide_gui *g, uint32_t id, const char *label, float *value);
bool tide_gui_layout_float2_field(tide_gui *g, uint32_t id, const char *label, tide_float2 *value);
bool tide_gui_layout_float3_field(tide_gui *g, uint32_t id, const char *label, tide_float3 *value);
bool tide_gui_layout_float4_field(tide_gui *g, uint32_t id, const char *label, tide_float4 *value);
bool tide_gui_layout_color_field(tide_gui *g, uint32_t id, const char *label, tide_color *value);
bool tide_gui_layout_text_field(tide_gui *g, uint32_t id, const char *label, tide_textref value);
bool tide_gui_layout_int_field_entered(tide_gui *g, uint32_t id, const char *label, int32_t *value, bool *entered);
bool tide_gui_layout_float_field_entered(tide_gui *g, uint32_t id, const char *label, float *value, bool *entered);
bool tide_gui_layout_text_field_entered(tide_gui *g, uint32_t id, const char *label, tide_textref value, bool *entered);
void tide_gui_layout_space(tide_gui *g, float size);

// Containers. Each returns how many were open before it, which the matching
// tide_gui_close takes: it closes this one and any left open inside it.
int tide_gui_begin_vertical(tide_gui *g, uint32_t id);
int tide_gui_begin_horizontal(tide_gui *g, uint32_t id);
// A clipped viewport; offset is in pixels from its content's top left.
// Wheel input goes to the innermost hovered viewport, then bubbles at its edge.
int tide_gui_begin_scroll(tide_gui *g, uint32_t id, tide_rect rect, tide_float2 *offset);
int tide_gui_begin_layout_scroll(tide_gui *g, uint32_t id, tide_float2 size, tide_float2 *offset);
int tide_gui_begin_area(tide_gui *g, uint32_t id, tide_rect rect);
int tide_gui_begin_area_at(tide_gui *g, uint32_t id, int32_t anchor);
// A modal: an area at an anchor over a dimmed screen, while `open` is true.
// Back closes it, setting `open` to false. Returns -1 when it isn't up: then
// its content doesn't run, and there's nothing to close.
int tide_gui_begin_modal(tide_gui *g, uint32_t id, int32_t anchor, bool *open);
// Widgets until the matching close are grayed out and don't work while
// `disabled` is true: they can't be hovered, pressed, focused or typed into,
// and let go of what they had. It lays out nothing: its widgets go on in the
// container around it. Inside another, it stays disabled whatever `disabled` is.
int tide_gui_begin_disabled(tide_gui *g, bool disabled);
// GUI.Theme: widgets until the matching close look as `theme` says, and then
// as they did before it. It lays out nothing, like a Disabled block.
int tide_gui_begin_theme(tide_gui *g, tide_gui_theme theme);
void tide_gui_close(tide_gui *g, int depth);
