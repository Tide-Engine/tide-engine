// Desktop windows (see src/window.h): GLFW's, drawn in with Vulkan 1.3
// (src/gpu_vk.c; on a Mac, MoltenVK beside the program), which a game needs:
// a machine without it is told so, in a dialog of the system's where one can
// be shown. The keyboard, mouse, gamepads and clipboard go through GLFW. Touchscreens are
// the system's own, as GLFW has no touch: Windows' pointer messages
// (src/touch_win32.c) and X11's touch events on Linux (src/touch_x11.c). A
// Mac's have none.

#if !defined(_WIN32) && !defined(__APPLE__)
#define _DEFAULT_SOURCE // readlink and posix_spawnp under strict C
#endif

#include "window.h"
#include "files.h" // tide_platform_driver_cache

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpu_vk.h" // Before GLFW's header, which declares its Vulkan functions where Vulkan's types are
#define GLFW_INCLUDE_NONE // No OpenGL: the window is Vulkan's
#include <GLFW/glfw3.h>

#include "tide/page.h"
#include "cursor.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include "touch_win32.h"
#include "touch_x11.h"

#ifdef _WIN32
void *glfwGetWin32Window(GLFWwindow *window); // GLFW's glfw3native.h, without Windows' headers: an HWND
#elif defined(__linux__)
unsigned long glfwGetX11Window(GLFWwindow *window); // ...without X11's: a Window
#endif

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

