#include "build.h"

#include <ctype.h>
#include <limits.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "android.h"
#include "apk.h"
#include "assets.h"
#include "asset_sizes.h"
#include "build_report.h"
#include "common.h"
#include "compile.h"
#include "fetch.h"
#include "folders.h"
#include "install.h"
#include "json.h"
#include "libraries.h"
#include "line.h"
#include "packages.h"
#include "serve.h"
#include "sys.h"
#include "telemetry.h"
#include "toolchain.h"
#include "unity_assets.h"
#include "unity_code.h"
#include "unity_shaders.h"
#include "tide/pack.h"
#include "tide/sha256.h"
#include "tide/tweaks.h"
#include "build_threads.h"

#ifdef TIDE_EMBEDDED_CLANG
#include <zlib.h>
#endif

#ifndef TIDE_VERSION
#define TIDE_VERSION "0.0.0-dev"
#endif

static struct {
    atomic_flag lock;
    char label[1024];
    char stage[128];
    bool build_program, succeeded;
    int game_generation;
    int completed, total;
    bool percent_only; // Parsing shows a percentage; C/C++ also shows its file count.
    int64_t started;
} feedback = {.lock = ATOMIC_FLAG_INIT};
static sys_activity *build_activity;

static void lock_feedback(void)
{
    while (atomic_flag_test_and_set_explicit(&feedback.lock, memory_order_acquire)) { }
}

static void unlock_feedback(void)
{
    atomic_flag_clear_explicit(&feedback.lock, memory_order_release);
}

static void draw_feedback_locked(const bool finished, const bool retain)
{
    char label[sizeof feedback.label];
    memcpy(label, feedback.label, sizeof label);
    const int completed = feedback.completed, total = feedback.total;
    const bool percent_only = feedback.percent_only;
    const int64_t elapsed = sys_now_ms() - feedback.started;
    // Fast stages leave no transient or completed row. Diagnostics are emitted separately.
    if (elapsed < 500) return;
    enum { WIDTH = 24, MARKER = 4, TRAVEL = WIDTH - MARKER, LABEL_WIDTH = 48 };
    char bar[WIDTH + 1];
    memset(bar, ' ', WIDTH);
    if (finished || total) {
        const int filled = finished ? WIDTH : completed * WIDTH / total;
        for (int i = 0; i < WIDTH; i++) bar[i] = i < filled ? '=' : i == filled ? '>' : ' ';
    } else {
        const int frame = (int)((elapsed / 100) % (TRAVEL * 2));
        const int at = frame <= TRAVEL ? frame : TRAVEL * 2 - frame;
        memcpy(bar + at, "====", MARKER);
    }
    bar[WIDTH] = '\0';
    char text[96];
    if (total && percent_only) snprintf(text, sizeof text, "[%s] %3d%%  %.1fs", bar, completed * 100 / total, (double)elapsed / 1000.0);
    else if (total) snprintf(text, sizeof text, "[%s] %3d%%  %d/%d  %.1fs", bar, completed * 100 / total,
                        completed, total, (double)elapsed / 1000.0);
    else snprintf(text, sizeof text, "[%s] %.1fs", bar, (double)elapsed / 1000.0);
    if (finished || retain) {
        char summary[384];
        if (finished) snprintf(summary, sizeof summary, "%-*.*s [%s] 100%%  in %.1fs", LABEL_WIDTH, LABEL_WIDTH, feedback.stage, bar, (double)elapsed / 1000.0);
        else snprintf(summary, sizeof summary, "%-*.*s %s", LABEL_WIDTH, LABEL_WIDTH, feedback.stage, text);
        line_clear();
        line_draw(summary);
        line_end();
    } else {
        char aligned[256];
        snprintf(aligned, sizeof aligned, "%-*.*s %s", LABEL_WIDTH, LABEL_WIDTH, label, text);
        line_draw(aligned);
    }
}

static void draw_build_feedback(void *user, const bool done)
{
    (void)user;
    lock_feedback();
    if (done) {
        // An error keeps its last observed progress.
        draw_feedback_locked(feedback.succeeded, true);
    } else draw_feedback_locked(false, false);
    unlock_feedback();
}

// Nested build steps share one display; the scope which starts it ends it.
static bool begin_build_feedback(void)
{
    if (build_activity || !sys_is_terminal()) return false;
    (void)diag_colored(); // Before stderr capture: preserve terminal diagnostics.
    feedback.stage[0] = '\0';
    feedback.percent_only = false;
    feedback.build_program = false;
    feedback.game_generation = 0;
    snprintf(feedback.label, sizeof feedback.label, "Preparing build");
    feedback.completed = feedback.total = 0;
    feedback.started = sys_now_ms();
    build_activity = sys_activity_begin(draw_build_feedback, NULL);
    return build_activity != NULL;
}

static void end_build_feedback(const bool succeeded)
{
    lock_feedback();
    feedback.succeeded = succeeded;
    unlock_feedback();
    sys_activity *activity = build_activity;
    build_activity = NULL;
    sys_activity_end(activity);
}

// Call with the feedback lock held. Detail changes within a stage keep its timer and row.
static void feedback_stage(const char *stage)
{
    if (strcmp(feedback.stage, stage) == 0) return;
    if (*feedback.stage) draw_feedback_locked(true, false);
    snprintf(feedback.stage, sizeof feedback.stage, "%s", stage);
    feedback.stage[0] = (char)toupper((unsigned char)feedback.stage[0]);
    feedback.started = sys_now_ms();
    feedback.completed = feedback.total = 0;
    feedback.percent_only = false;
}

// A step of the build: `step` in its report and redirected output, and `shown` (or `step`) in the terminal's
// display, a capital first, as its stages' labels are (tide_progress, build_progress).
static void build_step_shown(const char *step, const char *shown)
{
    build_report_stage(step);
    if (build_activity) {
        lock_feedback();
        char label[sizeof feedback.stage];
        snprintf(label, sizeof label, "%s", shown ? shown : step);
        label[0] = (char)toupper((unsigned char)label[0]);
        feedback_stage(label);
        snprintf(feedback.label, sizeof feedback.label, "%s", feedback.stage);
        unlock_feedback();
        return;
    }
    if (sys_is_terminal()) return;
    fprintf(stderr, "tide: %s\n", step);
    fflush(stderr);
}

static void build_step(const char *step)
{
    build_step_shown(step, NULL);
}

static void tide_progress(const char *stage, const char *detail, const int completed, const int total)
{
    if (!build_activity) return;
    // Keep the filename visible even when the source is an absolute path.
    if (detail) {
        for (const char *p = detail; *p; p++) {
            if (*p == '/' || *p == '\\') detail = p + 1;
        }
    }
    lock_feedback();
    if (strcmp(stage, "Running build code") == 0)
        feedback.build_program = detail && strcmp(detail, "making its program") == 0;
    if (strcmp(stage, "Checking Tide") == 0) feedback.build_program = false;
    if (strcmp(stage, "Generating C") == 0) {
        stage = feedback.build_program ? "Generating C for the asset build program"
              : ++feedback.game_generation == 1 ? "Generating game C" : "Generating asset data and finalizing game C";
    }
    const char *group = stage;
    // codegen reports packing and generation several times within this one program build.
    if (feedback.build_program) group = "Preparing asset build program";
    if (strcmp(stage, "Running build code") == 0 && !feedback.build_program) {
        group = detail ? "Compiling asset build program" : "Running asset build program";
        stage = group;
        detail = NULL;
    }
    // Checking imports assets as declarations are visited: keep those interleaved notifications together.
    if (strcmp(stage, "Checking Tide") == 0 || strcmp(stage, "Importing asset") == 0)
        group = "Checking Tide and importing assets";
    if (!feedback.build_program && strcmp(stage, "Packing asset") == 0) group = "Packing assets";
    feedback_stage(group);
    snprintf(feedback.label, sizeof feedback.label, "%s%s%s", stage, detail && *detail ? ": " : "", detail ? detail : "");
    // Other compiler counts cover importing plus packing, rather than this stage alone.
    feedback.completed = strcmp(stage, "Parsing Tide") == 0 ? completed : 0;
    feedback.total = strcmp(stage, "Parsing Tide") == 0 ? total : 0;
    feedback.percent_only = true;
    unlock_feedback();
}

static void build_progress(const int completed, const int total, const char *files)
{
    lock_feedback();
    feedback_stage("Compiling C/C++");
    snprintf(feedback.label, sizeof feedback.label, "%s%s%s", *files ? "Compiled C/C++" : "Compiling C/C++",
             *files ? ": " : "", files);
    feedback.completed = completed;
    feedback.total = total;
    feedback.percent_only = false; // Files
    unlock_feedback();
}

// A growable argv for sys_run, ending with NULL.
typedef struct args {
    const char **items;
    int count;
    int cap;
} args;

static void arg(args *a, const char *s)
{
    if (a->count + 2 > a->cap) {
        a->cap = a->cap * 2 + 16;
        a->items = realloc(a->items, sizeof(char *) * (size_t)a->cap);
        if (!a->items) abort();
    }
    a->items[a->count++] = s;
    a->items[a->count] = NULL;
}

static void arg_list(args *a, const char *const *list)
{
    for (int i = 0; list[i]; i++) arg(a, list[i]);
}

static char *format(const char *fmt, const char *a, const char *b)
{
    const size_t n = strlen(fmt) + strlen(a) + (b ? strlen(b) : 0) + 1;
    char *out = malloc(n);
    if (!out) abort();
    snprintf(out, n, fmt, a, b ? b : "");
    return out;
}

// ---------------------------------------------------------------------------
// The game's files

typedef struct file_list {
    char **items;
    int count;
} file_list;

static void add_file(void *user, const char *path)
{
    file_list *list = user;
    list->items = realloc(list->items, sizeof(char *) * (size_t)(list->count + 1));
    if (!list->items) abort();
    const size_t n = strlen(path) + 1;
    list->items[list->count] = malloc(n);
    if (!list->items[list->count]) abort();
    memcpy(list->items[list->count++], path, n);
}

static void free_files(file_list *list)
{
    for (int i = 0; i < list->count; i++) free(list->items[i]);
    free(list->items);
    *list = (file_list){0};
}

static int path_order(const void *a, const void *b)
{
    return path_compare(*(const char *const *)a, *(const char *const *)b);
}

// The .tide files in `folder` and its subfolders, but those of games and
// packages of their own (subfolders with a tide.packages), by path; in a game
// made in Unity, not those in folders Unity leaves out (packages.h).
static file_list tide_files(const char *folder)
{
    file_list list = {0};
    char *dir = path_join(folder, "");
    folder_find_own(dir, ".tide", add_file, &list);
    folder_find_own(dir, ".tidegraph", add_file, &list); // Graphs are Tide source (notes/visual-scripting.md)
    folder_find_own(dir, ".tprefab", add_file, &list);
    if (packages_unity_assets(dir)) {
        int kept = 0;
        for (int i = 0; i < list.count; i++) {
            if (packages_unity_left_out(list.items[i] + strlen(dir))) free(list.items[i]);
            else list.items[kept++] = list.items[i];
        }
        list.count = kept;
    }
    free(dir);
    if (list.count > 0) qsort(list.items, (size_t)list.count, sizeof(char *), path_order);
    return list;
}

// The game's own files of other kinds (its C, its headers, its libraries):
// not in a hidden folder, like .tide/, where tide keeps what it makes, or
// .build/, where builds go (folder_find_own never looks in one).
typedef struct own_files {
    const char *const *extensions;
    file_list list;
} own_files;

static bool has_extension(const char *path, const char *extension)
{
    const size_t n = strlen(path);
    const size_t e = strlen(extension);
    if (n <= e) return false;
    for (size_t i = 0; i < e; i++) {
        char ch = path[n - e + i];
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a'); // STEAM_API64.LIB
        if (ch != extension[i]) return false;
    }
    return true;
}

static void add_own_file(void *user, const char *path)
{
    own_files *o = user;
    bool wanted = false;
    for (int i = 0; o->extensions[i] && !wanted; i++) wanted = has_extension(path, o->extensions[i]);
    if (wanted) add_file(&o->list, path);
}

// None for a game made in Unity's Assets folder, whose C is only ever a
// package's (packages.h): Unity's plugins are there.
static file_list own_files_of(const char *folder, const char *const *extensions)
{
    if (packages_unity_assets(folder)) return (file_list){0};
    char *dir = path_join(folder, "");
    own_files o = {extensions, {0}};
    folder_find_own(dir, "", add_own_file, &o);
    free(dir);
    return o.list;
}

static const char *const cpp_extensions[] = {".cpp", ".cc", ".cxx", NULL};
static const char *const source_extensions[] = {".c", ".cpp", ".cc", ".cxx", NULL};
static const char *const header_extensions[] = {".h", ".hpp", ".hh", ".hxx", ".inl", NULL};
static const char *const library_extensions[] = {".a", ".lib", ".so", ".dll", ".dylib", NULL};
// Whatever a build of the game reads, besides its .tide files: tide run builds
// again when one changes.
static const char *const c_side_extensions[] = {".c",   ".cpp", ".cc", ".cxx", ".h",  ".hpp", ".hh",
                                                ".hxx", ".inl", ".a",  ".lib", ".so", ".dll", ".dylib", NULL};

static bool is_cpp(const char *path)
{
    for (int i = 0; cpp_extensions[i]; i++) {
        if (has_extension(path, cpp_extensions[i])) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Packages (packages.h): those from git are downloaded the first time a build
// needs them.

// Says what's wrong with a tide.packages, as tidec says what's wrong with code.
static void report_package(void *user, const char *where, const int line, const char *message, const char *note)
{
    (void)user;
    if (line > 0) fprintf(stderr, "%s:%d: error: %s\n", where, line, message);
    else fprintf(stderr, "%s: error: %s\n", where, message);
    if (note) fprintf(stderr, "  = note: %s\n", note);
}

// In a game made in Unity, C beside its .tide files, which tide doesn't build
// there (packages.h): a warning at each such file, which Unity's Console
// opens. Other C in Assets is Unity's plugins', and nothing to say.
static void warn_unity_c(const char *folder)
{
    char *dir = path_join(folder, "");
    if (!packages_unity_assets(dir)) {
        free(dir);
        return;
    }
    file_list tides = tide_files(dir);
    file_list sources = {0};
    for (int i = 0; source_extensions[i]; i++) folder_find_own(dir, source_extensions[i], add_file, &sources);
    for (int i = 0; i < sources.count; i++) {
        const char *path = sources.items[i];
        const char *name = strrchr(path, '/');
        const size_t folder_len = name ? (size_t)(name - path) + 1 : 0;
        bool beside = false;
        for (int k = 0; k < tides.count && !beside; k++) {
            const char *other = strrchr(tides.items[k], '/');
            beside = other && (size_t)(other - tides.items[k]) + 1 == folder_len && strncmp(tides.items[k], path, folder_len) == 0;
        }
        if (!beside || packages_unity_left_out(path + strlen(dir))) continue;
        fprintf(stderr, "%s:1:1: warning: tide doesn't build this: in a Unity project, a game's C goes in a package\n",
                path + strlen(dir));
        fprintf(stderr, "  = note: put it in a folder of its own with a tide.packages that says `package Name`; that "
                        "folder is then one of the game's packages\n");
    }
    free_files(&sources);
    free_files(&tides);
    free(dir);
}

// The packages of the game in `folder`, into `out`. False after saying
// what's wrong, which includes `folder` being a package rather than a game.
static bool find_packages(const char *folder, game_packages *out)
{
    packages_free(out);
    if (!packages_resolve(folder, out, fetch_package, report_package, NULL)) {
        telemetry_fail(TELEMETRY_ERROR_PACKAGES);
        return false;
    }
    warn_unity_c(folder);
    if (out->file.name) {
        telemetry_fail(TELEMETRY_ERROR_PACKAGES);
        fprintf(stderr, "tide: %s is package %s, not a game\n", folder, out->file.name);
        fprintf(stderr, "  = note: to try it, make a game in a folder of its own whose tide.packages lists this "
                        "folder, like `..` from a folder in it\n");
        return false;
    }
    return true;
}

// Every .tide file of the game, in the order they compile: each package's,
// in the packages' order, then the game's own, each by path. `paths` holds
// the paths. NULL after saying the game has no files of its own.
static compile_input *game_inputs(const char *folder, const game_packages *packages, file_list *paths, int *count)
{
    *paths = (file_list){0};
    const char **names = malloc(sizeof(char *) * 1); // Each path's package
    if (!names) abort();
    int game_start = 0;
    for (int p = 0; p <= packages->count; p++) {
        const char *name = p < packages->count ? packages->items[p].name : NULL;
        if (!name) game_start = paths->count;
        file_list files = tide_files(name ? packages->items[p].folder : folder);
        names = realloc(names, sizeof(char *) * (size_t)(paths->count + files.count + 1));
        if (!names) abort();
        for (int i = 0; i < files.count; i++) {
            names[paths->count] = name;
            add_file(paths, files.items[i]);
        }
        free_files(&files);
    }
    // A Unity project's game may be its C# alone, which unity_assets_read adds as Unity's compile lowered it
    const bool csharp_alone = game_start == paths->count && packages_unity_assets(folder) && unity_csharp_any(folder);
    if (game_start == paths->count && !csharp_alone) {
        fprintf(stderr, "tide: there are no .tide files in %s\n", folder);
        fprintf(stderr, "  = note: a game is every .tide file in its folder; add one, like game.tide\n");
        free_files(paths);
        free(names);
        return NULL;
    }
    telemetry_sizes(paths->count - game_start, packages->count); // Sent in ranges
    compile_input *inputs = malloc(sizeof(compile_input) * (size_t)(paths->count + 1));
    if (!inputs) abort();
    for (int i = 0; i < paths->count; i++) inputs[i] = (compile_input){paths->items[i], names[i], NULL};
    free(names);
    *count = paths->count;
    return inputs;
}

char *tide_work_folder(const char *folder)
{
    char *tide_dir = path_join(folder, ".tide");
    sys_mkdirs(tide_dir);
    sys_hide(tide_dir);
    char *ignore = path_join(tide_dir, ".gitignore");
    if (!sys_exists(ignore)) sys_write_text(ignore, "# Made by tide; safe to delete.\n*\n");
    free(ignore);
    return tide_dir;
}

// Where a build with no -o puts `file`: the game's .build/, which git ignores,
// as it does .tide/. Hidden folders are no part of a game.
static char *default_output(const char *folder, const char *file)
{
    char *old = format("%s/build/%s", folder, file);
    if (sys_exists(old)) {
        fprintf(stderr, "tide: build/%s is an older tide's build: builds go in .build/ now, and build/ is part of the "
                        "game like any folder, so delete it\n", file);
    }
    free(old);
    char *dir = path_join(folder, ".build");
    sys_mkdirs(dir);
    char *ignore = path_join(dir, ".gitignore");
    if (!sys_exists(ignore)) sys_write_text(ignore, "# Made by tide; safe to delete.\n*\n");
    free(ignore);
    char *output = path_join(dir, file);
    free(dir);
    return output;
}

// Adds what a build reads of the game or package in `dir` (ending in '/') to
// `list`: its tide.packages, its .tide files and its C side, each as `under`
// (the folder's path from the game's, ending in '/' or empty) and its path
// from `dir`. What tide made itself (.tide/, .build/) is no part of a game, as
// no hidden folder is.
static void add_sources_of(file_list *list, const char *dir, const char *under)
{
    file_list found = tide_files(dir);
    file_list c = own_files_of(dir, c_side_extensions);
    for (int i = 0; i < c.count; i++) add_file(&found, c.items[i]);
    free_files(&c);
    char *packages = path_join(dir, PACKAGES_FILE);
    if (sys_exists(packages)) add_file(&found, packages);
    free(packages);
    const size_t prefix = strlen(dir);
    for (int i = 0; i < found.count; i++) {
        const char *relative = found.items[i] + prefix;
        while (*relative == '/') relative++;
        char *path = format("%s%s", under, relative);
        add_file(list, path);
        free(path);
    }
    free_files(&found);
}

// The same on every machine, whatever its file system does with case.
static int byte_order(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

char **tide_game_sources(const char *folder_arg, int *count)
{
    *count = 0;
    char *folder = path_absolute(folder_arg);
    game_packages packages = {0};
    if (!find_packages(folder, &packages)) {
        free(folder);
        return NULL;
    }
    file_list sources = {0};
    char *own = path_join(folder, "");
    add_sources_of(&sources, own, "");
    free(own);
    free(folder);
    // The packages in folders: those from git are named by their commit, and tide's own come with tide
    const char *game = packages.file.folder;
    bool ok = true;
    for (int p = 0; p < packages.count; p++) {
        const package *package = &packages.items[p];
        if (!package->line->local) continue;
        if (strncmp(package->folder, game, strlen(game)) != 0) {
            fprintf(stderr, "%s:%d: error: %s is in a folder outside the game's, so it can't be published with it\n",
                    package->listed_in, package->line->line, package->name);
            fprintf(stderr, "  = note: list it from git, by its repository and commit, or move its folder into the game's\n");
            ok = false;
            continue;
        }
        add_sources_of(&sources, package->folder, package->folder + strlen(game));
    }
    packages_free(&packages);
    if (!ok) {
        free_files(&sources);
        return NULL;
    }
    if (sources.count > 0) qsort(sources.items, (size_t)sources.count, sizeof(char *), byte_order);
    *count = sources.count;
    if (!sources.items) sources.items = calloc(1, sizeof(char *)); // A folder with nothing to send isn't this function's to refuse
    if (!sources.items) abort();
    return sources.items;
}

// The folder's name, as a window title and a file name.
static const char *game_name(const char *folder)
{
    const char *name = path_base(folder);
    return name[0] ? name : "game";
}

// `text` in a C string literal.
static void c_string(char *out, const size_t size, const char *text)
{
    size_t n = 0;
    for (const char *p = text; *p && n + 3 < size; p++) {
        if (*p == '"' || *p == '\\') out[n++] = '\\';
        out[n++] = *p;
    }
    out[n] = '\0';
}

// The window's title in a tide_run_desc: `.title = "..."` when --title gave
// one, which goes over the game's title setting, or else the game's name,
// which only stands in when the game has none.
static void title_field(char *out, const size_t size, const build_options *opts, const char *name)
{
    char escaped[512];
    c_string(escaped, sizeof escaped, opts->title ? opts->title : name);
    snprintf(out, size, "%s = \"%s\"", opts->title ? ".title" : ".game_name", escaped);
}

// The generated host: the game in a window, through tide/run.h. The same as
// tide_add_game's (cmake/Tide.cmake).
static bool write_main(const char *path, const build_options *opts, const char *name)
{
    if (opts->managed) return sys_write_text(path, "#include \"game.h\"\n#include \"tide/managed_run.h\"\n");
    if (opts->server) {
        char server[1024], escaped[512];
        c_string(escaped, sizeof escaped, name);
        snprintf(server, sizeof server,
                 "// Generated by tide. Do not edit.\n#include \"game.h\"\n#include \"tide/server_run.h\"\n"
                 "int main(int argc, char **argv) { return tide_server_run(argc, argv, \"%s-server\"); }\n", escaped);
        return sys_write_text(path, server);
    }
    char title[600];
    title_field(title, sizeof title, opts, name);
    char text[1024];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit.\n"
             "#include \"game.h\"\n"
             "#include \"tide/run.h\"\n"
             "\n"
             "int main(int argc, char **argv)\n"
             "{\n"
             "    tide_run(&(tide_run_desc){%s, .stats = %s, .stats_open = %s, .debug_views = %s, .argc = argc,\n"
             "                              .argv = argv});\n"
             "}\n",
             title, opts->stats ? "true" : "false", opts->stats_open ? "true" : "false",
             opts->debug_views ? "true" : "false");
    return sys_write_text(path, text);
}

// ---------------------------------------------------------------------------
// Compiler flags

// Determinism: no fast-math and no contraction.
static const char *const common_flags[] = {"-fno-fast-math", "-ffp-contract=off", "-w", NULL};
static const char *const c_flags[] = {"-std=c17", NULL};
// C++ is the language alone: tide brings no C++ runtime, so no standard
// library (its headers aren't looked for, the system's neither, so the same
// code builds on every platform), no exceptions and no RTTI. A function's
// static with a constructor is made without the runtime's lock
// (__cxa_guard_acquire).
static const char *const cpp_flags[] = {"-std=c++20",      "-nostdinc++",             "-fno-exceptions",
                                        "-fno-rtti",       "-fno-threadsafe-statics", NULL};
static const char *const debug_flags[] = {"-O0", "-g", NULL};
static const char *const engine_debug_flags[] = {"-O2", "-g", NULL};
static const char *const release_flags[] = {"-O2", "-g", NULL};
static const char *const distribution_flags[] = {"-O2", "-DNDEBUG", NULL};
// Optimization is independent of symbols, assertions and shipping policy.
// Only -O0..3 reach this field; none relax floating-point rules.
static void build_flags(args *a, const build_options *opts, const bool engine)
{
    arg_list(a, opts->distribution ? distribution_flags : opts->release ? release_flags
                     : engine ? engine_debug_flags : debug_flags);
    if (opts->optimization) arg(a, opts->optimization);
}

// These compile flags are part of every object's stamp. The link runs on
// every build, so changing its collection policy cannot reuse an old program.
static const char *const release_sections[] = {"-ffunction-sections", "-fdata-sections", NULL};

#ifdef _WIN32
// Windows games use the MinGW-w64 target, whose C runtime comes with tide (as
// in cmake/mingw-toolchain.cmake): Microsoft's can't be redistributed. Its C
// library is the UCRT, part of Windows, so games need no DLLs of their own.
// The package holds exactly these libraries (platform/CMakeLists.txt).
#define NATIVE_TARGET "--target=x86_64-w64-windows-gnu"
#define NATIVE_RUNTIME "mingw"
// GLFW, in the platform layer, loads Vulkan's loader at run time.
static const char *const native_libs[] = {"-lmingw32", "-lmingwex", "-lmoldname", "-lmsvcrt", "-lkernel32",
                                          "-luser32", "-lgdi32", "-lshell32", "-ladvapi32", "-lws2_32",
                                          "-lsecur32", "-lole32", NULL};
#define EXE_SUFFIX ".exe"
#define LIBRARY_SUFFIX ".dll"
#elif defined(__APPLE__)
// What GLFW, in the platform layer, links on macOS, and Security, for TLS to
// the relay.
static const char *const native_libs[] = {"-framework", "Cocoa", "-framework", "IOKit", "-framework", "CoreFoundation",
                                          "-framework", "Security", "-framework", "AudioToolbox", "-framework", "CoreAudio",
                                          NULL};
#define EXE_SUFFIX ""
#define LIBRARY_SUFFIX ".dylib"
#else
// GLFW, in the platform layer, loads X11 and Vulkan's loader at run time, so
// games link neither.
static const char *const native_libs[] = {"-lm", "-lpthread", "-ldl", "-lrt", NULL};
#define EXE_SUFFIX ""
#define LIBRARY_SUFFIX ".so"
#endif

// Web builds: clang's own wasm target, with threads, and the package's
// wasi-libc (as in cmake/wasi-toolchain.cmake and TideFlags.cmake). The page's
// JavaScript implements the GL functions the platform imports (the only
// functions a program may leave undefined: see page_imports_flag), and makes
// the memory, which it shares with workers when it can.
// Threads are spelled out (-pthread, --shared-memory) for an installed clang
// older than tide's, which doesn't take them from the target's name.
static const char *const web_link_flags[] = {"-Wl,-z,stack-size=1048576", "-Wl,--import-memory",
                                             "-Wl,--export-memory",       "-Wl,--shared-memory",
                                             "-Wl,--max-memory=4294967296", NULL};

// The target, when it isn't the system's: its C library comes with tide, in
// <root>/<runtime>/sysroot, and its compiler runtime is passed by path, since
// clang looks for it in its own installation.
typedef struct target {
    const char *flag;   // --target=..., or NULL for the system's
    char *sysroot_flag; // --sysroot=...
    char *builtins;     // The compiler runtime
} target;

static target build_target;

static bool find_target(const char *root, const build_options *opts)
{
    const char *runtime = NULL;
    if (opts->android) return true; // Each of its CPUs, as it's built (build_android)
    if (opts->ios) return true;     // Compiled by the Xcode project its sources go to (tide_unity_ios)
    if (opts->web) {
        build_target.flag = opts->managed ? "--target=wasm32-wasip1" : "--target=wasm32-wasip1-threads";
        runtime = "wasi";
    }
#ifdef NATIVE_TARGET
    else {
        build_target.flag = NATIVE_TARGET;
        runtime = NATIVE_RUNTIME;
    }
#endif
    if (!runtime) return true;
    char *dir = path_join(root, runtime);
    build_target.sysroot_flag = format("--sysroot=%s/sysroot", dir, NULL);
    build_target.builtins = opts->web ? path_join(dir, "libclang_rt.builtins.a")
                                      : path_join(dir, "libclang_rt.builtins-x86_64.a");
    const bool found = sys_exists(build_target.builtins);
    if (!found) {
        fprintf(stderr, "tide: this installation can't build %s games: %s is missing\n", opts->web ? "web" : "native",
                dir);
        fprintf(stderr, "  = note: reinstall tide, or for a build of this repo package the %s preset too\n",
                opts->web ? "web-package" : "mingw-release");
    }
    free(dir);
    return found;
}

// ---------------------------------------------------------------------------
// A build: what it needs, found once

typedef struct build {
    const char *root;
    const build_options *opts;
    bool library; // For interactive `tide run`: the game is a library, which a host reloads (see tide/host.h)
    int abi;      // For Android: which of its CPUs is being built (android_abis)
    char *folder;
    const char *name;
    char *include;
    char *compiler;
    char *wasm_ld; // Web builds with an installed clang
    char *cache;   // <folder>/.tide/<configuration>
    uint64_t headers; // The installed headers, which every compiled file can include
    int jobs;         // How many files compile at once
    bool engine_built;
    bool generated_lto; // The current generated manifest contains ThinLTO partitions.
    // The game's own code starts compiling as soon as a generate has written it (game_written), into `early`:
    struct compiles *early;   // ...the build's list, NULL for a generate that compiles nothing ahead
    const char *early_gen;    // ...the generated files' folder
    char *early_object;       // ...game.c's object, NULL for a build that waits for the generate to end
    file_list early_queued;   // ...and the files looked at this way, by name: queue_game leaves them be
    game_info info; // Its settings, from its last generate
    sb externs;     // ...and the C function of each of its extern functions, a line each
    file_list engine;       // The engine's objects
    game_packages packages; // Found again by each build of the game
    file_list sources;      // The .tide files its last generate compiled: what a notified run looks at (game_stamp)
    char *unity_map;        // With opts->unity_assets: the map of its UnityEngine.Source numbers, from its last generate (unity_assets.h)
    char *outline;          // With opts->unity: what its last generate declared (print_outline), for outline.json
    char *shaders;          // ...and its shaders, each a name and its WGSL, NUL after each (unity_shaders.h)
    char *views;            // A debug native build's: its generate's folder, where tidec wrote game.natvis and game_lldb.py
    size_t shaders_size;
} build;

static uint64_t header_stamp(const char *folder);
static uint64_t hash_text(uint64_t h, const char *text);

// By default game code stays unoptimized for debugging and the engine uses O2.
// Explicit optimization overrides preserve the selected mode's diagnostics.
static void config_flags(args *a, const build *b, const bool cpp, const bool engine)
{
    if (b->opts->server) arg(a, "-DTIDE_SERVER_BUILD=1");
    if (build_target.flag) {
        arg(a, build_target.flag);
        arg(a, build_target.sysroot_flag);
    }
    if (b->opts->web) {
        if (!b->opts->managed) arg(a, "-pthread");
        arg(a, "-msimd128"); // WebAssembly's SIMD, the same on every machine (not relaxed SIMD)
    }
    arg_list(a, cpp ? cpp_flags : c_flags);
    arg_list(a, common_flags);
    build_flags(a, b->opts, engine);
    // Every type the game declares, for its debug views: a type only the generated plumbing names
    // (a list's element, a map's entry) would otherwise be left out with the plumbing's debug info.
    // No columns: generated C's would point into .tide lines at places that mean nothing there.
    if (!b->opts->distribution && !engine) {
        arg(a, "-fno-eliminate-unused-debug-types");
        arg(a, "-gno-column-info");
    }
    if (b->opts->release || b->opts->server) arg_list(a, release_sections);
    // A library's code works wherever it's loaded, and Android's games are libraries.
    // On Linux and Android, a function whose locals take more than a page
    // touches each page as it makes room for them (-fstack-clash-protection):
    // a stack that runs out, as recursion with no end does, then ends at its
    // guard page, and never past it in memory that's something else's.
    // Windows' targets check big frames by themselves.
#if !defined(_WIN32) && !defined(__APPLE__)
    if (b->library || b->opts->android) arg(a, "-fPIC");
    if (!b->opts->web) arg(a, "-fstack-clash-protection");
#else
    if (b->opts->android) {
        arg(a, "-fPIC");
        arg(a, "-fstack-clash-protection");
    }
#endif
#ifdef _WIN32
    // Debug info Visual Studio's debugger reads, in a .pdb next to the game.
    if (!b->opts->web && !b->opts->android && !b->opts->distribution) arg(a, "-gcodeview");
#endif
}

// The C compiler: an installed clang, or tide itself as `tide cc` when clang
// is built in (compiler/cli/llvm).
static void arg_compiler(args *a, const char *compiler)
{
    arg(a, compiler);
#ifdef TIDE_EMBEDDED_CLANG
    arg(a, "cc");
#endif
}

// One line with everything that decides the engine objects, and the game's
// C and C++ ones, so a change in any of it rebuilds them.
static void c_defines(args *a, const build *b)
{
    for (int i = 0; i < b->opts->define_count; i++) {
        arg(a, "-D");
        arg(a, b->opts->defines[i]);
    }
}

static char *stamp_of(const build *b, const bool engine, const bool defines)
{
    args a = {0};
    config_flags(&a, b, false, engine);
    if (defines) c_defines(&a, b);
    arg_list(&a, cpp_flags);
    // clang also reads header paths and the macOS SDK from its environment.
    // Changing those must not reuse objects compiled against other headers.
    static const char *const names[] = {"SDKROOT", "CPATH", "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH",
                                      "MACOSX_DEPLOYMENT_TARGET"};
    char *environment[sizeof names / sizeof names[0]];
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        const char *value = getenv(names[i]);
        environment[i] = format("%s=%s", names[i], value);
        arg(&a, environment[i]);
        arg(&a, value ? "set" : "unset");
    }
    size_t n = strlen(b->compiler) + strlen(TIDE_VERSION) + 40;
    for (int i = 0; i < a.count; i++) n += strlen(a.items[i]) + 1;
    char *stamp = malloc(n);
    if (!stamp) abort();
    snprintf(stamp, n, "%s %s %016llx %016llx", TIDE_VERSION, b->compiler,
             (unsigned long long)sys_file_stamp(b->compiler), (unsigned long long)b->headers);
    for (int i = 0; i < a.count; i++) {
        strcat(stamp, " ");
        strcat(stamp, a.items[i]);
    }
    free(a.items);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) free(environment[i]);
    return stamp;
}

// ---------------------------------------------------------------------------
// C++ with no runtime: what the compiler or the linker said for want of one,
// explained. clang's own words go to the terminal as they are; a link that
// failed runs once more for them as text, and a compile's are kept as it runs.

// What the program `argv` says, errors too. To free().
static char *said(const char *const *argv)
{
    const size_t size = 1u << 16;
    char *text = malloc(size);
    if (!text) abort();
    if (sys_capture_all(argv, text, size) == -1) text[0] = '\0';
    return text;
}

static bool says_any(const char *text, const char *const *words)
{
    for (int i = 0; words[i]; i++) {
        if (strstr(text, words[i])) return true;
    }
    return false;
}

