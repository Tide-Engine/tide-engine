#pragma once

// What the page's JavaScript (platform/web/tide.js) gives WebAssembly in web
// builds: the canvas and what draws in it, input, and the frame loop.
// WebGPU's functions are imported by gpu_web.c.

#include <stdbool.h>
#include <stdint.h>

#include "tide/io.h"

#define TIDE_WEB_IMPORT(name) __attribute__((import_module("tide"), import_name(#name)))

// Sizes the canvas, `width` x `height` CSS pixels, or the whole page when
// `resizable`, and readies WebGPU to draw in it, with the device the page
// found before the program started. False where the browser has no WebGPU
// (or gave no device): the page then shows, in the canvas's place, what the
// game needs.
TIDE_WEB_IMPORT(init_canvas) bool tide_web_init_canvas(int width, int height, bool resizable);
// Its size in CSS pixels, which the program counts in...
TIDE_WEB_IMPORT(canvas_width) int tide_web_canvas_width(void);
// How far in from the canvas's left, top, right or bottom edge (0 to 3) the
// page's safe area starts, in CSS pixels: a phone's notch and rounded corners.
TIDE_WEB_IMPORT(canvas_safe_inset) float tide_web_canvas_safe_inset(int edge);
TIDE_WEB_IMPORT(canvas_height) int tide_web_canvas_height(void);
// ...and in the pixels it renders: devicePixelRatio times as many.
TIDE_WEB_IMPORT(canvas_pixel_width) int tide_web_canvas_pixel_width(void);
TIDE_WEB_IMPORT(canvas_pixel_height) int tide_web_canvas_pixel_height(void);

// The mouse over the canvas, in CSS pixels from its top left. Buttons are a
// bit mask in tide_mouse's order: left, right, middle, back, forward. A button
// pressed since the last call reads as held, even if it's already up again.
TIDE_WEB_IMPORT(mouse_x) float tide_web_mouse_x(void);
TIDE_WEB_IMPORT(mouse_y) float tide_web_mouse_y(void);
TIDE_WEB_IMPORT(mouse_buttons) int tide_web_mouse_buttons(void);
// Scrolling since the last call, positive away from the user.
TIDE_WEB_IMPORT(take_wheel_x) float tide_web_take_wheel_x(void);
TIDE_WEB_IMPORT(take_wheel_y) float tide_web_take_wheel_y(void);

// The cursor's lock (see tide_window_cursor_lock): whether the program wants
// it, every frame, and whether the canvas has it, which is the browser's to
// say. The page asks the browser when the player clicks or presses a key, the
// only times it gives it, and never again on its own after it's refused or
// taken back (Escape, the page hidden or without the focus). While the canvas
// has it, the mouse's position stays, and take_mouse_moved is what the mouse
// moved since the last call, y down.
TIDE_WEB_IMPORT(cursor_lock) void tide_web_cursor_lock(bool lock);
TIDE_WEB_IMPORT(cursor_locked) bool tide_web_cursor_locked(void);
TIDE_WEB_IMPORT(take_mouse_moved_x) float tide_web_take_mouse_moved_x(void);
TIDE_WEB_IMPORT(take_mouse_moved_y) float tide_web_take_mouse_moved_y(void);

// Fingers on the canvas, from its pointer events, in the order they happened:
// take_touch moves to the next one since the last call (false once there are
// none), and the others read it. Phases are tide_touch_phase's; positions are
// in CSS pixels from the canvas's top left, as the mouse's. A finger is never
// the mouse.
TIDE_WEB_IMPORT(touchscreen) bool tide_web_touchscreen(void);
TIDE_WEB_IMPORT(take_touch) bool tide_web_take_touch(void);
TIDE_WEB_IMPORT(touch_phase) int tide_web_touch_phase(void);
TIDE_WEB_IMPORT(touch_source) uint32_t tide_web_touch_source(void);
TIDE_WEB_IMPORT(touch_x) float tide_web_touch_x(void);
TIDE_WEB_IMPORT(touch_y) float tide_web_touch_y(void);

// Keys by the DOM's `code`, which names physical positions: `index` is ours.
// Held keys are released when the page loses focus. A key pressed since the
// last call reads as held, even if it's already up again.
TIDE_WEB_IMPORT(watch_key) void tide_web_watch_key(int index, const char *code);
TIDE_WEB_IMPORT(key_held) bool tide_web_key_held(int index);

// The next character typed, as a Unicode code point, or 0 once there are no
// more. They follow the keyboard layout, unlike keys. What's pasted comes as
// characters typed too.
TIDE_WEB_IMPORT(take_char) int tide_web_take_char(void);

// Whether the player is typing into the GUI: the page focuses a field of its
// own, hidden, so phones show their keyboard, and what's typed there comes as
// characters typed (see tide_platform_typing).
TIDE_WEB_IMPORT(typing) void tide_web_typing(bool typing);

// Puts text on the clipboard (see tide_platform_copy).
TIDE_WEB_IMPORT(copy) void tide_web_copy(const char *text);

