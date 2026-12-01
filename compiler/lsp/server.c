#include "server.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "common.h"
#include "folders.h"
#include "graph.h"
#include "json.h"
#include "model_metadata.h"
#include "packages.h"

enum {
    INVALID_REQUEST = -32600,
    METHOD_NOT_FOUND = -32601,
    PARSE_ERROR = -32700,
    INVALID_PARAMS = -32602,
    REQUEST_FAILED = -32803,
    REQUEST_CANCELLED = -32800,
};

// The id of our one request of the editor: to watch files for us.
#define WATCH_REQUEST "tidels-watch"

void lsp_init(lsp_server *s, const lsp_send_fn send, void *user)
{
    memset(s, 0, sizeof *s);
    s->send = send;
    s->user = user;
}

static void free_kept(lsp_server *s);
static void free_asset_registrations(lsp_server *s);

static void forget_unsettled(lsp_server *s)
{
    for (int i = 0; i < s->unsettled_count; i++) free(s->unsettled[i]);
    free(s->unsettled);
    s->unsettled = NULL;
    s->unsettled_count = 0;
}

void lsp_free(lsp_server *s)
{
    forget_unsettled(s);
    for (int i = 0; i < s->doc_count; i++) {
        free(s->docs[i].uri);
        free(s->docs[i].text);
    }
    free(s->docs);
    s->docs = NULL;
    s->doc_count = s->doc_cap = 0;
    for (int i = 0; i < s->root_count; i++) free(s->roots[i]);
    free(s->roots);
    s->roots = NULL;
    s->root_count = 0;
    free_kept(s);
    free_asset_registrations(s);
    free(s->rename_filters);
    free(s->asset_watchers);
    s->rename_filters = s->asset_watchers = NULL;
    s->analyzed = false;
}

static char *copy_string(const char *text, const size_t len)
{
    char *out = malloc(len + 1);
    if (!out) abort();
    memcpy(out, text, len);
    out[len] = '\0';
    return out;
}

// ---------------------------------------------------------------------------
// Documents

static lsp_document *find_doc(lsp_server *s, const char *uri)
{
    for (int i = 0; i < s->doc_count; i++) {
        if (strcmp(s->docs[i].uri, uri) == 0) return &s->docs[i];
    }
    return NULL;
}

static lsp_document *set_doc(lsp_server *s, const char *uri, const json *text)
{
    lsp_document *d = find_doc(s, uri);
    if (!d) {
        if (s->doc_count == s->doc_cap) {
            s->doc_cap = s->doc_cap ? s->doc_cap * 2 : 8;
            lsp_document *docs = realloc(s->docs, sizeof(lsp_document) * (size_t)s->doc_cap);
            if (!docs) abort();
            s->docs = docs;
        }
        d = &s->docs[s->doc_count++];
        d->uri = copy_string(uri, strlen(uri));
        d->text = NULL;
    }
    free(d->text);
    d->text = copy_string(text->string, text->string_len);
    d->len = text->string_len;
    return d;
}

static void close_doc(lsp_server *s, const char *uri)
{
    lsp_document *d = find_doc(s, uri);
    if (!d) return;
    free(d->uri);
    free(d->text);
    *d = s->docs[--s->doc_count];
}

// Runs the analysis on `d` unless it's already the analysed one.
// ---------------------------------------------------------------------------
// Games: the files analysed together

// "file:///D:/a%20b.tide" -> "D:/a b.tide", malloc'd.
static char *uri_to_path(const char *uri)
{
    const char *p = strncmp(uri, "file://", 7) == 0 ? uri + 7 : uri;
    // file:///D:/x and file:///d%3A/x on Windows: drop the slash before the drive.
    if (p[0] == '/' && isalpha((unsigned char)p[1]) && (p[2] == ':' || (p[2] == '%' && p[3] == '3'))) p++;
    char *out = malloc(strlen(p) + 1);
    if (!out) abort();
    size_t n = 0;
    for (; *p; p++) {
        if (p[0] == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            const char hex[3] = {p[1], p[2], 0};
            out[n++] = (char)strtol(hex, NULL, 16);
            p += 2;
        } else {
            out[n++] = *p == '\\' ? '/' : *p;
        }
    }
    out[n] = '\0';
    return out;
}

// "D:/a b.tide" -> "file:///D:/a%20b.tide", malloc'd.
static char *path_to_uri(const char *path)
{
    jbuf b = {0};
    jb_put(&b, path[0] == '/' ? "file://" : "file:///");
    for (const char *p = path; *p; p++) {
        if (*p == '\\') jb_put(&b, "/");
        else if (*p == ' ' || *p == '%' || *p == '#' || *p == '?') jb_printf(&b, "%%%02X", (unsigned char)*p);
        else jb_putn(&b, p, 1);
    }
    return b.data;
}

static bool same_path(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a == '\\' ? '/' : *a;
        char y = *b == '\\' ? '/' : *b;
#ifdef _WIN32
        x = (char)tolower((unsigned char)x); // Windows paths ignore case
        y = (char)tolower((unsigned char)y);
#endif
        if (x != y) return false;
        if (x == '\0') return true;
    }
}

static char *read_all(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = malloc((size_t)(size > 0 ? size : 0) + 1);
    const size_t n = text ? fread(text, 1, (size_t)(size > 0 ? size : 0), f) : 0;
    fclose(f);
    if (text) text[n] = '\0';
    *len = n;
    return text;
}

// A game's files, without repeats, with the package each is in (NULL for
// the game's own files).
typedef struct path_list {
    char **items;
    char **packages;
    int count;
    char *game_folder; // The folder the game is, for a game that's one (ending in '/'); NULL for a manifest's
    char **roots;      // Its folder and its packages', where a moved asset is looked for
    int root_count;
} path_list;

typedef struct lsp_asset_context {
    path_list game;
} lsp_asset_context;

static void find_asset_contexts(lsp_server *s);
static bool same_game_context(const path_list *game, const char *alone, const path_list *seen);
static void copy_game_context(path_list *game, const path_list *list, const char *alone);

static void add_root_folder(path_list *list, const char *folder)
{
    list->roots = realloc(list->roots, sizeof(char *) * (size_t)(list->root_count + 1));
    if (!list->roots) abort();
    list->roots[list->root_count++] = copy_string(folder, strlen(folder));
}

static void add_path_in(path_list *list, const char *path, const char *package)
{
    for (int i = 0; i < list->count; i++)
        if (same_path(list->items[i], path)) return;
    list->items = realloc(list->items, sizeof(char *) * (size_t)(list->count + 1));
    list->packages = realloc(list->packages, sizeof(char *) * (size_t)(list->count + 1));
    if (!list->items || !list->packages) abort();
    list->items[list->count] = copy_string(path, strlen(path));
    list->packages[list->count++] = package ? copy_string(package, strlen(package)) : NULL;
}

static void add_path(void *user, const char *path)
{
    add_path_in(user, path, NULL);
}

// A visitor consumes its paths; active contexts must survive that analysis.
static path_list copy_paths(const path_list *list)
{
    path_list copy = {.count = list->count};
    if (copy.count > 0) {
        copy.items = malloc(sizeof *copy.items * (size_t)copy.count);
        copy.packages = malloc(sizeof *copy.packages * (size_t)copy.count);
        if (!copy.items || !copy.packages) abort();
        for (int i = 0; i < copy.count; i++) {
            copy.items[i] = copy_string(list->items[i], strlen(list->items[i]));
            copy.packages[i] = list->packages[i] ? copy_string(list->packages[i], strlen(list->packages[i])) : NULL;
        }
    }
    if (list->game_folder) copy.game_folder = copy_string(list->game_folder, strlen(list->game_folder));
    for (int i = 0; i < list->root_count; i++) add_root_folder(&copy, list->roots[i]);
    return copy;
}

static void free_roots(path_list *list)
{
    for (int i = 0; i < list->root_count; i++) free(list->roots[i]);
    free(list->roots);
    free(list->game_folder);
    list->roots = NULL;
    list->game_folder = NULL;
    list->root_count = 0;
}

static void free_paths(path_list *list)
{
    for (int i = 0; i < list->count; i++) {
        free(list->items[i]);
        free(list->packages[i]);
    }
    free(list->items);
    free(list->packages);
    free_roots(list);
    *list = (path_list){0};
}

static bool contains_path(const path_list *list, const char *path)
{
    for (int i = 0; i < list->count; i++) {
        if (same_path(list->items[i], path)) return true;
    }
    return false;
}

static bool is_folder(const char *path)
{
    const size_t n = strlen(path);
    return n > 0 && (path[n - 1] == '/' || path[n - 1] == '\\');
}

// Whether `path` is in `folder` (ending in '/') or its subfolders.
static bool under(const char *path, const char *folder)
{
    const size_t n = strlen(folder);
    if (strlen(path) <= n) return false;
    char *start = copy_string(path, n);
    const bool inside = same_path(start, folder);
    free(start);
    return inside;
}

// Whether `path` is a .tide file in `folder` (ending in '/') or its subfolders.
static bool in_folder(const char *path, const char *folder)
{
    const size_t len = strlen(path);
    return ((len >= 5 && same_path(path + len - 5, ".tide"))
            || (len >= 8 && same_path(path + len - 8, ".tprefab"))
            || (len >= 10 && same_path(path + len - 10, ".tidegraph"))) && under(path, folder);
}

static int compare_paths(const void *a, const void *b)
{
    return path_compare(*(const char *const *)a, *(const char *const *)b);
}

// The folder `path` is in, or the one `path` (a folder) is in, ending in '/':
// "D:/a/b.tide" and "D:/a/b/" -> "D:/a/". NULL at the top. malloc'd.
static char *parent_folder(const char *path)
{
    size_t n = strlen(path);
    if (n > 0 && (path[n - 1] == '/' || path[n - 1] == '\\')) n--;
    while (n > 0 && path[n - 1] != '/' && path[n - 1] != '\\') n--;
    return n > 0 ? copy_string(path, n) : NULL;
}

// Whether `folder` (ending in '/') is a game or a package of its own.
static bool has_packages(const char *folder)
{
    jbuf path = {0};
    jb_printf(&path, "%s%s", folder, PACKAGES_FILE);
    FILE *f = fopen(path.data, "rb");
    jb_free(&path);
    if (f) fclose(f);
    return f != NULL;
}

// Whether `path` is a .tide file in `folder` (ending in '/') or its
// subfolders, but not in a game or a package of their own there.
static bool in_own_folder(const char *path, const char *folder)
{
    if (!in_folder(path, folder)) return false;
    bool own = true;
    for (char *dir = parent_folder(path); dir;) {
        if (strlen(dir) <= strlen(folder)) {
            free(dir);
            break;
        }
        own = own && !has_packages(dir);
        char *up = parent_folder(dir);
        free(dir);
        dir = up;
    }
    return own;
}

typedef struct found_files {
    path_list *list;
    const char *package;
} found_files;

static void add_found(void *user, const char *path)
{
    const found_files *f = user;
    add_path_in(f->list, path, f->package);
}