#define NO_RUNTIME                                                                                                     \
    "a game's C++ builds with no C++ runtime: no standard library, exceptions or RTTI. Code that needs them comes "   \
    "as a prebuilt library behind a C API"

// C's headers, which C++ also has under names of its own: <cstdint> is <stdint.h>.
static const char *const c_headers[] = {"assert", "ctype",  "errno",  "fenv",   "float",  "inttypes", "limits", "locale",
                                        "math",   "setjmp", "signal", "stdarg", "stddef", "stdint",   "stdio",  "stdlib",
                                        "string", "time",   "uchar",  "wchar",  "wctype", NULL};

// Whether a header that wasn't found is the C++ standard library's: those
// have no extension and no folder, like <vector>.
static bool standard_header(const char *name, const size_t len)
{
    for (size_t i = 0; i < len; i++) {
        if (!islower((unsigned char)name[i]) && !isdigit((unsigned char)name[i]) && name[i] != '_') return false;
    }
    return len > 0;
}

// A C++ file that didn't compile, by what the compiler said (`text`): a header
// of the standard library, which isn't there, or exceptions or RTTI, which
// are off.
static void explain_cpp_compile(const char *text)
{
    bool note = false;
    static const char not_found[] = "' file not found";
    for (const char *at = text; (at = strstr(at, not_found)); at += sizeof not_found - 1) {
        const char *name = at;
        while (name > text && name[-1] != '\'') name--;
        const size_t len = (size_t)(at - name);
        if (name == text || !standard_header(name, len)) continue;
        const char *c_header = NULL;
        for (int i = 0; c_headers[i] && !c_header; i++) {
            if (name[0] == 'c' && strlen(c_headers[i]) == len - 1 && memcmp(c_headers[i], name + 1, len - 1) == 0) {
                c_header = c_headers[i];
            }
        }
        fprintf(stderr, "tide: <%.*s> is the C++ standard library's, which tide doesn't have\n", (int)len, name);
        if (c_header) fprintf(stderr, "  = note: include <%s.h>, C's header for the same\n", c_header);
        else note = true;
    }
    if (strstr(text, "with exceptions disabled")) {
        fprintf(stderr, "tide: a game's C++ builds without exceptions\n");
        note = true;
    }
    if (strstr(text, "requires -frtti")) {
        fprintf(stderr, "tide: a game's C++ builds without RTTI, so without typeid and dynamic_cast\n");
        note = true;
    }
    if (note) fprintf(stderr, "  = note: " NO_RUNTIME "\n");
}

// A link that failed for want of the C++ runtime: new and delete, which the
// game's C++ can define itself, or what a prebuilt library was built to need.
static void explain_cpp_link(const char *text)
{
    static const char *const allocation[] = {"operator new", "operator delete", "_Znw", "_Zna", "_Zdl", "_Zda", NULL};
    static const char *const runtime[] = {"std::",       "__cxa_guard_", "__cxa_throw",   "__cxa_begin_catch",
                                          "__cxa_allocate_exception",    "__gxx_personality", "_Unwind_",
                                          "typeinfo for", "__dynamic_cast", "__cxxabiv1", NULL};
    if (says_any(text, allocation)) {
        fprintf(stderr, "tide: the game's C++ uses new or delete, which tide has no C++ runtime to define\n");
        fprintf(stderr, "  = note: define the ones the linker names in one of the game's .cpp files, over malloc and "
                        "free, like `void *operator new(size_t size) { return malloc(size); }` and `void operator "
                        "delete(void *p) noexcept { free(p); }`. A class with a virtual destructor uses delete too\n");
    }
    if (strstr(text, "__cxa_pure_virtual")) {
        fprintf(stderr, "tide: a class with a pure virtual function needs __cxa_pure_virtual, which tide has no C++ "
                        "runtime to define\n");
        fprintf(stderr, "  = note: define it in one of the game's .cpp files: `extern \"C\" void __cxa_pure_virtual() "
                        "{ abort(); }`\n");
    }
    if (says_any(text, runtime)) {
        fprintf(stderr, "tide: a library the game links needs the C++ runtime, which tide doesn't have\n");
        fprintf(stderr, "  = note: " NO_RUNTIME ": build the library without them (-fno-exceptions, -fno-rtti, "
                        "-fno-threadsafe-statics, and no standard library), or bring it as a .dll, .so or .dylib, "
                        "which has its runtime with it\n");
    }
}

// ---------------------------------------------------------------------------
// Compiling: a build's files, several at a time
//
// The files a build has to compile are listed first, in the order tide
// compiles them (the engine's, the game's generated C, its own C, then each
// package's), and then compiled as many at once as the machine has
// processors. What that leaves is what compiling them one after another in
// that order leaves:
// - What the compilers say is kept, and said a file at a time in the files'
//   order, up to the first file that didn't compile. Nothing is said for the
//   files after that one.
// - No file after that one is started once it's known, and the files before
//   it all compile. The ones already on their way finish, and keep what they
//   made: an object is good for its source whatever else failed.
// So a build that fails says the same thing every time, whichever compiler
// was the quicker.

typedef struct compile_job {
    args a;           // The compiler's command line
    char *made[4];    // ...and the parts of it made for this file
    bool cpp;
    bool first;       // Started ahead of its turn: the game's own code, which takes the longest
    bool engine;      // One of the engine's files, which have one stamp for them all (compiles.engine_stamp)
    int64_t size;     // Start large engine and generated files early
    char *stamp_path; // The file that says what the object was made of, NULL for a file with none of its own:
    char *stamp;      // gone while the file compiles, so a compile that's cut short leaves no object that passes, and written once it has
    bool started;
    bool done;
    double began; // When it started, for a build's report (build_report.h)
    int code;   // The compiler's exit code; -1 if it couldn't start
    char *said; // What it said
} compile_job;

typedef struct compiles {
    compile_job *items;
    int count;
    int cap;
    char *engine_stamp_path; // Written once each of the engine's files listed here has compiled; NULL when none is
    char *engine_stamp;
    bool engine_queued;
    sys_process *running[SYS_AT_ONCE];
    int job_of[SYS_AT_ONCE];
    int running_count;
} compiles;

static char *copy_text(const char *text)
{
    return format("%s", text, NULL);
}

// Lists one C or C++ file to compile; `gen`, the generated files' folder, may
// be NULL. `optimized` takes the engine's flags (O2 in a debug build) for a
// file that isn't the engine's own: a package's C, the generated plumbing.
static compile_job *queue_compile_as(compiles *list, const build *b, const char *source, const char *object, const char *gen,
                                     const bool engine, const bool optimized)
{
    if (list->count == list->cap) {
        list->cap = list->cap * 2 + 64;
        list->items = realloc(list->items, sizeof(compile_job) * (size_t)list->cap);
        if (!list->items) abort();
    }
    compile_job *job = &list->items[list->count++];
    *job = (compile_job){.cpp = is_cpp(source), .engine = engine, .size = engine ? sys_file_size(source) : 0};
    job->made[0] = copy_text(source);
    job->made[1] = copy_text(object);
    job->made[2] = format("-I%s", b->include, NULL);
    job->made[3] = gen ? format("-I%s", gen, NULL) : NULL;
    arg_compiler(&job->a, b->compiler);
    arg(&job->a, "-c");
    arg(&job->a, job->made[0]);
    arg(&job->a, "-o");
    arg(&job->a, job->made[1]);
    arg(&job->a, job->made[2]);
    if (job->made[3]) arg(&job->a, job->made[3]);
    config_flags(&job->a, b, job->cpp, optimized);
    // The compiler's words are kept until its file's turn, so it can't see
    // that they're for a terminal: it's told. No part of an object's stamp.
    if (diag_colored()) {
        arg(&job->a, "-fcolor-diagnostics");
#ifdef _WIN32
        arg(&job->a, "-fansi-escape-codes"); // As escape sequences, which a pipe carries, not calls to the console
#endif
    }
    return job;
}

static compile_job *queue_compile(compiles *list, const build *b, const char *source, const char *object, const char *gen,
                                  const bool engine)
{
    return queue_compile_as(list, b, source, object, gen, engine, engine);
}

static void free_compiles(compiles *list)
{
    // Generation can fail while independent engine compiles are in flight.
    // Join their output readers before freeing commands or returning to a watcher.
    for (int i = 0; i < list->running_count; i++) sys_kill(list->running[i]);
    for (int i = 0; i < list->count; i++) {
        compile_job *job = &list->items[i];
        for (size_t m = 0; m < sizeof job->made / sizeof job->made[0]; m++) free(job->made[m]);
        free(job->a.items);
        free(job->stamp_path);
        free(job->stamp);
        free(job->said);
    }
    free(list->items);
    free(list->engine_stamp_path);
    free(list->engine_stamp);
    *list = (compiles){0};
}

// The next file before `stop`: explicitly prioritized jobs first, then larger
// engine and generated sources, then the remaining files in order. Diagnostics keep their
// original order independently. -1 when none is left.
static int next_compile(const compiles *list, const int stop)
{
    int next = -1;
    for (int i = 0; i < stop; i++) {
        const compile_job *job = &list->items[i];
        if (job->started) continue;
        if (job->first) return i;
        if (next < 0 || job->size > list->items[next].size) next = i;
    }
    return next;
}

static void start_compiles(compiles *list, const int at_once, int *stop)
{
    while (list->running_count < at_once) {
        const int next = next_compile(list, *stop);
        if (next < 0) break;
        compile_job *job = &list->items[next];
        job->started = true;
        job->began = build_report_clock_ms();
        if (job->stamp_path) sys_remove(job->stamp_path);
        sys_process *process = sys_start_kept(job->a.items);
        if (!process) {
            job->done = true;
            job->code = -1;
            *stop = next;
            continue;
        }
        list->running[list->running_count] = process;
        list->job_of[list->running_count++] = next;
    }
}

// Says what the compilers of the files that are done said, in the files'
// order: `shown` is how many have had their turn, which stops at the first
// that didn't compile.
static void show_compiles(const build *b, compiles *list, int *shown)
{
    while (*shown < list->count && list->items[*shown].done) {
        compile_job *job = &list->items[*shown];
        if (job->said) {
            // As the compiler would have printed it: a line ends once, and
            // stderr ends each as the system does.
            char *to = job->said;
            for (const char *from = job->said; *from; from++) {
                if (from[0] != '\r' || from[1] != '\n') *to++ = *from;
            }
            *to = '\0';
            fputs(job->said, stderr);
        }
        if (job->code == -1) {
            fprintf(stderr, "tide: couldn't start %s; check that the compiler exists and can run on this machine\n", b->compiler);
        }
        else if (job->code > 0 && job->cpp) explain_cpp_compile(job->said ? job->said : "");
        if (job->code != 0) {
            *shown = list->count; // Nothing after it has a turn
            return;
        }
        (*shown)++;
    }
}

// A file that compiled, in a build's report: from the game's folder or the installation's where it's in one.
static void report_compiled(const build *b, const compile_job *job)
{
    if (!build_report_current()) return;
    const char *source = job->made[0];
    const char *const bases[] = {b->folder, b->root};
    for (size_t i = 0; i < sizeof bases / sizeof bases[0]; i++) {
        const size_t n = strlen(bases[i]);
        if (n && strncmp(source, bases[i], n) == 0 && (source[n] == '/' || source[n] == '\\')) {
            source += n + 1;
            break;
        }
    }
    build_report_compiled(source, build_report_clock_ms() - job->began, job->engine);
}

static void report_reused(void)
{
    build_report *r = build_report_current();
    if (r) r->reused++;
}

// Compiles the files listed, and empties the list. False once it has said
// what's wrong with the first that didn't compile.
static bool run_compiles(build *b, compiles *list)
{
    const bool own_feedback = begin_build_feedback();
    if (list->count) build_report_stage("compiling C/C++");
    int completed = 0;
    const bool terminal = build_activity != NULL;
    if (list->count && terminal) build_progress(0, list->count, "");
    else if (list->count) {
        fprintf(stderr, "tide: compiling %d C/C++ files (%d jobs)\n", list->count, b->jobs > 0 ? b->jobs : 1);
        fflush(stderr);
    } else build_step("C/C++ objects are up to date");
    int stop = list->count; // Files from here on aren't started: the first that failed
    int shown = 0;
    int engine_left = 0;
    for (int i = 0; i < list->count; i++) {
        engine_left += list->items[i].engine;
        if (list->items[i].done && list->items[i].code != 0 && i < stop) stop = i;
    }
    const int at_once = b->jobs > 0 ? b->jobs : 1;
    for (;;) {
        start_compiles(list, at_once, &stop);
        show_compiles(b, list, &shown);
        if (list->running_count == 0) break;
        int code = 1;
        char *text = NULL;
        const int ended = sys_wait_any(list->running, list->running_count, &code, &text);
        if (ended < 0) {
            fprintf(stderr, "tide: the system couldn't wait for the compiler\n");
            stop = -1;
            break;
        }
        const int which = list->job_of[ended];
        compile_job *job = &list->items[which];
        list->running_count--;
        list->running[ended] = list->running[list->running_count];
        list->job_of[ended] = list->job_of[list->running_count];
        job->done = true;
        job->code = code;
        job->said = text;
        if (code != 0) {
            if (which < stop) stop = which;
            continue;
        }
        if (job->stamp_path) sys_write_text(job->stamp_path, job->stamp);
        report_compiled(b, job);
        if (job->engine && --engine_left == 0) {
            sys_write_text(list->engine_stamp_path, list->engine_stamp);
            b->engine_built = true;
        }
        completed++;
        if (terminal) build_progress(completed, list->count, path_base(job->made[0]));
        else {
            fprintf(stderr, "tide: compiled [%d/%d] %s\n", completed, list->count, path_base(job->made[0]));
            fflush(stderr);
        }
    }
    const bool ok = stop == list->count;
    if (own_feedback) end_build_feedback(ok);
    if (!ok) telemetry_fail(TELEMETRY_ERROR_C);
    free_compiles(list);
    return ok;
}

// Finds the compiler and makes the game's .tide folder. False after saying
// what's wrong.
static bool setup(build *b, const char *root, const build_options *opts, const bool library)
{
    b->root = root;
    b->opts = opts;
    b->library = library;
    b->folder = path_absolute(opts->folder);
    b->name = game_name(b->folder);
    b->include = path_join(root, "include");
    char *run_h = path_join(b->include, "tide/run.h");
    if (!sys_exists(run_h)) {
        fprintf(stderr, "tide: the engine files aren't next to tide, in %s\n", root);
        fprintf(stderr, "  = note: run `tide upgrade`, which installs them again, or for a build of this repo run "
                        "`cmake --install` first\n");
        return false;
    }
    free(run_h);
    // An upgrade that stopped partway leaves files of two versions, which
    // build nothing that works.
    if (!tide_installation_whole(root, TIDE_VERSION)) {
        fprintf(stderr, "tide: the installation in %s isn't whole: an upgrade of it stopped partway\n", root);
        fprintf(stderr, "  = note: run `tide upgrade`, which installs it again\n");
        return false;
    }

#ifdef TIDE_EMBEDDED_CLANG
    char *bin = sys_exe_dir();
    b->compiler = path_join(bin, "tide" EXE_SUFFIX);
    free(bin);
#ifdef __APPLE__
    // macOS's headers and libraries come with Apple's command line tools,
    // which clang finds through SDKROOT.
    if (!opts->web && !opts->ios && !find_macos_sdk()) {
        fprintf(stderr, "tide: building for macOS needs Apple's command line tools\n");
        fprintf(stderr, "  = note: install them with `xcode-select --install`\n");
        return false;
    }
#endif
#else
    // An iOS player's sources are compiled elsewhere: this machine needs no compiler for them
    b->compiler = opts->ios ? format("%s", "clang", NULL) : opts->web ? find_web_clang() : find_clang();
    if (!b->compiler) {
        fprintf(stderr, "tide: clang isn't installed, and tide needs it to build games\n");
        fprintf(stderr, "  = note: install LLVM (https://github.com/llvm/llvm-project/releases), add it to PATH, "
                        "or set LLVM_ROOT\n");
        return false;
    }
    if (opts->web) {
        b->wasm_ld = find_wasm_ld(b->compiler);
        if (!b->wasm_ld) {
            fprintf(stderr, "tide: web builds need wasm-ld, the WebAssembly linker, and it isn't next to clang\n");
            fprintf(stderr, "  = note: LLVM's releases include it; on Linux install your distribution's lld, and on "
                            "macOS `brew install llvm lld`\n");
            return false;
        }
    }
#endif
    if (!find_target(root, opts)) return false;
    b->headers = header_stamp(b->include);
    // Files compile as many at once as the machine has processors, or as
    // TIDE_JOBS says: for a machine short of memory, and for measuring.
    b->jobs = sys_processors();
    const char *asked = sys_env("TIDE_JOBS");
    if (asked) {
        char *end = NULL;
        const long jobs = strtol(asked, &end, 10);
        if (end == asked || *end || jobs < 1) {
            fprintf(stderr, "tide: TIDE_JOBS is '%s', which isn't how many files to compile at once\n", asked);
            fprintf(stderr, "  = note: set it to a whole number from 1 up, or leave it unset for as many as the machine has "
                            "processors\n");
            return false;
        }
        b->jobs = jobs > SYS_AT_ONCE ? SYS_AT_ONCE : (int)jobs;
    }
    if (b->jobs > SYS_AT_ONCE) b->jobs = SYS_AT_ONCE;

    // Everything tide makes goes in <folder>/.tide/<configuration>.
    char *tide_dir = tide_work_folder(b->folder);
    char config[32];
    snprintf(config, sizeof config, "%s-%s%s", opts->managed ? "managed" : opts->server ? "server" : opts->web ? "web" : opts->android ? "android" : opts->ios ? "ios" : "native",
             opts->distribution ? "distribution" : opts->release ? "release" : "debug",
             opts->optimization ? opts->optimization : "");
    b->cache = path_join(tide_dir, config);
    free(tide_dir);
    if (opts->scene) {
        const uint64_t identity = hash_text(0xCBF29CE484222325ull, opts->scene);
        char selected[40];
        snprintf(selected, sizeof selected, "startup-%016llx", (unsigned long long)identity);
        char *cache = path_join(b->cache, selected);
        free(b->cache);
        b->cache = cache;
    }
    sys_mkdirs(b->cache);
    return true;
}

static bool build_setup(build *b, const char *root, const build_options *opts, const bool library)
{
    build_step("preparing build");
    if (setup(b, root, opts, library)) return true;
    telemetry_fail(TELEMETRY_ERROR_SETUP);
    return false;
}

// ---------------------------------------------------------------------------
// Engine objects, compiled once per configuration and kept

typedef struct engine_build {
    const build *b;
    const char *out_dir;
    bool rebuild;
    compiles *list;
    file_list objects;
} engine_build;

static void queue_engine_file(void *user, const char *source)
{
    engine_build *e = user;
    char name[512];
    snprintf(name, sizeof name, "%s.o", path_base(source));
    char *object = path_join(e->out_dir, name);
    if (e->rebuild || sys_mtime(object) < sys_mtime(source)) {
        queue_compile(e->list, e->b, source, object, NULL, true);
    } else report_reused();
    add_file(&e->objects, object);
    free(object);
}

// Lists the engine's files that have to compile: all of them when tide, the
// compiler or the flags changed, and otherwise those changed since their
// objects were made. Once for a list.
static void queue_engine(build *b, compiles *list)
{
    if (list->engine_queued) return;
    list->engine_queued = true;
    if (b->engine_built) {
        for (int i = 0; i < b->engine.count; i++) report_reused();
        return;
    }
#if !defined(_WIN32) && !defined(__APPLE__)
    // Objects for a library have flags of their own (config_flags): kept apart,
    // so running and building don't rebuild each other's.
    char *engine_dir = path_join(b->cache, b->library ? "engine-pic" : "engine");
#else
    char *engine_dir = path_join(b->cache, "engine");
#endif
    sys_mkdirs(engine_dir);
    char *stamp_path = path_join(engine_dir, "stamp");
    char *engine_src = path_join(b->root, "src/engine/");
    // Private headers affect engine objects alone; game and user C objects
    // keep their ordinary public-header stamp.
    char *common_stamp = stamp_of(b, true, false);
    char private_headers[17];
    snprintf(private_headers, sizeof private_headers, "%016llx", (unsigned long long)header_stamp(engine_src));
    char *stamp = format("%s %s", common_stamp, private_headers);
    free(common_stamp);
    char *old_stamp = sys_read_file(stamp_path, NULL);
    engine_build engine = {b, engine_dir, !old_stamp || strcmp(old_stamp, stamp) != 0, list, {0}};
    const int listed = list->count;
    folder_find(engine_src, ".c", queue_engine_file, &engine);
    free(engine_src);
    free_files(&b->engine);
    b->engine = engine.objects;
    if (list->count == listed) {
        b->engine_built = true; // Nothing of it to compile: its stamp stands
        free(stamp_path);
        free(stamp);
    } else {
        // Some objects may be replaced before a later compile fails. Reverting
        // sources, headers or flags must not make that partial rebuild look
        // complete: the stamp is back once every file listed has compiled.
        sys_remove(stamp_path);
        list->engine_stamp_path = stamp_path;
        list->engine_stamp = stamp;
    }
    free(old_stamp);
    free(engine_dir);
}

// ---------------------------------------------------------------------------
// The game's C: the .c and .cpp files in its folder, which define its extern
// functions, and the prebuilt libraries there that were built for the target
// (see libraries.h).

typedef struct c_side {
    file_list objects; // Its .c and .cpp files, compiled
    file_list link;    // Its libraries for the target, as the linker takes them
    file_list dynamic; // ...those the program loads as it starts, which go next to it
    file_list names;   // On Android, the name each of those goes in the app by
    file_list unsure;  // On Android, ELF libraries for its CPU left out as Linux's
} c_side;

static void free_game_c(c_side *c)
{
    free_files(&c->objects);
    free_files(&c->link);
    free_files(&c->dynamic);
    free_files(&c->names);
    free_files(&c->unsure);
}

// Android's CPUs, in android_abis' order
static const unsigned android_cpus[ANDROID_ABIS] = {LIB_ARM64, LIB_X64};

static lib_platform target_platform(const build *b)
{
    if (b->opts->web) return LIB_WEB;
    if (b->opts->android) return LIB_ANDROID;
#ifdef _WIN32
    return LIB_WINDOWS;
#elif defined(__APPLE__)
    return LIB_MACOS;
#else
    return LIB_LINUX;
#endif
}

static unsigned target_cpu(const build *b)
{
    if (b->opts->web) return LIB_WASM32;
    if (b->opts->android) return android_cpus[b->abi];
#if defined(_WIN32) || defined(__x86_64__)
    return LIB_X64; // Windows games are always x86-64 (NATIVE_TARGET)
#elif defined(__aarch64__) || defined(__arm64__)
    return LIB_ARM64;
#else
    return LIB_OTHER_CPU;
#endif
}

// A second, as sys_time and sys_file_written count
#ifdef _WIN32
#define SYS_TIME_SECOND 10000000ull
#else
#define SYS_TIME_SECOND 1000000000ull
#endif

static uint64_t hash_text(uint64_t h, const char *text)
{
    for (const char *p = text; *p; p++) h = (h ^ (uint8_t)*p) * 0x100000001B3ull;
    return h;
}

// A file's path and its stamp, which changes whenever it does.
static uint64_t hash_file(const uint64_t h, const char *path)
{
    return (hash_text(h, path) ^ sys_file_stamp(path)) * 0x100000001B3ull;
}

static uint64_t header_stamp(const char *folder)
{
    file_list headers = own_files_of(folder, header_extensions);
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < headers.count; i++) h = hash_file(h, headers.items[i]);
    free_files(&headers);
    return h;
}

// Lists `source` when the stamp beside `object` isn't `h`, what it would be
// compiled from, `first` for the one to start ahead of its turn, `optimized`
// for one compiled as the engine is.
static void queue_unless_stamped(const build *b, compiles *list, const char *source, const char *object, const char *gen,
                                 const uint64_t h, const bool first, const bool optimized, const bool thin, const bool lean)
{
    char stamp[32];
    snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)h);
    char *stamp_path = format("%s.stamp", object, NULL);
    char *old = sys_read_file(stamp_path, NULL);
    if (!old || strcmp(old, stamp) != 0 || !sys_exists(object)) {
        // A failed compile may leave a partial object: never reuse it, even
        // if the source is then put back exactly as it was before the failure.
        // The stamp goes as the compile starts (run_compiles).
        compile_job *job = queue_compile_as(list, b, source, object, gen, false, optimized);
        if (thin) arg(&job->a, "-flto=thin");
        if (thin || optimized) job->size = sys_file_size(source);
        // Every type the game declares is in game.o's debug info (config_flags): once is enough
        if (lean && !b->opts->distribution) arg(&job->a, "-feliminate-unused-debug-types");
        job->stamp_path = stamp_path;
        job->stamp = copy_text(stamp);
        job->first = first;
    } else {
        free(stamp_path);
        report_reused();
    }
    free(old);
}

// tidec still checks the whole game, but its files are written again even
// when their contents haven't changed. Keep generated objects by contents,
// not modification times: a C-only edit needn't compile the game or launcher.
// The generated header is shared by both, so a layout change rebuilds both.
// Lists `source` when its object isn't what it would compile to, `first` for
// the one to start ahead of its turn, `plumbing` for the generated plumbing a
// debug build compiles as the engine (splits_plumbing). False when the
// generated files aren't there to read.
static bool generated_text_stamp(const build *b, const char *source, const char *gen, const bool first, const bool plumbing,
                            const bool thin, const bool lean, uint64_t *stamp)
{
    char *text = sys_read_file(source, NULL);
    char *header_path = path_join(gen, "game.h");
    char *header = sys_read_file(header_path, NULL);
    free(header_path);
    if (!text || !header) {
        free(text);
        free(header);
        return false;
    }
    char *flags = stamp_of(b, plumbing, false);
    uint64_t h = hash_text(0xCBF29CE484222325ull, flags);
    if (thin) h = hash_text(h, "ThinLTO partitions v1");
    if (lean) h = hash_text(h, "a part of the code");
    h = hash_text(hash_text(h, source), text);
    // Only the managed reactor embeds this macro in its launcher. Ordinary
    // launchers use the game API's identity, so gameplay edits still reuse
    // their objects, as does the plumbing, whose text an edit of the game's
    // code alone leaves as it was. Every other header byte remains a cache
    // dependency.
    char *identity = (!first || plumbing) && !b->opts->managed ? strstr(header, "\n#define TIDE_SIMULATION_ID ") : NULL;
    if (identity) {
        char *end = strchr(identity + 1, '\n');
        *identity = '\0';
        h = hash_text(h, header);
        h = hash_text(h, end ? end : "");
    } else {
        h = hash_text(h, header);
    }
    free(flags);
    free(text);
    free(header);
    *stamp = h;
    return true;
}

static bool queue_generated(const build *b, compiles *list, const char *source, const char *object, const char *gen,
                            const bool first, const bool plumbing, const bool thin, const bool lean)
{
    uint64_t h = 0;
    if (!generated_text_stamp(b, source, gen, first, plumbing, thin, lean, &h)) return false;
    queue_unless_stamped(b, list, source, object, gen, h, first, plumbing, thin, lean);
    return true;
}

// The stamps of a manifest's files, each on a thread: a big game's generated C is a hundred megabytes to read and
// hash, a third of a second one file after another.
typedef struct part_stamp {
    const build *b;
    const char *gen;
    char *source;
    bool first, plumbing, thin, lean;
    bool wanted; // Not looked at already (game_written)
    bool ok;
    uint64_t stamp;
    // What the stamp was last time, for a file that is as it was then (parts_stamped): its size and time, and what
    // else the stamp is made of. A big game's plumbing is a hundred megabytes an edit of its code leaves alone.
    uint64_t file, with;
    bool known, settled;
    uint64_t known_stamp;
} part_stamp;

static void part_stamp_work(void *context, const uint32_t i)
{
    part_stamp *p = &((part_stamp *)context)[i];
    if (!p->wanted) return;
    p->file = sys_file_stamp(p->source);
    if (p->known && p->file) { // (p->known says the last file's size and time, and the rest, are these)
        p->stamp = p->known_stamp;
        p->ok = true;
        return;
    }
    const uint64_t before = sys_time();
    p->ok = generated_text_stamp(p->b, p->source, p->gen, p->first, p->plumbing, p->thin, p->lean, &p->stamp);
    // Kept for next time where a later write would show: read two seconds or more after it was written, and the
    // same file after the read as before it
    const uint64_t written = sys_file_written(p->source);
    p->settled = p->ok && written && written <= before && before - written >= 2u * SYS_TIME_SECOND
              && sys_file_stamp(p->source) == p->file;
}

// What a part's stamp is made of besides its own text: the flags it compiles with, how it's cut, and the header as
// generated_text_stamp takes it (whole, or without the simulation's identity).
static uint64_t part_stamp_with(const build *b, const part_stamp *p, const char *header, const char *header_plain)
{
    char *flags = stamp_of(b, p->plumbing, false);
    uint64_t h = hash_text(0xCBF29CE484222325ull, flags);
    free(flags);
    const char marks[] = {(char)('0' + p->thin), (char)('0' + p->lean), (char)('0' + p->first), (char)('0' + p->plumbing), 0};
    h = hash_text(hash_text(h, marks), p->source);
    return hash_text(h, (!p->first || p->plumbing) && !b->opts->managed ? header_plain : header);
}

#define PARTS_STAMPED_FILE "parts.stamped"

// Fills each wanted part's `with`, and `known` where <gen>/parts.stamped has its stamp for the file as it is now.
static void parts_stamped_read(const build *b, const char *gen, part_stamp *stamps, const int count)
{
    char *header_path = path_join(gen, "game.h");
    char *header = sys_read_file(header_path, NULL);
    free(header_path);
    if (!header) return;
    char *plain = copy_text(header);
    char *identity = strstr(plain, "\n#define TIDE_SIMULATION_ID ");
    if (identity) { // The text without that line, as generated_text_stamp hashes its two halves
        char *end = strchr(identity + 1, '\n');
        memmove(identity, end ? end : identity + strlen(identity), strlen(end ? end : "") + 1u);
    }
    for (int i = 0; i < count; i++) {
        if (stamps[i].wanted && stamps[i].source) stamps[i].with = part_stamp_with(b, &stamps[i], header, plain);
    }
    free(plain);
    free(header);
    char *path = path_join(gen, PARTS_STAMPED_FILE);
    char *text = sys_read_file(path, NULL);
    free(path);
    for (char *line = text; line && *line;) {
        char *end = strchr(line, '\n');
        if (!end) break;
        *end = 0;
        unsigned long long file = 0, with = 0, stamp = 0;
        int at = 0;
        if (sscanf(line, "%llx %llx %llx %n", &file, &with, &stamp, &at) == 3 && at > 0) {
            for (int i = 0; i < count; i++) {
                part_stamp *p = &stamps[i];
                if (!p->wanted || !p->source || p->known || p->with != with || strcmp(path_base(p->source), line + at) != 0) continue;
                // The file's size and time are asked on the thread that would read it: here only what was kept
                p->known = sys_file_stamp(p->source) == file && file != 0;
                p->known_stamp = stamp;
            }
        }
        line = end + 1;
    }
    free(text);
}

// Keeps the stamps that may be kept (part_stamp.settled, and the ones taken as kept this time), where that differs
// from what's there.
static void parts_stamped_write(const char *gen, const part_stamp *stamps, const int count)
{
    char *path = path_join(gen, PARTS_STAMPED_FILE);
    char *was = sys_read_file(path, NULL);
    size_t len = 0, room = 256;
    char *text = malloc(room);
    if (!text) abort();
    text[0] = 0;
    for (int i = 0; i < count; i++) {
        const part_stamp *p = &stamps[i];
        if (!p->wanted || !p->source || !p->ok || !(p->known || p->settled)) continue;
        const char *name = path_base(p->source);
        const size_t need = strlen(name) + 64u;
        if (len + need > room) {
            room = (len + need) * 2u;
            text = realloc(text, room);
            if (!text) abort();
        }
        len += (size_t)snprintf(text + len, room - len, "%016llx %016llx %016llx %s\n", (unsigned long long)p->file,
                                (unsigned long long)p->with, (unsigned long long)p->stamp, name);
    }
    if (!was || strcmp(was, text) != 0) sys_write_text(path, text);
    free(was);
    free(text);
    free(path);
}

// Lists the .c and .cpp files of the game, or of one of its packages
// (`package`, its name), in `folder_path` to compile into a folder of the
// cache, each one again only when it, a header in that folder, or the flags
// changed: each object has a stamp of what made it. Objects for a library are
// kept apart on Linux, as the engine's are.
static void queue_c_files(const build *b, compiles *list, const char *folder_path, const char *package, c_side *out,
                           const char *gen)
{
    file_list sources = own_files_of(folder_path, source_extensions);
    if (sources.count == 0) return;
#if !defined(_WIN32) && !defined(__APPLE__)
    char *dir = path_join(b->cache, b->library ? "c-pic" : "c");
#else
    char *dir = path_join(b->cache, "c");
#endif
    if (package) {
        char sub[512];
        snprintf(sub, sizeof sub, "packages/%s", package);
        char *base = dir;
        dir = path_join(base, sub);
        free(base);
    }
    sys_mkdirs(dir);
    // A package's C is library code, as the engine's is: a debug build keeps
    // it optimized (with symbols), and only the game's own C at -O0
    const bool library = package != NULL;
    char *flags = stamp_of(b, library, true);
    uint64_t common = hash_text(0xCBF29CE484222325ull, flags);
    free(flags);
    if (b->opts->server) {
        char *header = path_join(gen, "game.h");
        common = hash_file(common, header);
        free(header);
    }
    file_list headers = own_files_of(folder_path, header_extensions);
    for (int i = 0; i < headers.count; i++) common = hash_file(common, headers.items[i]);
    free_files(&headers);
    char *folder = path_join(folder_path, "");
    const size_t prefix = strlen(folder);
    free(folder);
    for (int i = 0; i < sources.count; i++) {
        char name[512]; // lib/noise.c: lib_noise.c.o
        snprintf(name, sizeof name, "%s.o", sources.items[i] + prefix);
        for (char *p = name; *p; p++) {
            if (*p == '/') *p = '_';
        }
        char *object = path_join(dir, name);
        char *stamp_path = format("%s.stamp", object, NULL);
        char stamp[32];
        snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)hash_file(common, sources.items[i]));
        char *old = sys_read_file(stamp_path, NULL);
        if (!old || strcmp(old, stamp) != 0 || !sys_exists(object)) {
            compile_job *job = queue_compile_as(list, b, sources.items[i], object, b->opts->server ? gen : NULL, false, library);
            c_defines(&job->a, b);
            job->stamp_path = stamp_path;
            job->stamp = copy_text(stamp);
        } else {
            free(stamp_path);
        }
        add_file(&out->objects, object);
        free(old);
        free(object);
    }
    free(dir);
    free_files(&sources);
}

// Whether a build's generated C comes in two (codegen_options.split_plumbing):
// the game's code in game.c, compiled as the game's own C is, and everything
// else in game_plumbing.c, compiled as the engine is. Only where the two
// differ: a debug build optimizes its plumbing and leaves the game's code as
// written, for its debugger.
static bool splits_plumbing(const build *b)
{
    return !b->opts->release && !b->opts->distribution && !b->opts->optimization;
}

// The game's C, and its packages'.
static void queue_game_c(const build *b, compiles *list, c_side *out, const char *gen)
{
    queue_c_files(b, list, b->folder, NULL, out, gen);
    for (int p = 0; p < b->packages.count; p++) {
        queue_c_files(b, list, b->packages.items[p].folder, b->packages.items[p].name, out, gen);
    }
}