// The page's local virtual files. Reads and lists first report their size;
// lists are full paths packed as consecutive UTF-8 NUL-terminated strings.
TIDE_WEB_IMPORT(io_init) void tide_web_io_init(const char *app_id);
TIDE_WEB_IMPORT(io_path) int32_t tide_web_io_path(int kind, char *out, uint32_t capacity);
TIDE_WEB_IMPORT(io_exists) bool tide_web_io_exists(const char *path, bool directory);
TIDE_WEB_IMPORT(io_create) int32_t tide_web_io_create(const char *path, bool directory);
TIDE_WEB_IMPORT(io_read_size) int32_t tide_web_io_read_size(const char *path, uint32_t *size);
TIDE_WEB_IMPORT(io_read) int32_t tide_web_io_read(const char *path, void *out, uint32_t capacity);
TIDE_WEB_IMPORT(io_write) int32_t tide_web_io_write(const char *path, const void *data, uint32_t size, bool append);
TIDE_WEB_IMPORT(io_copy) int32_t tide_web_io_copy(const char *source, const char *destination, bool overwrite);
TIDE_WEB_IMPORT(io_move) int32_t tide_web_io_move(const char *source, const char *destination, bool overwrite, bool directory);
TIDE_WEB_IMPORT(io_delete) int32_t tide_web_io_delete(const char *path, bool directory, bool recursive);
TIDE_WEB_IMPORT(io_list_size) int32_t tide_web_io_list_size(const char *path, bool directories, bool recursive, uint32_t *size);
TIDE_WEB_IMPORT(io_list) int32_t tide_web_io_list(const char *path, bool directories, bool recursive, void *out, uint32_t capacity);
TIDE_WEB_IMPORT(io_flush_begin) uint32_t tide_web_io_flush_begin(void);
TIDE_WEB_IMPORT(io_flush_poll) bool tide_web_io_flush_poll(uint32_t ticket, tide_io_error *error);
TIDE_WEB_IMPORT(io_flush_forget) void tide_web_io_flush_forget(uint32_t ticket);
// Web.Fetch, as the page's fetch: begin starts a GET of `url` and gives a
// ticket; poll is -1 while it's going, and else the tide_io_error it ended
// with (0 for none), with the body's size; read copies the body out, and
// forget drops the ticket, stopping a fetch still going.
TIDE_WEB_IMPORT(io_fetch_begin) uint32_t tide_web_io_fetch_begin(const char *url);
TIDE_WEB_IMPORT(io_fetch_poll) int32_t tide_web_io_fetch_poll(uint32_t ticket, uint32_t *size);
TIDE_WEB_IMPORT(io_fetch_read) int32_t tide_web_io_fetch_read(uint32_t ticket, void *out, uint32_t capacity);
TIDE_WEB_IMPORT(io_fetch_forget) void tide_web_io_fetch_forget(uint32_t ticket);
// Web.Request's Send, as the same fetch: a method, headers (a line each,
// "Name: value\r\n") and a body with it. Its ticket is polled, read and
// forgotten as a fetch's, but an answer of any status is no error: status
// gives it once the poll says it's done (0 with no answer). `timeout` is the
// seconds it may take, 0 for no limit: past them the page aborts it, and its
// poll is TIDE_IO_TIMED_OUT.
TIDE_WEB_IMPORT(io_request_begin)
uint32_t tide_web_io_request_begin(const char *method, const char *url, const char *headers, const void *body, uint32_t size,
                                   float timeout);
TIDE_WEB_IMPORT(io_request_status) int32_t tide_web_io_request_status(uint32_t ticket);

// Gamepads in the browser's standard mapping: axes -1 to 1 (y down), buttons
// 0 to 1 (triggers are analog buttons 6 and 7).
TIDE_WEB_IMPORT(gamepad_connected) bool tide_web_gamepad_connected(int pad);
TIDE_WEB_IMPORT(gamepad_axis) float tide_web_gamepad_axis(int pad, int axis);
TIDE_WEB_IMPORT(gamepad_button) float tide_web_gamepad_button(int pad, int button);

// Starts calling the exported tide_web_frame, on animation frames or, with
// `timer_frames`, as fast as timers allow (headless pages have no animation
// frames). While the page is hidden, frames come from a worker's timers, since
// browsers slow the page's own, each when tide_web_frame said the next is
// needed (tide_platform_next_frame). Doesn't return: it unwinds main's stack
// back to the browser.
TIDE_WEB_IMPORT(run) __attribute__((noreturn)) void tide_web_run(bool timer_frames);
TIDE_WEB_IMPORT(stop) void tide_web_stop(void);

// Threads the program can run on: the processors the browser says the machine
// has when the page can share the program's memory with workers (it's
// cross-origin isolated), or else 1. A browser counts both threads of a core
// that runs two, and says nothing else, so a pool of this many has no core to
// spare: its threads sleep when they have nothing to do (platform/src/jobs.c).
// Each thread pthread_create makes is a worker (wasi-threads' thread-spawn).
TIDE_WEB_IMPORT(threads) uint32_t tide_web_threads(void);