// Every Tide key with GLFW's, which names physical positions after the US
// layout, as Tide does.
static const struct {
    tide_key key;
    int glfw;
} keys[] = {
    {TIDE_KEY_a, GLFW_KEY_A}, {TIDE_KEY_b, GLFW_KEY_B}, {TIDE_KEY_c, GLFW_KEY_C}, {TIDE_KEY_d, GLFW_KEY_D},
    {TIDE_KEY_e, GLFW_KEY_E}, {TIDE_KEY_f, GLFW_KEY_F}, {TIDE_KEY_g, GLFW_KEY_G}, {TIDE_KEY_h, GLFW_KEY_H},
    {TIDE_KEY_i, GLFW_KEY_I}, {TIDE_KEY_j, GLFW_KEY_J}, {TIDE_KEY_k, GLFW_KEY_K}, {TIDE_KEY_l, GLFW_KEY_L},
    {TIDE_KEY_m, GLFW_KEY_M}, {TIDE_KEY_n, GLFW_KEY_N}, {TIDE_KEY_o, GLFW_KEY_O}, {TIDE_KEY_p, GLFW_KEY_P},
    {TIDE_KEY_q, GLFW_KEY_Q}, {TIDE_KEY_r, GLFW_KEY_R}, {TIDE_KEY_s, GLFW_KEY_S}, {TIDE_KEY_t, GLFW_KEY_T},
    {TIDE_KEY_u, GLFW_KEY_U}, {TIDE_KEY_v, GLFW_KEY_V}, {TIDE_KEY_w, GLFW_KEY_W}, {TIDE_KEY_x, GLFW_KEY_X},
    {TIDE_KEY_y, GLFW_KEY_Y}, {TIDE_KEY_z, GLFW_KEY_Z},
    {TIDE_KEY_digit0, GLFW_KEY_0}, {TIDE_KEY_digit1, GLFW_KEY_1}, {TIDE_KEY_digit2, GLFW_KEY_2},
    {TIDE_KEY_digit3, GLFW_KEY_3}, {TIDE_KEY_digit4, GLFW_KEY_4}, {TIDE_KEY_digit5, GLFW_KEY_5},
    {TIDE_KEY_digit6, GLFW_KEY_6}, {TIDE_KEY_digit7, GLFW_KEY_7}, {TIDE_KEY_digit8, GLFW_KEY_8},
    {TIDE_KEY_digit9, GLFW_KEY_9},
    {TIDE_KEY_space, GLFW_KEY_SPACE}, {TIDE_KEY_enter, GLFW_KEY_ENTER}, {TIDE_KEY_escape, GLFW_KEY_ESCAPE},
    {TIDE_KEY_tab, GLFW_KEY_TAB}, {TIDE_KEY_backspace, GLFW_KEY_BACKSPACE},
    {TIDE_KEY_insert, GLFW_KEY_INSERT}, {TIDE_KEY_delete, GLFW_KEY_DELETE}, {TIDE_KEY_home, GLFW_KEY_HOME},
    {TIDE_KEY_end, GLFW_KEY_END}, {TIDE_KEY_pageUp, GLFW_KEY_PAGE_UP}, {TIDE_KEY_pageDown, GLFW_KEY_PAGE_DOWN},
    {TIDE_KEY_upArrow, GLFW_KEY_UP}, {TIDE_KEY_downArrow, GLFW_KEY_DOWN},
    {TIDE_KEY_leftArrow, GLFW_KEY_LEFT}, {TIDE_KEY_rightArrow, GLFW_KEY_RIGHT},
    {TIDE_KEY_leftShift, GLFW_KEY_LEFT_SHIFT}, {TIDE_KEY_rightShift, GLFW_KEY_RIGHT_SHIFT},
    {TIDE_KEY_leftCtrl, GLFW_KEY_LEFT_CONTROL}, {TIDE_KEY_rightCtrl, GLFW_KEY_RIGHT_CONTROL},
    {TIDE_KEY_leftAlt, GLFW_KEY_LEFT_ALT}, {TIDE_KEY_rightAlt, GLFW_KEY_RIGHT_ALT},
    {TIDE_KEY_capsLock, GLFW_KEY_CAPS_LOCK},
    {TIDE_KEY_f1, GLFW_KEY_F1}, {TIDE_KEY_f2, GLFW_KEY_F2}, {TIDE_KEY_f3, GLFW_KEY_F3}, {TIDE_KEY_f4, GLFW_KEY_F4},
    {TIDE_KEY_f5, GLFW_KEY_F5}, {TIDE_KEY_f6, GLFW_KEY_F6}, {TIDE_KEY_f7, GLFW_KEY_F7}, {TIDE_KEY_f8, GLFW_KEY_F8},
    {TIDE_KEY_f9, GLFW_KEY_F9}, {TIDE_KEY_f10, GLFW_KEY_F10}, {TIDE_KEY_f11, GLFW_KEY_F11},
    {TIDE_KEY_f12, GLFW_KEY_F12},
    {TIDE_KEY_minus, GLFW_KEY_MINUS}, {TIDE_KEY_equals, GLFW_KEY_EQUAL},
    {TIDE_KEY_leftBracket, GLFW_KEY_LEFT_BRACKET}, {TIDE_KEY_rightBracket, GLFW_KEY_RIGHT_BRACKET},
    {TIDE_KEY_backslash, GLFW_KEY_BACKSLASH}, {TIDE_KEY_semicolon, GLFW_KEY_SEMICOLON},
    {TIDE_KEY_quote, GLFW_KEY_APOSTROPHE}, {TIDE_KEY_comma, GLFW_KEY_COMMA}, {TIDE_KEY_period, GLFW_KEY_PERIOD},
    {TIDE_KEY_slash, GLFW_KEY_SLASH}, {TIDE_KEY_backquote, GLFW_KEY_GRAVE_ACCENT},
    {TIDE_KEY_numpad0, GLFW_KEY_KP_0}, {TIDE_KEY_numpad1, GLFW_KEY_KP_1}, {TIDE_KEY_numpad2, GLFW_KEY_KP_2},
    {TIDE_KEY_numpad3, GLFW_KEY_KP_3}, {TIDE_KEY_numpad4, GLFW_KEY_KP_4}, {TIDE_KEY_numpad5, GLFW_KEY_KP_5},
    {TIDE_KEY_numpad6, GLFW_KEY_KP_6}, {TIDE_KEY_numpad7, GLFW_KEY_KP_7}, {TIDE_KEY_numpad8, GLFW_KEY_KP_8},
    {TIDE_KEY_numpad9, GLFW_KEY_KP_9},
    {TIDE_KEY_numpadEnter, GLFW_KEY_KP_ENTER}, {TIDE_KEY_numpadPlus, GLFW_KEY_KP_ADD},
    {TIDE_KEY_numpadMinus, GLFW_KEY_KP_SUBTRACT}, {TIDE_KEY_numpadMultiply, GLFW_KEY_KP_MULTIPLY},
    {TIDE_KEY_numpadDivide, GLFW_KEY_KP_DIVIDE}, {TIDE_KEY_numpadPeriod, GLFW_KEY_KP_DECIMAL},
};

_Static_assert(COUNT_OF(keys) == TIDE_KEY_COUNT, "every key in devices.h needs GLFW's");