// Lists what a build of the game is made of and isn't compiled yet: the
// engine, the game's generated C (`game_c`) and what starts it (`start_c`: its
// launcher, or its library's side of a host) into `objects`, and the game's
// own C and its packages', whose objects go in `c`.
static bool queue_game(build *b, compiles *list, const char *gen, const char *game_c, const char *start_c,
                       const file_list *objects, c_side *c)
{
    queue_engine(b, list);
    char *manifest_path = path_join(gen, "game_parts.txt");
    char *manifest = sys_read_file(manifest_path, NULL);
    free(manifest_path);
    bool ok = true;
    b->generated_lto = false;
    part_stamp *stamps = NULL;
    int stamp_count = 0, at = 0;
    if (manifest) {
        // Well-formed lines alone: the loop below says what's wrong with another
        for (const char *line = manifest; *line; line = strchr(line, '\n') ? strchr(line, '\n') + 1 : line + strlen(line)) stamp_count++;
        stamps = calloc((size_t)stamp_count + 1u, sizeof *stamps);
        if (!stamps) abort();
        int n = 0;
        for (const char *line = manifest; *line && n < stamp_count; n++) {
            const char *end = strchr(line, '\n');
            const size_t len = end ? (size_t)(end - line) : strlen(line);
            char *name = len >= 10 ? malloc(len - 3) : NULL;
            if (name) {
                memcpy(name, line + 4, len - 4);
                name[len - 4] = 0;
            }
            if (name && (line[0] == '0' || line[0] == '1') && line[1] == ' ' && (line[2] == '0' || line[2] == '1') && line[3] == ' '
                && strncmp(name, "game", 4) == 0 && has_extension(name, ".c") && !strchr(name, '/') && !strchr(name, 92)
                && !strstr(name, "..")) {
                const bool plumbing = line[0] == '1', main = strcmp(name, "game.c") == 0;
                bool early = false;
                for (int i = 0; i < b->early_queued.count; i++) early = early || strcmp(b->early_queued.items[i], name) == 0;
                stamps[n] = (part_stamp){.b = b, .gen = gen, .source = path_join(gen, name), .first = main, .plumbing = plumbing,
                                         .thin = line[2] == '1' && !splits_plumbing(b),
                                         .lean = !plumbing && !main && splits_plumbing(b), .wanted = !early};
            }
            free(name);
            line = end ? end + 1 : line + len;
        }
        parts_stamped_read(b, gen, stamps, stamp_count);
        build_threads_each((uint32_t)stamp_count, (uint32_t)(b->jobs > 0 ? b->jobs : 1), part_stamp_work, stamps);
        parts_stamped_write(gen, stamps, stamp_count);
        for (char *line = manifest; *line && ok; at++) {
            char *end = strchr(line, '\n');
            if (end) *end = '\0';
            if (strlen(line) < 10 || strncmp(line + 4, "game", 4) != 0 || !has_extension(line + 4, ".c")
                || (line[0] != '0' && line[0] != '1') || line[1] != ' '
                || (line[2] != '0' && line[2] != '1') || line[3] != ' '
                || strchr(line + 4, '/') || strchr(line + 4, '\\') || strstr(line + 4, "..")) {
                fprintf(stderr, "tide: invalid generated C manifest; rebuild the game\n");
                ok = false;
                break;
            }
            const bool plumbing = line[0] == '1', thin = line[2] == '1' && !splits_plumbing(b);
            const char *name = line + 4;
            const bool main = strcmp(name, "game.c") == 0;
            char *source = path_join(gen, name);
            char *stem = copy_text(objects->items[0]);
            if (has_extension(stem, ".o")) stem[strlen(stem) - 2] = '\0';
            char *suffix = copy_text(name + 4);
            if (has_extension(suffix, ".c")) suffix[strlen(suffix) - 2] = '\0';
            char *object = main ? copy_text(objects->items[0]) : format("%s%s.o", stem, suffix);
            free(stem);
            free(suffix);
            // A debug build's code beside game.c: its other parts, compiled as it is. (And any of them looked at
            // already, and compiling if it changed: game_written)
            bool early = false;
            for (int i = 0; i < b->early_queued.count; i++) early = early || strcmp(b->early_queued.items[i], name) == 0;
            if (!early) {
                ok = stamps[at].ok;
                if (ok) queue_unless_stamped(b, list, source, object, gen, stamps[at].stamp, main, plumbing, thin, stamps[at].lean);
            }
            if (!main) add_file(&c->objects, object);
            b->generated_lto = b->generated_lto || thin;
            free(source);
            free(object);
            line = end ? end + 1 : line + strlen(line);
        }
        for (int i = 0; i < stamp_count; i++) free(stamps[i].source);
        free(stamps);
        free(manifest);
    } else {
        fprintf(stderr, "tide: the generated C manifest for %s is missing; rebuild the game\n", game_c);
        ok = false;
    }
    if (ok) ok = queue_generated(b, list, start_c, objects->items[1], gen, false, false, false, false);
    free_files(&b->early_queued);
    if (!ok) {
        free_compiles(list);
        return false;
    }
    queue_game_c(b, list, c, gen);
    return true;
}

// Links to the ELF shared library at `path` by its name, so the program asks
// for it by name, wherever the two are put.
static void link_by_name(c_side *out, const char *path)
{
    char *dir = path_dir(path);
    char *search = format("-L%s", dir, NULL);
    char *name = format("-l:%s", path_base(path), NULL);
    add_file(&out->link, search);
    add_file(&out->link, name);
    free(dir);
    free(search);
    free(name);
}

// The pages of Android's newer phones: a library loads there when its
// segments are aligned to them (the game's own is: link_android).
#define ANDROID_PAGE_SIZE 16384

// A shared library for the Android app: linked to, and put in the app beside
// the game's library under the name that one asks for it by, which is its
// soname, or its file's name when it has none. An app's libraries are named
// lib<name>.so, one of a name for each CPU. False after saying why it can't
// go in.
static bool add_android_library(const build *b, const char *path, const lib_info *info, c_side *out)
{
    const char *name = info->name[0] ? info->name : path_base(path);
    const size_t n = strlen(name);
    if (n < 7 || strncmp(name, "lib", 3) != 0 || strcmp(name + n - 3, ".so") != 0) {
        fprintf(stderr, "tide: %s can't go in an Android app: its libraries are named lib<name>.so, and this one's "
                        "name is %s\n", path, name);
        fprintf(stderr, info->name[0] ? "  = note: that's the name it was linked with, which the game asks for it by; "
                                        "link it again with -Wl,-soname,lib<name>.so\n"
                                      : "  = note: rename the file\n");
        return false;
    }
    if (strcmp(name, "libgame.so") == 0) {
        fprintf(stderr, "tide: %s can't go in an Android app: libgame.so is the game's own library there\n", path);
        return false;
    }
    for (int i = 0; i < out->names.count; i++) {
        if (strcmp(out->names.items[i], name) != 0) continue;
        fprintf(stderr, "tide: two libraries for %s are named %s: %s and %s\n", android_abis[b->abi], name,
                out->dynamic.items[i], path);
        fprintf(stderr, "  = note: an Android app holds one library of a name for each CPU\n");
        return false;
    }
    if (info->page_size && info->page_size < ANDROID_PAGE_SIZE) {
        fprintf(stderr, "tide: warning: %s is aligned for %u KiB pages, and phones with 16 KiB pages may not load it\n",
                path, (unsigned)(info->page_size / 1024));
        fprintf(stderr, "  = note: Google Play requires apps to run on those phones; build the library with NDK r28 or "
                        "newer, or link it with -Wl,-z,max-page-size=16384\n");
    }
    add_file(&out->dynamic, path);
    add_file(&out->names, name);
    link_by_name(out, path);
    return true;
}

// The libraries in `folder` (the game's or a package's) built for the target:
// static ones (and Windows import libraries) are linked in, and dynamic ones
// are linked to and go next to the program, which finds them there (on
// Android, in the app). A library tide can't read is left out, saying so; one
// for another platform or CPU is left out quietly. False after saying why a
// library for the target can't be used.
static bool find_libraries_in(const build *b, const char *folder, c_side *out)
{
    file_list libraries = own_files_of(folder, library_extensions);
    const lib_platform platform = target_platform(b);
    const unsigned cpu = target_cpu(b);
    bool dynamic = false;
    bool ok = true;
    for (int i = 0; i < libraries.count && ok; i++) {
        const char *path = libraries.items[i];
        const lib_info info = lib_identify_file(path);
        if (info.platform == LIB_UNKNOWN) {
            fprintf(stderr, "tide: left out %s: tide can't tell which platform it was built for; supply a library built for the selected target\n", path);
            continue;
        }
        // Linux's and Android's are both ELF (see libraries.h): if the link
        // fails, one taken for Linux's may be why
        if (platform == LIB_ANDROID && info.platform == LIB_LINUX && (info.cpus & cpu)) add_file(&out->unsure, path);
        if (info.platform != platform || !(info.cpus & cpu)) continue;
        if (!info.dynamic) {
            add_file(&out->link, path);
            continue;
        }
        if (platform == LIB_ANDROID) {
            ok = add_android_library(b, path, &info, out);
            continue;
        }
        add_file(&out->dynamic, path);
        dynamic = true;
#ifdef _WIN32
        // Linked through its import library (a .lib, static above): the .dll only goes next to the game
#elif defined(__APPLE__)
        add_file(&out->link, path);
#else
        link_by_name(out, path); // So the program looks for it by name: next to itself
#endif
    }
#ifdef __APPLE__
    if (dynamic) add_file(&out->link, "-Wl,-rpath,@loader_path");
#elif !defined(_WIN32)
    if (dynamic) add_file(&out->link, "-Wl,-rpath,$ORIGIN");
#else
    (void)dynamic;
#endif
    free_files(&libraries);
    return ok;
}

// The game's libraries, and its packages'.
static bool find_libraries(const build *b, c_side *out)
{
    bool ok = find_libraries_in(b, b->folder, out);
    for (int p = 0; p < b->packages.count && ok; p++) ok = find_libraries_in(b, b->packages.items[p].folder, out);
    return ok;
}

// On a Mac, MoltenVK (Vulkan on Metal, from lib/native) goes beside the
// program too, which draws with it where the Mac has no Vulkan of its own
// (platform/desktop/glfw.c): only its slice for the game's CPU, half of the
// universal library. One already there and up to date stays.
static void place_moltenvk(const build *b, const char *dir)
{
    if (target_platform(b) != LIB_MACOS) return;
    char *from = path_join(b->root, "lib/native/libMoltenVK.dylib");
    char *to = path_join(dir, "libMoltenVK.dylib");
    size_t size = 0;
    char *data = sys_exists(from) ? sys_read_file(from, &size) : NULL;
    size_t at = 0, length = size;
    if (data && !lib_universal_slice((const unsigned char *)data, size, target_cpu(b), &at, &length)) at = 0, length = size;
    const bool current = data && sys_file_size(to) == (int64_t)length && sys_mtime(to) >= sys_mtime(from);
    if (data && !current && !sys_write_file(to, data + at, length)) {
        fprintf(stderr, "tide: can't put MoltenVK next to the game, at %s: the game can't draw where the Mac has no Vulkan of its own\n", to);
    }
    free(data);
    free(from);
    free(to);
}

// Whether `text` is a report key as the hosting service makes them: base64url
static bool report_key(const char *text)
{
    const size_t length = text ? strlen(text) : 0;
    return length >= 16 && length <= 64
           && strspn(text, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == length;
}

// crash.json beside tide-crash, for a game whose folder is linked to a hosting
// project with crash reports on (tide.deploy.json's "reports", the project's
// report key, which tide deploy keeps): where tide-crash sends a crash's
// report, and which build crashed, the program's SHA-256. A game that isn't
// linked has none, and one a build before left goes.
static void place_report_link(const build *b, const char *dir, const char *program)
{
    char *link = path_join(b->folder, "tide.deploy.json");
    char *to = path_join(dir, "crash.json");
    size_t length = 0;
    char *text = sys_exists(link) && sys_file_size(link) <= 4096 ? sys_read_file(link, &length) : NULL;
    const json *config = text ? json_parse(text, length) : NULL;
    const char *origin = json_str(json_get(config, "origin")), *key = json_str(json_get(config, "reports"));
    const bool local = origin && (strncmp(origin, "http://localhost:", 17) == 0 || strncmp(origin, "http://127.0.0.1:", 17) == 0);
    const bool linked = origin && (local || strncmp(origin, "https://", 8) == 0) && !strpbrk(origin, "\"\\\r\n")
                        && strlen(origin) < 256 && report_key(key);
    if (linked) {
        size_t size = 0;
        char *bytes = sys_read_file(program, &size);
        char build_id[65] = "";
        if (bytes) {
            uint8_t hash[32];
            tide_sha256_of(bytes, size, hash);
            for (int i = 0; i < 32; i++) snprintf(build_id + i * 2, 3, "%02x", hash[i]);
        }
        free(bytes);
        char body[512];
        snprintf(body, sizeof body, "{\n  \"origin\": \"%s\",\n  \"reports\": \"%s\",\n  \"build\": \"%s\"\n}\n", origin, key,
                 build_id);
        if (!sys_write_text(to, body)) {
            fprintf(stderr, "tide: can't write %s: this build's crashes won't be sent to %s\n", to, origin);
        }
    } else if (sys_exists(to)) {
        sys_remove(to);
    }
    json_release();
    free(text);
    free(link);
    free(to);
}

// tide-crash (from lib/native) goes beside a desktop game: what a player sees
// after it crashed, which asks to zip the crash's report for the game's makers
// (platform/crash/crash.c). Not beside `tide run`'s, whose maker has the
// terminal. One already there and up to date stays.
static void place_crash_reporter(const build *b, const char *dir)
{
    const lib_platform platform = target_platform(b);
    if (platform != LIB_WINDOWS && platform != LIB_MACOS && platform != LIB_LINUX) return;
    const char *name = platform == LIB_WINDOWS ? "tide-crash.exe" : "tide-crash";
    char *native = path_join(b->root, "lib/native");
    char *from = path_join(native, name);
    char *to = path_join(dir, name);
    const bool current = sys_file_size(to) == sys_file_size(from) && sys_mtime(to) >= sys_mtime(from);
    if (sys_exists(from) && !current) {
        size_t size = 0;
        char *data = sys_read_file(from, &size);
        if (!data || !sys_write_file(to, data, size) || !sys_make_executable(to)) {
            fprintf(stderr, "tide: can't put tide-crash next to the game, at %s: a crash will leave its report "
                            "without asking the player to send it\n", to);
        }
        free(data);
    }
    free(native);
    free(from);
    free(to);
}

// Copies the game's dynamic libraries into `dir`, next to its program. Ones
// already there and up to date stay: the running game may have them open.
static void copy_dynamic(const c_side *c, const char *dir)
{
    for (int i = 0; i < c->dynamic.count; i++) {
        const char *from = c->dynamic.items[i];
        char *to = path_join(dir, path_base(from));
        const bool current = sys_file_size(to) == sys_file_size(from) && sys_mtime(to) >= sys_mtime(from);
        if (strcmp(from, to) != 0 && !current) {
            size_t len = 0;
            char *data = sys_read_file(from, &len);
            if (!data || !sys_write_file(to, data, len)) {
                fprintf(stderr, "tide: can't copy %s next to the game, to %s\n", from, to);
            }
            free(data);
        }
        free(to);
    }
}

static void write_import(void *user, const char *name, const size_t len)
{
    fprintf(user, "%.*s\n", (int)len, name);
}

// What a web program may leave for the page to define: the functions the
// prebuilt platform layer calls and doesn't define, which are GL's, from
// tide.js. Any other function nothing defines stops the link; allowing them
// all would leave it to fail when it's called. Lists them in a file next to
// `output`, and returns the linker's flag for it, to free().
static char *page_imports_flag(const char *output, const char *platform_lib)
{
    char *dir = path_dir(output);
    char *path = path_join(dir, "page-imports.txt");
    FILE *f = fopen(path, "wb");
    if (f) {
        size_t size = 0;
        char *archive = sys_read_file(platform_lib, &size);
        if (archive) wasm_archive_imports((const unsigned char *)archive, size, "env", write_import, f);
        free(archive);
        fclose(f);
    }
    char *flag = format("--allow-undefined-file=%s", path, NULL);
    free(dir);
    free(path);
    return flag;
}

// On the web, a C function of the game's that nothing defines: natively a
// library did, of a kind the web doesn't have.
static void explain_web_externs(const char *text, const sb *externs)
{
    if (!externs->data) return;
    static const char undefined[] = "undefined symbol: ";
    bool missing = false;
    for (const char *line = externs->data; *line;) {
        const char *end = strchr(line, '\n');
        const size_t len = (size_t)(end - line);
        for (const char *at = text; (at = strstr(at, undefined));) {
            at += sizeof undefined - 1;
            if (strncmp(at, line, len) != 0 || (at[len] != '\n' && at[len] != '\r' && at[len] != '\0')) continue;
            fprintf(stderr, "tide: nothing defines the C function %.*s for the web\n", (int)len, line);
            missing = true;
            break;
        }
        line = end + 1;
    }
    if (missing) {
        fprintf(stderr, "  = note: the game's C files and WebAssembly libraries (.a) define its C functions on the web; "
                        "for one that only exists natively, write a stand-in inside '#ifdef __wasm__'\n");
    }
}

// A link that failed, explained where tide knows more than the linker says.
static void explain_link(const build *b, const char *const *argv)
{
    telemetry_fail(TELEMETRY_ERROR_LINK);
    char *text = said(argv);
    explain_cpp_link(text);
    if (b->opts->web) explain_web_externs(text, &b->externs);
    free(text);
}

// What a link is made of: its command line, and each file it names as it is
// now, but what it makes (after -o); and the debug views it puts in a .pdb.
static uint64_t link_stamp(const args *a, const build *b)
{
    uint64_t h = 0xCBF29CE484222325ull;
    for (int i = 0; i < a->count; i++) {
        h = (hash_text(h, a->items[i]) ^ 0xFFu) * 0x100000001B3ull;
        if (i == 0 || strcmp(a->items[i - 1], "-o") != 0) h = (h ^ sys_file_stamp(a->items[i])) * 0x100000001B3ull;
    }
    if (b->views) {
        char *path = path_join(b->views, "game.natvis");
        char *natvis = sys_read_file(path, NULL);
        h = hash_text(h, natvis ? natvis : "");
        free(natvis);
        free(path);
    }
    return h;
}

// The same ThinLTO policy on native, web and Android links. Cache keys include target and flags.
static void generated_lto_flags(args *a, const build *b, char **cache_flag, char **jobs_flag)
{
    if (!b->generated_lto) return;
    const build_options *opts = b->opts;
    char *lto_cache = NULL, *lto_jobs = NULL;
    arg(a, "-flto=thin");
#if !defined(__APPLE__)
    if (!opts->web) arg(a, "-fuse-ld=lld");
#endif
    char *cache = path_join(b->cache, "thinlto");
    sys_mkdirs(cache);
#if defined(__APPLE__)
    if (!opts->web && !opts->android) {
        arg(a, "-Xlinker");
        arg(a, "-cache_path_lto");
        lto_cache = copy_text(cache);
    } else
#endif
    {
        lto_cache = format("--thinlto-cache-dir=%s", cache, NULL);
    }
    arg(a, "-Xlinker");
    arg(a, lto_cache);
    char jobs[32];
    snprintf(jobs, sizeof jobs, "%d", b->jobs);
#if defined(__APPLE__)
    if (!opts->web && !opts->android) {
        arg(a, "-Xlinker");
        arg(a, "-mllvm");
        lto_jobs = format("-threads=%s", jobs, NULL);
    } else
#endif
    lto_jobs = format("--thinlto-jobs=%s", jobs, NULL);
    arg(a, "-Xlinker");
    arg(a, lto_jobs);
    free(cache);
    *cache_flag = lto_cache;
    *jobs_flag = lto_jobs;
}

// Links `objects`, the game's C (`c`, NULL for tide run's host) and the
// engine's objects into `output`: a program, with the platform layer, or with
// `shared`, a library of the game for a host to load (see tide/host.h), whose
// debug info on Windows goes in `pdb`. With `kept`, only when it would make
// something other than what it made there last time: <output>.stamp says what
// that was made of.
// Runs a link whose arguments may be more than a command line holds (Windows': 32,767 characters, which a big
// game's objects' paths pass): then they go in a file beside the output, `<output>.rsp`, that the compiler reads
// (@file), each quoted as its command line's reader takes it.
static int run_link(const char *const *items, const char *output)
{
    size_t length = 0;
    int count = 0;
    for (; items[count]; count++) length += strlen(items[count]) + 3u;
#ifdef TIDE_EMBEDDED_CLANG
    const int head = 2; // tide, cc
#else
    const int head = 1;
#endif
    if (length < 24000u || count <= head) return sys_run(items, NULL, false);
    size_t room = length * 2u + 16u, at = 0;
    char *text = malloc(room);
    if (!text) abort();
    for (int i = head; i < count; i++) {
        text[at++] = '"';
        for (const char *c = items[i]; *c;) {
#ifdef _WIN32
            // Backslashes are themselves but before a quote, or the closing one, where each is two
            size_t slashes = 0;
            while (c[slashes] == 92) slashes++;
            if (slashes) {
                const bool doubled = c[slashes] == '"' || !c[slashes];
                for (size_t k = 0; k < slashes * (doubled ? 2u : 1u); k++) text[at++] = 92;
                c += slashes;
                continue;
            }
#else
            if (*c == 92) text[at++] = 92;
#endif
            if (*c == '"') text[at++] = 92;
            text[at++] = *c++;
        }
        text[at++] = '"';
        text[at++] = 10;
    }
    text[at] = 0;
    char *file = format("%s.rsp", output, NULL);
    char *named = format("@%s", file, NULL);
    int code = -1;
    if (sys_write_text(file, text)) {
        const char *run[4] = {items[0], head == 2 ? items[1] : named, head == 2 ? named : NULL, NULL};
        code = sys_run(run, NULL, false);
    }
    free(named);
    free(file);
    free(text);
    return code;
}

static bool link_objects(const build *b, const file_list *objects, const c_side *c, const char *output,
                         const bool shared, const char *pdb, const bool kept)
{
    const build_options *opts = b->opts;
    args a = {0};
    char *natvis = b->views ? format("-Xlink=-natvis:%s/game.natvis", b->views, NULL) : NULL;
    arg_compiler(&a, b->compiler);
    if (build_target.flag) {
        arg(&a, build_target.flag);
        arg(&a, build_target.sysroot_flag);
    }
    if (shared) arg(&a, "-shared");
    char *lto_cache = NULL, *lto_jobs = NULL;
    generated_lto_flags(&a, b, &lto_cache, &lto_jobs);
    for (int i = 0; i < objects->count; i++) arg(&a, objects->items[i]);
    for (int i = 0; c && i < c->objects.count; i++) arg(&a, c->objects.items[i]);
    for (int i = 0; c && i < c->link.count; i++) arg(&a, c->link.items[i]);
    for (int i = 0; i < b->engine.count; i++) arg(&a, b->engine.items[i]);
    // The prebuilt platform layer (see platform/CMakeLists.txt). A library of
    // the game has none of it, as its host does. But for the bold weight's
    // file, which is data: a game that says Font.Bold names it in its C, and
    // the linker takes that one object out of the platform layer's library,
    // as it does for a program. A game that doesn't is linked without the
    // library, so that nothing else can come from it.
    char *lib_dir = path_join(b->root, opts->web ? "lib/web" : "lib/native");
    char *platform_lib = format("%s/lib%s.a", lib_dir, "tide_platform");
    if (!opts->managed && (!shared || b->info.bold)) arg(&a, platform_lib);
    arg(&a, "-o");
    arg(&a, output);
    build_flags(&a, opts, b->generated_lto && splits_plumbing(b));
    // Hot-reload libraries keep their public symbols and their existing link
    // policy. Standalone releases only need code reachable from their entry;
    // distributions also strip their symbols.
    if ((opts->release || opts->server) && !opts->watch && !shared) {
        if (opts->web && opts->distribution) arg(&a, "-Wl,-s"); // wasm-ld already collects unused sections.
#ifdef __APPLE__
        else if (!opts->web) arg(&a, opts->distribution ? "-Wl,-dead_strip,-S,-x,-no_exported_symbols" : "-Wl,-dead_strip");
#else
        else if (!opts->web) arg(&a, opts->distribution ? "-Wl,--gc-sections,-s" : "-Wl,--gc-sections"); // ELF and Windows' MinGW lld.
#endif
    }
    char *pdb_flag = NULL;
    char *ld_flag = NULL;
    char *imports_flag = NULL;
    if (opts->web) {
        if (opts->managed) {
            arg(&a, "-mexec-model=reactor");
            arg(&a, "-Wl,--import-memory,--export-memory,--max-memory=134217728,-z,stack-size=1048576");
        } else {
            arg_list(&a, web_link_flags);
            imports_flag = page_imports_flag(output, platform_lib);
            arg(&a, "-Xlinker"); // Not -Wl, which would split a path at its commas
            arg(&a, imports_flag);
        }
#ifndef TIDE_EMBEDDED_CLANG
        ld_flag = format("-fuse-ld=%s", b->wasm_ld, NULL); // It may be elsewhere than clang, as with Homebrew
        arg(&a, ld_flag);
#endif
    } else {
#if defined(TIDE_EMBEDDED_CLANG) && !defined(_WIN32)
        arg(&a, "-fuse-ld=lld"); // The built-in linker
#endif
#ifdef _WIN32
        arg(&a, "-fuse-ld=lld");
        // The game's natvis goes in its .pdb, which Visual Studio, VS Code, CLion and WinDbg read it from
        if (natvis) {
            arg(&a, "-Xlinker"); // Not -Wl, which would split a path at its commas
            arg(&a, natvis);
        }
        if (shared) {
            if (pdb) {
                pdb_flag = format("-Wl,--pdb=%s", pdb, NULL);
                arg(&a, pdb_flag);
            }
        } else if (!opts->distribution) {
            arg(&a, "-Wl,--pdb="); // A debug game gets its debug info in a .pdb
        } else if (!b->library && !opts->server) {
            // A distribution game opens its window without a console next to it. tide
            // run's host keeps tide's, to say what each reload did.
            arg(&a, "-Wl,--subsystem,windows");
        }
#else
        (void)pdb;
#endif
        arg_list(&a, native_libs);
    }
    // A target's C library, when it comes with tide: its libraries by name
    // (on the web, just the C library) and the compiler runtime by path.
    if (build_target.flag) {
        arg(&a, "-nodefaultlibs");
        if (opts->web) arg(&a, "-lc");
        arg(&a, build_target.builtins);
    }
    char *stamp_path = kept ? format("%s.stamp", output, NULL) : NULL;
    char stamp[32] = "";
    bool same = false;
    if (stamp_path) {
        snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)link_stamp(&a, b));
        char *old = sys_read_file(stamp_path, NULL);
        same = old && strcmp(old, stamp) == 0 && sys_exists(output) && (!pdb || sys_exists(pdb));
        free(old);
        if (!same) sys_remove(stamp_path); // A link cut short leaves nothing that passes
    }
    // A ThinLTO link optimizes the generated C's parts as a whole first, which is most of its time
    build_step_shown(same ? "linked output is up to date" : "linking",
                     !same && b->generated_lto ? "optimizing across files and linking" : NULL);
    const int code = same ? 0 : run_link(a.items, output);
    if (code == 0 && stamp_path && !same) sys_write_text(stamp_path, stamp);
    free(stamp_path);
    if (code > 0) explain_link(b, a.items);
    free(a.items);
    free(lib_dir);
    free(platform_lib);
    free(pdb_flag);
    free(ld_flag);
    free(imports_flag);
    free(natvis);
    free(lto_cache);
    free(lto_jobs);
    if (code == -1) fprintf(stderr, "tide: couldn't start %s; check that the compiler exists and can run on this machine\n", b->compiler);
    return code == 0;
}

// ---------------------------------------------------------------------------
// The web page: the package's shell, with a <script> holding the program as
// base64 and tide.js, which runs it. The same as cmake/web_page.mjs.

static char *base64(const unsigned char *data, const size_t len)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char *out = malloc((len + 2) / 3 * 4 + 1);
    if (!out) abort();
    size_t n = 0;
    for (size_t i = 0; i < len; i += 3) {
        const unsigned v = (unsigned)data[i] << 16 | (i + 1 < len ? (unsigned)data[i + 1] << 8 : 0)
                         | (i + 2 < len ? data[i + 2] : 0);
        out[n++] = digits[v >> 18 & 63];
        out[n++] = digits[v >> 12 & 63];
        out[n++] = i + 1 < len ? digits[v >> 6 & 63] : '=';
        out[n++] = i + 2 < len ? digits[v & 63] : '=';
    }
    out[n] = '\0';
    return out;
}

// The installed compiler already links zlib for LLVM. Compress embedded
// release payloads before base64: the page's release runtime accepts gzip
// and raw bytes. Development builds need no additional dependency.
static char *page_payload(const char *data, const size_t len, const bool release)
{
#ifdef TIDE_EMBEDDED_CLANG
    if (release && len && len <= UINT_MAX) {
        z_stream stream = {0};
        if (deflateInit2(&stream, 9, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) == Z_OK) {
            const uLong bound = deflateBound(&stream, (uLong)len);
            if (bound <= UINT_MAX) {
                unsigned char *compressed = malloc((size_t)bound);
                if (!compressed) abort();
                // A stable header on every host: no timestamp or host OS.
                gz_header header = {0};
                header.os = 255;
                const int header_ok = deflateSetHeader(&stream, &header);
                stream.next_in = (Bytef *)(void *)data;
                stream.avail_in = (uInt)len;
                stream.next_out = compressed;
                stream.avail_out = (uInt)bound;
                if (header_ok == Z_OK && deflate(&stream, Z_FINISH) == Z_STREAM_END && stream.total_out < len) {
                    char *encoded = base64(compressed, (size_t)stream.total_out);
                    free(compressed);
                    deflateEnd(&stream);
                    return encoded;
                }
                free(compressed);
            }
            deflateEnd(&stream);
        }
    }
#else
    (void)release;
#endif
    return base64((const unsigned char *)data, len);
}

// The first line from `from` that's `marker` alone (indented or not), or NULL.
// `after` gets the start of the line after it.
static char *marker_line(char *from, const char *marker, char **after)
{
    const size_t n = strlen(marker);
    for (char *line = from; line && *line;) {
        char *text = line;
        while (*text == ' ' || *text == '\t') text++;
        char *end = text + n;
        if (strncmp(text, marker, n) == 0 && (*end == '\n' || (*end == '\r' && end[1] == '\n'))) {
            *after = end + (*end == '\r' ? 2 : 1);
            return line;
        }
        line = strchr(line, '\n');
        if (line) line++;
    }
    return NULL;
}

// Leaves out the lines tide.js has for tide run's hot reloading, from a
// `// <tide run>` line to a `// </tide run>` one: pages made to ship don't
// have them.
static void strip_reloading(char *script)
{
    char *after_start = NULL;
    char *after_end = NULL;
    for (char *start; (start = marker_line(script, "// <tide run>", &after_start));) {
        if (!marker_line(after_start, "// </tide run>", &after_end)) return;
        memmove(start, after_end, strlen(after_end) + 1);
    }
}

// The run's arguments as JavaScript strings. Quotes, backslashes and HTML
// delimiters aren't part of its session options and are left out.
static void page_arguments(char *text, const size_t size, const char *const *args)
{
    snprintf(text, size, "Tide.arguments = [");
    for (int i = 0; args && args[i]; i++) {
        size_t at = strlen(text);
        if (at + strlen(args[i]) + 8 >= size) break;
        text[at++] = i ? ',' : ' ';
        text[at++] = '"';
        for (const char *c = args[i]; *c; c++) {
            if (*c != '"' && *c != '\\' && *c != '<' && (unsigned char)*c >= ' ') text[at++] = *c;
        }
        text[at++] = '"';
        text[at] = '\0';
    }
    strcat(text, "];\n");
}

// The page around the game: the game's own shell.html, which replaces the
// package's (its loader, its look, or none), or the package's. NULL, said,
// for one that can't be read or has no {{{ SCRIPT }}} for the program.
static char *page_shell(const char *root, const char *folder)
{
    char *own = path_join(folder, "shell.html");
    const bool custom = sys_exists(own);
    char *path = custom ? own : path_join(root, "web/shell.html");
    if (!custom) free(own);
    char *shell = sys_read_file(path, NULL);
    if (!shell) {
        if (custom) fprintf(stderr, "tide: can't read %s\n", path);
        else fprintf(stderr, "tide: the web page's files are missing from %s/web; reinstall tide\n", root);
    } else if (!strstr(shell, "{{{ SCRIPT }}}")) {
        fprintf(stderr, "tide: %s has no {{{ SCRIPT }}} where the game's script goes: put it at the end of its <body>\n",
                path);
        free(shell);
        shell = NULL;
    }
    free(path);
    return shell;
}

// The game's icon.png, as the page's icon and in the shell's loader
// (#tide-loading-logo): a <script> to put before the game's, "" for a game
// with none, NULL, said, for an icon that isn't a PNG.
static char *page_logo(const char *folder)
{
    char *path = path_join(folder, "icon.png");
    size_t size = 0;
    const bool has = sys_exists(path);
    char *png = has ? sys_read_file(path, &size) : NULL;
    char *out = NULL;
    if (!has) {
        out = format("%s", "", NULL);
    } else if (!png) {
        fprintf(stderr, "tide: can't read %s\n", path);
    } else if (size < 8 || memcmp(png, "\x89PNG\r\n\x1a\n", 8) != 0) {
        fprintf(stderr, "tide: %s isn't a PNG image\n", path);
    } else {
        char *encoded = base64((const unsigned char *)png, size);
        out = format("<script>\n{\n"
                     "    const src = 'data:image/png;base64,%s';\n"
                     "    const logo = document.getElementById('tide-loading-logo');\n"
                     "    if (logo) { logo.src = src; logo.hidden = false; }\n"
                     "    const icon = document.createElement('link');\n"
                     "    icon.rel = 'icon';\n"
                     "    icon.href = src;\n"
                     "    document.head.appendChild(icon);\n"
                     "}\n</script>\n",
                     encoded, NULL);
        free(encoded);
    }
    free(png);
    free(path);
    return out;
}

// A file of the page's beside it: the page's path with `extension` for its
// .html, or after it for a page named otherwise.
static char *page_sibling(const char *page, const char *extension)
{
    char *stem = format("%s", page, NULL);
    const size_t n = strlen(stem);
    if (n > 5 && strcmp(stem + n - 5, ".html") == 0) stem[n - 5] = '\0';
    char *file = format("%s.%s", stem, extension);
    free(stem);
    return file;
}

// Writes one of the page's files beside it, and gives the address the page
// downloads it at, which has the file's hash in its query, so a browser
// keeps it in its cache until another build changes it.
static bool page_file(const char *page, const char *extension, const char *data, const size_t size, char *url,
                      const size_t url_size)
{
    char *file = page_sibling(page, extension);
    const bool ok = sys_write_file(file, data, size);
    if (!ok) fprintf(stderr, "tide: can't write %s\n", file);
    uint8_t hash[32];
    tide_sha256_of(data, size, hash);
    // The name as an address: anything but letters, digits and -._~ escaped
    size_t at = 0;
    for (const char *c = path_base(file); *c && at + 4 < url_size; c++) {
        const unsigned char u = (unsigned char)*c;
        if (isalnum(u) || strchr("-._~", u)) url[at++] = (char)u;
        else at += (size_t)snprintf(url + at, url_size - at, "%%%02X", u);
    }
    url[at] = '\0';
    snprintf(url + at, url_size - at, "?v=%02x%02x%02x%02x%02x%02x%02x%02x", hash[0], hash[1], hash[2], hash[3],
             hash[4], hash[5], hash[6], hash[7]);
    free(file);
    return ok;
}

// The pack's pieces compressed on every processor (tide_pack_compress)
static void pack_each(const uint32_t count, void (*work)(void *context, uint32_t i), void *context)
{
    build_threads_each(count, 0u, work, context);
}