// Every .tide file in `folder` and its subfolders, with new files the editor
// hasn't saved yet, by path: in `package` (NULL for the game's own). With
// `own`, but those of games and packages of their own in its subfolders, as
// tide builds them; without, every one, as tide_add_game does.
static void add_folder(const lsp_server *s, path_list *list, const char *folder, const char *package, const bool own)
{
    const int start = list->count;
    found_files f = {list, package};
    if (own) folder_find_own(folder, ".tide", add_found, &f);
    else folder_find(folder, ".tide", add_found, &f);
    if (own) folder_find_own(folder, ".tprefab", add_found, &f);
    else folder_find(folder, ".tprefab", add_found, &f);
    if (own) folder_find_own(folder, ".tidegraph", add_found, &f);
    else folder_find(folder, ".tidegraph", add_found, &f);
    for (int k = 0; k < s->doc_count; k++) {
        char *open = uri_to_path(s->docs[k].uri);
        if (own ? in_own_folder(open, folder) : in_folder(open, folder)) add_path_in(list, open, package);
        free(open);
    }
    if (list->count > start) qsort(list->items + start, (size_t)(list->count - start), sizeof(char *), compare_paths);
}

// A game made in Unity (packages.h), whose own files have just been added
// from its Assets folder at `assets`: not those in folders Unity leaves out,
// and then what tide unity wrote of the project's prefabs and scenes and its
// own declarations (UnityEngine.Prefabs, UnityEngine.Source...) in the
// project's Library/Tide, and the game's C# lowered to Tide there, as tide
// compiles them after the game's.
static void add_unity_game(const lsp_server *s, path_list *list, const char *assets)
{
    const size_t n = strlen(assets);
    int kept = 0;
    for (int i = 0; i < list->count; i++) {
        if (in_folder(list->items[i], assets) && packages_unity_left_out(list->items[i] + n)) {
            free(list->items[i]);
            free(list->packages[i]);
            continue;
        }
        list->items[kept] = list->items[i];
        list->packages[kept++] = list->packages[i];
    }
    list->count = kept;
    jbuf made = {0};
    jb_printf(&made, "%.*sLibrary/Tide/prefabs/", (int)(n - 7), assets); // Beside Assets/
    add_folder(s, list, made.data, NULL, false);
    jb_free(&made);
    jbuf declared = {0};
    jb_printf(&declared, "%.*sLibrary/Tide/Unity.tide", (int)(n - 7), assets);
    FILE *f = fopen(declared.data, "rb");
    if (f) {
        fclose(f);
        add_path(list, declared.data);
    }
    jb_free(&declared);
    // ...and the game's C#, as Unity's compile lowered it (com.tide.unity's analyzer), which tide compiles last
    jbuf lowered = {0};
    jb_printf(&lowered, "%.*sLibrary/Tide/csharp/", (int)(n - 7), assets);
    add_folder(s, list, lowered.data, NULL, false);
    jb_free(&lowered);
}

// The files of the game in `folder`, as tide compiles them: each of its
// packages' (packages.h), then its own. A package's folder is the package on
// its own, with the packages it needs. Packages from git that aren't
// downloaded yet are left out.
static void add_game(const lsp_server *s, path_list *list, const char *folder)
{
    game_packages g;
    packages_resolve(folder, &g, NULL, NULL, NULL);
    for (int i = 0; i < g.count; i++) {
        add_folder(s, list, g.items[i].folder, g.items[i].name, true);
        add_root_folder(list, g.items[i].folder);
    }
    add_folder(s, list, g.file.folder, g.file.name, true);
    if (packages_unity_assets(g.file.folder)) add_unity_game(s, list, g.file.folder);
    free(list->game_folder);
    list->game_folder = copy_string(g.file.folder, strlen(g.file.folder));
    add_root_folder(list, g.file.folder);
    packages_free(&g);
}

// A line of a manifest: a game and one of its files, or a folder (ending in
// '/') for every .tide file in it and its subfolders, as tide_add_game lists a
// game without SOURCES. A file of a package the game is built with has the
// package's name after it. Games of different manifests are different games.
typedef struct manifest_line {
    int manifest;
    const char *game;
    const char *path;
    const char *package; // NULL for the game's own
} manifest_line;

typedef struct manifests {
    char **sources; // Their paths
    char **texts;
    int count;
    manifest_line *lines;
    int line_count;
} manifests;

static void read_manifest(manifests *m, const char *source)
{
    for (int i = 0; i < m->count; i++)
        if (same_path(m->sources[i], source)) return;
    size_t len;
    char *text = read_all(source, &len);
    if (!text) return;
    m->sources = realloc(m->sources, sizeof(char *) * (size_t)(m->count + 1));
    m->texts = realloc(m->texts, sizeof(char *) * (size_t)(m->count + 1));
    m->sources[m->count] = copy_string(source, strlen(source));
    m->texts[m->count] = text;
    for (char *line = text; *line;) {
        char *end = line + strcspn(line, "\n");
        char *next = *end ? end + 1 : end;
        *end = '\0';
        if (end > line && end[-1] == '\r') end[-1] = '\0';
        char *tab = strchr(line, '\t');
        if (tab) {
            *tab = '\0';
            char *package = strchr(tab + 1, '\t');
            if (package) *package++ = '\0';
            m->lines = realloc(m->lines, sizeof(manifest_line) * (size_t)(m->line_count + 1));
            m->lines[m->line_count++] = (manifest_line){m->count, line, tab + 1, package && *package ? package : NULL};
        }
        line = next;
    }
    m->count++;
}

static void free_manifests(manifests *m)
{
    for (int i = 0; i < m->count; i++) {
        free(m->sources[i]);
        free(m->texts[i]);
    }
    free(m->sources);
    free(m->texts);
    free(m->lines);
}

static void read_game_manifests(const lsp_server *s, manifests *m)
{
    for (int i = 0; i < s->root_count; i++) {
        jbuf source = {0};
        jb_printf(&source, "%sbuild/tools/games.txt", s->roots[i]);
        read_manifest(m, source.data);
        jb_free(&source);
    }
    if (s->manifest) read_manifest(m, s->manifest);
}

static const manifest_line *manifest_game_of(const manifests *m, const char *path)
{
    for (int i = 0; i < m->line_count; i++) {
        const char *file = m->lines[i].path;
        if (is_folder(file) ? in_folder(path, file) : same_path(file, path)) return &m->lines[i];
    }
    return NULL;
}

static bool same_game(const manifest_line *a, const manifest_line *b)
{
    return a->manifest == b->manifest && strcmp(a->game, b->game) == 0;
}

// The files of the manifest game `game` is a line of, into `list`, in the
// order tidec compiles them: each package's, in the order the packages are
// first named, then the game's own, each by path.
static void add_manifest_game(const lsp_server *s, path_list *list, const manifests *m, const manifest_line *game)
{
    for (int i = 0; i < m->line_count; i++) {
        const manifest_line *line = &m->lines[i];
        if (!same_game(line, game) || !line->package) continue;
        bool named = false;
        for (int k = 0; k < i && !named; k++) {
            named = same_game(&m->lines[k], game) && m->lines[k].package && strcmp(m->lines[k].package, line->package) == 0;
        }
        if (named) continue;
        const int start = list->count;
        for (int k = i; k < m->line_count; k++) {
            const manifest_line *other = &m->lines[k];
            if (same_game(other, game) && other->package && strcmp(other->package, line->package) == 0) {
                add_path_in(list, other->path, line->package);
            }
        }
        if (list->count > start) qsort(list->items + start, (size_t)(list->count - start), sizeof(char *), compare_paths);
    }
    const int start = list->count;
    for (int i = 0; i < m->line_count; i++) {
        const manifest_line *line = &m->lines[i];
        if (!same_game(line, game) || line->package) continue;
        if (is_folder(line->path)) add_folder(s, list, line->path, NULL, false);
        else add_path(list, line->path);
    }
    if (list->count > start) qsort(list->items + start, (size_t)(list->count - start), sizeof(char *), compare_paths);
}

// The folder of the game that `path` (not in a manifest's game) belongs to,
// or NULL for none: the innermost folder with a tide.packages that it's in,
// up to the open folder it's in, or else that open folder, since that's the
// game `tide run` builds there; unless a manifest lists games in that folder,
// whose other files stand alone (tests, for example). A file of a package is
// analyzed with an open folder's game that uses it, if there's one. malloc'd.
static char *game_folder(const lsp_server *s, const char *path, const manifests *m)
{
    const char *root = NULL; // The innermost open folder it's in
    for (int i = 0; i < s->root_count; i++) {
        if (in_folder(path, s->roots[i]) && (!root || strlen(s->roots[i]) > strlen(root))) root = s->roots[i];
    }
    char *owner = NULL;
    for (char *dir = parent_folder(path); dir && !owner;) {
        const bool top = root && strlen(dir) <= strlen(root);
        if (has_packages(dir) || packages_unity_assets(dir)) { // A Unity project's Assets is a game without one
            owner = dir;
            break;
        }
        char *up = top ? NULL : parent_folder(dir);
        free(dir);
        dir = up;
    }
    if (!owner) {
        for (int i = 0; root && i < m->line_count; i++) {
            if (under(m->lines[i].path, root)) root = NULL;
        }
        return root ? copy_string(root, strlen(root)) : NULL;
    }
    packages_file own;
    packages_read(owner, &own, NULL, NULL);
    char *game = NULL;
    for (int r = 0; own.name && r < s->root_count && !game; r++) {
        game_packages g;
        packages_resolve(s->roots[r], &g, NULL, NULL, NULL);
        for (int i = 0; !g.file.name && i < g.count && !game; i++) {
            if (same_path(g.items[i].folder, own.folder)) game = copy_string(s->roots[r], strlen(s->roots[r]));
        }
        packages_free(&g);
    }
    packages_free_file(&own);
    if (!game) return owner;
    free(owner);
    return game;
}

// The paths of the game `path` belongs to, in the order tidec compiles them,
// into `list`; none if it's in no game.
//
// Games come from manifests: the one this server was built with, and the one
// in any open folder that builds games with CMake, where tide_add_game writes
// it. Other files belong to the game in a folder (see game_folder).
static void game_of(const lsp_server *s, const char *path, path_list *list)
{
    *list = (path_list){0};
    manifests m = {0};
    read_game_manifests(s, &m);
    const manifest_line *game = manifest_game_of(&m, path);

    if (game) {
        add_manifest_game(s, list, &m, game);
    } else {
        char *folder = game_folder(s, path, &m);
        if (folder) add_game(s, list, folder);
        free(folder);
    }
    free_manifests(&m);
}

typedef void (*game_visit_fn)(lsp_server *s, void *user, path_list *list, char *alone);