// GLFW's gamepad buttons, which its mappings name by position, as an Xbox
// pad's: A is south.
static const struct {
    tide_pad_button button;
    int glfw;
} pad_buttons[] = {
    {TIDE_PAD_buttonSouth, GLFW_GAMEPAD_BUTTON_A},
    {TIDE_PAD_buttonEast, GLFW_GAMEPAD_BUTTON_B},
    {TIDE_PAD_buttonWest, GLFW_GAMEPAD_BUTTON_X},
    {TIDE_PAD_buttonNorth, GLFW_GAMEPAD_BUTTON_Y},
    {TIDE_PAD_leftShoulder, GLFW_GAMEPAD_BUTTON_LEFT_BUMPER},
    {TIDE_PAD_rightShoulder, GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER},
    {TIDE_PAD_leftStickButton, GLFW_GAMEPAD_BUTTON_LEFT_THUMB},
    {TIDE_PAD_rightStickButton, GLFW_GAMEPAD_BUTTON_RIGHT_THUMB},
    {TIDE_PAD_start, GLFW_GAMEPAD_BUTTON_START},
    {TIDE_PAD_select, GLFW_GAMEPAD_BUTTON_BACK},
    {TIDE_PAD_dpad_up, GLFW_GAMEPAD_BUTTON_DPAD_UP},
    {TIDE_PAD_dpad_down, GLFW_GAMEPAD_BUTTON_DPAD_DOWN},
    {TIDE_PAD_dpad_left, GLFW_GAMEPAD_BUTTON_DPAD_LEFT},
    {TIDE_PAD_dpad_right, GLFW_GAMEPAD_BUTTON_DPAD_RIGHT},
};

_Static_assert(COUNT_OF(pad_buttons) == TIDE_PAD_COUNT, "every gamepad button needs GLFW's");

static GLFWwindow *window;
static bool vulkan; // Vulkan is open on it
static int pixel_width = 1, pixel_height = 1; // The framebuffer's, as of when it last had a size
static double wheel_x, wheel_y;               // Since the last tide_window_mouse_state
static bool paste_asked;

// What's held, and what was pressed since it was last asked about: a key or
// button pressed and released between two frames reads as held for one, so
// taps aren't lost when frames are slow. (GLFW's sticky keys would also hold
// every key a frame past its release.)
static int16_t key_of[GLFW_KEY_LAST + 1]; // 1 + GLFW's key's tide_key, or 0 for none
static bool keys_held[TIDE_KEY_COUNT], keys_tapped[TIDE_KEY_COUNT];
static uint32_t mouse_held, mouse_tapped; // Bits in tide_mouse's order

// Characters typed and not yet taken: more than fit are dropped.
static uint32_t typed[256];
static unsigned typed_start, typed_count;

static bool pasting; // Taking the clipboard's text, which it may hold none of

// The cursor's lock (see tide_window_cursor_lock): GLFW's disabled cursor,
// which is hidden, kept in the window, and moves a position of GLFW's own
// that has no screen's edge to stop at.
static tide_cursor cursor;                // Whether the game asks for it, and the player took it back (cursor.h)
static bool locked;                       // The window holds it
static double locked_x, locked_y;         // Where the cursor was when it was locked, which it's said to stay at
static double moved_from_x, moved_from_y; // GLFW's own position for it as of the last tide_window_mouse_state

static void on_error(const int code, const char *text)
{
    // Only while pasting: a clipboard with no text says so this way
    if (pasting && code == GLFW_FORMAT_UNAVAILABLE) return;
    fprintf(stderr, "tide: GLFW: %s (0x%X)\n", text, (unsigned)code);
}

static void on_char(GLFWwindow *from, const unsigned int codepoint)
{
    (void)from;
    if (typed_count < COUNT_OF(typed)) typed[(typed_start + typed_count++) % COUNT_OF(typed)] = codepoint;
}

static void on_scroll(GLFWwindow *from, const double x, const double y)
{
    (void)from;
    wheel_x += x;
    wheel_y += y;
}

static void on_key(GLFWwindow *from, const int key, const int scancode, const int action, const int mods)
{
    (void)from, (void)scancode;
    // Escape gives the player the cursor back, and another key takes it again (cursor.h)
    if (action == GLFW_PRESS) tide_cursor_key(&cursor, key == GLFW_KEY_ESCAPE);
    if (key == GLFW_KEY_V && action == GLFW_PRESS && (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER))) paste_asked = true;
    if (key < 0 || key > GLFW_KEY_LAST || !key_of[key]) return;
    const int ours = key_of[key] - 1;
    if (action == GLFW_PRESS) keys_held[ours] = keys_tapped[ours] = true;
    else if (action == GLFW_RELEASE) keys_held[ours] = false; // GLFW releases what's held when the window loses focus
}