// Whether a build's pack ships compressed (tide/pack.h, A pack compressed): a release's or a distribution's,
// which is built to be handed on. A debug build's, a watched run's and a run's with no window stay as tidec
// wrote them, copied with no pass over their bytes. Managed hosting takes the pack as it is.
static bool pack_ships_compressed(const build_options *opts)
{
    return opts->release && !opts->watch && !opts->run_pack && !opts->managed && !opts->unity;
}

// The page. Split (tide build --web): the program and its pack beside it, as
// <page>.wasm and <page>.pack, which it downloads, showing how much has come,
// and a browser caches between visits. Single (--single-file): both inside
// it as base64, gzipped in a release, so it opens straight from disk. With
// `compressed_pack`, a split page's pack is compressed (a single page's is
// gzipped with the rest of it, which makes fewer bytes of the pack as it is).
static bool make_page(const char *root, const char *folder, const char *program, const char *page, const char *pack,
                      const char *const *args, const bool release, const bool single_file, const bool compressed_pack)
{
    char *script_path = path_join(root, release ? "web/tide.release.js" : "web/tide.js");
    char *shell = page_shell(root, folder);
    char *logo = shell ? page_logo(folder) : NULL;
    char *script = sys_read_file(script_path, NULL);
    free(script_path);
    size_t wasm_len = 0;
    char *wasm = sys_read_file(program, &wasm_len);
    size_t pack_len = 0;
    char *packed = pack ? sys_read_file(pack, &pack_len) : NULL; // The game's assets
    if (packed && compressed_pack && !single_file) { // The file the page downloads (tide/pack.h, A pack compressed)
        size_t compressed_len = 0;
        char *compressed = (char *)tide_pack_compress((const uint8_t *)packed, pack_len, pack_each, &compressed_len);
        free(packed);
        packed = compressed;
        pack_len = compressed_len;
    }
    const char *slot = shell ? strstr(shell, "{{{ SCRIPT }}}") : NULL;
    bool ok = false;
    FILE *f = NULL;
    if (!shell || !logo) goto done;
    if (!script || !wasm) {
        fprintf(stderr, "tide: the web page's files are missing from %s/web; reinstall tide\n", root);
        goto done;
    }
    strip_reloading(script);
    char program_url[600] = "", pack_url[600] = "";
    if (!single_file) {
        if (!page_file(page, "wasm", wasm, wasm_len, program_url, sizeof program_url)) goto done;
        if (packed && !page_file(page, "pack", packed, pack_len, pack_url, sizeof pack_url)) goto done;
        if (!packed) { // An older build's, which no page names now
            char *old = page_sibling(page, "pack");
            if (sys_exists(old)) sys_remove(old);
            free(old);
        }
    }
    f = fopen(page, "wb");
    if (!f) {
        fprintf(stderr, "tide: can't write %s\n", page);
        goto done;
    }
    fwrite(shell, 1, (size_t)(slot - shell), f);
    fputs(logo, f);
    if (single_file) {
        char *encoded = page_payload(wasm, wasm_len, release);
        fprintf(f, "<script>\nconst TIDE_PROGRAM = \"%s\";\n", encoded);
        free(encoded);
        if (packed) {
            char *pack_encoded = page_payload(packed, pack_len, release);
            fprintf(f, "const TIDE_PACK = \"%s\";\n", pack_encoded);
            free(pack_encoded);
        }
    } else {
        fprintf(f, "<script>\nconst TIDE_FILES = {\n    program: { url: \"%s\", size: %zu },\n", program_url, wasm_len);
        if (packed) fprintf(f, "    pack: { url: \"%s\", size: %zu },\n", pack_url, pack_len);
        fputs("};\n", f);
    }
    if (args && args[0]) {
        char arguments[512];
        page_arguments(arguments, sizeof arguments, args);
        fputs(arguments, f);
    }
    fprintf(f, "%s</script>", script);
    fputs(slot + strlen("{{{ SCRIPT }}}"), f);
    ok = fclose(f) == 0;
    f = NULL;
done:
    if (f) fclose(f);
    free(shell);
    free(logo);
    free(script);
    free(wasm);
    free(packed);
    return ok;
}

// ---------------------------------------------------------------------------

// Finds the game's packages and generates its C. With `layout`, the generated
// code describes the data layout too, for hot reloading.
// The files and folders the game's assets name, as the last generate left
// them in its info: freed before the next.
static void free_asset_paths(game_info *info)
{
    for (int i = 0; i < info->asset_count; i++) free(info->asset_paths[i]);
    free(info->asset_paths);
    info->asset_paths = NULL;
    info->asset_count = 0;
}

// Where the game's pack of assets lands with its generated C: game.pack in
// `gen`, or nothing for a game with no assets (tide/pack.h).
static char *pack_of(const char *gen)
{
    return path_join(gen, "game.pack");
}

static bool folder_has_c_code(const char *folder)
{
    file_list sources = own_files_of(folder, source_extensions);
    file_list libraries = own_files_of(folder, library_extensions);
    const bool found = sources.count || libraries.count;
    free_files(&sources);
    free_files(&libraries);
    return found;
}

// C and libraries can read pack entries by name without a Tide reference.
// Only a closed Tide game gives the compiler every root of its asset graph.
static bool strip_game_assets(const build *b, const bool layout)
{
    if (!b->opts->release || b->opts->watch || b->library || layout) return false;
    if (b->opts->strip_assets) return true; // The game says its C reads no asset Tide code doesn't name
    if (folder_has_c_code(b->folder)) return false;
    for (int i = 0; i < b->packages.count; i++) {
        if (folder_has_c_code(b->packages.items[i].folder)) return false;
    }
    return true;
}

static bool strip_server_assets(const build *b)
{
    if (!b->opts->server) return false;
    if (b->opts->server_strip_assets) return true;
    if (folder_has_c_code(b->folder)) return false;
    for (int i = 0; i < b->packages.count; i++) if (folder_has_c_code(b->packages.items[i].folder)) return false;
    return true;
}

// A shader of the game's as codegen checked it, for tide unity's (unity_shaders.h): its name and WGSL, a NUL after each.
static void collect_shader(void *user, const char *name, const char *wgsl)
{
    sb *o = user;
    sb_putn(o, name, strlen(name) + 1u);
    sb_putn(o, wgsl, strlen(wgsl) + 1u);
}

// Whether a build writes how debuggers show the game's values (place_debug_views): a native one with debug info.
static bool debug_views(const build_options *opts)
{
    return !opts->web && !opts->android && !opts->managed && !opts->distribution;
}

// ---------------------------------------------------------------------------
// A generate kept from one build to the next. Compiling a big game's Tide code
// and assets takes seconds though nothing changed, so a generate leaves
// <gen>/generation: what it was made of, and what tide needs of it besides the
// files. The next generate there is that one when everything is as it was:
// - its key: tide itself, the build's options, and the stamps of the game's
//   and its packages' files, the same ones a watching run looks at to build
//   again (game_stamp);
// - the files its assets name (asset_stamp), which that generate listed;
// - what tidec wrote.
// Stamps are of a file's size and last-write time, as a watching run's are.
// Not kept: a generate that said a warning (which is then said by every
// build, as before), and one with an asset from a URL (asked about at each
// build). A build that asks what a generate does (a report, asset sizes, the
// compiler's phases) generates, and leaves its record; Unity's and the
// editor's builds, whose generate gives more than its files, neither take
// nor leave one.

#define GENERATION_FILE "generation"
#define GENERATION_FORMAT "tide generation 1"

static uint64_t game_stamp(const build *b);
static uint64_t stamp_assets(char *const *paths, int count);
static void stamp_asset_file(void *user, const char *path, unsigned long long size);

// Whether a generate of this build leaves a record: one whose files are all it gives.
static bool records_generation(const build *b)
{
    const build_options *o = b->opts;
    return !o->unity && !o->unity_assets && !o->declarations;
}

// ...and whether this build takes the generate there: not one that asks what a generate does (its report, its
// assets' sizes, the compiler's phases)
static bool keeps_generation(const build *b)
{
    return records_generation(b) && !b->opts->asset_sizes && !build_report_current() && !sys_env("TIDEC_TIMES");
}

static void key_text(tide_sha256 *h, const char *text)
{
    tide_sha256_add(h, text ? text : "", strlen(text ? text : "") + 1u);
}

static void key_number(tide_sha256 *h, const uint64_t n)
{
    tide_sha256_add(h, &n, sizeof n);
}

// What a generate is made of, but its assets' files: 64 hex digits. Empty when tide can't stamp itself.
static uint64_t tweaks_stamp(const build *b);

static void generation_key(const build *b, const char *gen, const bool layout, char out[65])
{
    out[0] = '\0';
    char *tide = sys_exe_path();
    const uint64_t self = sys_file_stamp(tide);
    free(tide);
    if (!self) return;
    const build_options *o = b->opts;
    tide_sha256 h;
    tide_sha256_init(&h);
    key_text(&h, GENERATION_FORMAT);
    key_text(&h, TIDE_VERSION);
    key_number(&h, self); // Another tide is another compiler
    key_text(&h, b->root);
    key_number(&h, b->headers); // Build code's program is made with the installation's files
    key_text(&h, b->folder);
    key_text(&h, gen);
    const uint8_t flags[] = {layout, b->library, (uint8_t)b->abi, o->release, o->distribution, o->web, o->single_file,
                             o->android, o->server, o->managed, o->server_strip_assets, o->strip_assets, o->watch,
                             splits_plumbing(b), debug_views(o), strip_server_assets(b), strip_game_assets(b, layout),
                             o->dev};
    tide_sha256_add(&h, flags, sizeof flags);
    key_text(&h, o->optimization);
    key_text(&h, o->scene);
    key_number(&h, (uint64_t)o->define_count);
    for (int i = 0; i < o->define_count; i++) key_text(&h, o->defines[i]);
    key_number(&h, (uint64_t)b->packages.count);
    for (int i = 0; i < b->packages.count; i++) {
        key_text(&h, b->packages.items[i].name);
        key_text(&h, b->packages.items[i].folder); // One from git is in a folder named for its commit
    }
    key_number(&h, game_stamp(b));
    key_number(&h, tweaks_stamp(b)); // A new .tweaks file is no file the last generation watched
    uint8_t digest[32];
    tide_sha256_end(&h, digest);
    for (int i = 0; i < 32; i++) snprintf(out + i * 2, 3, "%02x", digest[i]);
}

// The stamps of what tidec writes in `gen` for tide: the header, the manifest and the parts it lists, the pack and
// the debugger's views. A file that isn't there stamps as none.
static uint64_t generated_stamp(const char *gen)
{
    static const char *const always[] = {"game.h", "game_parts.txt", "game.pack", "game.natvis", "game_lldb.py", "game.names"};
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < sizeof always / sizeof always[0]; i++) {
        char *path = path_join(gen, always[i]);
        h = hash_file(h, path);
        free(path);
    }
    char *manifest_path = path_join(gen, "game_parts.txt");
    char *manifest = sys_read_file(manifest_path, NULL);
    free(manifest_path);
    for (char *line = manifest; line && *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        if (strlen(line) > 4 && !strchr(line + 4, '/') && !strchr(line + 4, '\\')) {
            char *path = path_join(gen, line + 4);
            h = hash_file(h, path);
            free(path);
        }
        line = end ? end + 1 : line + strlen(line);
    }
    free(manifest);
    return h;
}

static void newest_file(void *user, const char *path, const unsigned long long size)
{
    (void)size;
    uint64_t *newest = user;
    const uint64_t written = sys_file_written(path);
    if (written > *newest) *newest = written;
}

// When the newest of the files the game's assets name was last written, in sys_time's units.
static uint64_t assets_newest(const build *b)
{
    uint64_t newest = 0;
    for (int i = 0; i < b->info.asset_count; i++) {
        const char *path = b->info.asset_paths[i];
        if (path[0] && path[strlen(path) - 1] == '/') folder_find_files(path, newest_file, &newest);
        else newest_file(&newest, path, 0);
    }
    return newest;
}

// A generate's record, as read: what it says its generate was made of, and what tide needs of it.
typedef struct generation {
    char *text;          // The file, which the other texts are in
    const char *key;     // generation_key's, then
    const char *assets;  // stamp_assets of its paths, as 16 hex digits
    const char *written; // generated_stamp, likewise
    const char *externs;
    game_info info;
} generation;

static void generation_free(generation *g)
{
    free(g->text);
    free_asset_paths(&g->info);
    *g = (generation){0};
}

// Leaves the record of the generate just made in `gen`. `assets` is stamp_assets of its paths, taken after it ran.
static void generation_keep(const build *b, const char *gen, const char *key, const uint64_t assets)
{
    char *path = path_join(gen, GENERATION_FILE);
    char *fresh = format("%s.new", path, NULL);
    FILE *f = fopen(fresh, "wb");
    bool ok = f != NULL;
    if (f) {
        const game_info *info = &b->info;
        const char *externs = b->externs.data ? b->externs.data : "";
        fprintf(f, "%s\n%s\n%016llx\n%016llx\n%d%d%d\n", GENERATION_FORMAT, key,
                (unsigned long long)assets,
                (unsigned long long)generated_stamp(gen), info->bold, info->microphone, info->assets_affect_match);
        const char *const texts[] = {info->simulation, info->title, info->app_id, info->version, externs};
        for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++) fprintf(f, "%zu\n%s\n", strlen(texts[i]), texts[i]);
        fprintf(f, "%d\n", info->asset_count);
        for (int i = 0; i < info->asset_count; i++) fprintf(f, "%zu\n%s\n", strlen(info->asset_paths[i]), info->asset_paths[i]);
        ok = !ferror(f);
        if (fclose(f) != 0) ok = false;
    }
    if (!ok || !sys_rename(fresh, path)) sys_remove(fresh); // Without one, the next build generates
    free(fresh);
    free(path);
}

// The record's next line, ended in place: NULL at the text's end, or for a line cut short.
static char *record_line(char **at)
{
    char *line = *at;
    char *end = strchr(line, '\n');
    if (!end) return NULL;
    *end = '\0';
    *at = end + 1;
    return line;
}

// The record's next text: a line of its length, then its bytes and a line end. NULL when it isn't there whole.
static char *record_text(char **at, const char *limit)
{
    const char *line = record_line(at);
    if (!line) return NULL;
    char *end = NULL;
    const unsigned long long n = strtoull(line, &end, 10);
    if (end == line || *end || n >= (unsigned long long)(limit - *at) || (*at)[n] != '\n') return NULL;
    char *text = *at;
    text[n] = '\0';
    *at += n + 1;
    return text;
}

// Reads the record in `gen`. False, with nothing to free, when there's none or it isn't whole.
static bool generation_read(const char *gen, generation *g)
{
    *g = (generation){0};
    char *path = path_join(gen, GENERATION_FILE);
    size_t len = 0;
    g->text = sys_read_file(path, &len);
    free(path);
    if (!g->text) return false;
    char *at = g->text;
    const char *limit = g->text + len;
    game_info *info = &g->info;
    bool ok = false;
    do {
        const char *line = record_line(&at);
        if (!line || strcmp(line, GENERATION_FORMAT) != 0) break;
        g->key = record_line(&at);
        g->assets = g->key ? record_line(&at) : NULL;
        g->written = g->assets ? record_line(&at) : NULL;
        const char *flags = g->written ? record_line(&at) : NULL;
        if (!flags || strlen(flags) != 3) break;
        info->bold = flags[0] == '1';
        info->microphone = flags[1] == '1';
        info->assets_affect_match = flags[2] == '1';
        const char *simulation = record_text(&at, limit);
        const char *title = simulation ? record_text(&at, limit) : NULL;
        const char *app_id = title ? record_text(&at, limit) : NULL;
        const char *version = app_id ? record_text(&at, limit) : NULL;
        g->externs = version ? record_text(&at, limit) : NULL;
        if (!g->externs || strlen(simulation) >= sizeof info->simulation || strlen(title) >= sizeof info->title
            || strlen(app_id) >= sizeof info->app_id || strlen(version) >= sizeof info->version) break;
        snprintf(info->simulation, sizeof info->simulation, "%s", simulation);
        snprintf(info->title, sizeof info->title, "%s", title);
        snprintf(info->app_id, sizeof info->app_id, "%s", app_id);
        snprintf(info->version, sizeof info->version, "%s", version);
        line = record_line(&at);
        char *end = NULL;
        const long count = line ? strtol(line, &end, 10) : -1;
        if (count < 0 || end == line || *end || (unsigned long long)count > (unsigned long long)(limit - at)) break;
        info->asset_paths = calloc((size_t)count + 1u, sizeof *info->asset_paths);
        if (!info->asset_paths) abort();
        ok = true;
        for (long i = 0; i < count && ok; i++) {
            const char *asset = record_text(&at, limit);
            ok = asset != NULL;
            if (ok) info->asset_paths[info->asset_count++] = copy_text(asset);
        }
    } while (false);
    if (!ok) generation_free(g);
    return ok;
}

// Whether the generate `last` records in `gen` is the one `key` asks for, its assets' files and what tidec wrote as
// they were: then `b` has what that generate gave it (its settings, its externs' names, the paths its assets name),
// and `last` is empty.
static bool generation_kept(build *b, const char *gen, const char *key, generation *last, const uint64_t assets)
{
    if (!last->text || strcmp(last->key, key) != 0) return false;
    char stamp[32];
    snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)assets);
    if (strcmp(stamp, last->assets) != 0) return false;
    snprintf(stamp, sizeof stamp, "%016llx", (unsigned long long)generated_stamp(gen));
    if (strcmp(stamp, last->written) != 0) return false;
    // The .tide files it compiled, as a generate lists them
    file_list paths = {0};
    int count = 0;
    compile_input *inputs = game_inputs(b->folder, &b->packages, &paths, &count);
    if (!inputs) return false; // Its error is said: the generate that follows says it again, and fails
    free(inputs);
    arena_reset(); // What an earlier build compiled, when a run rebuilds the game
    b->externs = (sb){0};
    sb_put(&b->externs, last->externs);
    free_asset_paths(&b->info);
    b->info = last->info;
    last->info = (game_info){0};
    free_files(&b->sources);
    b->sources = paths;
    free(b->views);
    b->views = debug_views(b->opts) ? format("%s", gen, NULL) : NULL;
    generation_free(last);
    return true;
}

// Whether the files the game's assets name stayed as they were while the generate that just ended ran: tidec read
// each at some point of it, and a record of a generate that read one before it changed would say the pack has what
// it hasn't. `last` is the record before that generate, whose paths' stamp then was `before`: with the same paths
// now, their stamp tells. Otherwise (a first generate, another asset declared) none may have been written since
// the generate started, at `started`.
// *now gets the paths' stamp as it is after the generate, for its record.
static bool assets_stayed(const build *b, const generation *last, const uint64_t before, const uint64_t started, uint64_t *now)
{
    bool same = last->text && last->info.asset_count == b->info.asset_count;
    for (int i = 0; same && i < b->info.asset_count; i++) same = strcmp(last->info.asset_paths[i], b->info.asset_paths[i]) == 0;
    *now = stamp_assets(b->info.asset_paths, b->info.asset_count);
    if (same) return before == *now;
    return assets_newest(b) < started;
}

static bool generate_sources(build *b, const char *gen, const bool layout)
{
    file_list paths;
    int count = 0;
    compile_input *inputs = game_inputs(b->folder, &b->packages, &paths, &count);
    if (!inputs) return false;
    // A Unity project's prefabs and scenes, as the prefabs tide makes of them, after the game's own files
    unity_sources unity = {0};
    if (b->opts->unity_assets) {
        // ...as the game's packages say their components are baked there, with their Tide for a Unity project (each
        // package's unity.json)
        unity_package *packages = calloc((size_t)b->packages.count + 1, sizeof *packages);
        if (!packages) abort();
        for (int i = 0; i < b->packages.count; i++) packages[i] = (unity_package){b->packages.items[i].folder, b->packages.items[i].name};
        const bool read = unity_assets_read(b->opts->unity_assets, packages, b->packages.count, &unity);
        free(packages);
        if (!read) {
            unity_sources_free(&unity);
            free(inputs);
            free_files(&paths);
            return false;
        }
        inputs = realloc(inputs, sizeof(compile_input) * (size_t)(count + unity.count + 1));
        if (!inputs) abort();
        for (int i = 0; i < unity.count; i++) inputs[count++] = (compile_input){unity.items[i].path, unity.items[i].package, unity.items[i].text};
        // ...each as tide read it, beside the build, which its messages' lines are of
        char *prefabs = b->opts->unity && b->opts->output ? path_join(b->opts->output, "prefabs") : NULL;
        if (prefabs) sys_remove_tree(prefabs);
        for (int i = 0; prefabs && i < unity.count; i++) {
            // The game's lowered C# is where its messages say already
            if (strncmp(unity.items[i].path, UNITY_CSHARP_FOLDER, strlen(UNITY_CSHARP_FOLDER)) == 0) continue;
            if (strcmp(unity.items[i].path, UNITY_SOURCE_PATH) == 0 || unity.items[i].package) {
                // The declarations its own source makes (and a package's for a Unity project), where its messages say
                // they are, which tidels reads too
                char *declared = path_join(b->opts->output, unity.items[i].path + strlen("Library/Tide/"));
                if (unity.items[i].text) sys_write_text(declared, unity.items[i].text);
                free(declared);
                continue;
            }
            char *name = format("%s.tprefab", unity.items[i].path, NULL);
            char *path = path_join(prefabs, name);
            char *dir = path_dir(path);
            sys_mkdirs(dir);
            sys_write_text(path, unity.items[i].text);
            free(dir);
            free(path);
            free(name);
        }
        free(prefabs);
    }
    tide_sha256 external;
    tide_sha256_init(&external);
    static const char *const identity_extensions[] = {".c", ".cpp", ".cc", ".cxx", ".h", ".hpp", ".hh", ".hxx", ".inl",
        ".a", ".lib", ".so", ".dll", ".dylib", NULL};
    bool has_external = false;
    for (int k = 0; k <= b->packages.count; k++) {
        const char *folder = k == b->packages.count ? b->folder : b->packages.items[k].folder;
        const char *name = k == b->packages.count ? "game" : b->packages.items[k].name;
        file_list files = own_files_of(folder, identity_extensions);
        if (files.count) qsort(files.items, (size_t)files.count, sizeof(char *), path_order);
        char *prefix = path_join(folder, "");
        for (int i = 0; i < files.count; i++) {
            size_t size;
            char *bytes = sys_read_file(files.items[i], &size);
            if (!bytes) { fprintf(stderr, "tide: cannot fingerprint %s\n", files.items[i]); free_files(&files); free(prefix); free(inputs); free_files(&paths); unity_sources_free(&unity); return false; }
            has_external = true;
            // Source checkout line endings do not change C semantics. Binary
            // libraries remain exact bytes, including every target variant.
            if (!has_extension(files.items[i], ".a") && !has_extension(files.items[i], ".lib")
                && !has_extension(files.items[i], ".so") && !has_extension(files.items[i], ".dll") && !has_extension(files.items[i], ".dylib")) {
                size_t written = 0;
                for (size_t at = 0; at < size; at++) {
                    if (bytes[at] == '\r' && at + 1u < size && bytes[at + 1u] == '\n') continue;
                    bytes[written++] = bytes[at];
                }
                size = written;
            }
            tide_sha256_add(&external, name, strlen(name) + 1u);
            const char *relative = files.items[i] + strlen(prefix);
            tide_sha256_add(&external, relative, strlen(relative) + 1u);
            uint8_t digest[32];
            tide_sha256_of(bytes, size, digest);
            tide_sha256_add(&external, digest, sizeof digest);
            free(bytes);
        }
        free(prefix);
        free_files(&files);
    }
    uint8_t external_identity[32];
    if (has_external) {
        const uint8_t mode = b->opts->distribution ? 2u : b->opts->release ? 1u : 0u;
        tide_sha256_add(&external, &mode, 1);
        // Trusted C can branch on __OPTIMIZE__; different experiments must
        // not claim the same simulation identity merely because C text matches.
        const char optimization = b->opts->optimization ? b->opts->optimization[2] : b->opts->release ? '2' : '0';
        tide_sha256_add(&external, &optimization, 1);
        // Symbols used only by trusted C still change simulation compatibility.
        for (int i = 0; i < b->opts->define_count; i++) {
            const char *symbol = b->opts->defines[i];
            tide_sha256_add(&external, symbol, strlen(symbol) + 1u);
        }
    }
    tide_sha256_end(&external, external_identity);
    arena_reset(); // What an earlier build compiled, when a run rebuilds the game
    b->externs = (sb){0};
    game_info next_info = {0};
    char *pack = pack_of(gen);
    // The game's folder is where its .tide/ is: the hashes of the files its assets name, and fetched URLs, are kept there
    sb outline = {0}, shaders = {0};
    if (b->opts->asset_sizes) asset_sizes_free(b->opts->asset_sizes); // This compile's, as each Android CPU's is the same
    free(b->views);
    b->views = debug_views(b->opts) ? format("%s", gen, NULL) : NULL;
    // Build code's program (compiler/src/build_code.h) is this machine's, whatever the game's target: built as a
    // native game's C is, with the engine's sources, and run as the game builds
    const char *build_cc[3] = {b->compiler, NULL, NULL};
#ifdef TIDE_EMBEDDED_CLANG
    build_cc[1] = "cc";
#endif
    char *engine_src = path_join(b->root, "src/engine");
#ifdef _WIN32
    char *native_sysroot = format("--sysroot=%s/" NATIVE_RUNTIME "/sysroot", b->root, NULL);
    char *native_builtins = format("%s/" NATIVE_RUNTIME "/libclang_rt.builtins-x86_64.a", b->root, NULL);
    const char *native_flags[] = {NATIVE_TARGET, native_sysroot, NULL};
    VEC(const char *) native_link = {0};
    vec_push(native_link, "-fuse-ld=lld");
    vec_push(native_link, "-nodefaultlibs");
    for (int i = 0; native_libs[i]; i++) vec_push(native_link, native_libs[i]);
    vec_push(native_link, native_builtins);
    vec_push(native_link, NULL);
    const char *const *build_libs = native_link.items;
#else
    char *native_sysroot = NULL, *native_builtins = NULL;
    const char *const *native_flags = NULL;
    VEC(const char *) native_link = {0};
#ifdef TIDE_EMBEDDED_CLANG
    vec_push(native_link, "-fuse-ld=lld");
#endif
    for (int i = 0; native_libs[i]; i++) vec_push(native_link, native_libs[i]);
    vec_push(native_link, NULL);
    const char *const *build_libs = native_link.items;
#endif
    const codegen_options codegen = {.name = "game", .out_dir = gen, .line_directives = true, .layout = layout,
                                     .split_plumbing = splits_plumbing(b), .split_own_code = true,
                                     .split_code = true, .split_code_min_bytes = 4u * 1024u * 1024u,
                                     .split_code_parts = splits_plumbing(b) ? 32 : 16, // A debug build: plain objects, more of them
                                     .split_code_part_bytes = splits_plumbing(b) ? 128u * 1024u : 512u * 1024u,
                                     .build_cc = build_cc, .build_flags = native_flags, .build_libs = build_libs,
                                     .build_include = b->include, .build_engine = engine_src,
                                     .visualizers = b->views != NULL,
                                     .embed = b->opts->unity, .externs = &b->externs,
                                     .outline_to = b->opts->unity ? &outline : NULL,
                                     .shader_out = b->opts->unity ? collect_shader : NULL, .shader_user = &shaders,
                                     .info = &next_info, .game_folder = b->folder, .pack = pack,
                                     .asset_size_out = b->opts->asset_sizes ? asset_sizes_add : NULL,
                                     .asset_size_user = b->opts->asset_sizes,
                                     .server = b->opts->server,
                                     .strip_server_assets = strip_server_assets(b),
                                     .strip_unused_assets = strip_game_assets(b, layout),
                                     .strip_names = b->opts->distribution && !b->opts->watch && !b->library && !layout,
                                     .defines = b->opts->defines, .define_count = b->opts->define_count,
                                     .external_identity = has_external ? external_identity : NULL,
                                     .scene = b->opts->scene,
                                     .declarations_only = b->opts->declarations, .dev = b->opts->dev};
    compile_set_progress(tide_progress);
    const bool ok = compile_inputs(inputs, count, &codegen, NULL);
    compile_set_progress(NULL);
    if (!ok) telemetry_fail(TELEMETRY_ERROR_COMPILE);
    free(engine_src);
    free(native_sysroot);
    free(native_builtins); // native_link is the arena's
    if (ok) {
        free_asset_paths(&b->info);
        b->info = next_info;
        free(b->unity_map);
        b->unity_map = unity.map;
        free(b->outline);
        b->outline = outline.data ? format("%s", outline.data, NULL) : NULL; // The arena's goes with the next build
        free(b->shaders);
        b->shaders = NULL;
        b->shaders_size = shaders.len;
        if (shaders.len) {
            b->shaders = malloc(shaders.len);
            if (!b->shaders) abort();
            memcpy(b->shaders, shaders.data, shaders.len);
        }
        unity.map = NULL;
    } else {
        // A bad asset can be fixed without editing code: keep watching the
        // paths and rebuild policy of the last successful generation.
        free_asset_paths(&next_info);
    }
    free(pack);
    free(inputs);
    free_files(&b->sources);
    b->sources = paths;
    unity_sources_free(&unity);
    return ok;
}

// A generate has written a file of the game's own code whole (compile_written): a debug build's game.c and its
// parts, compiled at -O0, which take nothing the generate writes after them. One that changed starts compiling
// now, a compile more than are running, while the generate cuts the plumbing into its parts. Not when files
// compile one at a time (TIDE_JOBS=1). Their objects are named as queue_game names them.
static build *early_build;

static void game_written(const char *path)
{
    build *b = early_build;
    const char *name = path_base(path);
    if (!b || !b->early || !b->early_object || b->jobs < 2 || !splits_plumbing(b)) return;
    if (strncmp(name, "game", 4) != 0 || strncmp(name, "game_plumbing", 13) == 0 || !has_extension(name, ".c")) return;
    const bool main = strcmp(name, "game.c") == 0;
    char *stem = copy_text(b->early_object);
    if (has_extension(stem, ".o")) stem[strlen(stem) - 2] = '\0';
    char *suffix = copy_text(name + 4);
    suffix[strlen(suffix) - 2] = '\0';
    char *object = main ? copy_text(b->early_object) : format("%s%s.o", stem, suffix);
    const int before = b->early->count;
    if (queue_generated(b, b->early, path, object, b->early_gen, main, false, false, !main)) {
        add_file(&b->early_queued, name);
        if (b->early->count > before && b->early->running_count < b->jobs) {
            b->early->items[before].first = true; // Whichever it is, it starts now
            int stop = b->early->count;
            start_compiles(b->early, b->early->running_count + 1, &stop);
        }
    }
    free(stem);
    free(suffix);
    free(object);
}

static bool generate(build *b, const char *gen, const bool layout, compiles *ahead)
{
    const bool own_feedback = begin_build_feedback();
    b->early = ahead;
    b->early_gen = gen;
    free_files(&b->early_queued);
    build_step("resolving packages");
    const bool packages = find_packages(b->folder, &b->packages);
    if (packages && ahead) {
        queue_engine(b, ahead);
        // The front end stays on this thread. Independent engine objects need
        // no generated headers. A small head start for the largest files avoids
        // delaying generation on dozens of process launches; leave a CPU for it.
        int stop = ahead->count;
        const int workers = b->jobs > 4 ? 4 : b->jobs - 1;
        start_compiles(ahead, workers, &stop);
    }
    // The generate there already, when nothing it was made of changed (GENERATION_FILE)
    char key[65] = "";
    if (packages && records_generation(b)) generation_key(b, gen, layout, key);
    generation last = {0};
    if (key[0]) generation_read(gen, &last);
    // The stamp of the files the last generate's assets named, as they are now: what says whether it stands, and
    // what they're compared with once this one has run. Asked for once: a thousand files' sizes and times.
    const uint64_t before = last.text ? stamp_assets(last.info.asset_paths, last.info.asset_count) : 0;
    const bool kept = key[0] && keeps_generation(b) && generation_kept(b, gen, key, &last, before);
    if (kept) build_step("Tide code and assets are up to date");
    else if (packages) build_step("compiling Tide code and assets");
    if (packages && !kept) { // What's there is no generate's until this one ends well
        char *record = path_join(gen, GENERATION_FILE);
        sys_remove(record);
        free(record);
    }
    const uint64_t started = sys_time();
    const unsigned long said = diag_warnings_said();
    early_build = b;
    compile_set_written(game_written);
    const bool ok = packages && (kept || generate_sources(b, gen, layout));
    compile_set_written(NULL);
    early_build = NULL;
    b->early = NULL;
    uint64_t after = 0;
    if (ok && !kept && key[0] && said == diag_warnings_said() && !b->info.fetched_assets
        && assets_stayed(b, &last, before, started, &after)) generation_keep(b, gen, key, after);
    generation_free(&last);
    if (!ok && ahead) free_compiles(ahead);
    if (own_feedback) end_build_feedback(ok);
    return ok;
}

// Puts the pack `from` at `to` when there is one, and takes away what was at
// `to` when there isn't: a game whose assets went has none left beside it.
static bool place_pack(const char *from, const char *to);

// Beside a debug native program or library: how debuggers show its values,
// as <stem>.natvis and <stem>_lldb.py (codegen_options.visualizers). A program
// on macOS (`dsym`) also gets a dSYM with the LLDB views in it, which LLDB
// loads by itself with `settings set target.load-script-from-symbol-file true`.
// A watched build's library goes without, so a reload waits for no dsymutil:
// LLDB reads its debug info from its objects, which stay in the game's cache.
static bool place_debug_views(const build *b, const char *output, const char *stem, const bool dsym)
{
    if (!b->views) {
        if (!b->opts->distribution || b->library) return true;
        // A distribution can replace a debug/release build at the same output path. Those
        // old sidecars describe the game's source even after its code is stripped.
        char *dir = path_dir(output);
        const char *const suffixes[] = {".pdb", ".natvis", "_lldb.py"};
        bool ok = true;
        for (size_t i = 0; i < sizeof suffixes / sizeof suffixes[0]; i++) {
            char *file = format("%s%s", stem, suffixes[i]);
            char *sidecar = path_join(dir, file);
            if (sys_exists(sidecar) && !sys_remove(sidecar)) {
                fprintf(stderr, "tide: can't remove old debug file %s; close its debugger or remove it before distributing the game\n", sidecar);
                ok = false;
            }
            free(sidecar);
            free(file);
        }
#ifdef __APPLE__
        char *bundle = format("%s.dSYM", output, NULL);
        if (!sys_remove_tree(bundle)) {
            fprintf(stderr, "tide: can't remove old debug bundle %s; remove it before distributing the game\n", bundle);
            ok = false;
        }
        free(bundle);
#endif
        free(dir);
        return ok;
    }
    char *dir = path_dir(output);
    char *natvis = path_join(b->views, "game.natvis");
    char *lldb = path_join(b->views, "game_lldb.py");
    char *natvis_to = format("%s/%s.natvis", dir, stem);
    char *lldb_to = format("%s/%s_lldb.py", dir, stem);
    bool ok = place_pack(natvis, natvis_to) && place_pack(lldb, lldb_to);
#ifdef __APPLE__
    // dsymutil, from the toolchain that built it, gathers the debug info out of the objects
    char *dsymutil = dsym ? sys_which("dsymutil") : NULL;
    if (ok && dsymutil) {
        const char *argv[] = {dsymutil, output, NULL};
        if (sys_run(argv, NULL, true) == 0) {
            // LLDB loads Contents/Resources/Python/<the program's name, as a Python name>.py
            char *python = format("%s.dSYM/Contents/Resources/Python", output, NULL);
            char *module = format("%s", path_base(output), NULL);
            for (char *c = module; *c; c++) {
                if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'))) *c = '_';
            }
            char *script = format("%s/%s.py", python, module);
            ok = sys_mkdirs(python) && place_pack(lldb, script);
            free(python);
            free(module);
            free(script);
        }
    }
    free(dsymutil);
#else
    (void)dsym;
#endif
    free(dir);
    free(natvis);
    free(lldb);
    free(natvis_to);
    free(lldb_to);
    return ok;
}