// Every game in the open folders: those their manifests list, and an open
// folder that's a game itself; and the games of documents open elsewhere.
// The visitor consumes the list and `alone`, as run_game does.
static void visit_workspace_games(lsp_server *s, const game_visit_fn visit, void *user)
{
    manifests m = {0};
    read_game_manifests(s, &m);
    for (int i = 0; i < m.line_count; i++) {
        bool first = true;
        for (int k = 0; k < i && first; k++) first = !same_game(&m.lines[k], &m.lines[i]);
        bool open = false;
        for (int k = i; k < m.line_count && first && !open; k++) {
            for (int r = 0; r < s->root_count && same_game(&m.lines[k], &m.lines[i]) && !open; r++) {
                open = under(m.lines[k].path, s->roots[r]);
            }
        }
        if (!open) continue;
        path_list list = {0};
        add_manifest_game(s, &list, &m, &m.lines[i]);
        if (list.count > 0) visit(s, user, &list, NULL);
        else free_paths(&list);
    }
    for (int r = 0; r < s->root_count; r++) {
        bool listed = false;
        for (int i = 0; i < m.line_count && !listed; i++) listed = under(m.lines[i].path, s->roots[r]);
        if (listed) continue;
        path_list list = {0};
        add_game(s, &list, s->roots[r]);
        if (list.count > 0) visit(s, user, &list, NULL);
        else free_paths(&list);
    }
    free_manifests(&m);
    find_asset_contexts(s);
    for (int i = 0; i < s->asset_context_count; i++) {
        path_list list = copy_paths(&s->asset_contexts[i].game);
        visit(s, user, &list, NULL);
    }
}

static void free_kept(lsp_server *s)
{
    for (int i = 0; i < s->kept_count; i++) free(s->kept[i]);
    free(s->kept);
    s->kept = NULL;
    s->kept_count = 0;
}

static void keep(lsp_server *s, char *text)
{
    s->kept = realloc(s->kept, sizeof(char *) * (size_t)(s->kept_count + 1));
    if (!s->kept) abort();
    s->kept[s->kept_count++] = text;
}

static void register_assets_of(lsp_server *s, const path_list *list, const char *alone);

// Analyses the files in `list` (as game_of gives them) together, or with
// none, the file at `alone` by itself. Files open in the editor use its text;
// the others are read from disk. The analysis points to the paths, so they're
// kept until the next one, with `alone` (or NULL), and `list` is emptied.
typedef struct tweak_paths {
    char **items;
    int count;
} tweak_paths;

static void found_tweaks(void *user, const char *path)
{
    tweak_paths *t = user;
    t->items = realloc(t->items, sizeof(char *) * (size_t)(t->count + 1));
    if (!t->items) abort();
    t->items[t->count] = malloc(strlen(path) + 1);
    if (!t->items[t->count]) abort();
    strcpy(t->items[t->count++], path);
}

typedef struct tweak_folder {
    tweak_paths *found;
    const char *folder; // Ending in '/'
} tweak_folder;

static void found_tweaks_entry(void *user, const char *name, const bool is_folder)
{
    const tweak_folder *f = user;
    const size_t n = strlen(name);
    if (is_folder || n < 8 || strcmp(name + n - 7, ".tweaks") != 0) return;
    char *path = malloc(strlen(f->folder) + n + 1);
    if (!path) abort();
    strcpy(path, f->folder);
    strcat(path, name);
    found_tweaks(f->found, path);
    free(path);
}

// A game's .tweaks files, as tidec finds them: in its folder and the folders in it, or beside its first file alone.
// They go to the analysis with its code (tweaks_read reads them there, analysis.c), not into its list of files.
static tweak_paths game_tweaks(const path_list *list)
{
    tweak_paths found = {0};
    if (list->count == 0) return found;
    if (list->game_folder) {
        folder_find_own(list->game_folder, ".tweaks", found_tweaks, &found);
        return found;
    }
    const char *first = list->items[0];
    const char *slash = strrchr(first, '/');
    if (!slash) return found;
    char *folder = malloc((size_t)(slash - first) + 2);
    if (!folder) abort();
    memcpy(folder, first, (size_t)(slash - first) + 1);
    folder[slash - first + 1] = '\0';
    const tweak_folder f = {&found, folder};
    folder_list(folder, found_tweaks_entry, (void *)&f);
    free(folder);
    return found;
}

static void run_game(lsp_server *s, path_list *list, char *alone)
{
    free_kept(s);
    const int count = list->count;
    char **paths = list->items;
    const tweak_paths tweaks = game_tweaks(list);
    const int n = (count > 0 ? count : 1) + tweaks.count;
    analysis_file *files = calloc((size_t)n, sizeof(analysis_file));
    char **uris = calloc((size_t)n, sizeof(char *)); // Made here for files not open
    for (int i = 0; i < n; i++) {
        const bool tweak = i >= (count > 0 ? count : 1);
        const char *path = tweak ? tweaks.items[i - (count > 0 ? count : 1)] : count > 0 ? paths[i] : alone;
        const lsp_document *open = NULL;
        for (int k = 0; k < s->doc_count && !open; k++) {
            char *open_path = uri_to_path(s->docs[k].uri);
            if (same_path(open_path, path)) open = &s->docs[k];
            free(open_path);
        }
        const char *package = count > 0 && !tweak ? list->packages[i] : NULL;
        if (open) {
            files[i] = (analysis_file){open->uri, path, open->text, open->len, package};
        } else {
            size_t len = 0;
            char *text = read_all(path, &len);
            keep(s, text);
            uris[i] = path_to_uri(path);
            files[i] = (analysis_file){uris[i], path, text ? text : "", text ? len : 0, package};
        }
    }
    analysis_set_game_folders(list->game_folder, (const char *const *)list->roots, list->root_count);
    analysis_run(files, n);
    s->analyzed = true;
    s->analyzed_changes = s->changes;
    if (!s->analyzed_context) {
        s->analyzed_context = calloc(1, sizeof *s->analyzed_context);
        if (!s->analyzed_context) abort();
    }
    free_paths(&s->analyzed_context->game);
    copy_game_context(&s->analyzed_context->game, list, alone);
    register_assets_of(s, list, alone);

    // The analysis copied the texts; the URIs and paths must outlive it, so
    // they're kept with the disk texts.
    for (int i = 0; i < n; i++) {
        if (uris[i]) keep(s, uris[i]);
    }
    for (int i = 0; i < count; i++) {
        keep(s, paths[i]);
        if (list->packages[i]) keep(s, list->packages[i]);
    }
    for (int i = 0; i < tweaks.count; i++) keep(s, tweaks.items[i]);
    free(tweaks.items);
    free(list->items);
    free(list->packages);
    free_roots(list);
    *list = (path_list){0};
    if (alone) keep(s, alone);
    free(uris);
    free(files);
}

// Selects the analysed file at `uri`. Paths decide when URIs don't match: the
// editor and this server may spell one file's URI differently.
static bool select_uri(const char *uri)
{
    if (analysis_select(uri)) return true;
    char *path = uri_to_path(uri);
    bool found = false;
    for (int i = 0; i < analysis_file_count() && !found; i++) {
        found = same_path(analysis_file_path(i), path) && analysis_select(analysis_file_uri(i));
    }
    free(path);
    return found;
}

static const path_list *open_context_of(lsp_server *s, const char *uri)
{
    find_asset_contexts(s);
    for (int i = 0; i < s->doc_count; i++) {
        if (strcmp(s->docs[i].uri, uri) == 0) return &s->asset_contexts[s->asset_context_documents[i]].game;
    }
    return NULL;
}

// A file included in another game isn't necessarily checked in the context
// selected for its open document, especially with overlapping manifest games.
static bool select_current_document(lsp_server *s, const char *uri)
{
    if (!s->analyzed || s->analyzed_changes != s->changes || !s->analyzed_context) return false;
    const path_list *game = open_context_of(s, uri);
    return game && same_game_context(game, NULL, &s->analyzed_context->game) && select_uri(uri);
}

// Analyses the game of the file at `uri`, open in the editor or not, unless
// the last analysis is still current and includes it, and selects the file.
static void analyze(lsp_server *s, const char *uri)
{
    if (select_current_document(s, uri)) return;
    const path_list *open = open_context_of(s, uri);
    if (open) {
        path_list list = copy_paths(open);
        run_game(s, &list, NULL);
        select_uri(uri);
        return;
    }
    char *path = uri_to_path(uri);
    path_list list;
    game_of(s, path, &list);
    if (s->analyzed && s->analyzed_changes == s->changes && s->analyzed_context
        && same_game_context(&list, path, &s->analyzed_context->game) && select_uri(uri)) {
        free_paths(&list);
        free(path);
        return;
    }
    run_game(s, &list, path);
    select_uri(uri);
}

// ---------------------------------------------------------------------------
// Messages

static void send_buf(lsp_server *s, const jbuf *b)
{
    s->send(s->user, b->data, b->len);
}

static void reply_start(jbuf *b, const json *id)
{
    jb_put(b, "{\"jsonrpc\":\"2.0\",\"id\":");
    jb_json(b, id);
    jb_put(b, ",\"result\":");
}

static void reply_error(lsp_server *s, const json *id, const int code, const char *message)
{
    jbuf b = {0};
    jb_put(&b, "{\"jsonrpc\":\"2.0\",\"id\":");
    jb_json(&b, id);
    jb_printf(&b, ",\"error\":{\"code\":%d,\"message\":", code);
    jb_string(&b, message);
    jb_put(&b, "}}");
    send_buf(s, &b);
    jb_free(&b);
}

// A document changed, and its game's analysis waits (lsp_server.defer).
static void unsettle(lsp_server *s, const char *uri)
{
    for (int i = 0; i < s->unsettled_count; i++) {
        if (strcmp(s->unsettled[i], uri) == 0) return;
    }
    s->unsettled = realloc(s->unsettled, sizeof(char *) * (size_t)(s->unsettled_count + 1));
    char *copy = malloc(strlen(uri) + 1);
    if (!s->unsettled || !copy) abort();
    strcpy(copy, uri);
    s->unsettled[s->unsettled_count++] = copy;
}

// Discarding an open buffer changes what its consumers read, even when no
// file changed on disk. Queue just the remaining open consumers' games.
static bool unsettle_consumers(lsp_server *s, const char *closed_uri)
{
    char *closed = uri_to_path(closed_uri);
    bool affected = false;
    for (int i = 0; i < s->doc_count; i++) {
        const char *uri = s->docs[i].uri;
        if (strcmp(uri, closed_uri) == 0) continue;
        char *path = uri_to_path(uri);
        path_list list;
        game_of(s, path, &list);
        if (same_path(path, closed) || contains_path(&list, closed)) {
            unsettle(s, uri);
            affected = true;
        }
        free_paths(&list);
        free(path);
    }
    free(closed);
    return affected;
}

// Diagnostics for one file: of the analysed game, or none (`file` < 0).
static bool tweaks_document(const char *uri);