static void on_mouse_button(GLFWwindow *from, const int button, const int action, const int mods)
{
    (void)from, (void)mods;
    if (action == GLFW_PRESS) tide_cursor_click(&cursor); // Takes the cursor again, if the player had it back
    // GLFW's first five are left, right, middle, and the two mice send for back and forward
    if (button < 0 || button > 4) return;
    if (action == GLFW_PRESS) mouse_held |= 1u << button, mouse_tapped |= 1u << button;
    else if (action == GLFW_RELEASE) mouse_held &= ~(1u << button);
}

// What Vulkan asks of the window (gpu_vk.h): its functions, through the
// loader GLFW found, its surface and its size.
static PFN_vkVoidFunction VKAPI_PTR instance_proc(const VkInstance instance, const char *name)
{
    return (PFN_vkVoidFunction)glfwGetInstanceProcAddress(instance, name);
}

static VkResult make_surface(const VkInstance instance, VkSurfaceKHR *surface)
{
    return glfwCreateWindowSurface(instance, window, NULL, surface);
}

static void framebuffer_size(int *width, int *height)
{
    glfwGetFramebufferSize(window, width, height);
}

#ifdef __APPLE__
// Vulkan on a Mac: a loader the system has (the Vulkan SDK's, which brings
// its validation layer), else MoltenVK, Vulkan on Metal, which tide puts
// beside every game it builds, and an app has in its bundle's Frameworks.
// GLFW is handed the one found, and makes the window's surface with it; with
// none, it looks where it does by itself, and there's no window to draw in.
static void find_vulkan(void)
{
    static void *library;
    if (library) return;
    library = dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
    char path[4096];
    uint32_t size = sizeof path;
    char *slash = !library && _NSGetExecutablePath(path, &size) == 0 ? strrchr(path, '/') : NULL;
    static const char *const beside[] = {"libMoltenVK.dylib", "../Frameworks/libMoltenVK.dylib"};
    for (size_t i = 0; slash && i < COUNT_OF(beside) && !library; i++) {
        if ((size_t)(slash + 1 - path) + strlen(beside[i]) >= sizeof path) break;
        strcpy(slash + 1, beside[i]);
        library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    }
    const PFN_vkGetInstanceProcAddr proc = library ? (PFN_vkGetInstanceProcAddr)dlsym(library, "vkGetInstanceProcAddr") : NULL;
    if (proc) glfwInitVulkanLoader(proc);
}
#endif

// A window, not yet shown, for Vulkan: no OpenGL context.
static GLFWwindow *make_window(const tide_window_desc *desc, const bool hidden)
{
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, hidden ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, hidden ? GLFW_FALSE : GLFW_TRUE);
    // Pixels are the display's logical ones (see tide/platform.h): the size
    // asked for is in those, so the window is as many times bigger as the
    // display is scaled where the system counts windows in its own pixels
    // (Windows, X11). It renders at the display's full resolution either way.
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    return glfwCreateWindow(desc->width, desc->height, desc->title ? desc->title : "", NULL, NULL);
}