// What a marker beside `from` says of its last copy to `to` (place_pack): where it went, and both files' stamps
// after it, and whether it went there compressed (place_file).
static char *placed_record(const char *from, const char *to, const bool compressed)
{
    char stamps[64];
    snprintf(stamps, sizeof stamps, "%s\n%016llx %016llx\n", compressed ? "\ncompressed" : "",
             (unsigned long long)sys_file_stamp(from), (unsigned long long)sys_file_stamp(to));
    return format("%s%s", to, stamps);
}

// The pack at `from` written compressed at `to`.
static bool write_compressed_pack(const char *from, const char *to)
{
    size_t size = 0, compressed_size = 0;
    char *bytes = sys_read_file(from, &size);
    if (!bytes) return false;
    build_step("compressing assets");
    uint8_t *compressed = tide_pack_compress((const uint8_t *)bytes, size, pack_each, &compressed_size);
    free(bytes);
    const bool ok = sys_write_file(to, (const char *)compressed, compressed_size);
    free(compressed);
    return ok;
}

static bool place_file(const char *from, const char *to, bool compressed);

static bool place_pack(const char *from, const char *to)
{
    return place_file(from, to, false);
}

// `from` copied to `to`, or with `compressed` (a pack) written there compressed.
static bool place_file(const char *from, const char *to, const bool compressed)
{
    // A big game's pack is hundreds of megabytes, which tidec leaves alone when it comes out the same: copied again
    // only when it or the copy changed since the last copy. A marker for each place it goes, so a build's copy and
    // a run's don't take each other's
    char place[32];
    snprintf(place, sizeof place, "%016llx", (unsigned long long)hash_text(0xCBF29CE484222325ull, to));
    char *marker = format("%s.placed-%s", from, place);
    char *record = placed_record(from, to, compressed);
    char *last = sys_read_file(marker, NULL);
    const bool same = last && strcmp(last, record) == 0 && sys_exists(to);
    free(last);
    free(record);
    if (same) {
        free(marker);
        return true;
    }
    sys_remove(marker);
    if (!sys_exists(from)) {
        free(marker);
        sys_remove(to);
        return true;
    }
    const bool ok = compressed ? write_compressed_pack(from, to) : sys_copy_file(from, to);
    if (!ok) fprintf(stderr, "tide: can't write %s\n", to);
    if (ok) {
        record = placed_record(from, to, compressed);
        sys_write_text(marker, record);
        free(record);
    }
    free(marker);
    return ok;
}

static char *build_android(const char *root, const build_options *opts, char *package, size_t package_size);
static void report_output(const char *path);
static void report_output_in(void *user, const char *name, bool is_dir);

// What a build's mode cut or kept, for its report (build_report.h): a line each.
static void report_cuts(const build *b)
{
    const build_options *o = b->opts;
    if (!build_report_current()) return;
    if (strip_game_assets(b, false)) {
        build_report_cut(o->strip_assets ? "assets no Tide code names are left out of the pack (--strip-assets)"
                                         : "assets nothing names are left out of the pack");
    } else if (o->release && folder_has_c_code(b->folder)) {
        build_report_cut("every asset is packed: the game has C, which could read one by name (--strip-assets says it doesn't)");
    }
    else if (o->release) {
        for (int i = 0; i < b->packages.count; i++) {
            if (!folder_has_c_code(b->packages.items[i].folder)) continue;
            char line[512];
            snprintf(line, sizeof line, "every asset is packed: package %s has C, which could read one by name (--strip-assets says it doesn't)",
                     b->packages.items[i].name);
            build_report_cut(line);
            break;
        }
    } else build_report_cut("every asset is packed (debug: --release leaves out what nothing names)");
    if (o->server) {
        build_report_cut(strip_server_assets(b) ? "the server's pack has only what its match code reads"
                                                : "the server's pack has every asset: custom C could read one by name (--strip-server-assets)");
    }
    if ((o->release || o->server) && !o->watch) build_report_cut("the linker leaves out code and data nothing reaches");
    if (o->distribution) {
        build_report_cut("names of declarations and shaders are left out (a private game.names maps them)");
        build_report_cut("symbols are stripped; no debugger files go beside the program");
        build_report_cut("C assertions are off (NDEBUG)");
        if (o->web) build_report_cut("the page is minified and compressed");
    } else {
        build_report_cut(o->release ? "debug info, names and C assertions are kept (--distribution cuts them)"
                                    : "game code is unoptimized, with debug info, names and assertions");
    }
    if (o->optimization) {
        char line[64];
        snprintf(line, sizeof line, "optimization %s for all C", o->optimization);
        build_report_cut(line);
    }
}

static char *build_game(const char *root, const build_options *opts, const char *const *args)
{
    if (opts->android) return build_android(root, opts, NULL, 0);
    build b = {0};
    if (!build_setup(&b, root, opts, false)) return NULL;
    char *gen = path_join(b.cache, "gen");
    sys_mkdirs(gen);

    compiles list = {0};
    b.early_object = path_join(b.cache, "game.o");
    if (!generate(&b, gen, false, &list)) return NULL;
    report_cuts(&b);
    char *main_c = path_join(gen, "main.c");
    if (!write_main(main_c, opts, b.name)) { free_compiles(&list); return NULL; }

    char *game_c = path_join(gen, "game.c");
    file_list objects = {0};
    add_file(&objects, path_join(b.cache, "game.o"));
    add_file(&objects, path_join(b.cache, "main.o"));
    c_side c = {0};
    if (!queue_game(&b, &list, gen, game_c, main_c, &objects, &c)
        || !run_compiles(&b, &list) || !find_libraries(&b, &c)) return NULL;

    char *output;
    const char *suffix = opts->managed ? ".wasm" : opts->web ? ".html" : EXE_SUFFIX;
    if (opts->output) {
        output = path_absolute(opts->output);
    } else {
        char file[512];
        snprintf(file, sizeof file, "%s%s%s", b.name, opts->server ? "-server" : "", suffix);
        // A page split into files has a folder of its own, ready to put online as it is
        output = default_output(b.folder, opts->web && !opts->managed && !opts->single_file ? "web/index.html" : file);
    }
    char *output_dir = path_dir(output);
    sys_mkdirs(output_dir);
    // Web builds link a .wasm, which then goes inside the page or beside it.
    char *program = output;
    if (opts->web && !opts->managed) {
        char file[512];
        snprintf(file, sizeof file, "%s.wasm", b.name);
        program = path_join(b.cache, file);
    }
    if (!link_objects(&b, &objects, &c, program, false, NULL, opts->keep_output)) return NULL;
    if (!opts->web) {
        char *stem = format("%s", path_base(program), NULL);
        char *dot = strrchr(stem, '.');
        if (dot && strcmp(dot, EXE_SUFFIX) == 0 && dot != stem) *dot = 0;
        const bool placed = place_debug_views(&b, program, stem, true);
        free(stem);
        if (!placed) return NULL;
    }
    char *pack = pack_of(gen);
    if (opts->web && !opts->managed) {
        build_step("packaging web page");
        if (!make_page(root, b.folder, program, output, pack, args, opts->distribution && !opts->watch, opts->single_file,
                       pack_ships_compressed(opts))) {
            return NULL;
        }
    }
    if (!opts->web || opts->managed) { // Beside the program, as <name>.pack, which tide/run.h loads
        char file[512];
        snprintf(file, sizeof file, "%s.pack", opts->managed ? "server" : b.name);
        if (opts->server && !opts->managed) snprintf(file, sizeof file, "%s-server.pack", b.name);
        char *beside = path_join(output_dir, file);
        const bool placed = place_file(pack, beside, pack_ships_compressed(opts));
        free(beside);
        if (!placed) return NULL;
    }
    free(pack);
    char *identity = format("%s.simulation", output, NULL);
    const bool wrote_identity = sys_write_text(identity, b.info.simulation);
    free(identity);
    if (!wrote_identity) return NULL;
    copy_dynamic(&c, output_dir);
    if (!opts->server) {
        place_moltenvk(&b, output_dir);
        place_crash_reporter(&b, output_dir);
        if (target_platform(&b) == LIB_WINDOWS || target_platform(&b) == LIB_MACOS || target_platform(&b) == LIB_LINUX) {
            place_report_link(&b, output_dir, output);
        }
    }
    free_game_c(&c);
    if (build_report_current()) {
        // What a build put where it went: the program and what goes beside it. A page's own folder has only its files.
        report_output(output);
        if (opts->web && !opts->managed && !opts->single_file) sys_list(output_dir, report_output_in, output_dir);
        else {
            const char *const beside[] = {".pack", "-server.pack", ".pdb", ".natvis", "_lldb.py"};
            char *stem = format("%s", output, NULL);
            char *dot = strrchr(stem, '.');
            if (dot && *EXE_SUFFIX && strcmp(dot, EXE_SUFFIX) == 0) *dot = 0;
            char *named = path_join(output_dir, b.name);
            for (size_t i = 0; i < sizeof beside / sizeof beside[0]; i++) {
                char *file = format("%s%s", i < 2 ? named : stem, beside[i]);
                if (opts->managed && i == 0) {
                    free(file);
                    file = path_join(output_dir, "server.pack");
                }
                report_output(file);
                free(file);
            }
            free(named);
            free(stem);
        }
    }
    return output;
}

static void report_output(const char *path)
{
    if (sys_exists(path) && !sys_is_dir(path)) build_report_output(path, sys_file_size(path));
}

static void report_output_in(void *user, const char *name, const bool is_dir)
{
    if (is_dir) return;
    char *path = path_join(user, name);
    report_output(path);
    free(path);
}

// The target a build's report names: what the build is for.
static const char *report_target(const build_options *o)
{
    if (o->managed) return "managed server (wasm)";
    if (o->web) return o->single_file ? "web (one file)" : "web";
    if (o->android) return "android";
    if (o->server) return "native server";
    return "native";
}

static bool write_report(const build_options *o, const bool succeeded)
{
    const size_t n = strlen(o->report);
    const bool json = n >= 5 && strcmp(o->report + n - 5, ".json") == 0;
    char *folder = path_absolute(o->folder);
    const build_report_about about = {TIDE_VERSION, path_base(folder), folder,
                                      o->distribution ? "distribution" : o->release ? "release" : "debug",
                                      report_target(o), succeeded};
    char *text = build_report_end(&about, json);
    free(folder);
    char *dir = path_dir(o->report);
    sys_mkdirs(dir);
    free(dir);
    const bool ok = text && sys_write_text(o->report, text);
    if (!ok) fprintf(stderr, "tide: can't write the build report %s; check that its folder can be written\n", o->report);
    free(text);
    return ok;
}

char *tide_build(const char *root, const build_options *opts)
{
    // A report is of one build: the one this command makes, not a build of tide run's inside another
    const bool report = opts->report && !build_report_current();
    if (report) build_report_begin();
    const bool own_feedback = begin_build_feedback();
    char *output = build_game(root, opts, NULL);
    if (own_feedback) end_build_feedback(output != NULL);
    if (report) {
        if (output) report_output(output); // An Android app's, which build_game doesn't see
        build_report_stage(NULL); // Nothing after the build is its time
        if (!write_report(opts, output != NULL) && output) {
            free(output);
            output = NULL;
        }
    }
    return output;
}

// ---------------------------------------------------------------------------
// Interactive `tide run`: the game as a library in a small host program, which swaps in
// each new build of it (see tide/host.h), and a new build whenever one of the
// game's files changes. Each run has a folder of its own in .tide/<configuration>/run/
// (open_run), so two runs of one game (a server and a client) never build over
// each other.

typedef struct run {
    build b;
    bool web;        // Each build is a web program the page starts, not a library
    char *dir;       // This run's folder
    char *gen;       // ...and its generated files
    uint32_t builds; // Made so far, game-1 to game-<builds>
    uint32_t packs;  // Packs of the game's assets written so far, pack-1 to pack-<packs>: with a build or a named file's change that made another
    uint64_t pack_stamp; // The generated pack's stamp when pack-<packs> was copied from it
    bool watch_folder; // dir is a watch-<n> folder, which runs one after another use (open_run)
    bool kept_folder;  // ...or a once-<n> one, which keeps what a run with no window built there
    const char *host; // Initial native run only: compile its host in the game's batch
    // tide unity: the game as a player has it, built for its schema where that's another than the editor's
    // (find_player_schema), and that schema and its outline, NULL where the two are one game
    struct run *player;
    char *player_schema, *player_outline;
    // tide unity: which tide built the host Unity loads and wrote library.c (made_by)
    char made_by[96];
} run;

static bool queue_host(run *r, compiles *list, file_list *objects);

static void made_by_file(void *user, const char *source)
{
    uint64_t *h = user;
    *h += hash_file(0xCBF29CE484222325ull, source); // Summed: in whichever order the folder lists them
}

// Which tide builds, as it is now: its version, and a number of what a build is made with, which are tide itself,
// its compiler, the installation's headers, the engine's sources and the platform layer's library. A host that
// loads games' libraries (tide run's, and the one Unity loads) and each library say it (tide/host.h's
// TIDE_HOST_LIBRARY_MADE_BY), and a host loads only what its own tide built.
// Two tides of one version (a development tide built again) are two, and so is one whose files changed under it.
static void made_by(const build *b, char out[96])
{
    // tide itself as it was when this process first asked: one replaced on disk under a running tide is still the
    // old program here, and the tide started from the new file is another
    static uint64_t self;
    static bool stamped;
    if (!stamped) {
        char *tide = sys_exe_path();
        self = hash_file(0xCBF29CE484222325ull, tide);
        free(tide);
        stamped = true;
    }
    uint64_t h = (hash_text(0xCBF29CE484222325ull, TIDE_VERSION) ^ self) * 0x100000001B3ull;
    h = hash_file(h, b->compiler); // clang where tide hasn't it built in
    h = (h ^ header_stamp(b->include)) * 0x100000001B3ull;
    char *engine_src = path_join(b->root, "src/engine/");
    uint64_t sources = header_stamp(engine_src);
    folder_find(engine_src, ".c", made_by_file, &sources);
    free(engine_src);
    h = (h ^ sources) * 0x100000001B3ull;
    char *platform_lib = path_join(b->root, "lib/native/libtide_platform.a");
    h = hash_file(h, platform_lib);
    free(platform_lib);
    snprintf(out, 96, "%.60s (%016llx)", TIDE_VERSION, (unsigned long long)h);
}

static bool write_if_changed(const char *path, const char *text, size_t size);

// The game's pack as the last generate left it, into the run's folder as the
// next pack-<n>, which the host loads (platform/src/reload.c). Nothing for a
// game with no assets, nor when the pack is the one the last pack-<n> was made
// of: tidec leaves its file alone when it comes out the same, and a big game's
// is over a gigabyte to copy, and for the running game to load again.
static bool write_pack(run *r)
{
    char *from = pack_of(r->gen);
    const uint64_t stamp = sys_file_stamp(from);
    if (!stamp || (r->packs && stamp == r->pack_stamp)) {
        free(from);
        return true;
    }
    char name[32];
    snprintf(name, sizeof name, "pack-%u", (unsigned)(r->packs + 1u));
    char *to = path_join(r->dir, name);
    // Under another name until it's whole: the host loads a pack-<n> as soon as it's there
    char *fresh = format("%s.tmp", to, NULL);
    const bool ok = sys_copy_file(from, fresh) && sys_rename(fresh, to);
    if (ok) {
        r->packs++;
        r->pack_stamp = stamp;
    } else {
        fprintf(stderr, "tide: can't write %s\n", to);
        sys_remove(fresh);
    }
    free(fresh);
    free(to);
    free(from);
    return ok;
}

static void stamp_file(void *user, const char *path);

static void stamp_asset_file(void *user, const char *path, const unsigned long long size)
{
    (void)size;
    stamp_file(user, path);
}

static void stamp_file(void *user, const char *path);

// Changes whenever a file the game's assets name does, or one comes or goes
// in a folder a glob names: the paths the last generate listed. And whenever
// one of the game's .tweaks files does, or one comes or goes (tweaks.c): a new
// one is read as the game's next values are worked out.
// The game's .tweaks files, in its folder and the folders in it: one made or removed changes it, as an edit does
static uint64_t tweaks_stamp(const build *b)
{
    uint64_t h = 0;
    char *dir = path_join(b->folder, "");
    folder_find_own(dir, ".tweaks", stamp_file, &h);
    free(dir);
    return h;
}

static uint64_t asset_stamp(const build *b)
{
    return stamp_assets(b->info.asset_paths, b->info.asset_count) ^ tweaks_stamp(b);
}

// The same for the `count` paths a generate listed (game_info.asset_paths): a folder's ends in a slash.
// (Each file's stamp is asked of the system on a thread of its own turn: a big game names a thousand, a tenth of
// a second one after another, and a build asks before it generates and after. The stamp is what one thread makes.)
typedef struct asset_stamps {
    char *const *paths;
    uint64_t *stamps;
} asset_stamps;

static void asset_stamp_work(void *context, const uint32_t i)
{
    const asset_stamps *a = context;
    const char *path = a->paths[i];
    if (!(path[0] && path[strlen(path) - 1] == '/')) a->stamps[i] = sys_file_stamp(path);
}

static uint64_t stamp_assets(char *const *paths, const int count)
{
    uint64_t h = 0xCBF29CE484222325ull;
    asset_stamps a = {paths, calloc((size_t)count + 1u, sizeof *a.stamps)};
    if (!a.stamps) abort();
    build_threads_each((uint32_t)count, 0u, asset_stamp_work, &a);
    for (int i = 0; i < count; i++) {
        const char *path = paths[i];
        if (path[0] && path[strlen(path) - 1] == '/') {
            folder_find_files(path, stamp_asset_file, &h);
            continue;
        }
        for (const char *c = path; *c; c++) h = (h ^ (uint8_t)*c) * 0x100000001B3ull; // As stamp_file
        h = (h ^ a.stamps[i]) * 0x100000001B3ull;
    }
    free(a.stamps);
    return h;
}

// A file an asset names changed: the game's C stands, and its pack is made
// again, which the running game loads: a saved image is in it at once.
static void repack(run *r)
{
    if (generate(&r->b, r->gen, true, NULL)) write_pack(r);
    else fprintf(stderr, "tide: the game keeps its assets as they were\n");
}

static char *build_path(const run *r, const uint32_t n, const char *suffix)
{
    char name[64];
    snprintf(name, sizeof name, "game-%u%s", (unsigned)n, suffix);
    return path_join(r->dir, name);
}

// Builds the game's next library (or web program), game-<builds + 1>, linked
// to another name and renamed once it's whole: the host (or the page) takes
// it as soon as it's there, and says what it did with it. A run's first in
// its watch-<n> folder (open_run), which nothing takes before the run starts
// the host or serves the page, links in place, and only when the last run
// there didn't leave the same one. False after saying what's wrong.
static bool build_library_work(run *r)
{
    compiles list = {0};
    free(r->b.early_object);
    r->b.early_object = path_join(r->dir, "game.o");
    if (!generate(&r->b, r->gen, true, &list)) return false;
    const char *suffix = r->web ? ".wasm" : LIBRARY_SUFFIX;
    char *game_c = path_join(r->gen, "game.c");
    char *library_c = path_join(r->gen, r->web ? "main.c" : "library.c");
    file_list objects = {0};
    add_file(&objects, path_join(r->dir, "game.o"));
    add_file(&objects, path_join(r->dir, r->web ? "main.o" : "library.o"));
    c_side c = {0};
    file_list host_objects = {0};
    bool ok = queue_game(&r->b, &list, r->gen, game_c, library_c, &objects, &c);
    if (ok && r->host) ok = queue_host(r, &list, &host_objects);
    if (ok) ok = run_compiles(&r->b, &list) && find_libraries(&r->b, &c);
    else free_compiles(&list);
    if (ok) copy_dynamic(&c, r->dir); // Next to the host, which loads the game's library
    if (ok) place_moltenvk(&r->b, r->dir);
    const uint32_t n = r->builds + 1u;
    const bool in_place = n == 1 && r->watch_folder;
    char *linked = build_path(r, n, in_place ? suffix : ".tmp");
    char *pdb = build_path(r, n, ".pdb");
    char *library = build_path(r, n, suffix);
    ok = ok && link_objects(&r->b, &objects, &c, linked, !r->web, r->b.opts->distribution || r->web ? NULL : pdb, in_place);
    if (ok && r->host) ok = link_objects(&r->b, &host_objects, NULL, r->host, false, NULL, true);
    free_game_c(&c);
    if (ok && !in_place && !sys_rename(linked, library)) {
        fprintf(stderr, "tide: can't write %s\n", library);
        ok = false;
    }
    if (ok && !r->web) ok = place_debug_views(&r->b, library, "game", false); // Each build's own natvis is in its .pdb
    if (ok) ok = write_pack(r);
    if (ok) {
        r->builds = n;
        // The one before the last is done with; if the host still has it, it
        // stays until the run ends.
        if (n > 2) {
            char *old = build_path(r, n - 2u, suffix);
            char *old_pdb = build_path(r, n - 2u, ".pdb");
            sys_remove(old);
            sys_remove(old_pdb);
            free(old);
            free(old_pdb);
        }
    }
    free(game_c);
    free(library_c);
    free_files(&objects);
    free_files(&host_objects);
    free(linked);
    free(pdb);
    free(library);
    return ok;
}

static bool build_library(run *r)
{
    const bool own_feedback = begin_build_feedback();
    const bool ok = build_library_work(r);
    if (own_feedback) end_build_feedback(ok);
    return ok;
}

// The host: tide/host.h's loop, reloading the libraries in the run's folder.
static bool queue_host(run *r, compiles *list, file_list *objects)
{
    char title[600];
    char dir[2048];
    title_field(title, sizeof title, r->b.opts, r->b.name);
    c_string(dir, sizeof dir, r->dir);
    char text[4096];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit.\n"
             "#include \"tide/host.h\"\n"
             "\n"
             "int main(int argc, char **argv)\n"
             "{\n"
             "    tide_host_run_library(&(tide_run_desc){%s, .stats = %s, .stats_open = %s, .debug_views = %s,\n"
             "                                           .argc = argc, .argv = argv, .made_by = \"%s\"},\n"
             "                          \"%s\");\n"
             "}\n",
             title, r->b.opts->stats ? "true" : "false", r->b.opts->stats_open ? "true" : "false",
             r->b.opts->debug_views ? "true" : "false", r->made_by, dir);
    char *host_c = path_join(r->gen, "host.c");
    add_file(objects, path_join(r->dir, "host.o"));
    // Compiled again only when it changed, or what it's compiled with: the run's folder keeps it (clear_run_entry)
    char *flags = stamp_of(&r->b, false, false);
    const uint64_t h = hash_text(hash_text(hash_text(0xCBF29CE484222325ull, flags), host_c), text);
    free(flags);
    bool ok = sys_write_text(host_c, text);
    if (ok) queue_unless_stamped(&r->b, list, host_c, objects->items[0], NULL, h, false, false, false, false);
    free(host_c);
    return ok;
}

// What the host loads from each library (see tide/host.h): the game, with its
// data layout.
static bool write_library(run *r)
{
    made_by(&r->b, r->made_by);
    char *path = path_join(r->gen, "library.c");
    char text[2048];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit.\n"
             "#include \"game.h\"\n"
             "#include \"tide/run.h\"\n"
             "\n"
             "extern const tide_layout tide_game_layout;\n"
             "\n"
             "TIDE_HOST_EXPORT const tide_host_game *tide_host_library(void)\n"
             "{\n"
             "    static tide_host_game game;\n"
             "    game = tide_host_game_api;\n"
             "    game.layout = &tide_game_layout;\n"
             "    return &game;\n"
             "}\n"
             "\n"
             "// How this build lays out what the host reads the game through\n"
             "TIDE_HOST_EXPORT uint64_t tide_host_library_shape(void)\n"
             "{\n"
             "    return TIDE_HOST_SHAPE;\n"
             "}\n"
             "\n"
             "// Which tide built it: the host that loads it was built by the same\n"
             "TIDE_HOST_EXPORT const char *tide_host_library_made_by(void)\n"
             "{\n"
             "    return \"%s\";\n"
             "}\n",
             r->made_by);
    const bool ok = write_if_changed(path, text, strlen(text));
    free(path);
    return ok;
}

// The watched game built again, unless tide's installation changed since the run's host was built (tide upgraded or
// installed again, a development tide built again, while the game runs): a build made of the files as they are now
// is another tide's, which the host wouldn't load, and the host can't be built again while it runs.
static bool run_build(run *r)
{
    char now[96];
    made_by(&r->b, now);
    if (strcmp(now, r->made_by) != 0) {
        fprintf(stderr, "tide: tide's installation changed since this run started (it was tide %s, and is tide %s now), so "
                        "the game isn't built again: what's running was built by the first, and loads no other's builds\n"
                        "  = note: stop this run and start `tide run` again, which builds the game and what runs it anew\n",
                r->made_by, now);
        return false;
    }
    return build_library(r);
}

// Removes the folders of runs whose tide has ended without cleaning up.
static void remove_ended_run(void *user, const char *name, const bool is_dir)
{
    const char *runs = user;
    char *end = NULL;
    const unsigned long pid = strtoul(name, &end, 10);
    if (!is_dir || end == name || *end || sys_process_alive((uint32_t)pid)) return;
    char *path = path_join(runs, name);
    sys_remove_tree(path);
    free(path);
}

static void stamp_file(void *user, const char *path)
{
    uint64_t *h = user;
    for (const char *p = path; *p; p++) *h = (*h ^ (uint8_t)*p) * 0x100000001B3ull;
    *h = (*h ^ sys_file_stamp(path)) * 0x100000001B3ull;
}

// Stamps the .tide files in `folder`, its C, headers and libraries, and its
// tide.packages.
static void stamp_folder(uint64_t *h, const char *folder)
{
    char *dir = path_join(folder, "");
    folder_find_own(dir, ".tide", stamp_file, h);
    folder_find_own(dir, ".tidegraph", stamp_file, h);
    folder_find_own(dir, ".tprefab", stamp_file, h);
    char *packages = path_join(dir, PACKAGES_FILE);
    stamp_file(h, packages);
    free(packages);
    if (packages_unity_assets(dir)) folder_find(dir, PACKAGES_FILE, stamp_file, h); // A package folder made in it
    free(dir);
    file_list others = own_files_of(folder, c_side_extensions);
    for (int i = 0; i < others.count; i++) stamp_file(h, others.items[i]);
    free_files(&others);
}

// Changes whenever one of the game's .tide files does, or its C, headers and
// libraries, or one comes or goes; or its tide.packages, or the files of a
// package in a folder on this machine, or of one that comes with tide. Those
// from git, at their commits, never change.
static uint64_t game_stamp(const build *b)
{
    uint64_t h = 0xCBF29CE484222325ull;
    if (b->opts->notified && packages_unity_assets(b->folder)) {
        // The editor says what else changes in Assets (a file made, moved or gone, a prefab, a scene, a package):
        // here, only the files it compiled and its tide.packages, which an editor outside Unity may save while
        // Unity looks at nothing
        for (int i = 0; i < b->sources.count; i++) stamp_file(&h, b->sources.items[i]);
        char *packages = path_join(b->folder, PACKAGES_FILE);
        stamp_file(&h, packages);
        free(packages);
    } else {
        stamp_folder(&h, b->folder);
        if (b->opts->unity_assets) h = (h ^ unity_assets_stamp(b->opts->unity_assets)) * 0x100000001B3ull;
    }
    // The game's C# as Unity's compile lowered it, which no asset import tells of: one small folder
    if (b->opts->unity_assets) h = (h ^ unity_csharp_stamp(b->opts->unity_assets)) * 0x100000001B3ull;
    for (int p = 0; p < b->packages.count; p++) {
        const package_line *line = b->packages.items[p].line;
        if (line->local || line->builtin) stamp_folder(&h, b->packages.items[p].folder);
    }
    return h;
}

// A change is built once the files have stayed the same this long, as
// editors can save in steps.
#define SETTLE_MS 200

typedef struct run_folder {
    const char *dir;
    bool busy; // Something in it couldn't go: a program of a run that ended without its tide is still using it
} run_folder;

// Whether `path` + `suffix` + ".stamp" is there.
static bool stamped(const char *path, const size_t len, const char *suffix)
{
    char *stamp = malloc(len + strlen(suffix) + sizeof ".stamp");
    if (!stamp) abort();
    snprintf(stamp, len + strlen(suffix) + sizeof ".stamp", "%.*s%s.stamp", (int)len, path, suffix);
    const bool there = sys_exists(stamp);
    free(stamp);
    return there;
}

// Removes what a watching run made in its folder but its generated files and
// what was made of them with a stamp, objects and links (queue_unless_stamped,
// link_objects): the next run there makes them from the same paths, so what
// hasn't changed since isn't made again.
static void clear_run_entry(void *user, const char *name, const bool is_dir)
{
    run_folder *folder = user;
    char *path = path_join(folder->dir, name);
    const size_t n = strlen(path);
    const bool kept = is_dir ? strcmp(name, "gen") == 0
                             : (n > 6 && strcmp(path + n - 6, ".stamp") == 0) || stamped(path, n, "")
                                   || (n > 4 && strcmp(path + n - 4, ".pdb") == 0
                                       && (stamped(path, n - 4, EXE_SUFFIX) || stamped(path, n - 4, LIBRARY_SUFFIX)));
    if (!kept && !sys_remove_tree(path)) folder->busy = true;
    free(path);
}

// This run's folder, after removing those of runs that ended. A watching run
// takes the first watch-<n> no other run has, as it was left; a run with no
// window the first once-<n>, with everything the last run there built (its
// program, and its pack, which a big game's run would otherwise copy each
// time); and a run that finds none free, one named for tide's process ID, made
// anew.
static void open_run(run *r, const bool watching)
{
    char *runs = path_join(r->b.cache, "run");
    sys_mkdirs(runs);
    sys_list(runs, remove_ended_run, (void *)runs);
    // A folder is a run's while its tide has <name>.lock, which the system lets go of however tide ends
    for (unsigned n = 1; !r->dir && n <= 64; n++) {
        char name[32];
        snprintf(name, sizeof name, "%s-%u", watching ? "watch" : "once", n);
        char *dir = path_join(runs, name);
        char *lock = format("%s.lock", dir, NULL);
        run_folder folder = {dir, false};
        if (!sys_lock_file(lock)) folder.busy = true; // Kept until tide ends
        else if (watching) sys_list(dir, clear_run_entry, &folder);
        else {
            // Its program still running, of a run that ended without its tide: it can't be linked over
            char file[512];
            snprintf(file, sizeof file, "%s%s", r->b.name, EXE_SUFFIX);
            char *program = path_join(dir, file);
            FILE *written = sys_exists(program) ? fopen(program, "r+b") : NULL;
            if (written) fclose(written);
            else if (sys_exists(program)) folder.busy = true;
            free(program);
        }
        if (folder.busy) free(dir);
        else r->dir = dir;
        free(lock);
    }
    r->watch_folder = watching && r->dir != NULL;
    r->kept_folder = !watching && r->dir != NULL;
    if (!r->dir) {
        char pid[32];
        snprintf(pid, sizeof pid, "%u", (unsigned)sys_pid());
        r->dir = path_join(runs, pid);
        sys_remove_tree(r->dir); // A run that ended with the same process ID
    }
    r->gen = path_join(r->dir, "gen");
    sys_mkdirs(r->gen);
    free(runs);
}

// Removes what the run made for itself alone, as it ends.
static void close_run(const run *r)
{
    run_folder folder = {r->dir, false};
    if (r->watch_folder) sys_list(r->dir, clear_run_entry, &folder);
    else sys_remove_tree(r->dir);
}

int tide_run_native(const char *root, const build_options *opts, const char *const *game_args)
{
    run r = {0};
    if (!build_setup(&r.b, root, opts, false)) return 1;
    open_run(&r, false);
    char file[512];
    snprintf(file, sizeof file, "%s%s", r.b.name, EXE_SUFFIX);
    char *output = path_join(r.dir, file);
    build_options standalone = *opts;
    standalone.output = output; // Another run never links over this one's executable
    standalone.keep_output = r.kept_folder;
    standalone.run_pack = true;
    char *program = tide_build(root, &standalone);
    int code = 1;
    if (program) {
        args a = {0};
        arg(&a, program);
        for (int i = 0; game_args[i]; i++) arg(&a, game_args[i]);
        build_step("starting game");
        code = sys_run(a.items, r.b.folder, false);
        if (code < 0) fprintf(stderr, "tide: couldn't start %s\n", program);
        else if (code > 0) telemetry_fail(TELEMETRY_ERROR_GAME);
        free(a.items);
    }
    if (!r.kept_folder) sys_remove_tree(r.dir); // A once-<n> folder keeps its program and pack for the next run
    free(output);
    free(program);
    return code < 0 ? 1 : code;
}

// Whether a line typed into tide's terminal asks to start the game over,
// saying so either way.
static bool typed_restart(void)
{
    char line[64];
    if (!sys_typed_line(line, sizeof line)) return false;
    const bool restart = strcmp(line, "r") == 0;
    if (restart) printf("tide: started over\n");
    else if (line[0]) printf("tide: type r and press Enter to start the game over\n");
    fflush(stdout);
    return restart;
}

static int run_reloading(const char *root, const build_options *opts, const char *const *game_args)
{
    run r = {0};
    if (!build_setup(&r.b, root, opts, true)) return 1;
    open_run(&r, true);

    char file[512];
    snprintf(file, sizeof file, "%s%s", r.b.name, EXE_SUFFIX);
    char *program = path_join(r.dir, file);
    r.host = program;
    if (!write_library(&r) || !build_library(&r)) return 1;
    r.host = NULL;

    args a = {0};
    arg(&a, program);
    for (int i = 0; game_args[i]; i++) arg(&a, game_args[i]);
    build_step("starting game");
    end_build_feedback(true);
    sys_process *game = sys_start(a.items, r.b.folder);
    free(a.items);
    if (!game) {
        fprintf(stderr, "tide: couldn't start %s\n", program);
        return 1;
    }
    int code = 0;
    printf("tide: save to reload; r + Enter to restart; Ctrl+C to stop\n");
    fflush(stdout);
    sys_read_lines();

    uint64_t stamp = game_stamp(&r.b);
    uint64_t assets = asset_stamp(&r.b);
    int64_t changed_at = -1, assets_changed_at = -1;
    while (!sys_wait(game, 250, &code)) {
        if (typed_restart()) {
            char *restart = path_join(r.dir, "restart");
            sys_write_text(restart, "");
            free(restart);
        }
        const uint64_t now = game_stamp(&r.b);
        if (now != stamp) {
            stamp = now;
            changed_at = sys_now_ms();
            continue;
        }
        const uint64_t assets_now = asset_stamp(&r.b);
        if (assets_now != assets) {
            assets = assets_now;
            assets_changed_at = sys_now_ms();
            continue;
        }
        if (changed_at >= 0 && sys_now_ms() - changed_at >= SETTLE_MS) {
            changed_at = -1;
            assets_changed_at = -1; // A build brings the pack as the files are now
            if (!run_build(&r)) fprintf(stderr, "tide: the game keeps running its last build\n");
        } else if (assets_changed_at >= 0 && sys_now_ms() - assets_changed_at >= SETTLE_MS) {
            assets_changed_at = -1;
            if (r.b.info.assets_affect_match) {
                if (!run_build(&r)) fprintf(stderr, "tide: the game keeps running its last build\n");
            } else {
                repack(&r);
            }
        }
    }
    close_run(&r);
    if (code != 0) telemetry_fail(TELEMETRY_ERROR_GAME);
    return code;
}

