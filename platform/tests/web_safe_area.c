// Web only: the page's safe area (a phone's notch and rounded corners, where
// a page asks for viewport-fit=cover), which tide.js measures from
// env(safe-area-inset-*) as an unseen element's padding, relative to the
// canvas, and the program reads as tide_platform_safe_area. The test sets
// that element's padding as the browser would, and says the page changed size.

#include <math.h>
#include <stdio.h>

#include "tide/platform.h"
#include "tide_web.h"

static int failures;

static void check(const bool ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) failures++;
}

static bool near(const float a, const float b)
{
    return fabsf(a - b) < 0.5f;
}

static int frame(void *user, const float seconds)
{
    (void)user, (void)seconds;
    static int step;
    const tide_float2 screen = tide_platform_screen_size();
    const tide_rect safe = tide_platform_safe_area();
    int code = TIDE_KEEP_RUNNING;
    switch (step++) {
    case 0:
        check(safe.x == 0.0f && safe.y == 0.0f && safe.width == screen.x && safe.height == screen.y,
              "with nothing over the page, the safe area is the whole canvas");
        check(tide_web_eval("!!document.getElementById('tide-safe-area')"), "measured from an element of the page's");
        // The canvas in the page's top left corner
        tide_web_eval("{ const c = document.querySelector('canvas'); c.style.position = 'fixed'; c.style.left = '0px';"
                      " c.style.top = '0px'; }");
        tide_web_eval("{ document.getElementById('tide-safe-area').style.padding = '30px 44px 21px 40px';"
                      " window.dispatchEvent(new Event('resize')); }");
        break;
    case 1:
        break; // The page measures as it fits the canvas, before the next frame
    case 2:
        check(near(safe.x, 40.0f) && near(safe.y, 30.0f) && near(safe.x + safe.width, screen.x)
                  && near(safe.y + safe.height, screen.y),
              "in the page's top left corner, the left notch's 40 and the status bar's 30 are over it, and nothing else");
        // ...and in its bottom right corner
        tide_web_eval("{ const c = document.querySelector('canvas'); c.style.left = (innerWidth - 300) + 'px';"
                      " c.style.top = (innerHeight - 200) + 'px'; window.dispatchEvent(new Event('resize')); }");
        break;
    case 3:
        break;
    case 4:
        check(near(safe.x, 0.0f) && near(safe.y, 0.0f) && near(safe.x + safe.width, screen.x - 44.0f)
                  && near(safe.y + safe.height, screen.y - 21.0f),
              "in its bottom right corner, the right notch's 44 and the home bar's 21");
        tide_web_eval("{ document.getElementById('tide-safe-area').style.padding = '0px';"
                      " window.dispatchEvent(new Event('resize')); }");
        break;
    case 5:
        break;
    case 6:
        check(safe.x == 0.0f && safe.y == 0.0f && safe.width == screen.x && safe.height == screen.y,
              "and with nothing over it again, the whole canvas");
        code = failures == 0 ? 0 : 1;
        break;
    }
    return code;
}

int main(void)
{
    tide_platform_open(&(tide_window_desc){.title = "web safe area", .width = 300, .height = 200, .hidden = true});
    tide_platform_run(frame, NULL);
}