// What a machine that can't draw a game is told: on stderr, and where somebody
// can see it (not in a quiet run, TIDE_HIDDEN), in a dialog of the system's.
// Linux has no dialog of its own, so the first of zenity, kdialog and xmessage
// it has shows it.
static void say_needs_vulkan(const char *why)
{
    static const char title[] = "This game can't draw";
    char text[768];
    snprintf(text, sizeof text,
             "This game needs Vulkan 1.3 to draw, and %s.\n\nUpdating the graphics driver usually brings it: "
             "any GPU from 2016 on has it with a current driver.", why);
    fprintf(stderr, "tide: %s\n", text);
    if (tide_hidden()) return;
#ifdef _WIN32
    wchar_t wide_title[64], wide_text[768];
    if (MultiByteToWideChar(CP_UTF8, 0, title, -1, wide_title, (int)COUNT_OF(wide_title)) &&
        MultiByteToWideChar(CP_UTF8, 0, text, -1, wide_text, (int)COUNT_OF(wide_text)))
        MessageBoxW(NULL, wide_text, wide_title, MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
#elif defined(__APPLE__)
    CFStringRef cf_title = CFStringCreateWithCString(NULL, title, kCFStringEncodingUTF8);
    CFStringRef cf_text = CFStringCreateWithCString(NULL, text, kCFStringEncodingUTF8);
    CFOptionFlags answer = 0;
    if (cf_title && cf_text)
        CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, NULL, NULL, NULL, cf_title, cf_text, NULL,
                                       NULL, NULL, &answer);
    if (cf_title) CFRelease(cf_title);
    if (cf_text) CFRelease(cf_text);
#else
    if (!getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY")) return;
    extern char **environ;
    char *const dialogs[][6] = {
        {"zenity", "--error", "--title", (char *)title, "--text", text},
        {"kdialog", "--title", (char *)title, "--error", text, NULL},
        {"xmessage", "-center", text, NULL, NULL, NULL},
    };
    for (size_t i = 0; i < COUNT_OF(dialogs); i++) {
        char *argv[7] = {0};
        for (int k = 0; k < 6; k++) argv[k] = dialogs[i][k];
        pid_t child = 0;
        if (posix_spawnp(&child, argv[0], NULL, NULL, argv, environ) != 0) continue;
        int status = 0;
        // A dialog program that isn't there ends at once with 127, as the shell's would
        if (waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 127) continue;
        return;
    }
#endif
}

bool tide_window_open(const tide_window_desc *desc)
{
    // In a run nobody watches (TIDE_HIDDEN), no window shows, whatever asked for it
    const bool hidden = desc->hidden || tide_hidden();
    tide_platform_driver_cache(); // Before Vulkan starts, which is when the driver reads where its cache is
    glfwSetErrorCallback(on_error);
#ifdef __APPLE__
    find_vulkan(); // Before GLFW starts, which looks for Vulkan as it does
#endif
    if (!glfwInit()) {
        fprintf(stderr, "tide: no desktop to open a window on\n");
        return false;
    }
    vulkan = false;
    if (!glfwVulkanSupported()) {
        say_needs_vulkan("this machine has no Vulkan driver (no Vulkan loader was found)");
        glfwTerminate();
        return false;
    }
    uint32_t count = 0;
    const char **extensions = glfwGetRequiredInstanceExtensions(&count);
    if (!extensions) {
        say_needs_vulkan("this machine's Vulkan can't draw in a window");
        glfwTerminate();
        return false;
    }
    window = make_window(desc, hidden);
    if (!window) {
        fprintf(stderr, "tide: no window to be had\n");
        glfwTerminate();
        return false;
    }
    const tide_vk_window vk = {instance_proc, extensions, count, make_surface, framebuffer_size, !hidden};
    vulkan = tide_gpu_vk_open(&vk, true); // Which says why on stderr where it finds no device
    if (!vulkan) {
        glfwDestroyWindow(window);
        window = NULL;
        say_needs_vulkan("this machine has no GPU whose driver has it with what Tide needs");
        glfwTerminate();
        return false;
    }

    for (size_t i = 0; i < COUNT_OF(keys); i++) key_of[keys[i].glfw] = (int16_t)(keys[i].key + 1);
    glfwSetCharCallback(window, on_char);
    glfwSetScrollCallback(window, on_scroll);
    glfwSetKeyCallback(window, on_key);
    glfwSetMouseButtonCallback(window, on_mouse_button);
    // A locked cursor moves by what the mouse itself says, where the system
    // gives it: no acceleration, which a camera turns evenly with. It only
    // applies while the cursor is locked.
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    cursor = (tide_cursor){0};
    locked = false;
#ifdef _WIN32
    tide_win32_touch_attach(glfwGetWin32Window(window));
#elif defined(__linux__)
    tide_x11_touch_attach(glfwGetX11Window(window));
#endif

    if (!hidden) {
        GLFWmonitor *monitor = glfwGetPrimaryMonitor();
        if (monitor) {
            int x = 0, y = 0, width = 0, height = 0, across = 0, down = 0;
            glfwGetMonitorWorkarea(monitor, &x, &y, &width, &height);
            glfwGetWindowSize(window, &across, &down);
            if (width > across && height > down) glfwSetWindowPos(window, x + (width - across) / 2, y + (height - down) / 2);
        }
        glfwShowWindow(window);
    }
    return true;
}

// The window, for a test that resizes it as a player would (tests/swapchain.c).
GLFWwindow *tide_glfw_window(void);
GLFWwindow *tide_glfw_window(void)
{
    return window;
}

const tide_gpu *tide_window_gpu(void)
{
    return &tide_gpu_vulkan;
}

void tide_window_close(void)
{
    if (vulkan) tide_gpu_vk_close(); // Before the window its surface is of
    vulkan = false;
#ifdef __linux__
    tide_x11_touch_detach(); // Before the window it took the touches of
#endif
    if (window) glfwDestroyWindow(window);
    window = NULL;
    glfwTerminate();
}

bool tide_window_should_close(void)
{
    return glfwWindowShouldClose(window);
}

bool tide_window_unseen(void)
{
    return glfwGetWindowAttrib(window, GLFW_ICONIFIED);
}

// A desktop's window has nothing of the system's over it.
void tide_window_safe_insets(float insets[4])
{
    insets[0] = insets[1] = insets[2] = insets[3] = 0.0f;
}

void tide_window_pixel_size(int *width, int *height)
{
    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    if (w > 0 && h > 0) pixel_width = w, pixel_height = h; // A minimized window has none
    *width = pixel_width;
    *height = pixel_height;
}

// The display's pixels per logical pixel, as the system says the window's
// contents are scaled.
static void content_scale(float *x, float *y)
{
    *x = *y = 1.0f;
    glfwGetWindowContentScale(window, x, y);
    if (!(*x > 0.0f)) *x = 1.0f;
    if (!(*y > 0.0f)) *y = 1.0f;
}

void tide_window_size(int *width, int *height)
{
    int w, h;
    float x, y;
    tide_window_pixel_size(&w, &h);
    content_scale(&x, &y);
    *width = (int)((float)w / x + 0.5f);
    *height = (int)((float)h / y + 0.5f);
    if (*width < 1) *width = 1;
    if (*height < 1) *height = 1;
}

void tide_window_present(void)
{
    if (vulkan) tide_gpu_vk_present_updating(tide_window_update_while_waiting);
    glfwPollEvents();
}

void tide_window_wait(const double seconds)
{
    // Less than the system's timers wait (Windows' take milliseconds)
    if (seconds < 0.001) {
        const double until = glfwGetTime() + seconds;
        while (glfwGetTime() < until) { }
        return;
    }
    glfwWaitEventsTimeout(seconds);
}

bool tide_window_key_held(const tide_key key)
{
    const bool held = keys_held[key] || keys_tapped[key];
    keys_tapped[key] = false;
    return held;
}

// Takes the cursor or lets it go, as the game asks and the player and the
// focus allow (cursor.h). Only a window with the focus holds the cursor: one
// that loses it (Alt+Tab) lets the cursor go, and takes it again when it has
// the focus back, if the game still asks. Escape lets it go too, until the
// player clicks on the window or presses another key.
static void follow_lock(void)
{
    // Focus alone is not permission to confine the desktop's mouse. In
    // particular, a hidden test must never acquire it, even with stale focus.
    const bool visible = !tide_hidden() && glfwGetWindowAttrib(window, GLFW_VISIBLE) &&
                         !glfwGetWindowAttrib(window, GLFW_ICONIFIED);
    const bool hold = tide_cursor_held(&cursor, glfwGetWindowAttrib(window, GLFW_FOCUSED), visible);
    if (hold == locked) return;
    if (hold) glfwGetCursorPos(window, &locked_x, &locked_y);
    glfwSetInputMode(window, GLFW_CURSOR, hold ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    locked = hold;
    glfwGetCursorPos(window, &moved_from_x, &moved_from_y);
}

void tide_window_cursor_lock(const bool lock)
{
    tide_cursor_ask(&cursor, lock);
    follow_lock();
}

void tide_window_mouse_state(tide_window_mouse *out)
{
    // The cursor is in the units the system counts windows in: logical pixels
    // on macOS, the display's own elsewhere.
    double x = 0.0, y = 0.0;
    int across = 0, down = 0, width, height;
    follow_lock(); // The focus may have changed since the game last asked, or the player pressed Escape, or clicked
    glfwGetCursorPos(window, &x, &y);
    glfwGetWindowSize(window, &across, &down);
    tide_window_size(&width, &height);
    const double scale_x = across > 0 ? (double)width / (double)across : 0.0;
    const double scale_y = down > 0 ? (double)height / (double)down : 0.0;
    out->locked = locked;
    out->moved_x = out->moved_y = 0.0f;
    if (locked) { // GLFW's position for a locked cursor goes on past the window: only how it moves means anything
        out->moved_x = (float)((x - moved_from_x) * scale_x);
        out->moved_y = (float)((y - moved_from_y) * scale_y);
        moved_from_x = x, moved_from_y = y;
        x = locked_x, y = locked_y;
    }
    out->x = (float)(x * scale_x);
    out->y = (float)(y * scale_y);
    out->wheel_x = (float)wheel_x;
    out->wheel_y = (float)wheel_y;
    wheel_x = wheel_y = 0.0;
    out->buttons = mouse_held | mouse_tapped;
    mouse_tapped = 0;
}

void tide_window_gamepad_state(tide_window_gamepad *out)
{
    *out = (tide_window_gamepad){0};
    for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST; id++) {
        GLFWgamepadstate state;
        if (!glfwJoystickIsGamepad(id) || !glfwGetGamepadState(id, &state)) continue;
        out->connected = true;
        out->left_x = state.axes[GLFW_GAMEPAD_AXIS_LEFT_X];
        out->left_y = state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];
        out->right_x = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X];
        out->right_y = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y];
        // GLFW's triggers are -1 released to 1 fully pressed
        out->left_trigger = (state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] + 1.0f) * 0.5f;
        out->right_trigger = (state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] + 1.0f) * 0.5f;
        for (size_t i = 0; i < COUNT_OF(pad_buttons); i++) {
            if (state.buttons[pad_buttons[i].glfw] == GLFW_PRESS) out->buttons |= 1u << pad_buttons[i].button;
        }
        return;
    }
}