int tide_run_reloading(const char *root, const build_options *opts, const char *const *game_args)
{
    begin_build_feedback();
    const int code = run_reloading(root, opts, game_args);
    end_build_feedback(code == 0);
    return code;
}

// ---------------------------------------------------------------------------
// `tide unity`: the game for Unity's Tide package (unity/com.tide.unity), which
// runs it inside the editor through tide/embed.h. Into the folder it's given
// (the project's Library/Tide) go the host Unity loads, tide_embed, once, then
// the game's libraries and packs, as tide run writes them for its host.

#ifdef _WIN32
#define EMBED_LIBRARY "tide_embed.dll"
#elif defined(__APPLE__)
#define EMBED_LIBRARY "libtide_embed.dylib"
#else
#define EMBED_LIBRARY "libtide_embed.so"
#endif

// What tide/embed.h's host gives the program that loads it
static const char *const embed_exports[] = {"tide_embed_abi", "tide_embed_create", "tide_embed_destroy", "tide_embed_frame",
                                            "tide_embed_view", "tide_embed_status_of", "tide_embed_request", "tide_embed_command",
                                            "tide_embed_background", "tide_embed_schema", "tide_embed_draw",
                                            "tide_embed_camera", "tide_embed_render", "tide_embed_render_view",
                                            "tide_embed_render_reset", "tide_embed_render_read", "tide_embed_render_formats",
                                            "tide_embed_audio", "tide_embed_microphone",
                                            "tide_embed_travel_of", "tide_embed_travel_keep", "tide_embed_pause",
                                            "tide_embed_step", "tide_embed_show", "tide_embed_continue", "tide_embed_recording", "tide_embed_replay",
                                            "tide_embed_replay_end", "tide_embed_log", "tide_embed_view_want",
                                            "tide_embed_view_again", "tide_embed_local_texture", "tide_embed_local_object", "tide_embed_local_value",
                                            "tide_embed_sounds", NULL};

typedef struct numbered {
    const char *prefix, *suffix;
    uint32_t most;
} numbered;

static void count_numbered(void *user, const char *name, const bool is_dir)
{
    numbered *n = user;
    const size_t size = strlen(name), prefix = strlen(n->prefix), suffix = strlen(n->suffix);
    if (is_dir || size <= prefix + suffix || strncmp(name, n->prefix, prefix) != 0 || strcmp(name + size - suffix, n->suffix) != 0) return;
    uint64_t value = 0;
    size_t i = prefix;
    for (; i < size - suffix && name[i] >= '0' && name[i] <= '9' && value <= UINT32_MAX; i++) value = value * 10u + (uint64_t)(name[i] - '0');
    if (i == size - suffix && value > n->most && value <= UINT32_MAX) n->most = (uint32_t)value;
}

// The highest n of a `<prefix><n><suffix>` in `dir`, or 0: where its numbers go on from.
static uint32_t highest_numbered(const char *dir, const char *prefix, const char *suffix)
{
    numbered n = {prefix, suffix, 0};
    sys_list(dir, count_numbered, &n);
    return n.most;
}

// What each library loads the game through: tide/run.h's table, with what --embed generated and the layout, and
// which tide built it, as it is now (`r->made_by`). Written only where it changes: a build compiles what did.
static bool write_unity_library(run *r)
{
    made_by(&r->b, r->made_by);
    char *path = path_join(r->gen, "library.c");
    char text[2048];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit.\n"
             "#define TIDE_HAS_EMBED 1 // tide/run.h's table has tide_game_embed and the layout\n"
             "#include \"game.h\"\n"
             "#include \"tide/run.h\"\n"
             "\n"
             "TIDE_HOST_EXPORT const tide_host_game *tide_host_library(void)\n"
             "{\n"
             "    return &tide_host_game_api;\n"
             "}\n"
             "\n"
             "// How this build lays out what the host reads the game through\n"
             "TIDE_HOST_EXPORT uint64_t tide_host_library_shape(void)\n"
             "{\n"
             "    return TIDE_HOST_SHAPE;\n"
             "}\n"
             "\n"
             "// Which tide built it: the host that loads it was built by the same\n"
             "TIDE_HOST_EXPORT const char *tide_host_library_made_by(void)\n"
             "{\n"
             "    return \"%s\";\n"
             "}\n"
             "\n"
             "// The schema, for tide to write beside the build: what Unity's package binds the game by\n"
             "TIDE_HOST_EXPORT uint32_t tide_unity_schema(char *out, uint32_t capacity)\n"
             "{\n"
             "    return tide_game_embed.schema(out, capacity);\n"
             "}\n",
             r->made_by);
    const bool ok = write_if_changed(path, text, strlen(text));
    free(path);
    return ok;
}

// The host Unity loads: the platform layer and the engine, with tide/embed.h's functions for it to call, linked
// under another name and renamed into place once it's whole. False after saying what's wrong.
static bool build_embed_host(run *r)
{
    char *source = path_join(r->gen, "embed_host.c");
    char *object = path_join(r->dir, "embed_host.o");
    char text[1024];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit. The host is the platform layer's tide/embed.h\n"
             "#include \"tide/embed.h\"\n"
             "\n"
             "// Which tide built this host, said as it's loaded: a game's library another tide built isn't loaded\n"
             "__attribute__((constructor)) static void made_by(void)\n"
             "{\n"
             "    tide_embed_made_by(\"%s\");\n"
             "}\n",
             r->made_by);
    bool ok = sys_write_text(source, text);
    compiles list = {0};
    if (ok) {
        queue_compile(&list, &r->b, source, object, NULL, false);
        queue_engine(&r->b, &list);
        ok = run_compiles(&r->b, &list);
    }
    char *linked = path_join(r->dir, EMBED_LIBRARY ".tmp");
    char *library = path_join(r->dir, EMBED_LIBRARY);
    char *exports = path_join(r->gen, "tide_embed.def");
    char *lib_dir = path_join(r->b.root, "lib/native");
    char *platform_lib = format("%s/lib%s.a", lib_dir, "tide_platform");
    args a = {0};
    file_list keep = {0};
    if (ok) {
        arg_compiler(&a, r->b.compiler);
        if (build_target.flag) {
            arg(&a, build_target.flag);
            arg(&a, build_target.sysroot_flag);
        }
        arg(&a, "-shared");
        arg(&a, object);
        for (int i = 0; i < r->b.engine.count; i++) arg(&a, r->b.engine.items[i]);
        arg(&a, platform_lib);
#ifdef _WIN32
        // A MinGW DLL exports what a module definition file lists
        char def[2048] = "EXPORTS\n";
        for (int i = 0; embed_exports[i]; i++) {
            const size_t at = strlen(def);
            snprintf(def + at, sizeof def - at, "    %s\n", embed_exports[i]);
        }
        ok = sys_write_text(exports, def);
        arg(&a, exports);
#endif
        // Each from the platform layer's library, which links only what's asked for
        for (int i = 0; embed_exports[i]; i++) {
#ifdef __APPLE__
            char *flag = format("-Wl,-u,_%s", embed_exports[i], NULL);
#else
            char *flag = format("-Wl,-u,%s", embed_exports[i], NULL);
#endif
            add_file(&keep, flag);
            free(flag);
        }
        for (int i = 0; i < keep.count; i++) arg(&a, keep.items[i]);
        arg(&a, "-o");
        arg(&a, linked);
        build_flags(&a, r->b.opts, false);
#if defined(_WIN32) || defined(TIDE_EMBEDDED_CLANG)
        arg(&a, "-fuse-ld=lld");
#endif
        arg_list(&a, native_libs);
        if (build_target.flag) {
            arg(&a, "-nodefaultlibs");
            arg(&a, build_target.builtins);
        }
        const int code = sys_run(a.items, NULL, false);
        if (code > 0) explain_link(&r->b, a.items);
        if (code == -1) fprintf(stderr, "tide: couldn't start %s; check that the compiler exists and can run on this machine\n", r->b.compiler);
        ok = ok && code == 0;
    }
    if (ok && !sys_rename(linked, library)) {
        fprintf(stderr, "tide: can't write %s\n", library);
        ok = false;
    }
    free(a.items);
    free_files(&keep);
    free(source);
    free(object);
    free(linked);
    free(library);
    free(exports);
    free(lib_dir);
    free(platform_lib);
    return ok;
}

// Writes `text` to `path` unless it holds it already: Unity, and tide, compile again for what changes.
static bool write_if_changed(const char *path, const char *text, const size_t size)
{
    size_t had = 0;
    char *old = sys_read_file(path, &had);
    const bool same = old && had == size && memcmp(old, text, size) == 0;
    free(old);
    return same || sys_write_file(path, text, size);
}

// ---------------------------------------------------------------------------
// The game as a player has it, where that's another game than the editor's
//
// The editor's game is built with DEBUG and a player's without, so a game whose data differs between the two (a
// field inside #if DEBUG) is laid out otherwise in a player. Its C# in the project goes into the player too, and
// has to read that layout there. So where the two differ, tide also builds the game as a player has it, for its
// schema alone, and writes the game's C# for both: each file's text for the editor inside #if UNITY_EDITOR and
// the player's after its #else, which Unity compiles one of.

// Whether a file of the game's says DEBUG anywhere: without it, the two are one game, and nothing more is asked.
static bool mentions_debug(const char *path)
{
    size_t size = 0;
    char *text = sys_read_file(path, &size);
    const bool found = text && strstr(text, "DEBUG") != NULL;
    free(text);
    return found;
}

// The schema of the build's newest library, as it gives it (tide_unity_schema): malloc'd, NULL where it has none.
static char *read_unity_schema(const run *r, uint32_t *size)
{
    char *library_path = build_path(r, r->builds, LIBRARY_SUFFIX);
    void *library = sys_library_open(library_path);
    typedef uint32_t (*schema_fn)(char *, uint32_t);
    schema_fn schema = NULL;
    void (*found)(void) = sys_library_find(library, "tide_unity_schema");
    if (found) memcpy(&schema, &found, sizeof schema);
    char *text = NULL;
    if (schema) {
        *size = schema(NULL, 0);
        text = malloc((size_t)*size + 1u);
        if (!text) abort();
        schema(text, *size + 1u);
    }
    sys_library_close(library);
    free(library_path);
    return text;
}

// A generated game's hash, as 16 hex digits: false where its game.c has none.
static bool game_hash_in(const char *gen, char hash[17])
{
    char *game_c = path_join(gen, "game.c");
    size_t size = 0;
    char *text = sys_read_file(game_c, &size);
    static const char field[] = "\n    .hash = 0x";
    const char *at = text ? strstr(text, field) : NULL;
    int n = 0;
    if (at) {
        at += sizeof field - 1;
        for (; n < 16 && ((at[n] >= '0' && at[n] <= '9') || (at[n] >= 'A' && at[n] <= 'F') || (at[n] >= 'a' && at[n] <= 'f')); n++) {
            hash[n] = at[n] >= 'a' ? (char)(at[n] - 'a' + 'A') : at[n];
        }
    }
    hash[n == 16 ? 16 : 0] = '\0';
    free(text);
    free(game_c);
    return n == 16;
}

// Sets r->player_schema (and its outline) to the schema of the game as a player has it, or to NULL where that's the
// editor's game: after the editor's build, which r->gen holds. A game that doesn't build without DEBUG gets a
// warning and none: its player build says the errors.
static void find_player_schema(run *r)
{
    free(r->player_schema);
    free(r->player_outline);
    r->player_schema = r->player_outline = NULL;
    if (!r->b.opts->unity_assets || r->b.opts->release || r->b.opts->declarations) return; // Already a player's game
    bool mentioned = false;
    for (int i = 0; !mentioned && i < r->b.sources.count; i++) mentioned = mentions_debug(r->b.sources.items[i]);
    char *packages = path_join(r->b.folder, "tide.packages");
    mentioned = mentioned || mentions_debug(packages);
    free(packages);
    if (!mentioned) return;
    if (!r->player) {
        // The same build, but for DEBUG, into a folder of its own beside the editor's
        r->player = calloc(1, sizeof *r->player);
        build_options *opts = malloc(sizeof *opts);
        const char **defines = malloc(sizeof *defines * (size_t)(r->b.opts->define_count + 1));
        if (!r->player || !opts || !defines) abort();
        *opts = *r->b.opts;
        opts->define_count = 0;
        for (int i = 0; i < r->b.opts->define_count; i++) { // DEBUG, with a value or not
            const char *d = r->b.opts->defines[i];
            if (strncmp(d, "DEBUG", 5) != 0 || (d[5] != '\0' && d[5] != '=')) defines[opts->define_count++] = d;
        }
        opts->defines = defines;
        opts->output = path_join(r->dir, "player");
        opts->watch = false;
        if (!build_setup(&r->player->b, r->b.root, opts, true)) {
            free(r->player);
            r->player = NULL;
            return;
        }
        r->player->dir = path_absolute(opts->output);
        r->player->gen = path_join(r->player->dir, "gen");
    }
    run *p = r->player;
    char ours[17], theirs[17];
    if (!sys_mkdirs(p->gen) || !generate(&p->b, p->gen, true, NULL) || !game_hash_in(r->gen, ours) || !game_hash_in(p->gen, theirs)) {
        fprintf(stderr, "tide: warning: the game doesn't build as a player has it (without DEBUG), so its C# is the "
                        "editor's game's alone: a player's build says what's wrong\n");
        return;
    }
    if (strcmp(ours, theirs) == 0) return; // Laid out alike: one game's C# reads both
    p->builds = 0; // game-1 again each time: nothing runs it
    if (!write_unity_library(p) || !build_library(p)) {
        fprintf(stderr, "tide: warning: the game doesn't build as a player has it (without DEBUG), so its C# is the "
                        "editor's game's alone: a player's build says what's wrong\n");
        return;
    }
    uint32_t size = 0;
    r->player_schema = read_unity_schema(p, &size);
    if (r->player_schema && p->b.outline) {
        const size_t n = strlen(p->b.outline) + 1;
        r->player_outline = malloc(n);
        if (!r->player_outline) abort();
        memcpy(r->player_outline, p->b.outline, n);
    }
}

// Two folders of the game's C#, the editor's game's and a player's, into the package's: a file that's the same in
// both as it is, and one that differs as both, each inside the #if Unity compiles it by. What isn't C# (the
// scripts' metas, components.json, which the editor's game's assets are read by) is the editor's.
typedef struct code_merge {
    const char *editor, *player, *into, *under; // The three folders, and the folder inside them being gone through
    bool from_player;                           // Going through the player's, for what the editor's hasn't
    bool failed;
} code_merge;

static bool ends_with(const char *name, const char *suffix)
{
    const size_t n = strlen(name), s = strlen(suffix);
    return n >= s && strcmp(name + n - s, suffix) == 0;
}

static void merge_code_entry(void *user, const char *name, const bool is_dir)
{
    code_merge *m = user;
    char *relative = m->under[0] ? path_join(m->under, name) : path_join("", name);
    if (is_dir) {
        code_merge inner = *m;
        inner.under = relative;
        char *from = path_join(m->from_player ? m->player : m->editor, relative);
        char *to = path_join(m->into, relative);
        sys_mkdirs(to);
        sys_list(from, merge_code_entry, &inner);
        m->failed = m->failed || inner.failed;
        free(from);
        free(to);
        free(relative);
        return;
    }
    char *editor = path_join(m->editor, relative), *player = path_join(m->player, relative), *into = path_join(m->into, relative);
    size_t editor_size = 0, player_size = 0;
    char *a = sys_read_file(editor, &editor_size), *b = sys_read_file(player, &player_size);
    if (m->from_player && a) {
        // Done with the editor's
    } else if (!ends_with(name, ".cs")) {
        const char *text = a ? a : b;
        if (text && !write_if_changed(into, text, a ? editor_size : player_size)) m->failed = true;
    } else if (a && b && editor_size == player_size && memcmp(a, b, editor_size) == 0) {
        if (!write_if_changed(into, a, editor_size)) m->failed = true;
    } else {
        sb both = {0};
        sb_put(&both, "// Written by tide unity. Do not edit. The game is laid out otherwise in a player than in the editor (its\n"
                      "// data differs with DEBUG), so this is its C# for each, of which Unity compiles one.\n");
        if (a && b) {
            sb_put(&both, "#if UNITY_EDITOR\n");
            sb_putn(&both, a, editor_size);
            sb_put(&both, "#else\n");
            sb_putn(&both, b, player_size);
            sb_put(&both, "#endif\n");
        } else {
            sb_put(&both, a ? "#if UNITY_EDITOR\n" : "#if !UNITY_EDITOR\n");
            sb_putn(&both, a ? a : b, a ? editor_size : player_size);
            sb_put(&both, "#endif\n");
        }
        if (!write_if_changed(into, both.data, both.len)) m->failed = true; // The builder's text is the arena's
    }
    free(a);
    free(b);
    free(editor);
    free(player);
    free(into);
    free(relative);
}

// A component's script in the package that neither game has any more goes, with its meta
typedef struct code_sweep {
    const code_merge *m;
    const char *under;
} code_sweep;

static void sweep_code_entry(void *user, const char *name, const bool is_dir)
{
    const code_sweep *s = user;
    char *relative = path_join(s->under, name);
    char *into = path_join(s->m->into, relative);
    if (is_dir) {
        const code_sweep inner = {s->m, relative};
        sys_list(into, sweep_code_entry, (void *)&inner);
    } else {
        char *editor = path_join(s->m->editor, relative), *player = path_join(s->m->player, relative);
        if (!sys_exists(editor) && !sys_exists(player)) sys_remove(into);
        free(editor);
        free(player);
    }
    free(into);
    free(relative);
}

static bool merge_code(const char *editor, const char *player, const char *into)
{
    code_merge m = {editor, player, into, "", false, false};
    sys_list(editor, merge_code_entry, &m);
    m.from_player = true;
    sys_list(player, merge_code_entry, &m);
    const code_sweep s = {&m, "Components"};
    char *components = path_join(into, "Components");
    sys_list(components, sweep_code_entry, (void *)&s);
    free(components);
    return !m.failed;
}

// The project's Packages/com.tide.game, an embedded package of the assembly Tide.Game: the schema, and the game's
// C# made of it (unity_code.h: its components as TideComponents, its other types, and components.json), each file
// written only where it changed, so Unity compiles only then. Made from the project of opts->unity_assets, as each
// build's schema changes; meant for source control, so a clone compiles before tide has built anything. False after
// saying what's wrong.
static bool write_unity_package(const run *r, const char *schema, const uint32_t size)
{
    if (!r->b.opts->unity_assets) return true;
    // A player's build (--release) leaves the project's C# as the editor's build wrote it, for both games: what
    // Unity compiles into the player is what it had as the build began, which the package checks against game-hash
    if (r->b.opts->release) return true;
    char *assets = path_absolute(r->b.opts->unity_assets);
    char *project = path_dir(assets);
    char *dir = path_join(project, "Packages/com.tide.game");
    bool ok = sys_mkdirs(dir);
    // The schema the C# there was written from, for the record of what became of its names
    char *was_path = path_join(dir, "schema.json");
    size_t was_size = 0;
    char *was = sys_read_file(was_path, &was_size);
    free(was_path);
    static const char package[] = "{\n  \"name\": \"com.tide.game\",\n  \"displayName\": \"Tide game types\",\n  \"version\": \"0.0.0\",\n"
                                  "  \"description\": \"Written by tide unity: the game's schema and the C# made of it, its "
                                  "components and types. Keep it in source control.\"\n}\n";
    static const char asmdef[] = "{\n    \"name\": \"Tide.Game\",\n    \"rootNamespace\": \"Tide.Game\",\n"
                                 "    \"references\": [\n        \"Tide.Runtime\",\n        \"Tide.Runtime.CSharp\",\n        \"Tide.Api\",\n        \"Unity.Mathematics\"\n    ],\n    \"allowUnsafeCode\": true,\n"
                                 "    \"autoReferenced\": true\n}\n";
    const char *const names[] = {"package.json", "Tide.Game.asmdef", "schema.json"};
    const char *const texts[] = {package, asmdef, schema};
    const size_t sizes[] = {sizeof package - 1, sizeof asmdef - 1, size};
    for (int i = 0; ok && i < 3; i++) {
        char *path = path_join(dir, names[i]);
        ok = write_if_changed(path, texts[i], sizes[i]);
        if (!ok) fprintf(stderr, "tide: can't write %s\n", path);
        free(path);
    }
    // The stub that named the schema's hash for the source generator before: TideGame.cs is the game's C# now
    for (int i = 0; i < 2; i++) {
        char *path = path_join(dir, i ? "TideGameSchema.cs.meta" : "TideGameSchema.cs");
        sys_remove(path);
        free(path);
    }
    // ...with what the game's packages say of their components in Unity (each one's unity.json)
    unity_package *packages = calloc((size_t)r->b.packages.count + 1, sizeof *packages);
    if (!packages) abort();
    for (int i = 0; i < r->b.packages.count; i++) packages[i] = (unity_package){r->b.packages.items[i].folder, r->b.packages.items[i].name};
    // ...and from the declarations alone, taking none away: components only the game's code gives entities aren't in them
    if (r->player_schema && !r->b.opts->declarations) {
        // The C# of each game into a folder of its own (as deep in the project as the package's, which is how the
        // writer finds the project), then both into the package's
        char *library = path_join(project, "Library");
        char *editor_code = path_join(library, "Tide.editor-code"), *player_code = path_join(library, "Tide.player-code");
        ok = ok && sys_mkdirs(editor_code) && sys_mkdirs(player_code)
            && unity_code_write(editor_code, schema, r->b.outline, packages, r->b.packages.count)
            && unity_code_write(player_code, r->player_schema, r->player_outline ? r->player_outline : r->b.outline, packages,
                                r->b.packages.count)
            && merge_code(editor_code, player_code, dir);
        free(editor_code);
        free(player_code);
        free(library);
    } else {
        ok = ok && (r->b.opts->declarations ? unity_code_add : unity_code_write)(dir, schema, r->b.outline, packages, r->b.packages.count);
    }
    // ...and what became of the names the C# had, in Library/Tide, for com.tide.unity to explain a script's error on one
    if (ok) {
        char *record = path_join(r->dir, "renamed.json");
        ok = unity_code_record(record, was, schema, r->b.outline, dir, packages, r->b.packages.count, !r->b.opts->declarations);
        free(record);
    }
    free(was);
    free(packages);
    // A build of the declarations alone has no shaders of the game's: the last build's stay until the next one's
    if (!r->b.opts->declarations) ok = ok && unity_shaders_write(dir, r->b.shaders, r->b.shaders_size);
    free(dir);
    free(project);
    free(assets);
    return ok;
}

static void put_json_text(sb *o, const char *s)
{
    sb_put(o, "\"");
    for (; s && *s; s++) {
        if (*s == '"' || *s == '\\') sb_printf(o, "\\%c", *s);
        else if ((unsigned char)*s < 0x20) sb_printf(o, "\\u%04x", (unsigned char)*s);
        else sb_putn(o, s, 1);
    }
    sb_put(o, "\"");
}

// What the game is, for the Unity package's inspectors: its packages as tide found them (each one's folder, and the
// game's line for it: none, line 0, for a folder of Assets found by its `package` line), then what its files
// declare (print_outline). outline.json, beside schema.json.
static bool write_unity_outline(const run *r)
{
    sb o = {0};
    sb_put(&o, "{\"packages\": [");
    const game_packages *g = &r->b.packages;
    for (int i = 0; i < g->count; i++) {
        const package *p = &g->items[i];
        const package_line *line = p->line;
        sb_put(&o, i ? ",\n  {\"name\": " : "\n  {\"name\": ");
        put_json_text(&o, p->name);
        sb_put(&o, ", \"folder\": ");
        put_json_text(&o, p->folder);
        if (line) {
            const char *kind = line->builtin ? "builtin" : line->local ? line->line == 0 ? "found" : "local" : "git";
            sb_printf(&o, ", \"kind\": \"%s\", \"line\": %d, \"source\": ", kind, line->line);
            put_json_text(&o, line->source);
            if (line->ref) {
                sb_put(&o, ", \"ref\": ");
                put_json_text(&o, line->ref);
            }
            if (line->commit) {
                sb_put(&o, ", \"commit\": ");
                put_json_text(&o, line->commit);
            }
        }
        sb_put(&o, "}");
    }
    sb_put(&o, g->count ? "\n],\n" : "],\n");
    // The packages that come with tide, which `tide add` takes by name
    char **builtin = NULL;
    const int builtin_count = packages_builtin_names(&builtin);
    sb_put(&o, "\"builtin\": [");
    for (int i = 0; i < builtin_count; i++) {
        if (i) sb_put(&o, ", ");
        put_json_text(&o, builtin[i]);
    }
    sb_put(&o, "],\n");
    packages_free_names(builtin, builtin_count);
    // ...and the declarations, after the outline's own opening brace
    const char *declared = r->b.outline ? r->b.outline : "{\"declarations\": []}\n";
    sb_put(&o, declared + 1);
    char *written = path_join(r->dir, "outline.json.tmp");
    char *path = path_join(r->dir, "outline.json");
    const bool ok = sys_write_file(written, o.data, o.len) && sys_rename(written, path);
    if (!ok) fprintf(stderr, "tide: can't write %s\n", path);
    free(written);
    free(path);
    return ok;
}

// The game's hash (tide_game.hash, as its generated C in `gen` has it: what its view packets and its schema say),
// as 16 hex digits in <dir>/game-hash. A player's build writes it, so Unity's package can tell that the game's C#
// in the project, which goes into the player, was made from this game and not from an earlier build of it.
static void write_game_hash(const char *gen, const char *dir)
{
    char *out = path_join(dir, "game-hash");
    char hash[17];
    if (game_hash_in(gen, hash)) sys_write_file(out, hash, 16);
    else sys_remove(out); // None is better than another build's
    free(out);
}

// The newest build's schema, from the build itself, as schema.json beside it: what the package's C# bindings are
// generated from before anything runs. False after saying what's wrong.
static bool write_unity_schema(run *r)
{
    char *library_path = build_path(r, r->builds, LIBRARY_SUFFIX);
    void *library = sys_library_open(library_path);
    typedef uint32_t (*schema_fn)(char *, uint32_t);
    schema_fn schema = NULL;
    void (*found)(void) = sys_library_find(library, "tide_unity_schema");
    if (found) memcpy(&schema, &found, sizeof schema);
    bool ok = schema != NULL;
    if (ok) {
        const uint32_t size = schema(NULL, 0);
        char *text = malloc((size_t)size + 1u);
        if (!text) abort();
        schema(text, size + 1u);
        char *written = path_join(r->dir, "schema.json.tmp");
        char *path = path_join(r->dir, "schema.json");
        ok = sys_write_file(written, text, size) && sys_rename(written, path);
        if (!ok) fprintf(stderr, "tide: can't write the schema of %s\n", library_path);
        // The game as a player has it, where that's another: its C# is written with this one's
        if (ok) find_player_schema(r);
        // The outline first: the package regenerates its C# when com.tide.game's schema changes, and reads it
        ok = ok && write_unity_outline(r) && write_unity_package(r, text, size);
        free(written);
        free(path);
        free(text);
    } else {
        fprintf(stderr, "tide: can't read the schema of %s\n", library_path);
    }
    sys_library_close(library);
    free(library_path);
    // ...and which GameObject shows each entity of the Unity project's prefabs and scenes
    if (ok) {
        char *written = path_join(r->dir, "unity.json.tmp");
        char *path = path_join(r->dir, "unity.json");
        const char *map = r->b.unity_map ? r->b.unity_map : "{\"assets\": []}\n";
        ok = sys_write_file(written, map, strlen(map)) && sys_rename(written, path);
        if (!ok) fprintf(stderr, "tide: can't write %s\n", path);
        free(written);
        free(path);
    }
    return ok;
}

// Tide's program in a Unity WebGL player's page: tide/embed.h's host with the game linked in, its frames run by
// Unity's through tide.js's `pageFrames`, and what Unity's Tide.jslib calls (com.tide.unity).
static const char unity_web_main[] =
    "// Generated by tide. Do not edit. Tide's program beside Unity's on the web (tide unity --web): tide/embed.h's\n"
    "// host with the game linked in, its frames run by Unity's (Tide.jslib, through tide.js's pageFrames) while the\n"
    "// page is shown, and by tide.js's worker while it's hidden. The jslib copies Unity's input in and the view\n"
    "// packet, schema and status out through these exports.\n"
    "#define TIDE_HAS_EMBED 1\n"
    "#include \"game.h\"\n"
    "#include \"tide/run.h\"\n"
    "#include \"tide/embed.h\"\n"
    "#include \"tide/platform.h\"\n"
    "\n"
    "#include <stdlib.h>\n"
    "#include <string.h>\n"
    "\n"
    "#define TIDE_UNITY_EXPORT(name) __attribute__((export_name(#name)))\n"
    "\n"
    "static tide_embed *unity_embed;\n"
    "static tide_embed_input unity_input;\n"
    "static bool unity_fresh; // Unity gave this frame's input: a frame without it (the page hidden) has none\n"
    "static float unity_width = 960.0f, unity_height = 540.0f, unity_scale = 1.0f;\n"
    "static tide_embed_status unity_status;\n"
    "static uint32_t unity_view_size, unity_schema_size, unity_draw_size, unity_render_size;\n"
    "static uint8_t *unity_scratch;\n"
    "static uint32_t unity_scratch_size;\n"
    "\n"
    "static int unity_frame(void *user, const float seconds)\n"
    "{\n"
    "    (void)user;\n"
    "    if (!unity_fresh) memset(&unity_input, 0, sizeof unity_input);\n"
    "    unity_fresh = false;\n"
    "    tide_embed_frame(unity_embed, seconds, &unity_input, unity_width, unity_height, unity_scale);\n"
    "    return TIDE_KEEP_RUNNING;\n"
    "}\n"
    "\n"
    "int main(int argc, char **argv)\n"
    "{\n"
    "    size_t pack_size = 0;\n"
    "    uint8_t *pack = tide_platform_pack(&pack_size); // The page's (TIDE_PACK)\n"
    "    unity_embed = tide_embed_create(&(tide_embed_desc){.game = &tide_host_game_api, .pack = pack, .pack_size = pack_size,\n"
    "                                                       .argc = argc, .argv = argv, .game_name = \"%s\"});\n"
    "    free(pack);\n"
    "    if (!unity_embed) return 1;\n"
    "    tide_platform_run(unity_frame, NULL);\n"
    "}\n";

// ...and what Tide.jslib calls
static const char unity_web_exports[] =
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_ready) int tide_unity_ready(void) { return unity_embed != NULL; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_input) tide_embed_input *tide_unity_input(void) { return &unity_input; }\n"
    "\n"
    "// The page's clock times frames, the worker's too: Unity's seconds aren't needed\n"
    "TIDE_UNITY_EXPORT(tide_unity_frame_info) void tide_unity_frame_info(float seconds, float width, float height, float scale)\n"
    "{\n"
    "    (void)seconds;\n"
    "    unity_fresh = true;\n"
    "    unity_width = width;\n"
    "    unity_height = height;\n"
    "    unity_scale = scale;\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_status) const tide_embed_status *tide_unity_status(void)\n"
    "{\n"
    "    tide_embed_status_of(unity_embed, &unity_status);\n"
    "    return &unity_status;\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_view) const uint8_t *tide_unity_view(void) { return tide_embed_view(unity_embed, &unity_view_size); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_view_size) uint32_t tide_unity_view_size(void) { return unity_view_size; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_schema) const char *tide_unity_schema(void) { return tide_embed_schema(unity_embed, &unity_schema_size); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_schema_size) uint32_t tide_unity_schema_size(void) { return unity_schema_size; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_draw) const uint8_t *tide_unity_draw(void) { return tide_embed_draw(unity_embed, &unity_draw_size); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_draw_size) uint32_t tide_unity_draw_size(void) { return unity_draw_size; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_render) const uint8_t *tide_unity_render(void) { return tide_embed_render(unity_embed, &unity_render_size); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_render_size) uint32_t tide_unity_render_size(void) { return unity_render_size; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_render_reset) void tide_unity_render_reset(void) { tide_embed_render_reset(unity_embed); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_render_formats) void tide_unity_render_formats(uint32_t formats)\n"
    "{\n"
    "    tide_embed_render_formats(unity_embed, formats);\n"
    "}\n"
    "\n"
    "// A read back the page made: `size` bytes at `data` (tide_unity_buffer's), or NULL for one it couldn't make\n"
    "TIDE_UNITY_EXPORT(tide_unity_render_read) void tide_unity_render_read(uint32_t token, const void *data, uint32_t size)\n"
    "{\n"
    "    tide_embed_render_read(unity_embed, token, data, size);\n"
    "}\n"
    "\n"
    "// Where the page puts what it passes in (a request's text, a command's value): `size` bytes, till the next call\n"
    "TIDE_UNITY_EXPORT(tide_unity_buffer) uint8_t *tide_unity_buffer(const uint32_t size)\n"
    "{\n"
    "    if (size > (64u << 20)) return NULL;\n"
    "    if (size > unity_scratch_size) {\n"
    "        uint8_t *grown = realloc(unity_scratch, size);\n"
    "        if (!grown) return NULL;\n"
    "        unity_scratch = grown;\n"
    "        unity_scratch_size = size;\n"
    "    }\n"
    "    return unity_scratch;\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_request) int tide_unity_request(uint32_t kind, const char *text, uint32_t port)\n"
    "{\n"
    "    return tide_embed_request(unity_embed, (tide_session_request_kind)kind, text, port);\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_command) int tide_unity_command(uint32_t type, uint32_t birth_low, uint32_t birth_high, uint32_t lineage_low, uint32_t lineage_high,\n"
    "                                                             const void *value, uint32_t size)\n"
    "{\n"
    "    return tide_embed_command(unity_embed, type, (uint64_t)birth_low | (uint64_t)birth_high << 32, (uint64_t)lineage_low | (uint64_t)lineage_high << 32, value, size);\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_background) void tide_unity_background(int hidden) { tide_embed_background(unity_embed, hidden != 0); }\n"
    "\n"
    "static float unity_camera_matrices[32];\n"
    "\n"
    "// Where tide_unity_camera reads the camera's transform and projection from, 16 floats each, column by column\n"
    "TIDE_UNITY_EXPORT(tide_unity_camera_matrices) float *tide_unity_camera_matrices(void) { return unity_camera_matrices; }\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_camera) void tide_unity_camera(int given)\n"
    "{\n"
    "    tide_embed_camera(unity_embed, given ? unity_camera_matrices : NULL, given ? unity_camera_matrices + 16 : NULL);\n"
    "}\n";