// Whether the page is hidden: another tab in front, or the window minimized.
// Frames go on, but nobody sees what they draw.
TIDE_WEB_IMPORT(hidden) bool tide_web_hidden(void);

// The page's audio: an AudioContext with a worklet the program feeds
// (tide_web_audio_render, which the page calls as its queue runs low). The
// context's rate, or 0 with none. The browser only plays once the player
// touched the page, which the page waits for itself.
TIDE_WEB_IMPORT(audio_open) int tide_web_audio_open(void);
TIDE_WEB_IMPORT(audio_close) void tide_web_audio_close(void);

// The page's microphone: getUserMedia and a worklet that posts what it hears
// to the program (tide_web_audio_captured, into tide_web_audio_capture_buffer).
// Open gives 1 once the page is asking, whatever the player then says; a
// browser with no capture gives 0.
TIDE_WEB_IMPORT(audio_capture_open) int tide_web_audio_capture_open(void);
TIDE_WEB_IMPORT(audio_capture_close) void tide_web_audio_capture_close(void);

// Runs JavaScript, for tests that need to fake browser events or ask the page
// something: whether its value is truthy.
TIDE_WEB_IMPORT(eval) bool tide_web_eval(const char *script);

// Rooms (platform/src/rooms.c): matches players find by a code, through the
// relay, with WebRTC data channels between them. One at a time: opening one
// closes the last. Each has a number, which the calls about it take; the host
// is player 0 to those who join, and they're 1 and up to it.
TIDE_WEB_IMPORT(room_host) uint32_t tide_web_room_host(void);
TIDE_WEB_IMPORT(room_join) uint32_t tide_web_room_join(const char *code);
// Host migration: room `code` again, with its `key` (see tide_platform_room_migrate)
TIDE_WEB_IMPORT(room_migrate) uint32_t tide_web_room_migrate(const char *code, const char *key);
// 1 hosting it, 2 joining its host, -1 failed, 0 not known yet
TIDE_WEB_IMPORT(room_migrated) int32_t tide_web_room_migrated(uint32_t number);
// The key of the room this program hosts, into `out` (TIDE_ROOM_KEY_LENGTH + 1 bytes)
TIDE_WEB_IMPORT(room_key) void tide_web_room_key(char *out);
// The match in room `number`, which this program hosts, ended: the relay keeps it as ended a while
TIDE_WEB_IMPORT(room_end) void tide_web_room_end(uint32_t number);
TIDE_WEB_IMPORT(room_close) void tide_web_room_close(uint32_t room);
// The room's code into `out` (7 bytes), "" while it has none.
TIDE_WEB_IMPORT(room_code) void tide_web_room_code(char *out);
// The link that joins room `room` into `out`, with its NUL: the page's address
// without its query or fragment, then `?join=` and the room. A hosted room's
// invite is empty until the relay confirms it. Bytes written including the
// NUL, or 0 and nothing written when it needs more than `size` bytes, or the
// page's address is no place to link to (not http, https or file).
TIDE_WEB_IMPORT(room_invite) uint32_t tide_web_room_invite(const char *room, char *out, uint32_t size);
// The room joined isn't one, or it couldn't be reached.
TIDE_WEB_IMPORT(room_failed) bool tide_web_room_failed(void);
TIDE_WEB_IMPORT(room_send) void tide_web_room_send(uint32_t room, uint32_t to, const void *data, uint32_t size);
// The next datagram that arrived: its size, or 0 when there's none.
TIDE_WEB_IMPORT(room_receive) uint32_t tide_web_room_receive(uint32_t room, uint32_t *from, void *data,
                                                             uint32_t capacity);
// When the datagram room_receive last gave arrived in the page: milliseconds,
// by the clock the program's own goes by (performance.now).
TIDE_WEB_IMPORT(room_arrived) double tide_web_room_arrived(void);
// What the session measures to the room's host (see tide_platform_room_ping).
TIDE_WEB_IMPORT(room_ping) void tide_web_room_ping(int32_t ping_ms, uint32_t answer_ms);
// The page's `Tide.netcode`: whether it gave one, and the session's numbers for it (see tide_platform_netcode).
TIDE_WEB_IMPORT(netcode_wanted) bool tide_web_netcode_wanted(void);
TIDE_WEB_IMPORT(netcode) void tide_web_netcode(const double *values, uint32_t count);

// Hot reloading, under tide run --web: what the page's last program left this
// one (tide_reload_save in platform/src/reload.c), 0 bytes if nothing, and a
// copy of it.
TIDE_WEB_IMPORT(resume_size) uint32_t tide_web_resume_size(void);
TIDE_WEB_IMPORT(resume_copy) void tide_web_resume_copy(void *to);

// The game's pack of assets (tide/pack.h): the page's own (TIDE_PACK, which a
// page that ships holds), or under tide run the one tide serves (pack-<n>),
// which the page swaps as tide writes another. 0 bytes for none.
TIDE_WEB_IMPORT(pack_size) uint32_t tide_web_pack_size(void);
TIDE_WEB_IMPORT(pack_copy) void tide_web_pack_copy(void *to);