static void publish_diagnostics(lsp_server *s, const char *uri, const int file)
{
    if (file >= 0 && !tweaks_document(uri)) { // A .tweaks file is the game's it was analysed with
        // Other games can include this open file with different active #if
        // branches. Its editor diagnostics belong to its selected context.
        const path_list *game = open_context_of(s, uri);
        if (game && (!s->analyzed_context || !same_game_context(game, NULL, &s->analyzed_context->game))) return;
    }
    jbuf b = {0};
    jb_put(&b, "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":");
    jb_string(&b, uri);
    jb_put(&b, ",\"diagnostics\":");
    if (file < 0) jb_put(&b, "[]");
    else analysis_diagnostics(file, &b);
    jb_put(&b, "}}");
    send_buf(s, &b);
    jb_free(&b);
}

// Every file of the analysed game: an edit in one file can fix or break another.
static void publish_game_diagnostics(lsp_server *s)
{
    for (int i = 0; i < analysis_file_count(); i++) publish_diagnostics(s, analysis_file_uri(i), i);
}

// A folder's path from its URI, ending in '/' as roots do: malloc'd, or NULL.
static char *folder_path(const char *uri)
{
    char *path = uri_to_path(uri);
    const size_t n = strlen(path);
    if (n == 0) {
        free(path);
        return NULL;
    }
    if (path[n - 1] != '/') {
        path = realloc(path, n + 2);
        if (!path) abort();
        path[n] = '/';
        path[n + 1] = '\0';
    }
    return path;
}

static void add_root(lsp_server *s, const char *uri)
{
    char *path = folder_path(uri);
    for (int i = 0; path && i < s->root_count; i++) {
        if (same_path(s->roots[i], path)) {
            free(path);
            return;
        }
    }
    if (!path) return;
    s->roots = realloc(s->roots, sizeof(char *) * (size_t)(s->root_count + 1));
    if (!s->roots) abort();
    s->roots[s->root_count++] = path;
}

static void remove_root(lsp_server *s, const char *uri)
{
    char *path = folder_path(uri);
    for (int i = 0; path && i < s->root_count; i++) {
        if (!same_path(s->roots[i], path)) continue;
        free(s->roots[i]);
        s->roots[i--] = s->roots[--s->root_count];
    }
    free(path);
}

// Analyses the games of the documents open in the editor again, and publishes
// their diagnostics: what's on disk, or which files make up each game,
// changed. Each game once.
static void refresh(lsp_server *s)
{
    s->changes++;
    bool *done = calloc((size_t)s->doc_count + 1, sizeof(bool));
    for (int i = 0; i < s->doc_count; i++) {
        if (done[i]) continue;
        analyze(s, s->docs[i].uri);
        publish_game_diagnostics(s);
        for (int k = i; k < s->doc_count; k++) done[k] = done[k] || select_current_document(s, s->docs[k].uri);
    }
    free(done);
}

// Asks the editor to say when .tide files and the games' lists change on disk,
// whether the editor changed them or something else did: a build, git, another
// program. Those lists are build/tools/games.txt in an open folder, and the one
// this server was built with, which may be outside them.
static void register_watchers(lsp_server *s)
{
    jbuf b = {0};
    jb_put(&b, "{\"jsonrpc\":\"2.0\",\"id\":\"" WATCH_REQUEST "\",\"method\":\"client/registerCapability\","
               "\"params\":{\"registrations\":[{\"id\":\"tide-files\",\"method\":\"workspace/didChangeWatchedFiles\","
               "\"registerOptions\":{\"watchers\":[{\"globPattern\":\"**/*.tide\"},"
               "{\"globPattern\":\"**/*.tprefab\"},{\"globPattern\":\"**/*.tidegraph\"},"
               "{\"globPattern\":\"**/build/tools/games.txt\"},{\"globPattern\":\"**/tide.packages\"},"
               "{\"globPattern\":\"**/*.gltf\"},{\"globPattern\":\"**/*.glb\"},{\"globPattern\":\"**/*.[fF][bB][xX]\"},"
               "{\"globPattern\":\"**/.tide/assets/urls/*\"}");
    bool outside = s->manifest != NULL;
    for (int i = 0; outside && i < s->root_count; i++) outside = !under(s->manifest, s->roots[i]);
    const char *slash = outside ? strrchr(s->manifest, '/') : NULL;
    if (slash && s->relative_patterns) {
        char *folder = copy_string(s->manifest, (size_t)(slash - s->manifest));
        char *uri = path_to_uri(folder);
        jb_put(&b, ",{\"globPattern\":{\"baseUri\":");
        jb_string(&b, uri);
        jb_put(&b, ",\"pattern\":");
        jb_string(&b, slash + 1);
        jb_put(&b, "}}");
        free(uri);
        free(folder);
    } else if (outside) {
        jb_put(&b, ",{\"globPattern\":");
        jb_string(&b, s->manifest);
        jb_put(&b, "}");
    }
    jb_put(&b, "]}}]}}");
    send_buf(s, &b);
    jb_free(&b);
}

// ---------------------------------------------------------------------------
// Assets: the editor asks before renaming a file an asset names (the paths are
// rewritten: analysis_rename_files), and says when one changes on disk.

// `path` as a glob that means just itself: what a glob reads as more is put
// in a class of one.
static void put_glob_escaped(jbuf *b, const char *path)
{
    for (const char *p = path; *p; p++) {
        if (*p == '[') jb_put(b, "[[]");
        else if (strchr("*?{}()!@+", *p)) jb_printf(b, "[%c]", *p);
        else jb_putn(b, p, 1);
    }
}

typedef struct folder_set {
    char **items;
    int count;
} folder_set;

typedef struct lsp_asset_registration {
    path_list game;
    folder_set files;
    folder_set folders;
    folder_set watched;
} lsp_asset_registration;

static bool first_game_context(path_list **seen, int *seen_count, const path_list *list, const char *alone);

// Whether `folder` (or a file) was seen, noting it.
static bool folder_seen(folder_set *set, const char *folder)
{
    for (int i = 0; i < set->count; i++) {
        if (same_path(set->items[i], folder)) return true;
    }
    set->items = realloc(set->items, sizeof(char *) * (size_t)(set->count + 1));
    if (!set->items) abort();
    set->items[set->count++] = copy_string(folder, strlen(folder));
    return false;
}

static void free_folder_set(folder_set *set)
{
    for (int i = 0; i < set->count; i++) free(set->items[i]);
    free(set->items);
    *set = (folder_set){0};
}

static void free_asset_registration(lsp_asset_registration *registration)
{
    free_paths(&registration->game);
    free_folder_set(&registration->files);
    free_folder_set(&registration->folders);
    free_folder_set(&registration->watched);
}

static void free_asset_registrations(lsp_server *s)
{
    for (int i = 0; i < s->asset_registration_count; i++) free_asset_registration(&s->asset_registrations[i]);
    free(s->asset_registrations);
    s->asset_registrations = NULL;
    s->asset_registration_count = 0;
    for (int i = 0; i < s->asset_context_count; i++) free_paths(&s->asset_contexts[i].game);
    free(s->asset_contexts);
    s->asset_contexts = NULL;
    s->asset_context_count = 0;
    free(s->asset_context_documents);
    s->asset_context_documents = NULL;
    s->asset_context_changes = 0;
    if (s->analyzed_context) free_paths(&s->analyzed_context->game);
    free(s->analyzed_context);
    s->analyzed_context = NULL;
}

static void put_rename_filter(jbuf *b, int *written, const char *path, const bool folder)
{
    if ((*written)++) jb_put(b, ",");
    jb_put(b, "{\"scheme\":\"file\",\"pattern\":{\"glob\":\"");
    put_glob_escaped(b, path);
    jb_printf(b, "\",\"matches\":\"%s\",\"options\":{\"ignoreCase\":true}}}", folder ? "folder" : "file");
}

// The filters of the renames that can move a file an asset names: the file,
// and each folder above it up to the folder of the game or package it is in.
// A glob's matches aren't among them: a glob isn't rewritten.
static void collect_asset_registration(lsp_asset_registration *registration, const path_list *list)
{
    for (int i = 0; i < analysis_asset_count(); i++) {
        const char *path = analysis_asset_path(i);
        if (!path) continue;
        folder_seen(&registration->watched, path);
        if (analysis_asset_is_glob(i) || folder_seen(&registration->files, path)) continue;
        for (char *folder = parent_folder(path); folder;) {
            bool in_root = false;
            for (int r = 0; r < list->root_count && !in_root; r++) {
                in_root = same_path(folder, list->roots[r]) || under(folder, list->roots[r]);
            }
            if (!in_root || folder_seen(&registration->folders, folder)) {
                free(folder);
                break;
            }
            char *up = parent_folder(folder);
            free(folder);
            folder = up;
        }
    }
}

static void rename_filters(jbuf *b, const folder_set *files, const folder_set *folders)
{
    jb_put(b, "[");
    int written = 0;
    for (int i = 0; i < files->count; i++) put_rename_filter(b, &written, files->items[i], false);
    for (int i = 0; i < folders->count; i++) {
        char *path = folders->items[i];
        const size_t n = strlen(path);
        path[n - 1] = '\0'; // Without its '/', as the editor names a folder
        put_rename_filter(b, &written, path, true);
        path[n - 1] = '/';
    }
    jb_put(b, "]");
}

// A watcher for each file or glob an asset names, so a file that moves, goes
// or arrives is seen: relative to the folder the path's fixed part leads to,
// where the editor takes that, else by the rest of the path anywhere.
static void asset_watchers(jbuf *b, const bool relative, const folder_set *paths)
{
    jb_put(b, "[");
    int written = 0;
    folder_set patterns = {0};
    for (int i = 0; i < paths->count; i++) {
        const char *path = paths->items[i];
        size_t fixed = 0; // Through the last '/' before a wildcard
        for (size_t k = 0; path[k] && path[k] != '*' && path[k] != '?'; k++) {
            if (path[k] == '/') fixed = k + 1;
        }
        if (fixed == 0) continue;
        if (!relative && folder_seen(&patterns, path + fixed)) continue;
        if (written++) jb_put(b, ",");
        if (relative) {
            char *folder = copy_string(path, fixed - 1);
            char *uri = path_to_uri(folder);
            jb_put(b, "{\"globPattern\":{\"baseUri\":");
            jb_string(b, uri);
            jb_put(b, ",\"pattern\":");
            jb_string(b, path + fixed);
            jb_put(b, "}}");
            free(uri);
            free(folder);
        } else {
            jbuf pattern = {0};
            jb_printf(&pattern, "**/%s", path + fixed);
            jb_put(b, "{\"globPattern\":");
            jb_string(b, pattern.data);
            jb_put(b, "}");
            jb_free(&pattern);
        }
    }
    free_folder_set(&patterns);
    jb_put(b, "]");
}

// Registers `registrations` (the items of the request's array) in place of
// what `last` says was registered, when they differ: that is taken back
// first (`unregistrations`, the same way). Nothing when nothing changed.
static void reregister(lsp_server *s, char **last, const char *registrations, const char *unregistrations, const char *id)
{
    if (*last && strcmp(*last, registrations) == 0) return;
    if (*last && (*last)[0]) {
        jbuf b = {0};
        jb_printf(&b, "{\"jsonrpc\":\"2.0\",\"id\":\"tidels-un%s\",\"method\":\"client/unregisterCapability\","
                      "\"params\":{\"unregisterations\":[%s]}}", id, unregistrations);
        send_buf(s, &b);
        jb_free(&b);
    }
    if (registrations[0]) {
        jbuf b = {0};
        jb_printf(&b, "{\"jsonrpc\":\"2.0\",\"id\":\"tidels-%s\",\"method\":\"client/registerCapability\","
                      "\"params\":{\"registrations\":[%s]}}", id, registrations);
        send_buf(s, &b);
        jb_free(&b);
    }
    free(*last);
    *last = copy_string(registrations, strlen(registrations));
}

// After an analysis: the filters for the renames to ask about, and the
// watchers for the assets' files, as the game names them now.
static int active_game_index(const lsp_server *s, const path_list *list, const char *alone)
{
    for (int i = 0; i < s->asset_context_count; i++) {
        if (same_game_context(list, alone, &s->asset_contexts[i].game)) return i;
    }
    return -1;
}

static bool active_game(const lsp_server *s, const path_list *list, const char *alone)
{
    return active_game_index(s, list, alone) >= 0;
}

static void find_asset_contexts(lsp_server *s)
{
    if (s->asset_context_changes == s->changes) return;
    for (int i = 0; i < s->asset_context_count; i++) free_paths(&s->asset_contexts[i].game);
    s->asset_context_count = 0;
    free(s->asset_context_documents);
    s->asset_context_documents = s->doc_count > 0 ? malloc(sizeof *s->asset_context_documents * (size_t)s->doc_count) : NULL;
    if (s->doc_count > 0 && !s->asset_context_documents) abort();
    manifests m = {0};
    read_game_manifests(s, &m);
    for (int i = 0; i < s->doc_count; i++) {
        char *path = uri_to_path(s->docs[i].uri);
        const manifest_line *manifest = manifest_game_of(&m, path);
        int context = -1;
        for (int k = 0; !manifest && k < s->asset_context_count && context < 0; k++) {
            const path_list *game = &s->asset_contexts[k].game;
            if (!game->game_folder) continue;
            bool nested_root = false;
            for (int r = 0; r < s->root_count && !nested_root; r++) {
                nested_root = under(s->roots[r], game->game_folder) && in_folder(path, s->roots[r]);
            }
            if (nested_root) continue;
            // A folder game's own files have one context. Its package files
            // and manifests' shared sources still need game_of's selection,
            // as do documents inside a more specific open workspace root.
            for (int file = 0; game->game_folder && file < game->count && context < 0; file++) {
                if (!game->packages[file] && same_path(game->items[file], path)) context = k;
            }
        }
        if (context < 0) {
            path_list game = {0};
            if (manifest) {
                add_manifest_game(s, &game, &m, manifest);
            } else {
                char *folder = game_folder(s, path, &m);
                if (folder) add_game(s, &game, folder);
                free(folder);
            }
            context = active_game_index(s, &game, path);
            if (context < 0) {
                s->asset_contexts = realloc(s->asset_contexts, sizeof *s->asset_contexts * (size_t)(s->asset_context_count + 1));
                if (!s->asset_contexts) abort();
                if (game.count == 0) add_path(&game, path);
                context = s->asset_context_count;
                s->asset_contexts[s->asset_context_count++].game = game;
            } else {
                free_paths(&game);
            }
        }
        s->asset_context_documents[i] = context;
        free(path);
    }
    free_manifests(&m);
    s->asset_context_changes = s->changes;
}

// Every open game's registrations survive analyses of another game. Only
// copied paths are retained: responses and the next analysis may rewind/reset
// the compiler arena. Temporary workspace searches don't add inactive games.
static void register_assets_of(lsp_server *s, const path_list *list, const char *alone)
{
    if (!s->rename_dynamic && !s->watch_files) return;
    find_asset_contexts(s);
    for (int i = 0; i < s->asset_registration_count; i++) {
        lsp_asset_registration *registration = &s->asset_registrations[i];
        if (active_game(s, &registration->game, NULL)) continue;
        free_asset_registration(registration);
        *registration = s->asset_registrations[--s->asset_registration_count];
        i--;
    }
    if (list && active_game(s, list, alone)) {
        lsp_asset_registration *registration = NULL;
        for (int i = 0; i < s->asset_registration_count && !registration; i++) {
            if (same_game_context(list, alone, &s->asset_registrations[i].game)) registration = &s->asset_registrations[i];
        }
        if (!registration) {
            s->asset_registrations = realloc(s->asset_registrations,
                sizeof *s->asset_registrations * (size_t)(s->asset_registration_count + 1));
            if (!s->asset_registrations) abort();
            registration = &s->asset_registrations[s->asset_registration_count++];
            *registration = (lsp_asset_registration){0};
            copy_game_context(&registration->game, list, alone);
        }
        free_folder_set(&registration->files);
        free_folder_set(&registration->folders);
        free_folder_set(&registration->watched);
        collect_asset_registration(registration, list);
    }
    folder_set files = {0}, folders = {0}, paths = {0};
    for (int i = 0; i < s->asset_registration_count; i++) {
        const lsp_asset_registration *registration = &s->asset_registrations[i];
        for (int k = 0; k < registration->files.count; k++) folder_seen(&files, registration->files.items[k]);
        for (int k = 0; k < registration->folders.count; k++) folder_seen(&folders, registration->folders.items[k]);
        for (int k = 0; k < registration->watched.count; k++) folder_seen(&paths, registration->watched.items[k]);
    }
    if (files.count > 1) qsort(files.items, (size_t)files.count, sizeof *files.items, compare_paths);
    if (folders.count > 1) qsort(folders.items, (size_t)folders.count, sizeof *folders.items, compare_paths);
    if (paths.count > 1) qsort(paths.items, (size_t)paths.count, sizeof *paths.items, compare_paths);
    const bool any = files.count + folders.count > 0;
    if (s->rename_dynamic) {
        jbuf filters = {0};
        jbuf b = {0};
        if (any) {
            rename_filters(&filters, &files, &folders);
            jb_printf(&b, "{\"id\":\"tide-rename\",\"method\":\"workspace/willRenameFiles\",\"registerOptions\":{\"filters\":%s}},"
                          "{\"id\":\"tide-renamed\",\"method\":\"workspace/didRenameFiles\",\"registerOptions\":{\"filters\":%s}}",
                       filters.data, filters.data);
        }
        reregister(s, &s->rename_filters, b.data ? b.data : "",
                   "{\"id\":\"tide-rename\",\"method\":\"workspace/willRenameFiles\"},"
                   "{\"id\":\"tide-renamed\",\"method\":\"workspace/didRenameFiles\"}", "rename");
        jb_free(&filters);
        jb_free(&b);
    }
    if (s->watch_files) {
        jbuf watchers = {0};
        jbuf b = {0};
        if (paths.count) {
            asset_watchers(&watchers, s->relative_patterns, &paths);
            jb_printf(&b, "{\"id\":\"tide-assets\",\"method\":\"workspace/didChangeWatchedFiles\",\"registerOptions\":{\"watchers\":%s}}",
                       watchers.data);
        }
        reregister(s, &s->asset_watchers, b.data ? b.data : "",
                   "{\"id\":\"tide-assets\",\"method\":\"workspace/didChangeWatchedFiles\"}", "assets");
        jb_free(&watchers);
        jb_free(&b);
    }
    free_folder_set(&files);
    free_folder_set(&folders);
    free_folder_set(&paths);
}

// workspace/willRenameFiles: the edits that keep every asset path at its
// file, across the games of the files and folders renamed in one batch.
typedef struct renamed_document {
    char *uri;
    char *path;
    char **edits;
    int count;
} renamed_document;

typedef struct rename_edits {
    renamed_document *documents;
    int count;
} rename_edits;

typedef struct rename_search {
    const asset_rename *renames;
    int count;
    path_list *seen;
    int seen_count;
    rename_edits edits;
} rename_search;

// A shared file can have different active #if branches in different games.
// Merge its edits, keeping each range and replacement only once. Everything
// copied here must outlive the next analysis, which resets the arena.
static void collect_rename_edit(void *user, const char *uri, const char *path, const jbuf *edit)
{
    rename_edits *all = user;
    renamed_document *document = NULL;
    for (int i = 0; i < all->count && !document; i++) {
        if (same_path(all->documents[i].path, path)) document = &all->documents[i];
    }
    if (!document) {
        all->documents = realloc(all->documents, sizeof(renamed_document) * (size_t)(all->count + 1));
        if (!all->documents) abort();
        document = &all->documents[all->count++];
        *document = (renamed_document){copy_string(uri, strlen(uri)), copy_string(path, strlen(path)), NULL, 0};
    }
    for (int i = 0; i < document->count; i++) {
        if (strcmp(document->edits[i], edit->data) == 0) return;
    }
    document->edits = realloc(document->edits, sizeof(char *) * (size_t)(document->count + 1));
    if (!document->edits) abort();
    document->edits[document->count++] = copy_string(edit->data, edit->len);
}

static bool same_game_context(const path_list *game, const char *alone, const path_list *seen)
{
    if (game->game_folder || seen->game_folder) {
        return game->game_folder && seen->game_folder && same_path(game->game_folder, seen->game_folder);
    }
    const int count = game->count > 0 ? game->count : 1;
    if (count != seen->count) return false;
    for (int i = 0; i < count; i++) {
        const char *path = game->count > 0 ? game->items[i] : alone;
        const char *package = game->count > 0 ? game->packages[i] : NULL;
        if (!same_path(path, seen->items[i])) return false;
        if ((package == NULL) != (seen->packages[i] == NULL)) return false;
        if (package && strcmp(package, seen->packages[i]) != 0) return false;
    }
    return true;
}

// Remember the whole context before analysis consumes its paths. Merely
// having seen its files in another game doesn't imply the same #if symbols.
static bool first_game_context(path_list **seen, int *seen_count, const path_list *list, const char *alone)
{
    for (int i = 0; i < *seen_count; i++) {
        if (same_game_context(list, alone, &(*seen)[i])) return false;
    }
    *seen = realloc(*seen, sizeof(path_list) * (size_t)(*seen_count + 1));
    if (!*seen) abort();
    path_list *game = &(*seen)[(*seen_count)++];
    copy_game_context(game, list, alone);
    return true;
}

static void copy_game_context(path_list *game, const path_list *list, const char *alone)
{
    *game = (path_list){0};
    if (list->game_folder) {
        game->game_folder = copy_string(list->game_folder, strlen(list->game_folder));
    } else {
        if (list->count == 0) add_path(game, alone);
        for (int file = 0; file < list->count; file++) {
            add_path_in(game, list->items[file], list->packages[file]);
        }
    }
}

static void rename_game(lsp_server *s, void *user, path_list *list, char *alone)
{
    rename_search *search = user;
    if (!first_game_context(&search->seen, &search->seen_count, list, alone)) {
        free_paths(list);
        free(alone);
        return;
    }
    run_game(s, list, alone);
    analysis_rename_files(search->renames, search->count, collect_rename_edit, &search->edits);
}

static void will_rename_files(lsp_server *s, const json *id, const json *params)
{
    const json *files = json_get(params, "files");
    const int capacity = files && files->kind == JSON_ARRAY ? files->count : 0;
    asset_rename *renames = capacity > 0 ? malloc(sizeof(asset_rename) * (size_t)capacity) : NULL;
    if (capacity > 0 && !renames) abort();
    int count = 0;
    for (int i = 0; i < capacity; i++) {
        const char *old_uri = json_str(json_get(files->items[i], "oldUri"));
        const char *new_uri = json_str(json_get(files->items[i], "newUri"));
        if (!old_uri || !new_uri) continue;
        char *pair[2] = {uri_to_path(old_uri), uri_to_path(new_uri)};
        for (int k = 0; k < 2; k++) {
            const size_t n = strlen(pair[k]);
            if (n > 1 && pair[k][n - 1] == '/') pair[k][n - 1] = '\0';
        }
        renames[count++] = (asset_rename){pair[0], pair[1]};
    }
    jbuf b = {0};
    reply_start(&b, id);
    if (count == 0) {
        jb_put(&b, "null}");
    } else {
        jb_put(&b, "{\"changes\":{");
        rename_search search = {.renames = renames, .count = count};
        // Asset paths can lead outside their declaring game's folder, and
        // a package can be consumed by several games. Discover those games
        // from their sources instead of assigning the asset one owner.
        visit_workspace_games(s, rename_game, &search);
        for (int i = 0; i < count; i++) {
            // Keep the usual lookup for a renamed file outside the known
            // workspace games, including one with no open document.
            jbuf there = {0};
            jb_printf(&there, "%s/x.tide", renames[i].old_path);
            path_list list;
            game_of(s, there.data, &list);
            if (list.count == 0) {
                free_paths(&list);
                jb_free(&there);
                continue;
            }
            rename_game(s, &search, &list, there.data);
        }
        for (int i = 0; i < search.seen_count; i++) free_paths(&search.seen[i]);
        free(search.seen);
        for (int i = 0; i < search.edits.count; i++) {
            renamed_document *document = &search.edits.documents[i];
            if (i) jb_put(&b, ",");
            jb_string(&b, document->uri);
            jb_put(&b, ":[");
            for (int k = 0; k < document->count; k++) {
                if (k) jb_put(&b, ",");
                jb_put(&b, document->edits[k]);
                free(document->edits[k]);
            }
            jb_put(&b, "]");
            free(document->uri);
            free(document->path);
            free(document->edits);
        }
        free(search.edits.documents);
        jb_put(&b, "}}}");
    }
    send_buf(s, &b);
    jb_free(&b);
    for (int i = 0; i < count; i++) {
        free((void *)renames[i].old_path);
        free((void *)renames[i].new_path);
    }
    free(renames);
}

// Whether the editor applies edits that create files.
static bool client_creates_files(const json *params)
{
    const json *edit = json_path(params, "capabilities", "workspace", "workspaceEdit", NULL);
    const json *changes = json_get(edit, "documentChanges");
    const json *operations = json_get(edit, "resourceOperations");
    if (!changes || changes->kind != JSON_TRUE || !operations || operations->kind != JSON_ARRAY) return false;
    for (int i = 0; i < operations->count; i++) {
        const char *op = json_str(operations->items[i]);
        if (op && strcmp(op, "create") == 0) return true;
    }
    return false;
}

static void initialize(lsp_server *s, const json *id, const json *params)
{
    analysis_set_can_create_files(client_creates_files(params));
    const json *related = json_path(params, "capabilities", "textDocument", "publishDiagnostics", "relatedInformation", NULL);
    analysis_set_related_information(related && related->kind == JSON_TRUE);
    const json *watch = json_path(params, "capabilities", "workspace", "didChangeWatchedFiles", NULL);
    const json *dynamic = json_get(watch, "dynamicRegistration");
    const json *relative = json_get(watch, "relativePatternSupport");
    s->watch_files = dynamic && dynamic->kind == JSON_TRUE;
    s->relative_patterns = relative && relative->kind == JSON_TRUE;
    const json *operations = json_path(params, "capabilities", "workspace", "fileOperations", NULL);
    const json *will_rename = json_get(operations, "willRename");
    const json *rename_dynamic = json_get(operations, "dynamicRegistration");
    s->rename_dynamic = will_rename && will_rename->kind == JSON_TRUE && rename_dynamic && rename_dynamic->kind == JSON_TRUE;
    const json *folders = json_get(params, "workspaceFolders");
    if (folders && folders->kind == JSON_ARRAY && folders->count > 0) {
        for (int i = 0; i < folders->count; i++) {
            const char *uri = json_str(json_get(folders->items[i], "uri"));
            if (uri) add_root(s, uri);
        }
    } else if (json_str(json_get(params, "rootUri"))) {
        add_root(s, json_str(json_get(params, "rootUri")));
    }

    jbuf b = {0};
    reply_start(&b, id);
    jb_put(&b, "{\"capabilities\":{"
               "\"textDocumentSync\":{\"openClose\":true,\"change\":1,\"save\":{\"includeText\":false}},"
               "\"workspace\":{\"workspaceFolders\":{\"supported\":true,\"changeNotifications\":true}");
    // An editor that takes no registration (LSP4IJ reads only these) is asked about every rename, and
    // answered from the game's assets; one that asks about no renames ignores it
    if (!s->rename_dynamic) {
        jb_put(&b, ",\"fileOperations\":{\"willRename\":{\"filters\":[{\"scheme\":\"file\",\"pattern\":{\"glob\":\"**/*\"}}]},"
                   "\"didRename\":{\"filters\":[{\"scheme\":\"file\",\"pattern\":{\"glob\":\"**/*\"}}]}}");
    }
    jb_put(&b, "},"
               "\"completionProvider\":{\"triggerCharacters\":[\".\"]},"
               "\"hoverProvider\":true,"
               "\"definitionProvider\":true,"
               "\"typeDefinitionProvider\":true,"
               "\"implementationProvider\":true,"
               "\"callHierarchyProvider\":true,"
               "\"referencesProvider\":true,"
               "\"documentHighlightProvider\":true,"
               "\"renameProvider\":{\"prepareProvider\":true},"
               "\"documentFormattingProvider\":true,"
               "\"documentRangeFormattingProvider\":true,"
               "\"signatureHelpProvider\":{\"triggerCharacters\":[\"(\",\",\"],\"retriggerCharacters\":[\",\"]},"
               "\"documentSymbolProvider\":true,"
               "\"workspaceSymbolProvider\":true,"
               "\"inlayHintProvider\":true,"
               "\"foldingRangeProvider\":true,"
               "\"selectionRangeProvider\":true,"
               "\"codeLensProvider\":{},"
               "\"codeActionProvider\":{\"codeActionKinds\":[\"quickfix\",\"refactor.move\"]},"
               "\"semanticTokensProvider\":{\"legend\":");
    analysis_semantic_legend(&b);
    jb_put(&b, ",\"full\":true}},\"serverInfo\":{\"name\":\"tidels\",\"version\":\"0.1\"}}}");
    send_buf(s, &b);
    jb_free(&b);
}

// Requests about one position or one document.
// A .tweaks file, which editors hand the server as Tide: the game's, but not its code. An analysis of the game it's
// beside has it as a file of its own (game_tweaks), where its names go to their tweaks as code's do, its errors are
// said, and a rename of a tweak reaches it: the analysis there is, or one of a .tide file of its folder open in the
// editor. False, with none selected, where there's no such game.
static bool tweaks_document(const char *uri)
{
    const size_t n = strlen(uri);
    return n >= 7 && strcmp(uri + n - 7, ".tweaks") == 0;
}

static void analyze(lsp_server *s, const char *uri);

static bool select_tweaks(lsp_server *s, const char *uri)
{
    if (s->analyzed && s->analyzed_changes == s->changes && select_uri(uri)) return true;
    const char *slash = strrchr(uri, '/');
    const size_t folder = slash ? (size_t)(slash - uri) + 1u : 0u;
    for (int k = 0; k < s->doc_count; k++) {
        const char *u = s->docs[k].uri;
        const size_t n = strlen(u);
        if (n > folder && strncmp(u, uri, folder) == 0 && n >= 5 && strcmp(u + n - 5, ".tide") == 0) {
            analyze(s, u);
            return select_uri(uri);
        }
    }
    // The game last analysed, again, if it has this file
    if (!s->analyzed_context || s->analyzed_context->game.count == 0) return false;
    char *first = path_to_uri(s->analyzed_context->game.items[0]);
    analyze(s, first);
    free(first);
    return select_uri(uri);
}

static void document_request(lsp_server *s, const char *method, const json *id, const json *params)
{
    const char *uri = json_str(json_path(params, "textDocument", "uri", NULL));
    const lsp_document *d = uri ? find_doc(s, uri) : NULL;
    if (!d) {
        reply_error(s, id, INVALID_PARAMS, "unknown document");
        return;
    }
    const int line = json_int(json_path(params, "position", "line", NULL), 0);
    const int character = json_int(json_path(params, "position", "character", NULL), 0);
    const bool formatting = strcmp(method, "textDocument/formatting") == 0 || strcmp(method, "textDocument/rangeFormatting") == 0
        || strcmp(method, "textDocument/onTypeFormatting") == 0;
    if (tweaks_document(d->uri)) {
        if (formatting || !select_tweaks(s, d->uri)) { // Not code to lay out; or no game of its to answer from
            jbuf none = {0};
            reply_start(&none, id);
            jb_put(&none, strcmp(method, "textDocument/semanticTokens/full") == 0 ? "{\"data\":[]}}" : "null}");
            send_buf(s, &none);
            jb_free(&none);
            return;
        }
    } else {
        analyze(s, d->uri);
    }

    // A graph (notes/visual-scripting.md): its own requests, whose places are offsets into the Tide it stands for.
    // Its JSON is no Tide to ask about by its places, so the others answer nothing
    const bool graph_request = strncmp(method, "tide/graph", 10) == 0;
    if (graph_request || analysis_is_graph()) {
        jbuf g = {0};
        reply_start(&g, id);
        if (!graph_request || !analysis_is_graph()) {
            jb_put(&g, strcmp(method, "textDocument/semanticTokens/full") == 0 ? "{\"data\":[]}" : "null");
        } else if (strcmp(method, "tide/graphText") == 0) {
            analysis_graph_text(&g);
        } else if (strcmp(method, "tide/graphTypes") == 0) {
            analysis_graph_types(&g);
        } else if (strcmp(method, "tide/graphCalls") == 0) {
            analysis_graph_calls(&g);
        } else if (strcmp(method, "tide/graphNames") == 0) {
            analysis_graph_names(&g);
        } else if (strcmp(method, "tide/graphOperators") == 0) {
            // Which operators take a value of a type, and one of "other" (or of the type) on the right
            analysis_set_graph_operators_probe(d->uri, json_str(json_path(params, "type", NULL)), json_str(json_path(params, "other", NULL)));
            s->analyzed = false;
            analyze(s, d->uri);
            analysis_graph_operators(&g);
            analysis_set_graph_probe(NULL, 0, false);
            s->analyzed = false;
        } else if (strcmp(method, "tide/graphMembers") == 0) {
            // What a node's value has: the game read again with a '.' after the node, and completion there; and the
            // node's type, read first with the node written and no '.'. The next request reads the graph as it is
            // ...or what a value of a type has ("type": its name), for a pin nothing reads yet
            const int node = json_int(json_path(params, "node", NULL), 0);
            // ...or what a name itself has ("name": an enum's choices, a namespace's functions)
            const char *of_name = json_str(json_path(params, "name", NULL));
            const char *of_type = of_name ? of_name : json_str(json_path(params, "type", NULL));
            jbuf type = {0};
            if (of_type) {
                jb_string(&type, of_type);
                analysis_set_graph_type_probe(d->uri, of_type, of_name != NULL);
            } else {
                analysis_set_graph_probe(d->uri, node, false);
                s->analyzed = false;
                analyze(s, d->uri);
                analysis_graph_node_type(node, &type);
                analysis_set_graph_probe(d->uri, node, true);
            }
            s->analyzed = false;
            analyze(s, d->uri);
            const int offset = analysis_graph_probe_offset();
            int graph_line, graph_character;
            if (offset >= 0 && analysis_graph_position(offset, &graph_line, &graph_character)) {
                analysis_completion(graph_line, graph_character, &g);
                if (g.len && g.data[g.len - 1] == '}') { // ...and whose they are
                    g.len--;
                    jb_put(&g, ",\"type\":");
                    jb_putn(&g, type.data, type.len);
                    jb_put(&g, "}");
                }
            } else {
                jb_put(&g, "{\"isIncomplete\":false,\"items\":[]}");
            }
            jb_free(&type);
            analysis_set_graph_probe(NULL, 0, false);
            s->analyzed = false;
        } else {
            int graph_line, graph_character;
            const int offset = json_int(json_path(params, "offset", NULL), -1);
            if (!analysis_graph_position(offset, &graph_line, &graph_character)) jb_put(&g, "null");
            else if (strcmp(method, "tide/graphCompletion") == 0) analysis_completion(graph_line, graph_character, &g);
            else if (strcmp(method, "tide/graphHover") == 0) analysis_hover(graph_line, graph_character, &g);
            else if (strcmp(method, "tide/graphSignatureHelp") == 0) analysis_signature_help(graph_line, graph_character, &g);
            else jb_put(&g, "null");
        }
        jb_put(&g, "}");
        send_buf(s, &g);
        jb_free(&g);
        return;
    }

    jbuf b = {0};
    reply_start(&b, id);
    const size_t result_start = b.len;
    const char *error = NULL;
    if (strcmp(method, "textDocument/completion") == 0) {
        analysis_completion(line, character, &b);
    } else if (strcmp(method, "textDocument/hover") == 0) {
        analysis_hover(line, character, &b);
    } else if (strcmp(method, "textDocument/definition") == 0) {
        analysis_definition(uri, line, character, &b);
    } else if (strcmp(method, "textDocument/typeDefinition") == 0) {
        analysis_type_definition(line, character, &b);
    } else if (strcmp(method, "textDocument/implementation") == 0) {
        analysis_implementation(line, character, &b);
    } else if (strcmp(method, "textDocument/prepareCallHierarchy") == 0) {
        analysis_prepare_call_hierarchy(line, character, &b);
    } else if (strcmp(method, "textDocument/references") == 0) {
        const json *declaration = json_path(params, "context", "includeDeclaration", NULL);
        analysis_references(uri, line, character, !declaration || declaration->kind == JSON_TRUE, &b);
    } else if (strcmp(method, "textDocument/documentHighlight") == 0) {
        analysis_highlights(line, character, &b);
    } else if (strcmp(method, "textDocument/signatureHelp") == 0) {
        analysis_signature_help(line, character, &b);
    } else if (strcmp(method, "textDocument/prepareRename") == 0) {
        error = analysis_prepare_rename(line, character, &b);
    } else if (strcmp(method, "textDocument/rename") == 0) {
        const char *new_name = json_str(json_get(params, "newName"));
        error = new_name ? analysis_rename(uri, line, character, new_name, &b) : "No new name given.";
    } else if (strcmp(method, "textDocument/formatting") == 0 || strcmp(method, "textDocument/rangeFormatting") == 0) {
        const json *spaces = json_path(params, "options", "insertSpaces", NULL);
        const json *range = json_get(params, "range");
        int first = 0;
        int last = 1 << 30;
        if (range) { // A range ending at a line's start leaves that line out
            first = json_int(json_path(range, "start", "line", NULL), 0);
            last = json_int(json_path(range, "end", "line", NULL), 0);
            if (last > first && json_int(json_path(range, "end", "character", NULL), 0) == 0) last--;
        }
        error = analysis_format(json_int(json_path(params, "options", "tabSize", NULL), 4),
                                !spaces || spaces->kind != JSON_FALSE, first, last, &b);
    } else if (strcmp(method, "textDocument/documentSymbol") == 0) {
        analysis_symbols(&b);
    } else if (strcmp(method, "textDocument/codeLens") == 0) {
        analysis_code_lenses(&b);
    } else if (strcmp(method, "textDocument/foldingRange") == 0) {
        analysis_folding_ranges(&b);
    } else if (strcmp(method, "textDocument/selectionRange") == 0) {
        analysis_selection_ranges(json_get(params, "positions"), &b);
    } else if (strcmp(method, "textDocument/inlayHint") == 0) {
        analysis_inlay_hints(json_int(json_path(params, "range", "start", "line", NULL), 0),
                             json_int(json_path(params, "range", "end", "line", NULL), 0), &b);
    } else if (strcmp(method, "textDocument/codeAction") == 0) {
        analysis_code_actions(json_int(json_path(params, "range", "start", "line", NULL), 0),
                              json_int(json_path(params, "range", "end", "line", NULL), 0), &b);
    } else {
        analysis_semantic_tokens(&b);
    }
    if (error) {
        reply_error(s, id, REQUEST_FAILED, error);
    } else {
        if (b.len == result_start) jb_put(&b, "null");
        jb_put(&b, "}");
        send_buf(s, &b);
    }
    jb_free(&b);
}

// workspace/symbol: every compilation context, with shared symbols once.
typedef struct workspace_symbol_record {
    char *data; // Copied before the next analysis resets the arena
} workspace_symbol_record;

typedef struct symbol_search {
    const char *query;
    path_list *seen;
    int seen_count;
    workspace_symbol_record *symbols;
    int count;
    int cap;
} symbol_search;

static void collect_workspace_symbol(void *user, const jbuf *symbol)
{
    symbol_search *search = user;
    if (search->count == search->cap) {
        search->cap = search->cap ? search->cap * 2 : 64;
        search->symbols = realloc(search->symbols, sizeof(workspace_symbol_record) * (size_t)search->cap);
        if (!search->symbols) abort();
    }
    search->symbols[search->count++].data = copy_string(symbol->data, symbol->len);
}

static int workspace_symbol_order(const void *a, const void *b)
{
    const workspace_symbol_record *const *left = a;
    const workspace_symbol_record *const *right = b;
    const int order = strcmp((*left)->data, (*right)->data);
    return order ? order : *left < *right ? -1 : *left > *right;
}

// Searches a whole game's context (`list`, or `alone`, as run_game takes
// them), even when another game previously searched every one of its files.
static void search_game(lsp_server *s, void *user, path_list *list, char *alone)
{
    symbol_search *search = user;
    if (!first_game_context(&search->seen, &search->seen_count, list, alone)) {
        free_paths(list);
        free(alone);
        return;
    }
    run_game(s, list, alone);
    analysis_workspace_symbols(search->query, collect_workspace_symbol, search);
}

static void workspace_symbols(lsp_server *s, const json *id, const char *query)
{
    jbuf b = {0};
    reply_start(&b, id);
    jb_put(&b, "[");
    symbol_search search = {.query = query};

    visit_workspace_games(s, search_game, &search);

    for (int i = 0; i < search.seen_count; i++) free_paths(&search.seen[i]);
    free(search.seen);
    // Compare complete serialized items, including location and container.
    // Sorting pointers avoids a quadratic scan and preserves traversal order.
    workspace_symbol_record **sorted = search.count > 0 ? malloc(sizeof(*sorted) * (size_t)search.count) : NULL;
    if (search.count > 0 && !sorted) abort();
    for (int i = 0; i < search.count; i++) sorted[i] = &search.symbols[i];
    if (search.count > 1) qsort(sorted, (size_t)search.count, sizeof(*sorted), workspace_symbol_order);
    const char *previous = NULL;
    for (int i = 0; i < search.count; i++) {
        if (previous && strcmp(previous, sorted[i]->data) == 0) {
            free(sorted[i]->data);
            sorted[i]->data = NULL;
        } else {
            previous = sorted[i]->data;
        }
    }
    free(sorted);
    int written = 0;
    for (int i = 0; i < search.count; i++) {
        if (!search.symbols[i].data) continue;
        if (written++) jb_put(&b, ",");
        jb_put(&b, search.symbols[i].data);
        free(search.symbols[i].data);
    }
    free(search.symbols);
    jb_put(&b, "]}");
    send_buf(s, &b);
    jb_free(&b);
}

static bool is_document_request(const char *method)
{
    static const char *const methods[] = {
        "textDocument/completion", "textDocument/hover", "textDocument/definition", "textDocument/references",
        "textDocument/documentHighlight", "textDocument/signatureHelp", "textDocument/prepareRename",
        "textDocument/rename", "textDocument/formatting", "textDocument/documentSymbol",
        "textDocument/codeLens", "textDocument/codeAction", "textDocument/inlayHint", "textDocument/foldingRange",
        "textDocument/semanticTokens/full", "textDocument/typeDefinition", "textDocument/implementation",
        "textDocument/prepareCallHierarchy", "textDocument/rangeFormatting", "textDocument/selectionRange",
        "tide/graphText", "tide/graphTypes", "tide/graphCalls", "tide/graphNames", "tide/graphCompletion", "tide/graphHover", "tide/graphSignatureHelp",
        "tide/graphMembers",
        "tide/graphOperators",
    };
    for (size_t i = 0; i < sizeof methods / sizeof methods[0]; i++) {
        if (strcmp(method, methods[i]) == 0) return true;
    }
    return false;
}

void lsp_handle(lsp_server *s, const char *message, const size_t len)
{
    const json *msg = json_parse(message, len);
    if (!msg) {
        json null_id = {.kind = JSON_NULL};
        reply_error(s, &null_id, PARSE_ERROR, "invalid JSON");
        json_release();
        return;
    }
    const char *method = json_str(json_get(msg, "method"));
    const json *id = json_get(msg, "id");
    const json *params = json_get(msg, "params");

    // Shutdown finishes the protocol's work; only exit is handled afterward.
    // Ignore notifications and answer later requests without touching state.
    if (s->shutdown && method && strcmp(method, "exit") != 0) {
        if (id) reply_error(s, id, INVALID_REQUEST, "the server has shut down; send exit");
        json_release();
        return;
    }

    // Changes that waited are analysed before anything but another change:
    // what's sent comes in the order it would have without waiting
    if (s->unsettled_count > 0 && method && strcmp(method, "textDocument/didOpen") != 0
        && strcmp(method, "textDocument/didChange") != 0 && strcmp(method, "$/cancelRequest") != 0) {
        lsp_settle(s);
    }

    if (!method) {
        // A response to our request: the editor watches the files, or it
        // can't and says so. Nothing waits for it either way.
    } else if (strcmp(method, "initialize") == 0) {
        initialize(s, id, params);
    } else if (strcmp(method, "initialized") == 0) {
        if (s->watch_files) register_watchers(s);
    } else if (strcmp(method, "shutdown") == 0) {
        s->shutdown = true;
        jbuf b = {0};
        reply_start(&b, id);
        jb_put(&b, "null}");
        send_buf(s, &b);
        jb_free(&b);
    } else if (strcmp(method, "exit") == 0) {
        s->exited = true;
        s->exit_code = s->shutdown ? 0 : 1;
    } else if (strcmp(method, "textDocument/didOpen") == 0 || strcmp(method, "textDocument/didChange") == 0) {
        const char *uri = json_str(json_path(params, "textDocument", "uri", NULL));
        const json *text = json_path(params, "textDocument", "text", NULL);
        const json *changes = json_path(params, "contentChanges", NULL);
        if (!text && changes && changes->kind == JSON_ARRAY && changes->count > 0) {
            text = json_get(changes->items[changes->count - 1], "text"); // Full sync: the last change is the whole text
        }
        if (uri && text && text->kind == JSON_STRING && tweaks_document(uri)) {
            // The game's, though not its code: analysed with it, its errors said as it's typed
            set_doc(s, uri, text);
            s->changes++;
            if (!s->defer && select_tweaks(s, uri)) publish_game_diagnostics(s);
        } else if (uri && text && text->kind == JSON_STRING) {
            const lsp_document *d = set_doc(s, uri, text);
            s->changes++;
            if (s->defer) {
                unsettle(s, d->uri); // Analysed once the changes after it are in
            } else {
                analyze(s, d->uri);
                publish_game_diagnostics(s);
            }
        }
    } else if (strcmp(method, "textDocument/didClose") == 0) {
        const char *uri = json_str(json_path(params, "textDocument", "uri", NULL));
        if (uri) {
            publish_diagnostics(s, uri, -1);
            if (find_doc(s, uri)) {
                const bool affected = unsettle_consumers(s, uri);
                close_doc(s, uri);
                s->changes++;
                s->analyzed = false; // The analysis may point at the closed document's text
                register_assets_of(s, NULL, NULL);
                if (affected) {
                    unsettle(s, uri); // A closed-file marker: keep its diagnostics cleared in this batch
                    if (!s->defer) lsp_settle(s);
                }
            }
        }
    } else if (strcmp(method, "textDocument/didSave") == 0) {
        // The editor's text is already ours, but saving is when other files
        // tend to change on disk too, for editors that watch none for us.
        const char *uri = json_str(json_path(params, "textDocument", "uri", NULL));
        const json *text = json_get(params, "text");
        if (uri && text && text->kind == JSON_STRING && find_doc(s, uri)) set_doc(s, uri, text);
        if (!s->watch_files) model_metadata_invalidate(NULL);
        refresh(s);
    } else if (strcmp(method, "workspace/didChangeWatchedFiles") == 0) {
        // A deleted file's diagnostics go with it, unless the editor still has it open.
        const json *changes = json_get(params, "changes");
        for (int i = 0; changes && changes->kind == JSON_ARRAY && i < changes->count; i++) {
            const char *uri = json_str(json_get(changes->items[i], "uri"));
            if (!uri) continue;
            char *path = uri_to_path(uri);
            model_metadata_invalidate(path);
            analysis_file_changed(path);
            if (json_int(json_get(changes->items[i], "type"), 0) == 3 && !find_doc(s, uri)) {
                publish_diagnostics(s, uri, -1);
                char *ours = path_to_uri(path); // As this server spells it, if the editor spells it otherwise
                if (strcmp(ours, uri) != 0) publish_diagnostics(s, ours, -1);
                free(ours);
            }
            free(path);
        }
        refresh(s);
    } else if (strcmp(method, "workspace/didChangeWorkspaceFolders") == 0) {
        const json *added = json_path(params, "event", "added", NULL);
        const json *removed = json_path(params, "event", "removed", NULL);
        for (int i = 0; removed && removed->kind == JSON_ARRAY && i < removed->count; i++) {
            const char *uri = json_str(json_get(removed->items[i], "uri"));
            if (uri) remove_root(s, uri);
        }
        for (int i = 0; added && added->kind == JSON_ARRAY && i < added->count; i++) {
            const char *uri = json_str(json_get(added->items[i], "uri"));
            if (uri) add_root(s, uri);
        }
        refresh(s); // Which files make up a game depends on the open folders
    } else if (strcmp(method, "tide/graphSchema") == 0 || strcmp(method, "tide/graphLayout") == 0) {
        // What graph editors share (notes/visual-scripting.md): the schema of every kind of node and declaration,
        // and where a graph's nodes go, given its JSON as `graph`
        jbuf b = {0};
        reply_start(&b, id);
        if (method[10] == 'S') {
            size_t len;
            const char *schema = graph_schema_text(&len);
            jb_putn(&b, schema, len);
        } else {
            jbuf graph = {0};
            // `graph`: one body's or value's nodes; `file`: a whole file's cards and frames, as a board
            const json *file = json_get(params, "file");
            const json *given = file ? file : json_get(params, "graph");
            if (given) jb_json(&graph, given);
            source src = {.path = "<graph>", .text = graph.data ? graph.data : "", .len = graph.len};
            const arena_mark mark = arena_checkpoint();
            sb out = {0};
            const graph_json *parsed = given ? graph_json_parse(&src) : NULL;
            if (parsed && (file ? graph_layout_board_json(parsed, &out) : graph_layout_json(parsed, &out))) jb_putn(&b, out.data, out.len);
            else jb_put(&b, "null");
            arena_rewind(mark);
            jb_free(&graph);
        }
        jb_put(&b, "}");
        send_buf(s, &b);
        jb_free(&b);
    } else if (is_document_request(method)) {
        document_request(s, method, id, params);
    } else if (strcmp(method, "workspace/willRenameFiles") == 0) {
        will_rename_files(s, id, params);
    } else if (strcmp(method, "workspace/didRenameFiles") == 0) {
        const json *files = json_get(params, "files");
        for (int i = 0; files && files->kind == JSON_ARRAY && i < files->count; i++) {
            const char *keys[] = {"oldUri", "newUri"};
            for (int k = 0; k < 2; k++) {
                const char *uri = json_str(json_get(files->items[i], keys[k]));
                if (!uri) continue;
                char *path = uri_to_path(uri);
                analysis_file_changed(path);
                free(path);
            }
        }
        model_metadata_invalidate(NULL);
        refresh(s); // The files moved: what's missing, and what's found, changed
    } else if (strcmp(method, "workspace/symbol") == 0) {
        const char *query = json_str(json_get(params, "query"));
        workspace_symbols(s, id, query ? query : "");
    } else if (strcmp(method, "callHierarchy/incomingCalls") == 0 || strcmp(method, "callHierarchy/outgoingCalls") == 0) {
        // About an item, at its name, in a file the editor may not have open
        const char *uri = json_str(json_path(params, "item", "uri", NULL));
        const int line = json_int(json_path(params, "item", "selectionRange", "start", "line", NULL), 0);
        const int character = json_int(json_path(params, "item", "selectionRange", "start", "character", NULL), 0);
        jbuf b = {0};
        reply_start(&b, id);
        if (!uri) jb_put(&b, "[]");
        else analyze(s, uri);
        if (uri && strcmp(method, "callHierarchy/incomingCalls") == 0) analysis_incoming_calls(line, character, &b);
        else if (uri) analysis_outgoing_calls(line, character, &b);
        jb_put(&b, "}");
        send_buf(s, &b);
        jb_free(&b);
    } else if (id) {
        reply_error(s, id, METHOD_NOT_FOUND, method);
    }
    // Other notifications ($/cancelRequest, $/setTrace...) need nothing.

    json_release();
}

void lsp_settle(lsp_server *s)
{
    path_list closed = {0};
    for (int i = 0; i < s->unsettled_count; i++) {
        if (find_doc(s, s->unsettled[i])) continue;
        char *path = uri_to_path(s->unsettled[i]);
        add_path(&closed, path);
        free(path);
    }
    bool analyzed = false;
    for (int i = 0; i < s->unsettled_count; i++) {
        const lsp_document *d = find_doc(s, s->unsettled[i]);
        if (!d) continue;                                    // Closed since
        if (analyzed && select_current_document(s, d->uri)) continue; // Its context is the one just analysed
        analyze(s, d->uri);
        for (int file = 0; file < analysis_file_count(); file++) {
            const char *uri = analysis_file_uri(file);
            // URI spelling can change when the closed buffer is read from
            // disk. Another open URI for the same file still gets its diagnostics.
            if (find_doc(s, uri) || !contains_path(&closed, analysis_file_path(file))) publish_diagnostics(s, uri, file);
        }
        analyzed = true;
    }
    free_paths(&closed);
    forget_unsettled(s);
}

// Whether `text` has `word` in it: a look before parsing.
static bool mentions(const char *text, const size_t len, const char *word)
{
    const size_t n = strlen(word);
    for (size_t i = 0; i + n <= len; i++) {
        if (text[i] == word[0] && memcmp(text + i, word, n) == 0) return true;
    }
    return false;
}

void lsp_handle_ahead(lsp_server *s, const char *message, const size_t len, const lsp_message *later, const int later_count)
{
    if (s->shutdown) {
        lsp_handle(s, message, len);
        return;
    }
    // Few messages cancel anything, so most are handled without a second parse
    bool cancels = false;
    for (int i = 0; i < later_count && !cancels; i++) cancels = mentions(later[i].text, later[i].len, "$/cancelRequest");
    if (!cancels) {
        lsp_handle(s, message, len);
        return;
    }
    // A request's id, kept past its tree
    const json *msg = json_parse(message, len);
    const json *id = msg ? json_get(msg, "id") : NULL;
    const bool request = id && json_str(json_get(msg, "method")) && (id->kind == JSON_NUMBER || id->kind == JSON_STRING);
    json mine = {0};
    char *name = NULL;
    if (request) {
        mine.kind = id->kind;
        mine.number = id->number;
        if (id->kind == JSON_STRING) {
            name = malloc(id->string_len + 1);
            if (!name) abort();
            memcpy(name, id->string, id->string_len);
            name[id->string_len] = '\0';
            mine.string = name;
            mine.string_len = id->string_len;
        }
    }
    json_release();
    bool cancelled = false;
    for (int i = 0; request && i < later_count && !cancelled; i++) {
        if (!mentions(later[i].text, later[i].len, "$/cancelRequest")) continue;
        const json *other = json_parse(later[i].text, later[i].len);
        const char *method = other ? json_str(json_get(other, "method")) : NULL;
        const json *theirs = method && strcmp(method, "$/cancelRequest") == 0 ? json_path(other, "params", "id", NULL) : NULL;
        if (theirs && theirs->kind == mine.kind) {
            cancelled = mine.kind == JSON_NUMBER ? theirs->number == mine.number
                                                 : theirs->string_len == mine.string_len
                                                       && memcmp(theirs->string, mine.string, mine.string_len) == 0;
        }
        json_release();
    }
    if (cancelled) reply_error(s, &mine, REQUEST_CANCELLED, "cancelled");
    else lsp_handle(s, message, len);
    free(name);
}