// ...and the assets of Unity's own that the game's local fields take
static const char unity_web_asset_exports[] =
    "\n"
    "// An image of the page's other program (Unity's texture) into a local Texture field: `sampling` its filter in the\n"
    "// low byte and its wrap in the next\n"
    "TIDE_UNITY_EXPORT(tide_unity_local_texture) int tide_unity_local_texture(uint32_t type, uint32_t offset, uint32_t birth_low, uint32_t birth_high,\n"
    "                                                                         uint32_t lineage_low, uint32_t lineage_high, uint32_t image, uint32_t width,\n"
    "                                                                         uint32_t height, uint32_t sampling)\n"
    "{\n"
    "    return tide_embed_local_texture(unity_embed, type, offset, (uint64_t)birth_low | (uint64_t)birth_high << 32,\n"
    "                                    (uint64_t)lineage_low | (uint64_t)lineage_high << 32, image, width, height, sampling & 255u,\n"
    "                                    sampling >> 8 & 255u);\n"
    "}\n"
    "\n"
    "TIDE_UNITY_EXPORT(tide_unity_local_object) int tide_unity_local_object(uint32_t type, uint32_t offset, uint32_t birth_low, uint32_t birth_high,\n"
    "                                                                       uint32_t lineage_low, uint32_t lineage_high, uint32_t object)\n"
    "{\n"
    "    return tide_embed_local_object(unity_embed, type, offset, (uint64_t)birth_low | (uint64_t)birth_high << 32,\n"
    "                                   (uint64_t)lineage_low | (uint64_t)lineage_high << 32, object);\n"
    "}\n"
    "\n"
    "// A value of Unity's into the game's local state (tide_embed_local_value): its bytes, which the page copied in\n"
    "TIDE_UNITY_EXPORT(tide_unity_local_value) int tide_unity_local_value(uint32_t type, uint32_t birth_low, uint32_t birth_high, uint32_t lineage_low,\n"
    "                                                                     uint32_t lineage_high, const void *value, uint32_t size)\n"
    "{\n"
    "    return tide_embed_local_value(unity_embed, type, (uint64_t)birth_low | (uint64_t)birth_high << 32,\n"
    "                                  (uint64_t)lineage_low | (uint64_t)lineage_high << 32, value, size);\n"
    "}\n"
    "\n"
    "// The frame's sounds of Unity's own, for the page to copy out: where they are, and how many (12 bytes each)\n"
    "static uint32_t unity_sound_count;\n"
    "TIDE_UNITY_EXPORT(tide_unity_sounds) const tide_embed_sound *tide_unity_sounds(void) { return tide_embed_sounds(unity_embed, &unity_sound_count); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_sound_count) uint32_t tide_unity_sound_count(void) { return unity_sound_count; }\n";

// ...and time travel's (tide/embed.h): its status, and what the jslib asks of it
// What the page reads of the match (tide_embed_view_want, _again): a string of its own, as one literal holds 4,095
// characters
static const char unity_web_read_exports[] =
    "\n"
    "// What the page reads of the match: `types` bits at `bits` (tide_unity_buffer's, so aligned), or none for everything;\n"
    "// as many again after them, the local entities it shows; then `prefabs` bits, those shown by their prefab\n"
    "TIDE_UNITY_EXPORT(tide_unity_view_want) void tide_unity_view_want(const uint64_t *bits, uint32_t types, uint32_t prefabs)\n"
    "{\n"
    "    const uint32_t words = (types + 63u) / 64u;\n"
    "    tide_embed_view_want(unity_embed, bits, types, bits ? bits + words : NULL, bits && prefabs ? bits + 2u * words : NULL,\n"
    "                         bits ? prefabs : 0u);\n"
    "}\n"
    "TIDE_UNITY_EXPORT(tide_unity_view_again) int tide_unity_view_again(void) { return tide_embed_view_again(unity_embed); }\n";

static const char unity_web_travel_exports[] =
    "\n"
    "// Time travel (tide/embed.h): its status, and what the jslib asks of it\n"
    "static tide_embed_travel unity_travel;\n"
    "static uint32_t unity_recording_size;\n"
    "TIDE_UNITY_EXPORT(tide_unity_travel) const tide_embed_travel *tide_unity_travel(void)\n"
    "{\n"
    "    tide_embed_travel_of(unity_embed, &unity_travel);\n"
    "    return &unity_travel;\n"
    "}\n"
    "TIDE_UNITY_EXPORT(tide_unity_travel_keep) void tide_unity_travel_keep(float seconds) { tide_embed_travel_keep(unity_embed, seconds); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_pause) int tide_unity_pause(int paused) { return tide_embed_pause(unity_embed, paused != 0); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_step) int tide_unity_step(void) { return tide_embed_step(unity_embed); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_show) int tide_unity_show(uint32_t tick) { return tide_embed_show(unity_embed, tick); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_continue) int tide_unity_continue(void) { return tide_embed_continue(unity_embed); }\n"
    "TIDE_UNITY_EXPORT(tide_unity_recording) const uint8_t *tide_unity_recording(void)\n"
    "{\n"
    "    return tide_embed_recording(unity_embed, &unity_recording_size);\n"
    "}\n"
    "TIDE_UNITY_EXPORT(tide_unity_recording_size) uint32_t tide_unity_recording_size(void) { return unity_recording_size; }\n"
    "TIDE_UNITY_EXPORT(tide_unity_replay) int tide_unity_replay(const uint8_t *data, uint32_t size)\n"
    "{\n"
    "    return tide_embed_replay(unity_embed, data, size);\n"
    "}\n"
    "TIDE_UNITY_EXPORT(tide_unity_replay_end) void tide_unity_replay_end(void) { tide_embed_replay_end(unity_embed); }\n";

// tide-game.js, for the page: the Tide config tide.js reads (the program waits for Unity's TideRunner to start
// it, its frames are Unity's, and it draws in a canvas of its own that no one sees), the program and its pack as
// base64, and tide.js. False after saying what's wrong.
static bool write_unity_script(const char *root, const char *program, const char *script_path, const char *pack, const bool release)
{
    char *runtime_path = path_join(root, release ? "web/tide.release.js" : "web/tide.js");
    char *runtime = sys_read_file(runtime_path, NULL);
    free(runtime_path);
    size_t wasm_len = 0, pack_len = 0;
    char *wasm = sys_read_file(program, &wasm_len);
    char *packed = pack ? sys_read_file(pack, &pack_len) : NULL;
    bool ok = false;
    FILE *f = NULL;
    if (!runtime || !wasm) {
        fprintf(stderr, "tide: the web page's files are missing from %s/web; reinstall tide\n", root);
        goto done;
    }
    strip_reloading(runtime);
    f = fopen(script_path, "wb");
    if (!f) {
        fprintf(stderr, "tide: can't write %s\n", script_path);
        goto done;
    }
    fputs("// Generated by tide unity --web. Tide's program for a Unity WebGL player's page, which Tide's package for Unity\n"
          "// puts in it before Unity's own: it runs as the player's TideRunner says (Tide.jslib).\n"
          "var Tide = window.Tide = Object.assign(window.Tide || {}, {\n"
          "    wait: true, pageFrames: true, embedded: true, canvas: document.createElement('canvas'),\n"
          "});\n", f);
    char *encoded = page_payload(wasm, wasm_len, release);
    fprintf(f, "const TIDE_PROGRAM = \"%s\";\n", encoded);
    free(encoded);
    if (packed) {
        char *pack_encoded = page_payload(packed, pack_len, release);
        fprintf(f, "const TIDE_PACK = \"%s\";\n", pack_encoded);
        free(pack_encoded);
    }
    fputs(runtime, f);
    ok = fclose(f) == 0;
    f = NULL;
    if (!ok) fprintf(stderr, "tide: can't write %s\n", script_path);
done:
    if (f) fclose(f);
    free(runtime);
    free(wasm);
    free(packed);
    return ok;
}

// tide unity --web: the game as Tide's program for a Unity WebGL player (tide-game.js), with unity.json. Once.
static int tide_unity_web(const char *root, const build_options *opts)
{
    build b = {0};
    if (!build_setup(&b, root, opts, false)) return 1;
    char *dir = path_absolute(opts->output);
    char *gen = path_join(b.cache, "gen-unity");
    sys_mkdirs(dir);
    sys_mkdirs(gen);
    int code = 1;
    char *main_c = path_join(gen, "main.c");
    char *game_c = path_join(gen, "game.c");
    char *program = path_join(b.cache, "unity.wasm");
    char *script = path_join(dir, "tide-game.js");
    char *map = path_join(dir, "unity.json");
    char *pack = NULL;
    file_list objects = {0};
    c_side c = {0};
    compiles list = {0};
    if (!generate(&b, gen, false, &list)) goto done;
    char escaped[512];
    c_string(escaped, sizeof escaped, b.name);
    char *text = malloc(sizeof unity_web_main + strlen(escaped) + sizeof unity_web_exports + sizeof unity_web_read_exports
                        + sizeof unity_web_asset_exports + sizeof unity_web_travel_exports);
    if (!text) abort();
    sprintf(text, unity_web_main, escaped);
    strcat(text, unity_web_exports);
    strcat(text, unity_web_read_exports);
    strcat(text, unity_web_asset_exports);
    strcat(text, unity_web_travel_exports);
    const bool wrote = sys_write_text(main_c, text);
    free(text);
    if (!wrote) goto done;
    add_file(&objects, path_join(b.cache, "unity-game.o"));
    add_file(&objects, path_join(b.cache, "unity-main.o"));
    if (!queue_game(&b, &list, gen, game_c, main_c, &objects, &c)
        || !run_compiles(&b, &list) || !find_libraries(&b, &c)) goto done;
    if (!link_objects(&b, &objects, &c, program, false, NULL, false)) goto done;
    pack = pack_of(gen);
    if (!write_unity_script(root, program, script, pack, opts->distribution)) goto done;
    const char *mapped = b.unity_map ? b.unity_map : "{\"assets\": []}\n";
    if (!sys_write_file(map, mapped, strlen(mapped))) {
        fprintf(stderr, "tide: can't write %s\n", map);
        goto done;
    }
    write_game_hash(gen, dir);
    printf("tide: built the game for Unity's WebGL player in %s\n", dir);
    code = 0;
done:
    free_compiles(&list);
    free_game_c(&c);
    free_files(&objects);
    free(pack);
    free(map);
    free(script);
    free(program);
    free(game_c);
    free(main_c);
    free(gen);
    free(dir);
    return code;
}

static bool link_android(const build *b, const file_list *objects, const c_side *c, const char *output, bool unity);

// A Unity Android player's game: for each of Android's CPUs, one library, libtide_game.so, which Unity's package
// loads by its name. It's the game with tide/embed.h's host in it (one copy of the engine, as a page's program has),
// and the game's pack inside it, read where the system maps the library, as a player's files are inside its APK. Into
// <-o>/android/<abi>, with the libraries the game's own C links beside it, and the map of Unity's prefabs and scenes
// in <-o>/unity.json. The package's build processor puts them in the player.
static const char unity_android_library[] =
    "// Generated by tide. Do not edit.\n"
    "#define TIDE_HAS_EMBED 1 // tide/run.h's table has tide_game_embed and the layout\n"
    "#include \"game.h\"\n"
    "#include \"tide/run.h\"\n"
    "\n"
    "TIDE_HOST_EXPORT const tide_host_game *tide_host_library(void)\n"
    "{\n"
    "    return &tide_host_game_api;\n"
    "}\n"
    "\n"
    "// How this build lays out what the host reads the game through\n"
    "TIDE_HOST_EXPORT uint64_t tide_host_library_shape(void)\n"
    "{\n"
    "    return TIDE_HOST_SHAPE;\n"
    "}\n"
    "\n"
    "// The platform layer's activity starts a program's main, and is linked with its window: no activity is made\n"
    "// of this library, whose process and window are Unity's, so nothing calls it\n"
    "__attribute__((visibility(\"hidden\"))) int main(void)\n"
    "{\n"
    "    return 0;\n"
    "}\n"
    "\n";

static int tide_unity_android(const char *root, const build_options *opts)
{
    build b = {0};
    if (!build_setup(&b, root, opts, false)) return 1;
    android_ndk ndk;
    if (!android_find_ndk(root, &ndk)) return 1;
    char *dir = path_absolute(opts->output);
    char *gen = path_join(b.cache, "gen-unity");
    sys_mkdirs(dir);
    sys_mkdirs(gen);
    if (!generate(&b, gen, true, NULL)) return 1;
    // The library's own C: the game's table, and its pack's bytes. The pack's stamp is in the text, so a pack that
    // changed is compiled in again.
    char *pack = pack_of(gen);
    char *main_c = path_join(gen, "library.c");
    char *game_c = path_join(gen, "game.c");
    const bool packed = sys_exists(pack);
    char escaped[4096];
    c_string(escaped, sizeof escaped, pack);
    for (char *at = escaped; *at; at++) {
        if (*at == '\\' && at[1] == '\\') { // The assembler takes a path with forward slashes on any system
            *at = '/';
            memmove(at + 1, at + 2, strlen(at + 2) + 1);
        }
    }
    const size_t room = sizeof unity_android_library + strlen(escaped) * 2 + 1024;
    char *text = malloc(room);
    if (!text) abort();
    if (packed) {
        snprintf(text, room,
                 "%s"
                 "// The game's pack (stamp %016llx), as the build made it\n"
                 "__asm__(\".section .rodata.tide_pack,\\\"a\\\"\\n\"\n"
                 "        \".balign 16\\n\"\n"
                 "        \".globl tide_unity_pack_start\\n\"\n"
                 "        \".hidden tide_unity_pack_start\\n\"\n"
                 "        \"tide_unity_pack_start:\\n\"\n"
                 "        \".incbin \\\"%s\\\"\\n\"\n"
                 "        \".globl tide_unity_pack_end\\n\"\n"
                 "        \".hidden tide_unity_pack_end\\n\"\n"
                 "        \"tide_unity_pack_end:\\n\"\n"
                 "        \".byte 0\\n\"\n"
                 "        \".text\\n\");\n"
                 "extern const uint8_t tide_unity_pack_start[], tide_unity_pack_end[];\n"
                 "\n"
                 "TIDE_HOST_EXPORT const uint8_t *tide_host_library_pack(uint64_t *size)\n"
                 "{\n"
                 "    *size = (uint64_t)(tide_unity_pack_end - tide_unity_pack_start);\n"
                 "    return tide_unity_pack_start;\n"
                 "}\n",
                 unity_android_library, (unsigned long long)sys_file_stamp(pack), escaped);
    } else {
        snprintf(text, room,
                 "%s"
                 "// A game with no assets has no pack\n"
                 "TIDE_HOST_EXPORT const uint8_t *tide_host_library_pack(uint64_t *size)\n"
                 "{\n"
                 "    *size = 0;\n"
                 "    return NULL;\n"
                 "}\n",
                 unity_android_library);
    }
    const bool wrote = sys_write_text(main_c, text);
    free(text);
    if (!wrote) {
        fprintf(stderr, "tide: can't write %s\n", main_c);
        return 1;
    }
    char *cache = b.cache;
    char *out = path_join(dir, "android");
    for (int abi = 0; abi < ANDROID_ABIS; abi++) {
        char target_flag[64];
        snprintf(target_flag, sizeof target_flag, "--target=%s-linux-android" ANDROID_API, android_arches[abi]);
        build_target.flag = target_flag;
        build_target.sysroot_flag = format("--sysroot=%s", ndk.sysroot, NULL);
        build_target.builtins = ndk.builtins[abi];
        b.abi = abi;
        char *abi_cache = path_join(cache, "unity");
        b.cache = path_join(abi_cache, android_abis[abi]);
        free(abi_cache);
        sys_mkdirs(b.cache);
        b.engine_built = false;
        b.engine = (file_list){0};
        file_list objects = {0};
        add_file(&objects, path_join(b.cache, "game.o"));
        add_file(&objects, path_join(b.cache, "library.o"));
        compiles list = {0};
        c_side c = {0};
        char *into = path_join(out, android_abis[abi]);
        sys_mkdirs(into);
        char *library = path_join(into, "libtide_game.so");
        const bool ok = queue_game(&b, &list, gen, game_c, main_c, &objects, &c) && run_compiles(&b, &list) && find_libraries(&b, &c)
            && link_android(&b, &objects, &c, library, true);
        if (ok) copy_dynamic(&c, into);
        free(library);
        free(into);
        free_game_c(&c);
        free_files(&objects);
        if (!ok) {
            build_target = (target){0};
            return 1;
        }
    }
    build_target = (target){0};
    char *map = path_join(dir, "unity.json");
    const char *mapped = b.unity_map ? b.unity_map : "{\"assets\": []}\n";
    if (!sys_write_file(map, mapped, strlen(mapped))) {
        fprintf(stderr, "tide: can't write %s\n", map);
        return 1;
    }
    free(map);
    write_game_hash(gen, dir);
    free(out);
    free(pack);
    free(main_c);
    free(game_c);
    printf("tide: built the game for Unity's Android player in %s\n", dir);
    return 0;
}

// ---------------------------------------------------------------------------
// tide unity --ios: a Unity iOS player's game, as sources. An iOS game is linked into the player (a static library:
// iOS loads no library of an app's by name), and what compiles for iOS is Xcode's clang with Apple's SDK, on a Mac. So
// tide compiles nothing here, on any system: into <-o>/ios/Tide go the game's generated C, its packages' C, the
// engine's sources and the platform layer's with no window of its own (platform/embedded: tide/embed.h's host, files,
// UDP and rooms), and <-o>/ios/Tide/sources.txt lists each file to compile with its flags, the determinism flags
// among them, as tide would compile it. Unity's package adds them to the Xcode project it exports (TideIosBuild), which
// then builds on a Mac that has no tide. The game's pack goes to <-o>/ios/pack, a file in the app.
//
// sources.txt: `tide sources 1`, then a line each, tab-separated:
//   framework <name>           a system framework to link
//   needs microphone           the game listens to the microphone, which an app says before its system lets it
//   source <path> <flags>      a file to compile, from the folder's root, with its flags; `@` in a flag is the folder
// Nothing in it is iOS's but the frameworks: a console's project would take the same folder.

typedef struct tree_copy {
    const char *from, *to;
    const char *const *extensions; // NULL for every file
    bool ok;
} tree_copy;

static void copy_tree_entry(void *user, const char *name, const bool is_dir)
{
    tree_copy *t = user;
    if (!t->ok || name[0] == '.') return;
    char *from = path_join(t->from, name), *to = path_join(t->to, name);
    if (is_dir) {
        tree_copy inner = {from, to, t->extensions, true};
        sys_list(from, copy_tree_entry, &inner);
        t->ok = inner.ok;
    } else {
        bool wanted = !t->extensions;
        for (int i = 0; !wanted && t->extensions[i]; i++) wanted = has_extension(name, t->extensions[i]);
        if (wanted) {
            sys_mkdirs(t->to);
            if (!sys_copy_file(from, to)) {
                fprintf(stderr, "tide: can't copy %s to %s\n", from, to);
                t->ok = false;
            }
        }
    }
    free(from);
    free(to);
}

// Copies the files of `from` and its folders that have one of `extensions` into `to`, laid out the same.
static bool copy_tree(const char *from, const char *to, const char *const *extensions)
{
    tree_copy t = {from, to, extensions, true};
    sys_list(from, copy_tree_entry, &t);
    return t.ok;
}

static bool is_slash(const char c)
{
    return c == '/' || c == '\\';
}

// What follows `base` in `path`, when `path` is inside it, whichever way their slashes lean; else NULL.
static const char *path_under(const char *path, const char *base)
{
    size_t i = 0;
    for (; base[i]; i++) {
        if (is_slash(base[i]) ? !is_slash(path[i]) : path[i] != base[i]) return NULL;
    }
    if (i && is_slash(base[i - 1])) return path + i;
    return is_slash(path[i]) ? path + i + 1 : NULL;
}

static void put_slashed(sb *out, const char *path)
{
    for (; *path; path++) sb_printf(out, "%c", *path == '\\' ? '/' : *path);
}

// A file tide would compile, as a line of sources.txt: where it is in the folder (`placed`), and of its compiler's
// arguments the ones that say how its code is made (the language, the determinism flags, the optimization, macros and
// the two folders of headers), not this machine's target, debugger or paths.
static void put_source(sb *out, const build *b, const compile_job *job, const char *placed)
{
    static const char *const kept[] = {"-fno-fast-math", "-ffp-contract=off", "-w", "-nostdinc++", "-fno-exceptions",
                                       "-fno-rtti", "-fno-threadsafe-statics", NULL};
    sb_put(out, "source\t");
    put_slashed(out, placed);
    sb_put(out, "\t");
    bool first = true;
    for (int i = 0; i < job->a.count; i++) {
        const char *a = job->a.items[i];
        const char *flag = NULL;
        char macro[1024];
        if (strncmp(a, "-std=", 5) == 0 || (a[0] == '-' && a[1] == 'O')) flag = a;
        else if (strcmp(a, "-D") == 0 && i + 1 < job->a.count) {
            snprintf(macro, sizeof macro, "-D%s", job->a.items[++i]);
            flag = macro;
        } else if (strncmp(a, "-D", 2) == 0) flag = a;
        else if (strncmp(a, "-I", 2) == 0) flag = strcmp(a + 2, b->include) == 0 ? "-I@/include" : "-I@/game";
        for (int k = 0; !flag && kept[k]; k++) {
            if (strcmp(a, kept[k]) == 0) flag = a;
        }
        if (!flag) continue;
        sb_printf(out, "%s%s", first ? "" : " ", flag);
        first = false;
    }
    sb_put(out, "\n");
}

typedef struct platform_sources {
    sb *out;
    const char *base; // <root>/src/platform
} platform_sources;

static void put_platform_source(void *user, const char *source)
{
    const platform_sources *p = user;
    const char *rest = path_under(source, p->base);
    // Vulkan is a window's: inside another program, what's drawn is written down for it (gpu_record.c)
    if (!rest || strcmp(path_base(source), "gpu_vk.c") == 0) return;
    sb_put(p->out, "source\tplatform/");
    put_slashed(p->out, rest);
    sb_put(p->out, "\t-std=c17 -fno-fast-math -ffp-contract=off -w -O2 -I@/include -I@/platform/src -I@/platform/third_party "
                   "-I@/platform/gen/kernels\n");
}

static int tide_unity_ios(const char *root, const build_options *opts)
{
    build b = {0};
    if (!build_setup(&b, root, opts, false)) return 1;
    char *platform = path_join(root, "src/platform");
    char *embedded = path_join(platform, "embedded/window.c");
    if (!sys_exists(embedded)) {
        fprintf(stderr, "tide: this installation can't build iOS games: %s is missing\n", platform);
        fprintf(stderr, "  = note: reinstall tide, or for a build of this repo install its platform sources (the package preset)\n");
        return 1;
    }
    free(embedded);
    char *dir = path_absolute(opts->output);
    char *gen = path_join(b.cache, "gen-unity");
    sys_mkdirs(dir);
    sys_mkdirs(gen);
    if (!generate(&b, gen, true, NULL)) return 1;
    char *main_c = path_join(gen, "library.c");
    char *game_c = path_join(gen, "game.c");
    if (!sys_write_text(main_c, "// Generated by tide. Do not edit.\n"
                                "#define TIDE_HAS_EMBED 1 // tide/run.h's table has tide_game_embed and the layout\n"
                                "#include \"game.h\"\n"
                                "#include \"tide/run.h\"\n"
                                "\n"
                                "// The game, linked into the program that runs it (tide_embed_desc.game)\n"
                                "TIDE_HOST_EXPORT const tide_host_game *tide_host_library(void)\n"
                                "{\n"
                                "    return &tide_host_game_api;\n"
                                "}\n")) {
        fprintf(stderr, "tide: can't write %s\n", main_c);
        return 1;
    }
    // Every file of the build, as tide would compile it: nothing here was compiled before, so each is listed
    char *cache = b.cache;
    b.cache = path_join(cache, "unity-ios");
    sys_remove_tree(b.cache);
    sys_mkdirs(b.cache);
    file_list objects = {0};
    add_file(&objects, path_join(b.cache, "game.o"));
    add_file(&objects, path_join(b.cache, "library.o"));
    compiles list = {0};
    c_side c = {0};
    if (!queue_game(&b, &list, gen, game_c, main_c, &objects, &c)) return 1;
    char *out = path_join(dir, "ios");
    char *tide = path_join(out, "Tide");
    sys_remove_tree(out);
    sys_mkdirs(tide);
    char *engine = path_join(root, "src/engine");
    static const char *const code[] = {".c", ".cpp", ".cc", ".cxx", ".h", ".hpp", ".hh", ".hxx", ".inl", ".inc", NULL};
    char *to_include = path_join(tide, "include"), *to_engine = path_join(tide, "engine"), *to_game = path_join(tide, "game");
    char *to_platform = path_join(tide, "platform");
    bool ok = copy_tree(b.include, to_include, NULL) && copy_tree(engine, to_engine, code) && copy_tree(gen, to_game, code)
        && copy_tree(platform, to_platform, code);
    sb text = {0};
    sb_put(&text, "tide sources 1\nframework\tSecurity\nframework\tCoreFoundation\n");
    if (b.info.microphone) sb_put(&text, "needs\tmicrophone\n"); // The game says Clip.Microphone: its app asks to record
    for (int i = 0; i < list.count && ok; i++) {
        const compile_job *job = &list.items[i];
        const char *source = job->made[0], *rest;
        char *placed = NULL;
        if ((rest = path_under(source, engine))) placed = format("engine/%s", rest, NULL);
        else if ((rest = path_under(source, gen))) placed = format("game/%s", rest, NULL);
        for (int p = 0; !placed && p < b.packages.count; p++) {
            if (!(rest = path_under(source, b.packages.items[p].folder))) continue;
            // Its C with the headers beside it, once for the package
            char *sub = format("packages/%s", b.packages.items[p].name, NULL);
            char *to = path_join(tide, sub);
            if (!sys_exists(to)) ok = copy_tree(b.packages.items[p].folder, to, code);
            placed = format("%s/%s", sub, rest);
            free(to);
            free(sub);
        }
        if (!placed && (rest = path_under(source, b.folder))) {
            char *to = path_join(tide, "own");
            if (!sys_exists(to)) ok = copy_tree(b.folder, to, code);
            placed = format("own/%s", rest, NULL);
            free(to);
        }
        if (!placed) {
            fprintf(stderr, "tide: %s is in none of the folders an iOS player's sources come from\n", source);
            ok = false;
            break;
        }
        put_source(&text, &b, job, placed);
        free(placed);
    }
    platform_sources listed = {&text, platform};
    char *platform_folder = path_join(platform, ""); // Ending in a slash, as folder_find takes one
    if (ok) folder_find(platform_folder, ".c", put_platform_source, &listed);
    free(platform_folder);
    // Prebuilt libraries are the project's own to add: tide can't tell an iOS one from a Mac's
    file_list libraries = own_files_of(b.folder, library_extensions);
    for (int p = 0; p < b.packages.count; p++) {
        file_list more = own_files_of(b.packages.items[p].folder, library_extensions);
        for (int i = 0; i < more.count; i++) add_file(&libraries, more.items[i]);
        free_files(&more);
    }
    for (int i = 0; i < libraries.count; i++) {
        fprintf(stderr, "%s:1:1: warning: tide doesn't add this library to an iOS player: add one built for iOS to the "
                        "Xcode project yourself, if the game's C needs it there\n", libraries.items[i]);
    }
    free_files(&libraries);
    char *manifest = path_join(tide, "sources.txt");
    if (ok && !sys_write_file(manifest, text.data ? text.data : "", text.len)) {
        fprintf(stderr, "tide: can't write %s\n", manifest);
        ok = false;
    }
    char *pack = pack_of(gen), *packed = path_join(out, "pack");
    if (ok && sys_exists(pack) && !sys_copy_file(pack, packed)) {
        fprintf(stderr, "tide: can't copy %s to %s\n", pack, packed);
        ok = false;
    }
    char *map = path_join(dir, "unity.json");
    const char *mapped = b.unity_map ? b.unity_map : "{\"assets\": []}\n";
    if (ok && !sys_write_file(map, mapped, strlen(mapped))) {
        fprintf(stderr, "tide: can't write %s\n", map);
        ok = false;
    }
    if (ok) {
        write_game_hash(gen, dir);
        printf("tide: wrote the game for Unity's iOS player in %s\n", dir);
    }
    free_compiles(&list);
    free_game_c(&c);
    free_files(&objects);
    free(b.cache);
    b.cache = cache;
    return ok ? 0 : 1;
}

// While the game's code doesn't build, the C# of its components still comes: a project starts with code that spawns a
// Unity prefab, which doesn't build until the prefab is made, which needs the component the code declares. So after a
// build that failed, tide unity builds the game's declarations alone (--declarations, quietly: the errors are the
// build's own) into <-o>/declared, which writes the project's Packages/com.tide.game from them. Nothing runs that
// build: the editor's game goes on with its last, and the next build that works writes the C# again.
static void write_unity_declarations(const run *r)
{
    const build_options *opts = r->b.opts;
    if (!opts->unity_assets) return;
    char *dir = path_join(r->dir, "declared");
    char *bin = sys_exe_dir();
    char *tide = path_join(bin, "tide" EXE_SUFFIX); // Itself: the compiler is clang where tide hasn't it built in
    free(bin);
    const int fixed = 10;
    const char **argv = calloc((size_t)(fixed + 2 * opts->define_count + 1), sizeof *argv);
    if (!argv) abort();
    int n = 0;
    argv[n++] = tide;
    argv[n++] = "unity";
    argv[n++] = r->b.folder;
    argv[n++] = "-o";
    argv[n++] = dir;
    argv[n++] = "--declarations";
    argv[n++] = "--assets";
    argv[n++] = opts->unity_assets;
    if (opts->distribution) argv[n++] = "--distribution";
    else if (opts->release) argv[n++] = "--release";
    if (opts->optimization) argv[n++] = opts->optimization;
    for (int i = 0; i < opts->define_count; i++) {
        if (strcmp(opts->defines[i], "DEBUG") == 0) continue; // Every build's but --release's, said again there
        argv[n++] = "--define";
        argv[n++] = opts->defines[i];
    }
    argv[n] = NULL;
    sys_run(argv, NULL, true);
    free(argv);
    free(tide);
    free(dir);
}

// A build starting, which the editor shows as it waits (com.tide.unity's TideBuildService), as it shows its end: the
// "built" line, or the errors and "keeps running its last build".
static void building(const run *r)
{
    printf("tide: building game-%u\n", (unsigned)(r->builds + 1u));
    fflush(stdout);
}

// The editor's game built again, by tide as it is now. Where that's another tide than built the host Unity loads
// (installed again, or a development tide built again, under a running editor: each build reads the installation's
// files as they are), the host is built again with it first, so the next Play's host and game are one tide's. A
// Play that's running keeps the host it loaded, which says the new build isn't its tide's and goes on with its own.
static bool unity_build(run *r)
{
    char now[96];
    made_by(&r->b, now);
    if (strcmp(now, r->made_by) != 0) {
        r->b.headers = header_stamp(r->b.include); // What was compiled with the headers as they were isn't kept
        r->b.engine_built = false;
        if (!write_unity_library(r) || !build_embed_host(r)) {
            r->made_by[0] = '\0'; // The host is still the old tide's: built again with the next build
            return false;
        }
    }
    return build_library(r);
}

// tide unity --declarations: the game's types alone, and the C# made of them (write_unity_declarations).
static int tide_unity_declared(const char *root, const build_options *opts)
{
    run r = {0};
    if (!build_setup(&r.b, root, opts, true)) return 1;
    r.dir = path_absolute(opts->output);
    r.gen = path_join(r.dir, "gen");
    if (!sys_mkdirs(r.gen)) return 1;
    r.builds = highest_numbered(r.dir, "game-", LIBRARY_SUFFIX);
    r.packs = highest_numbered(r.dir, "pack-", "");
    return write_unity_library(&r) && build_library(&r) && write_unity_schema(&r) ? 0 : 1;
}