bool tide_window_touchscreen(void)
{
#ifdef _WIN32
    return tide_win32_touchscreen();
#elif defined(__linux__)
    return tide_x11_touchscreen();
#else
    return false;
#endif
}

bool tide_window_take_touch(tide_touch_report *report)
{
#if defined(_WIN32) || defined(__linux__)
#ifdef _WIN32
    if (!tide_win32_take_touch(report)) return false;
#else
    int across = 0, down = 0; // X11's pixels, as the touches are
    glfwGetWindowSize(window, &across, &down);
    if (!tide_x11_take_touch(report, across, down)) return false;
#endif
    int width, height;
    tide_window_size(&width, &height);
    report->x *= (float)width;
    report->y *= (float)height;
    return true;
#else
    (void)report;
    return false;
#endif
}

uint32_t tide_window_take_char(void)
{
    if (typed_count == 0) return 0;
    const uint32_t c = typed[typed_start];
    typed_start = (typed_start + 1) % COUNT_OF(typed);
    typed_count--;
    return c;
}

const char *tide_window_take_paste(void)
{
    if (!paste_asked) return NULL;
    paste_asked = false;
    pasting = true;
    const char *text = glfwGetClipboardString(window);
    pasting = false;
    return text;
}

void tide_window_copy(const char *text)
{
    glfwSetClipboardString(window, text);
}