int tide_unity(const char *root, const build_options *opts)
{
    if (opts->web) return tide_unity_web(root, opts);
    if (opts->android) return tide_unity_android(root, opts);
    if (opts->ios) return tide_unity_ios(root, opts);
    if (opts->declarations) return tide_unity_declared(root, opts);
    run r = {0};
    if (!build_setup(&r.b, root, opts, true)) return 1;
    r.dir = path_absolute(opts->output);
    r.gen = path_join(r.dir, "gen");
    if (!sys_mkdirs(r.gen)) {
        fprintf(stderr, "tide: can't make %s\n", r.gen);
        return 1;
    }
    // A running game swaps in a build numbered past the one it runs: go on from what's there
    r.builds = highest_numbered(r.dir, "game-", LIBRARY_SUFFIX);
    r.packs = highest_numbered(r.dir, "pack-", "");
    if (!write_unity_library(&r) || !build_embed_host(&r)) return 1;
    if (!build_library(&r) || !write_unity_schema(&r)) {
        write_unity_declarations(&r);
        if (!opts->watch) return 1;
        fprintf(stderr, "tide: the game will build once its files are fixed\n");
    }
    if (!opts->watch) {
        write_game_hash(r.gen, r.dir);
        printf("tide: built the game for Unity in %s\n", r.dir);
        return 0;
    }
    printf("tide: building the game for Unity in %s whenever its files change\n", r.dir);
    fflush(stdout);
    sys_read_lines();
    uint64_t stamp = game_stamp(&r.b);
    uint64_t assets = asset_stamp(&r.b);
    int64_t changed_at = -1, assets_changed_at = -1;
    // The editor waits for the builds of what it said, before Play: "sync <n>", which "tide: synced <n>" answers once
    // they're done, numbered as lines come one at a time and an answer can cross the next question
    bool sync = false;
    char synced[32] = "";
    while (!sys_input_ended()) { // The editor closed tide's input, or went away
        sys_sleep_ms(250);
        char line[64];
        while (sys_typed_line(line, sizeof line)) {
            if (strcmp(line, "changed") == 0) { // --notified: a file of the project changed, which the editor saw
                changed_at = sys_now_ms();
                continue;
            }
            // Before Play, once the editor's said what changed (its unsaved scenes too)
            if (strncmp(line, "sync", 4) == 0 && (line[4] == '\0' || line[4] == ' ')) {
                sync = true;
                snprintf(synced, sizeof synced, "%s", line + 4);
                continue;
            }
            if (strcmp(line, "restart") != 0) continue; // The editor asks the running game to start over
            char *restart = path_join(r.dir, "restart");
            sys_write_text(restart, "");
            free(restart);
        }
        const uint64_t now = game_stamp(&r.b);
        if (now != stamp) {
            stamp = now;
            changed_at = sys_now_ms();
            continue;
        }
        const uint64_t assets_now = asset_stamp(&r.b);
        if (assets_now != assets) {
            assets = assets_now;
            assets_changed_at = sys_now_ms();
            continue;
        }
        if (changed_at >= 0 && sys_now_ms() - changed_at >= SETTLE_MS) {
            changed_at = -1;
            assets_changed_at = -1; // A build brings the pack as the files are now
            building(&r);
            if (unity_build(&r) && write_unity_schema(&r)) {
                printf("tide: built game-%u\n", (unsigned)r.builds);
            } else {
                write_unity_declarations(&r);
                fprintf(stderr, "tide: the game keeps running its last build\n");
            }
            fflush(stdout);
        } else if (assets_changed_at >= 0 && sys_now_ms() - assets_changed_at >= SETTLE_MS) {
            assets_changed_at = -1;
            if (r.b.info.assets_affect_match) {
                building(&r);
                if (unity_build(&r)) printf("tide: built game-%u\n", (unsigned)r.builds);
                else fprintf(stderr, "tide: the game keeps running its last build\n");
                fflush(stdout);
            } else {
                repack(&r);
            }
        }
        if (sync && changed_at < 0 && assets_changed_at < 0) { // Nothing waits to build: what was said is built
            sync = false;
            printf("tide: synced%s\n", synced);
            fflush(stdout);
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// `tide run --web`: tide serves the game's page on this machine, which asks
// it for the newest build four times a second and starts each new one in the
// running one's place (platform/web/tide.js).

typedef struct web_run {
    run r;
    char *page;
    uint32_t restarts; // Times `r` was typed: the page starts the game over when it changes
    char status[48];
    char *program; // The newest build, read when first asked for
    size_t program_size;
    uint32_t program_build;
    char *pack;    // The newest pack of assets, likewise
    size_t pack_size;
    uint32_t pack_number;
    char *tweaks; // A dev build's tweaks as tidec last worked them out (<gen>/game_tweaks.bin), and a hash of them
    size_t tweaks_size;
    uint32_t tweaks_stamp;
    char *checkpoint; // The checkpoint the page last asked for, and the game's checkpoints' names, a line each
    size_t checkpoint_size;
    char *checkpoint_names;
    // Without watching, the built page's program and pack beside it, and their paths
    char *files[2];
    size_t file_sizes[2];
    char *file_paths[2];
} web_run;

// The game's program for the page: tide/host.h's loop, going on from where
// the last build left it.
static bool write_web_main(const run *r)
{
    char title[600];
    title_field(title, sizeof title, r->b.opts, r->b.name);
    char text[2048];
    snprintf(text, sizeof text,
             "// Generated by tide. Do not edit.\n"
             "#include \"game.h\"\n"
             "#include \"tide/run.h\"\n"
             "\n"
             "extern const tide_layout tide_game_layout;\n"
             "\n"
             "int main(int argc, char **argv)\n"
             "{\n"
             "    static tide_host_game game;\n"
             "    game = tide_host_game_api;\n"
             "    game.layout = &tide_game_layout;\n"
             "    tide_host_run_web(&(tide_run_desc){%s, .stats = %s, .stats_open = %s, .debug_views = %s,\n"
             "                                       .argc = argc, .argv = argv},\n"
             "                      &game);\n"
             "}\n",
             title, r->b.opts->stats ? "true" : "false", r->b.opts->stats_open ? "true" : "false",
             r->b.opts->debug_views ? "true" : "false");
    char *path = path_join(r->gen, "main.c");
    const bool ok = sys_write_text(path, text);
    free(path);
    return ok;
}

// The page: the package's shell, and tide.js as it is, hot reloading and all,
// which loads the program from tide. `args` (--host, --join, --connect, ending with NULL)
// go to the game.
static char *web_page(const char *root, const char *folder, const char *const *args)
{
    char *script_path = path_join(root, "web/tide.js");
    char *shell = page_shell(root, folder);
    char *logo = shell ? page_logo(folder) : NULL;
    char *script = sys_read_file(script_path, NULL);
    free(script_path);
    const char *slot = shell ? strstr(shell, "{{{ SCRIPT }}}") : NULL;
    if (!slot || !logo || !script) {
        if (slot && logo) fprintf(stderr, "tide: the web page's files are missing from %s/web; reinstall tide\n", root);
        free(shell);
        free(logo);
        free(script);
        return NULL;
    }
    char arguments[512];
    page_arguments(arguments, sizeof arguments, args);
    char before[600];
    snprintf(before, sizeof before, "<script>\nTide.reload = true;\n%s", arguments);
    const char *after = "</script>";
    const size_t n = (size_t)(slot - shell) + strlen(logo) + strlen(before) + strlen(script) + strlen(after)
                   + strlen(slot + strlen("{{{ SCRIPT }}}")) + 1;
    char *page = malloc(n);
    if (!page) abort();
    snprintf(page, n, "%.*s%s%s%s%s%s", (int)(slot - shell), shell, logo, before, script, after,
             slot + strlen("{{{ SCRIPT }}}"));
    free(shell);
    free(logo);
    free(script);
    return page;
}

// What a query's `key=` holds, %-decoded, into `out`: false if it isn't there or doesn't fit
static bool query_value(const char *query, const char *key, char *out, const size_t size)
{
    const size_t n = strlen(key);
    for (const char *at = query; at && *at; at = strchr(at, '&') ? strchr(at, '&') + 1 : NULL) {
        if (strncmp(at, key, n) != 0 || at[n] != '=') continue;
        size_t o = 0;
        for (const char *c = at + n + 1; *c && *c != '&'; c++) {
            int byte = (unsigned char)*c;
            if (byte == '%' && isxdigit((unsigned char)c[1]) && isxdigit((unsigned char)c[2])) {
                const char hex[3] = {c[1], c[2], '\0'};
                byte = (int)strtol(hex, NULL, 16);
                c += 2;
            } else if (byte == '+') {
                byte = ' ';
            }
            if (o + 1 >= size) return false;
            out[o++] = (char)byte;
        }
        out[o] = '\0';
        return true;
    }
    return false;
}

// The dev menu of a page, which has no files of this machine, writing a tweak's value into its .tweaks file:
// `/tweak?file=...&name=...&value=...`. The file is a .tweaks file in the game's folder, the name a tweak's, and
// the value one expression, as tide_tweaks_save writes it; the watch loop then works the tweaks out again.
static bool write_page_tweak(const web_run *w, const char *query)
{
    char file[1024], name[256], value[512];
    if (!query_value(query, "file", file, sizeof file) || !query_value(query, "name", name, sizeof name)
        || !query_value(query, "value", value, sizeof value))
        return false;
    const size_t n = strlen(file);
    if (n < 8 || strcmp(file + n - 7, ".tweaks") != 0 || strstr(file, "..") || !asset_path_under(file, w->r.b.folder))
        return false;
    for (const char *c = name; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '.') return false;
    for (const char *c = value; *c; c++)
        if (*c == ';' || *c == '\n' || *c == '\r' || *c == '/') return false; // One value, with nothing after it
    return tide_tweaks_write(file, name, value);
}

// The tweaks' values file tidec last wrote, read again when it changed: its stamp, 0 for none
static uint32_t read_page_tweaks(web_run *w)
{
    char *path = path_join(w->r.gen, "game_tweaks.bin");
    size_t size = 0;
    char *bytes = sys_read_file(path, &size);
    free(path);
    if (!bytes) return w->tweaks_stamp = 0;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; i++) h = (h ^ (uint8_t)bytes[i]) * 16777619u;
    h |= 1u;
    free(w->tweaks);
    w->tweaks = bytes;
    w->tweaks_size = size;
    return w->tweaks_stamp = h;
}

// A dev build's checkpoints for a page, which has no files of this machine (tide/checkpoint.h): in the game's
// `checkpoints` folder, named by letters, digits, '-', '_' and '.' (not first)
static bool page_checkpoint_name(const char *query, char *name, const size_t size)
{
    if (!query_value(query, "name", name, size) || !name[0] || strlen(name) >= 64u) return false;
    for (const char *c = name; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_' && (*c != '.' || c == name)) return false;
    return true;
}

typedef struct page_checkpoint {
    char name[64];
    int64_t when;
} page_checkpoint;

// Which kind a query asks for: a checkpoint's file (no kind, or `kind=checkpoint`) or a recording's
// (`kind=recording`), by its extension; NULL for another
static const char *page_checkpoint_kind(const char *query)
{
    char kind[32];
    if (!query || !query_value(query, "kind", kind, sizeof kind) || strcmp(kind, "checkpoint") == 0) return ".checkpoint";
    return strcmp(kind, "recording") == 0 ? ".recording" : NULL;
}

typedef struct page_checkpoints {
    const char *folder;
    const char *extension;
    page_checkpoint *found;
    size_t count, capacity;
} page_checkpoints;

static void page_checkpoint_found(void *user, const char *file, const bool is_dir)
{
    page_checkpoints *l = user;
    const size_t n = strlen(file), suffix = strlen(l->extension);
    if (is_dir || n <= suffix || n - suffix >= 64u || strcmp(file + n - suffix, l->extension) != 0) return;
    if (l->count == l->capacity) {
        l->capacity = l->capacity ? l->capacity * 2u : 16u;
        l->found = realloc(l->found, l->capacity * sizeof *l->found);
        if (!l->found) abort();
    }
    page_checkpoint *c = &l->found[l->count++];
    memcpy(c->name, file, n - suffix);
    c->name[n - suffix] = '\0';
    char *path = path_join(l->folder, file);
    c->when = sys_mtime(path);
    free(path);
}

static int page_checkpoint_newest(const void *a, const void *b)
{
    const page_checkpoint *x = a, *y = b;
    if (x->when != y->when) return x->when > y->when ? -1 : 1;
    return strcmp(x->name, y->name);
}

// `/checkpoints`: their names, newest first, a line each; `/checkpoint?name=...`: one's bytes; a POST to it saves one.
// With `kind=recording`, a recording's (a match's ticks) beside them instead.
static bool answer_checkpoint(web_run *w, const char *path, const uint8_t *body, const size_t size, serve_reply *reply)
{
    const char *query = strchr(path, '?');
    const char *extension = page_checkpoint_kind(query ? query + 1 : NULL);
    if (!extension) return false;
    char *folder = path_join(w->r.b.folder, "checkpoints");
    char name[64];
    bool answered = true;
    if (!body && (strcmp(path, "/checkpoints") == 0 || strncmp(path, "/checkpoints?", 13) == 0)) {
        page_checkpoints l = {folder, extension, NULL, 0, 0};
        sys_list(folder, page_checkpoint_found, &l);
        if (l.count) qsort(l.found, l.count, sizeof *l.found, page_checkpoint_newest);
        free(w->checkpoint_names);
        w->checkpoint_names = malloc(l.count * 64u + 1u);
        if (!w->checkpoint_names) abort();
        size_t at = 0;
        for (size_t i = 0; i < l.count; i++) at += (size_t)sprintf(w->checkpoint_names + at, "%s\n", l.found[i].name);
        w->checkpoint_names[at] = '\0';
        free(l.found);
        *reply = (serve_reply){200, "text/plain; charset=utf-8", w->checkpoint_names, at};
    } else if (strncmp(path, "/checkpoint?", 12) == 0 && page_checkpoint_name(path + 12, name, sizeof name)) {
        char file[96];
        snprintf(file, sizeof file, "%s%s", name, extension);
        char *at = path_join(folder, file);
        if (body) {
            // Written whole beside it, then in its place, as a native run writes one
            char *part = path_join(folder, "saving.part");
            const bool saved = sys_mkdirs(folder) && sys_write_file(part, (const char *)body, size) && sys_rename(part, at);
            if (saved) *reply = (serve_reply){200, "text/plain; charset=utf-8", "", 0};
            else fprintf(stderr, "tide: the page's checkpoint %s couldn't be written to %s\n", name, at);
            free(part);
        } else {
            free(w->checkpoint);
            w->checkpoint = sys_read_file(at, &w->checkpoint_size);
            if (w->checkpoint) *reply = (serve_reply){200, "application/octet-stream", w->checkpoint, w->checkpoint_size};
        }
        free(at);
    } else {
        answered = false;
    }
    free(folder);
    return answered;
}

static void answer_web(void *user, const char *path, const uint8_t *body, const size_t size, serve_reply *reply)
{
    web_run *w = user;
    if (w->r.b.opts->watch && answer_checkpoint(w, path, body, size, reply)) return;
    if (body) return; // No other POST
    char newest[64], pack[64];
    snprintf(newest, sizeof newest, "/game-%u.wasm", (unsigned)w->r.builds);
    snprintf(pack, sizeof pack, "/pack-%u", (unsigned)w->r.packs);
    if (strcmp(path, "/") == 0) {
        *reply = (serve_reply){200, "text/html; charset=utf-8", w->page, strlen(w->page)};
        return;
    }
    for (int i = 0; i < 2; i++) { // A built page's program and pack
        if (w->files[i] && path[0] == '/' && strcmp(path + 1, path_base(w->file_paths[i])) == 0) {
            *reply = (serve_reply){200, i ? "application/octet-stream" : "application/wasm", w->files[i], w->file_sizes[i]};
            return;
        }
    }
    if (w->r.b.opts->watch && strcmp(path, "/build") == 0) {
        // The newest build, how often to start over, the newest pack of assets (0 for none), and the tweaks' values
        // (0 for none)
        snprintf(w->status, sizeof w->status, "%u %u %u %u", (unsigned)w->r.builds, (unsigned)w->restarts,
                 (unsigned)w->r.packs, (unsigned)read_page_tweaks(w));
        *reply = (serve_reply){200, "text/plain; charset=utf-8", w->status, strlen(w->status)};
    } else if (w->r.b.opts->watch && strcmp(path, "/tweaks") == 0) {
        if (w->tweaks) *reply = (serve_reply){200, "application/octet-stream", w->tweaks, w->tweaks_size};
    } else if (w->r.b.opts->watch && strncmp(path, "/tweak?", 7) == 0) {
        if (write_page_tweak(w, path + 7)) *reply = (serve_reply){200, "text/plain; charset=utf-8", "", 0};
        else fprintf(stderr, "tide: the page's tweak couldn't be written\n");
    } else if (w->r.packs && strcmp(path, pack) == 0) {
        if (w->pack_number != w->r.packs) {
            char *file = path_join(w->r.dir, pack + 1);
            free(w->pack);
            w->pack = sys_read_file(file, &w->pack_size);
            w->pack_number = w->pack ? w->r.packs : 0;
            free(file);
        }
        if (w->pack) *reply = (serve_reply){200, "application/octet-stream", w->pack, w->pack_size};
    } else if (w->r.b.opts->watch && strcmp(path, newest) == 0) {
        if (w->program_build != w->r.builds) {
            char *file = build_path(&w->r, w->r.builds, ".wasm");
            free(w->program);
            w->program = sys_read_file(file, &w->program_size);
            w->program_build = w->program ? w->r.builds : 0;
            free(file);
        }
        if (w->program) *reply = (serve_reply){200, "application/wasm", w->program, w->program_size};
    }
}

static int run_web(const char *root, const build_options *opts, const bool open_page, const char *const *args)
{
    web_run w = {0};
    run *r = &w.r;
    r->web = true;
    if (opts->watch) {
        if (!build_setup(&r->b, root, opts, false)) return 1;
        open_run(r, true);
        w.page = web_page(root, r->b.folder, args);
        if (!w.page || !write_web_main(r) || !build_library(r)) return 1;
    } else {
        char *page = build_game(root, opts, args);
        if (!page) return 1;
        w.page = sys_read_file(page, NULL);
        if (!opts->single_file) { // ...and what it downloads
            w.file_paths[0] = page_sibling(page, "wasm");
            w.file_paths[1] = page_sibling(page, "pack");
            for (int i = 0; i < 2; i++) w.files[i] = sys_read_file(w.file_paths[i], &w.file_sizes[i]);
        }
        free(page);
        if (!w.page) return 1;
        r->b.opts = opts;
    }

    uint16_t port = 0;
    serve *server = serve_open(&port);
    if (!server) {
        fprintf(stderr, "tide: can't serve the game's page on this machine\n");
        return 1;
    }
    char url[64];
    snprintf(url, sizeof url, "http://127.0.0.1:%u/", (unsigned)port);
    end_build_feedback(true);
    printf("tide: the game is at %s\n", url); // The VS Code extension reads the address from this line
    if (opts->watch) printf("tide: save to reload; r + Enter to restart; Ctrl+C to stop\n");
    else printf("tide: Ctrl+C stops serving the page\n");
    fflush(stdout);
    if (open_page && !sys_open_in_browser(url)) fprintf(stderr, "tide: couldn't open a browser; open %s in one\n", url);
    if (opts->watch) sys_read_lines();

    uint64_t stamp = opts->watch ? game_stamp(&r->b) : 0;
    uint64_t assets = opts->watch ? asset_stamp(&r->b) : 0;
    int64_t changed_at = -1, assets_changed_at = -1;
    for (;;) {
        serve_poll(server, 250, answer_web, &w);
        if (!opts->watch) continue;
        if (typed_restart()) w.restarts++;
        const uint64_t now = game_stamp(&r->b);
        if (now != stamp) {
            stamp = now;
            changed_at = sys_now_ms();
            continue;
        }
        const uint64_t assets_now = asset_stamp(&r->b);
        if (assets_now != assets) {
            assets = assets_now;
            assets_changed_at = sys_now_ms();
            continue;
        }
        if (changed_at >= 0 && sys_now_ms() - changed_at >= SETTLE_MS) {
            changed_at = -1;
            assets_changed_at = -1;
            if (build_library(r)) printf("tide: built it again; the page reloads it\n");
            else fprintf(stderr, "tide: the page keeps running its last build\n");
            fflush(stdout);
        } else if (assets_changed_at >= 0 && sys_now_ms() - assets_changed_at >= SETTLE_MS) {
            assets_changed_at = -1;
            if (r->b.info.assets_affect_match) {
                if (build_library(r)) printf("tide: built it again; the page reloads it\n");
                else fprintf(stderr, "tide: the page keeps running its last build\n");
                fflush(stdout);
            } else {
                repack(r);
            }
        }
    }
}

int tide_run_web(const char *root, const build_options *opts, const bool open_page, const char *const *args)
{
    begin_build_feedback();
    const int code = run_web(root, opts, open_page, args);
    end_build_feedback(code == 0);
    return code;
}

// ---------------------------------------------------------------------------
// Android: the game as a library for each of Android's CPUs, which its
// NativeActivity loads (see platform/android), in an app tide signs itself
// (apk.h).

// The app's ID: its appId setting, or dev.tide.<its name> to test with, since
// an app store would take that one from whoever got there first.
static bool app_id(const build *b, char *out, const size_t size)
{
    if (b->info.app_id[0]) {
        snprintf(out, size, "%s", b->info.app_id);
        return true;
    }
    char name[128];
    size_t n = 0;
    for (const char *c = b->name; *c && n < sizeof name - 1; c++) {
        if (isalnum((unsigned char)*c)) name[n++] = (char)tolower((unsigned char)*c);
    }
    name[n] = '\0';
    if (b->opts->distribution) {
        fprintf(stderr, "tide: an app made to ship needs an ID of its own, which phones and app stores know it by\n");
        fprintf(stderr, "  = note: give the game one in its settings, like 'settings { appId = \"com.studio.%s\"; }'\n",
                n ? name : "game");
        return false;
    }
    snprintf(out, size, "dev.tide.%s%s", n && isalpha((unsigned char)name[0]) ? "" : "game", name);
    return true;
}

// The app's version code, which Android and Google Play only take updates
// with higher ones of: the minutes since 2020 began, so each build is newer
// than the last with no number to keep. SOURCE_DATE_EPOCH stands in for now
// where it's set, for builds that come out the same each time.
static int android_version_code(void)
{
    const char *epoch = getenv("SOURCE_DATE_EPOCH");
    const int64_t now = epoch && *epoch ? strtoll(epoch, NULL, 10) : sys_now();
    const int64_t minutes = (now - 1577836800) / 60; // 2020-01-01
    return minutes > 1 ? (int)minutes : 1;
}

// Links the game for one CPU: a library with the platform layer, built for
// Android in the package (lib/android/<abi>), the game's libraries for that
// CPU, and Android's own.
//
// `unity` links the library Unity's player loads instead (tide_unity_android): the game with tide/embed.h's host, its
// functions kept for the package to call, and no activity of its own, as the process and its exit are Unity's.
static bool link_android(const build *b, const file_list *objects, const c_side *c, const char *output, const bool unity)
{
    char step[80], shown[96];
    snprintf(step, sizeof step, "linking Android %s", android_abis[b->abi]);
    snprintf(shown, sizeof shown, "optimizing across files and linking Android %s", android_abis[b->abi]);
    build_step_shown(step, b->generated_lto ? shown : NULL);
    char *lib_dir = path_join(b->root, "lib/android");
    char *abi_dir = path_join(lib_dir, android_abis[b->abi]);
    char *platform_lib = path_join(abi_dir, "libtide_platform.a");
    free(lib_dir);
    if (!sys_exists(platform_lib)) {
        fprintf(stderr, "tide: this installation can't build Android games: %s is missing\n", abi_dir);
        fprintf(stderr, "  = note: reinstall tide, or for a build of this repo package the android-package presets too\n");
        free(abi_dir);
        free(platform_lib);
        return false;
    }
    args a = {0};
    arg_compiler(&a, b->compiler);
    arg(&a, build_target.flag);
    arg(&a, build_target.sysroot_flag);
    arg(&a, "-shared");
    char *lto_cache = NULL, *lto_jobs = NULL;
    generated_lto_flags(&a, b, &lto_cache, &lto_jobs);
    for (int i = 0; i < objects->count; i++) arg(&a, objects->items[i]);
    for (int i = 0; i < c->objects.count; i++) arg(&a, c->objects.items[i]);
    for (int i = 0; i < c->link.count; i++) arg(&a, c->link.items[i]);
    for (int i = 0; i < b->engine.count; i++) arg(&a, b->engine.items[i]);
    arg(&a, platform_lib);
    arg(&a, "-o");
    arg(&a, output);
    build_flags(&a, b->opts, b->generated_lto && splits_plumbing(b));
    char *exports = NULL;
    // A release collects unused sections; a distribution also strips its
    // symbols and exports only the activity's way in.
    if (b->opts->release && !b->opts->distribution && !b->opts->watch) arg(&a, "-Wl,--gc-sections");
    if (b->opts->distribution && !b->opts->watch && !unity) {
        exports = path_join(b->root, "lib/android/game.exports");
        if (!sys_exists(exports)) {
            fprintf(stderr, "tide: this installation is missing %s; reinstall tide before building an Android distribution\n", exports);
            free(exports);
            free(abi_dir);
            free(platform_lib);
            free(lto_cache);
            free(lto_jobs);
            free(a.items);
            return false;
        }
        arg(&a, "-Wl,--gc-sections,-s");
        arg(&a, "-Xlinker");
        arg(&a, "--version-script");
        arg(&a, "-Xlinker");
        arg(&a, exports);
    }
    // The activity's way in, which nothing in the game calls; exit() as the
    // activity ends an app (__wrap_exit in platform/android/activity.c); a C
    // function nothing defines fails here, not when the app starts; pages of
    // 16 KiB, as Android 15's devices can have.
    static const char *const flags[] = {"-fuse-ld=lld", "-Wl,--no-undefined",
                                        "-Wl,-z,max-page-size=16384", "-nodefaultlibs", "-lc", "-lm", "-ldl",
                                        "-landroid", "-llog", "-laaudio", NULL};
    static const char *const app_flags[] = {"-Wl,-u,ANativeActivity_onCreate", "-Wl,--wrap=exit", NULL};
    file_list keep = {0};
    if (unity) {
        // Each of the embed's functions, from the platform layer's library, which links only what's asked for
        for (int i = 0; embed_exports[i]; i++) {
            char *flag = format("-Wl,-u,%s", embed_exports[i], NULL);
            add_file(&keep, flag);
            free(flag);
        }
        for (int i = 0; i < keep.count; i++) arg(&a, keep.items[i]);
        if (b->opts->distribution) arg(&a, "-Wl,--gc-sections");
    } else {
        arg_list(&a, app_flags);
    }
    arg_list(&a, flags);
    arg(&a, build_target.builtins);
    const int code = sys_run(a.items, NULL, false);
    free_files(&keep);
    free(abi_dir);
    free(platform_lib);
    free(exports);
    if (code == -1) fprintf(stderr, "tide: couldn't start %s; check that the compiler exists and can run on this machine\n", b->compiler);
    // What the link may have lacked: a library that doesn't say it's Android's
    for (int i = 0; code > 0 && i < c->unsure.count; i++) {
        const char *path = c->unsure.items[i];
        if (has_extension(path, ".so")) {
            fprintf(stderr, "  = note: left out %s, which tide took for Linux's: it has no .note.android.ident, the "
                            "note the NDK puts in the libraries it links for Android\n", path);
        } else {
            fprintf(stderr, "  = note: left out %s, which tide took for Linux's: a static library doesn't say which "
                            "of the two it's for, so build it as a shared one (.so) for Android\n", path);
        }
    }
    if (code > 0) explain_link(b, a.items);
    free(a.items);
    free(lto_cache);
    free(lto_jobs);
    return code == 0;
}

// Builds the app, and gives its ID in `package` if it's there. Returns the
// app's path, or NULL after saying what went wrong.
static char *build_android_work(const char *root, const build_options *opts, char *package, const size_t package_size)
{
    build b = {0};
    if (!build_setup(&b, root, opts, false)) return NULL;
    android_ndk ndk;
    if (!android_find_ndk(root, &ndk)) return NULL;
    char *gen = path_join(b.cache, "gen");
    sys_mkdirs(gen);
    if (!generate(&b, gen, false, NULL)) return NULL;
    char id[256];
    if (!app_id(&b, id, sizeof id)) return NULL;
    char *main_c = path_join(gen, "main.c");
    write_main(main_c, opts, b.name);
    char *game_c = path_join(gen, "game.c");

    // Each CPU: objects of its own, in <cache>/<abi>, and the game's libraries
    // for it, of which the shared ones go in the app with the game's. The app
    // is made for Android 16, as Google Play wants.
    char *cache = b.cache;
    apk_desc desc = {.package = id, .lib_name = "game", .version_code = android_version_code(),
                     .version_name = b.info.version[0] ? b.info.version : "1.0",
                     .min_sdk = atoi(ANDROID_API), .target_sdk = 36, .debuggable = !opts->distribution};
    c_side c[ANDROID_ABIS] = {0};
    apk_lib *needed = NULL;
    for (int abi = 0; abi < ANDROID_ABIS; abi++) {
        char target_flag[64];
        snprintf(target_flag, sizeof target_flag, "--target=%s-linux-android" ANDROID_API, android_arches[abi]);
        build_target.flag = target_flag;
        build_target.sysroot_flag = format("--sysroot=%s", ndk.sysroot, NULL);
        build_target.builtins = ndk.builtins[abi];
        b.abi = abi;
        b.cache = path_join(cache, android_abis[abi]);
        sys_mkdirs(b.cache);
        b.engine_built = false;
        b.engine = (file_list){0};
        file_list objects = {0};
        add_file(&objects, path_join(b.cache, "game.o"));
        add_file(&objects, path_join(b.cache, "main.o"));
        compiles list = {0};
        if (!queue_game(&b, &list, gen, game_c, main_c, &objects, &c[abi])
            || !run_compiles(&b, &list) || !find_libraries(&b, &c[abi])) return NULL;
        char *lib = path_join(b.cache, "libgame.so");
        if (!link_android(&b, &objects, &c[abi], lib, false)) return NULL;
        desc.abis[desc.lib_count] = android_abis[abi];
        desc.libs[desc.lib_count++] = lib;
        needed = realloc(needed, sizeof(apk_lib) * (size_t)(desc.needed_count + c[abi].dynamic.count + 1));
        if (!needed) abort();
        for (int i = 0; i < c[abi].dynamic.count; i++) {
            needed[desc.needed_count++] = (apk_lib){android_abis[abi], c[abi].names.items[i], c[abi].dynamic.items[i]};
        }
    }
    desc.needed = needed;
    build_target = (target){0};

    char *output;
    if (opts->output) {
        output = path_absolute(opts->output);
    } else {
        char file[512];
        snprintf(file, sizeof file, "%s.apk", b.name);
        output = default_output(b.folder, file);
    }
    char *output_dir = path_dir(output);
    sys_mkdirs(output_dir);
    desc.label = opts->title ? opts->title : b.info.title[0] ? b.info.title : b.name;
    // Its icon: the game's icon.png, or Tide's
    char *icon = path_join(b.folder, "icon.png");
    if (!sys_exists(icon)) {
        free(icon);
        icon = path_join(root, "lib/android/icon.png");
    }
    desc.icon = sys_exists(icon) ? icon : NULL;
    char *pack = pack_of(gen);
    if (sys_exists(pack) && pack_ships_compressed(opts)) { // The app's is a compressed copy of it, made beside it
        char *shipped = format("%s.shipped", pack, NULL);
        if (!place_file(pack, shipped, true)) return NULL;
        free(pack);
        pack = shipped;
    }
    desc.pack = sys_exists(pack) ? pack : NULL; // The game's assets, as assets/game.pack
    desc.microphone = b.info.microphone;
    char error[512];
    apk_key key;
    bool made;
    char *key_path = android_key_path();
    if (!apk_key_load(key_path, &key, &made, error, sizeof error)) {
        fprintf(stderr, "tide: %s\n", error);
        return NULL;
    }
    if (made) {
        end_build_feedback(true);
        printf("Made the key that signs your Android apps: %s\n"
               "  Keep a copy somewhere safe. An app's updates have to be signed with the key the app was, and on\n"
               "  Google Play it's your upload key.\n",
               key_path);
    }
    begin_build_feedback();
    build_step("packaging Android app");
    if (!apk_write(output, &desc, &key, error, sizeof error)) {
        fprintf(stderr, "tide: %s\n", error);
        return NULL;
    }
    // Made to ship: an App Bundle too, which Google Play takes
    if (opts->distribution) {
        const size_t n = strlen(output);
        char *bundle = format("%s%s", output, ".aab");
        if (n > 4 && strcmp(output + n - 4, ".apk") == 0) strcpy(bundle + n - 4, ".aab");
        if (!apk_bundle_write(bundle, &desc, &key, error, sizeof error)) {
            fprintf(stderr, "tide: %s\n", error);
            return NULL;
        }
        end_build_feedback(true);
        printf("Built %s for Google Play\n", bundle);
    }
    for (int abi = 0; abi < ANDROID_ABIS; abi++) free_game_c(&c[abi]);
    free(needed);
    if (package) snprintf(package, package_size, "%s", id);
    return output;
}

static char *build_android(const char *root, const build_options *opts, char *package, const size_t package_size)
{
    begin_build_feedback();
    char *output = build_android_work(root, opts, package, package_size);
    end_build_feedback(output != NULL);
    return output;
}

// adb's devices, as `adb devices` lists them: how many are ready.
static int android_devices(const char *adb)
{
    char out[4096];
    const char *const argv[] = {adb, "devices", NULL};
    if (sys_capture(argv, out, sizeof out) != 0) return 0;
    int count = 0;
    for (const char *line = strchr(out, '\n'); line; line = strchr(line + 1, '\n')) {
        const char *tab = strchr(line + 1, '\t');
        const char *end = strchr(line + 1, '\n');
        if (tab && (!end || tab < end) && strncmp(tab + 1, "device", 6) == 0) count++;
    }
    return count;
}

// The app's process on the device, or 0 when it isn't running.
static long android_pid(const char *adb, const char *package)
{
    char out[256];
    const char *const argv[] = {adb, "shell", "pidof", package, NULL};
    if (sys_capture(argv, out, sizeof out) != 0) return 0;
    return strtol(out, NULL, 10);
}

// Installs the app. One installed before with another key (another
// machine's) can't be updated: it goes, and this one comes in its place.
static bool install_app(const char *adb, const char *apk, const char *package)
{
    printf("Installing %s...\n", path_base(apk));
    fflush(stdout);
    const char *const install[] = {adb, "install", "-r", apk, NULL};
    char out[4096];
    if (sys_capture(install, out, sizeof out) == 0) return true;
    if (strstr(out, "INSTALL_FAILED_UPDATE_INCOMPATIBLE") || strstr(out, "signatures do not match")) {
        printf("The app on the device was signed with another key: replacing it.\n");
        const char *const uninstall[] = {adb, "uninstall", package, NULL};
        sys_run(uninstall, NULL, true);
    }
    if (sys_run(install, NULL, false) == 0) return true;
    fprintf(stderr, "tide: the device didn't take the app\n");
    return false;
}

// Starts the app, or starts it over, with what goes to its main
// (platform/android): the session's flags.
static bool start_app(const char *adb, const char *package, const char *const *args)
{
    char start[1024];
    int at = snprintf(start, sizeof start, "am start -S -n %s/android.app.NativeActivity", package);
    if (args[0]) {
        at += snprintf(start + at, sizeof start - (size_t)at, " --es tide.args '");
        for (int i = 0; args[i]; i++) {
            for (const char *c = args[i]; *c && at < (int)sizeof start - 8; c++) {
                if (*c != '\'') start[at++] = *c; // Codes and addresses never have quotes
            }
            if (args[i + 1]) start[at++] = ' ';
        }
        at += snprintf(start + at, sizeof start - (size_t)at, "'");
    }
    const char *const launch[] = {adb, "shell", start, NULL};
    if (sys_run(launch, NULL, true) == 0) return true;
    fprintf(stderr, "tide: the app didn't start\n");
    return false;
}

int tide_run_android(const char *root, const build_options *opts, const char *const *args)
{
    char *adb = android_find_adb(root);
    if (!adb) return 1;
    if (android_devices(adb) == 0) {
        fprintf(stderr, "tide: no Android phone or emulator is connected\n");
        fprintf(stderr, "  = note: on the phone, turn on USB debugging (Settings > About phone: tap Build number seven "
                        "times; then System > Developer options > USB debugging), connect it, and allow this computer\n");
        return 1;
    }
    char package[256];
    char *apk = build_android(root, opts, package, sizeof package);
    if (!apk || !install_app(adb, apk, package)) return 1;
    const char *const clear[] = {adb, "logcat", "-c", NULL};
    sys_run(clear, NULL, true);
    if (!start_app(adb, package, args)) return 1;

    // What it prints, until it ends; saving a file makes the app again and
    // starts it over, as the device can't swap code into a running app.
    printf("Running %s on the device; its output follows.\n", package);
    if (opts->watch) printf("Saving a .tide or C file builds it again and starts it over; type r and press Enter to start it "
                           "over, or close it to stop.\n");
    fflush(stdout);
    if (opts->watch) sys_read_lines();
    const char *const logs[] = {adb, "logcat", "-v", "raw", "-s", "tide:V", NULL};
    sys_process *log = sys_start(logs, NULL);
    build watch = {0}; // The game's files and its packages', for their stamp
    if (opts->watch) {
        watch.folder = path_absolute(opts->folder);
        find_packages(watch.folder, &watch.packages);
    }
    uint64_t stamp = opts->watch ? game_stamp(&watch) : 0;
    int64_t changed_at = -1;
    bool seen = false;
    int waits = 0; // Half seconds without the app, since it was started
    for (;;) {
        int code;
        if (log && sys_wait(log, 500, &code)) log = NULL;
        bool restart = opts->watch && typed_restart();
        const uint64_t now = opts->watch ? game_stamp(&watch) : stamp;
        if (now != stamp) {
            stamp = now;
            changed_at = sys_now_ms();
        } else if (changed_at >= 0 && sys_now_ms() - changed_at >= SETTLE_MS) {
            changed_at = -1;
            char *rebuilt = build_android(root, opts, package, sizeof package);
            if (rebuilt && install_app(adb, rebuilt, package)) restart = true;
            else fprintf(stderr, "tide: the device keeps running the last build\n");
        }
        if (restart) {
            if (!start_app(adb, package, args)) break;
            seen = false;
            waits = 0;
            continue;
        }
        const long pid = android_pid(adb, package);
        if (pid) seen = true;
        else waits++;
        if ((seen && !pid) || (!seen && waits > 40) || !log) break;
    }
    if (log) sys_kill(log);
    printf(seen ? "The app ended.\n" : "The app didn't start.\n");
    return seen ? 0 : 1;
}

bool tide_schedule(const build_options *opts, const bool shaders)
{
    char *folder = path_absolute(opts->folder);
    game_packages packages = {0};
    file_list paths;
    int count = 0;
    compile_input *inputs = find_packages(folder, &packages) ? game_inputs(folder, &packages, &paths, &count) : NULL;
    if (!inputs) return false;
    // A Unity project's prefabs and scenes, and its packages' Tide for Unity, as tide unity has them
    unity_sources unity = {0};
    if (opts->unity_assets) {
        unity_package *listed = calloc((size_t)packages.count + 1, sizeof *listed);
        if (!listed) abort();
        for (int i = 0; i < packages.count; i++) listed[i] = (unity_package){packages.items[i].folder, packages.items[i].name};
        const bool read = unity_assets_read(opts->unity_assets, listed, packages.count, &unity);
        free(listed);
        if (!read) {
            unity_sources_free(&unity);
            free(inputs);
            return false;
        }
        inputs = realloc(inputs, sizeof(compile_input) * (size_t)(count + unity.count + 1));
        if (!inputs) abort();
        for (int i = 0; i < unity.count; i++) inputs[count++] = (compile_input){unity.items[i].path, unity.items[i].package, unity.items[i].text};
    }
    const codegen_options codegen = {.name = game_name(folder), .line_directives = true, .shaders = shaders, .game_folder = folder,
                                     .defines = opts->defines, .define_count = opts->define_count,
                                     .profile = shaders ? NULL : opts->measured, .dev = true}; // What a game has at most
    sb text = {0};
    const bool ok = compile_inputs(inputs, count, &codegen, &text);
    unity_sources_free(&unity);
    free(inputs);
    if (!ok) {
        telemetry_fail(TELEMETRY_ERROR_COMPILE);
        return false;
    }
    fputs(text.data, stdout);
    return true;
}