void tide_window_typing(const bool typing)
{
    (void)typing; // Desktops have their keyboard out already
}

// The program's own path, with its extension replaced by .pack: what tide
// build and tide_add_game put a game's assets in, beside it.
bool tide_window_pack_path(char path[4096])
{
#ifdef _WIN32
    const DWORD n = GetModuleFileNameA(NULL, path, 4096);
    if (!n || n >= 4096) return false;
#elif defined(__APPLE__)
    uint32_t n = 4096;
    if (_NSGetExecutablePath(path, &n) != 0) return false;
#else
    const ssize_t n = readlink("/proc/self/exe", path, 4096 - 1);
    if (n <= 0) return false;
    path[n] = '\0';
#endif
    char *dot = strrchr(path, '.');
    const char *slash = strrchr(path, '/');
    const char *backslash = strrchr(path, '\\');
    if (dot && (!slash || dot > slash) && (!backslash || dot > backslash)) *dot = '\0';
    if (strlen(path) + 6 >= 4096) return false;
    strcat(path, ".pack");
    return true;
}

uint8_t *tide_window_pack(size_t *size, uint64_t progress[2])
{
    *size = 0;
    char path[4096];
    if (!tide_window_pack_path(path)) return NULL;
    return tide_platform_read_counted(path, size, progress);
}
