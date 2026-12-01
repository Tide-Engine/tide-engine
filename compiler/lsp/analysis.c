#include "analysis.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asset_files.h"
#include "assets.h"
#include "ast.h"
#include "builtins.h"
#include "indexing.h"
#include "cdefs.h"
#include "csharp.h"
#include "unity_names.h"
#include "folders.h"
#include "graph.h"
#include "lexer.h"
#include "model_metadata.h"
#include "purity.h"
#include "sha256.h"
#include "tweaks.h"
#include "types.h"

// Everything here points into the compiler's arena, so it all belongs to the
// last analysis and is reset by the next one.

// A note about another place in the code, which the editor can show there.
typedef struct related_note {
    loc at;
    const char *message;
} related_note;

typedef struct diagnostic {
    diag_severity severity;
    loc at;
    sb message; // Notes are appended on their own lines, but not those about another place that the editor shows there
    VEC(related_note) related; // Notes about another place
    loc fix_at; // A "did you mean": the name written, `fix_len` bytes, which `fix` replaces
    int fix_len;
    str fix;
    const char *port; // A graph's input with no wire: its key, and its place among the key's items or -1
    int port_index;
} diagnostic;

// A name in the source and what it refers to.
typedef enum occ_kind {
    OCC_TYPE,     // Component, singleton, input, record, struct, event or built-in value type
    OCC_SYSTEM,   // System, view or event handler
    OCC_FIELD,
    OCC_PARAM,
    OCC_LOCAL,
    OCC_OWNER,    // Math, Draw
    OCC_FUNCTION, // Math.Dot, Draw.Circle, Spawn, Send, and the game's functions (with `decl`)
    OCC_CONSTANT, // Math.PI, Color.red
    OCC_METHOD,   // e.Add, e.Remove, e.Destroy, e.Send, and methods of structs and components (with `decl`)
    OCC_MEMBER,   // Swizzles, color channels, quaternion.value, matrix columns, input .down/.up
    OCC_NAMESPACE, // Combat in `namespace Combat;` or Combat.Health
    OCC_ATTRIBUTE, // Stage, Before, After, Clamp, Min, Max
    OCC_ENUM_MEMBER, // Title in Page.Title, and in `enum Page { Title }` (with `decl`, the enum)
    OCC_THIS,     // `this`, with `decl` the system, view, handler, method or frag it's in
    OCC_DEFAULT,  // `default`, with the type it takes
    OCC_CONST,    // A constant the game declares, MAX_HEALTH, with `decl`
    OCC_SETTING,  // One of the engine's settings, tickRate in settings { ... }
    OCC_OWNERSHIP, // `ownership` after `with` or `without`, with `param` the filter
    OCC_VERIFIED, // `verified` before a parameter's or filter's type, or a trigger's event, with `param` the one it's on
    OCC_PREVIOUS, // `previous` before a query binding's type, with `param` the binding it's on
    // `out` before a parameter's type (a declaration, with `param` the one it's on), or before an argument, with
    // `param` the parameter it's for where the game declares one, and `local` the variable the argument declares
    OCC_OUT,
    OCC_REPLACE,  // `virtual` or `override` before a declaration, with `decl` the declaration
} occ_kind;

typedef struct occurrence {
    loc at;
    int len;
    occ_kind kind;
    bool declaration;
    const decl *decl;   // The type, system, method or function, or a field's owner. NULL for built-in value types.
    const field *field;
    const param *param;
    const decl *param_of;
    const stmt *local;
    str owner;          // Functions and constants: "Math", "Draw", "Color"...
    str name;
    type type;
    type object_type;   // Members, and built-in methods: the type they're read from or called on
    const char *c_name; // Functions and constants: what they are in C, like tide_draw_circle
    builtin_call call;  // Built-in methods: which kind, CALL_LIST for items.Add(...)
    int order;          // When it was found, which decides between two at one position
    bool write;         // What an assignment changes: `x` in `x = 1`, `radius` in `body.radius += 1`; and what a call makes, `x` in `F(out x)`
    const decl *component; // The World's methods: the component in <>, Health in world.Get<Health>(e)
    bool backing;       // An enum's backing type: byte in `enum Voxel : byte`
} occurrence;

typedef struct afile {
    source src;
    const char *uri;
    token *toks;
    int tok_count;
    bool *query_keywords; // Contextual query keywords, by token, for highlighting and formatting
    int lex_errors; // Characters the lexer skipped
    VEC(const char *) lines; // Where each line starts
    unsigned char *inactive; // Each line, from 1: LINE_DIRECTIVE, LINE_LEFT_OUT, or 0 for code
    // A graph's (notes/visual-scripting.md): src.text is the Tide it stands for, and `lines` that text's; the file
    // as the editor has it is its JSON, whose lines are these, for the places of its diagnostics
    bool graph;
    VEC(const char *) json_lines;
} afile;

// Lines no code is read from (see lex_all_spans).
enum { LINE_DIRECTIVE = 1, LINE_LEFT_OUT = 2 };

// The file an `asset` declaration names (see Assets, at the end).
typedef struct asset_site {
    int file;           // The declaring file
    int string;         // Its path's token there
    str path;           // As written, between the quotes
    const char *folder; // The declaring file's, absolute, ending in '/'
    const char *abs;    // The path resolved from it, a glob as written where it's one; NULL for a URL
    bool glob;
    bool url;
    bool many;          // A List or Map: a glob's matches, or the one file its path names
    const char *const *formats; // Accepted suffixes, or NULL for any file
    int format_count;
} asset_site;

// A path to write at a site whose file is missing, fixing its diagnostic.
typedef struct asset_fix {
    int site;
    int diag;
    const char *path;
    bool preferred;
} asset_fix;

typedef struct asset_file {
    const char *path;
    unsigned long long size;
} asset_file;

static struct {
    afile *files; // Index i is source file i: locations' `file` indexes this
    int file_count;
    int doc;           // The file requests are about
    int syntax_errors; // Lexer and parser errors in any file: code recovery skipped
    program *prog;
    VEC(diagnostic) diags;
    VEC(occurrence) occs;
    VEC(const expr *) calls; // Calls of the game's methods and functions, for inlay hints
    // Every declaration a file writes outside a type. The program's own list has what's built: an override
    // where what it replaced was, and nothing of what was replaced. This one has both, each where its file
    // has it, and an override of a method, which the program keeps in the method's type.
    VEC(const decl *) written;
    VEC(const decl *) probes;      // What checked each generic nothing instantiates (decl.probe): its code, walked as written's
    VEC(const unit *) blocks;      // Every `namespace Name { ... }` block, file by file, a block before those inside it
    loc from;                      // Where the request reads names from, for which namespace is its own; no line: the file's
    VEC(asset_site) assets;        // The files `asset` declarations name
    VEC(asset_fix) asset_fixes;
    VEC(asset_file) asset_files;   // Every file of the game's folders, once it's been listed
    bool asset_files_listed;
} A;

static void collect_assets(void);
static void check_assets(void);

// The folders of the analysed game: set by the server before each analysis,
// and kept across them (malloc'd).
static struct {
    char *game_folder; // Where its .tide/ is; NULL for a game a manifest lists
    char **roots;      // Where a moved file is looked for: the game's folder and its packages'
    int root_count;
} asset_roots;

#define DOC (&A.files[A.doc])

// ---------------------------------------------------------------------------
// Positions

// Orders positions file by file, then by line and column.
static int loc_cmp(const loc a, const loc b)
{
    if (a.file != b.file) return a.file - b.file;
    return a.line != b.line ? a.line - b.line : a.col - b.col;
}

// The namespace block a position is in, the innermost; NULL outside every one.
static const unit *block_at(const loc at)
{
    const unit *found = NULL;
    for (int i = 0; i < A.blocks.count; i++) {
        const unit *u = A.blocks.items[i];
        if (u->open_at.file != at.file || loc_cmp(at, u->open_at) <= 0) continue;
        if (u->close_at.line && loc_cmp(at, u->close_at) > 0) continue;
        found = u; // A block inside this one comes after it
    }
    return found;
}

// The column declarations start at where `at` is: 1, or inside a namespace
// block, the block's.
static int decl_col_at(const loc at)
{
    const unit *u = block_at(at);
    return u ? u->decl_col : 1;
}

static bool namespace_brace(const loc at)
{
    for (int i = 0; i < A.blocks.count; i++) {
        const unit *u = A.blocks.items[i];
        if (u->open_at.file != at.file) continue;
        if (loc_cmp(at, u->open_at) == 0 || (u->close_at.line && loc_cmp(at, u->close_at) == 0)) return true;
    }
    return false;
}

// 0-based UTF-16 column of a 1-based byte column.
static int utf16_col(const loc at)
{
    if (at.file < 0 || at.file >= A.file_count) return 0;
    const afile *f = &A.files[at.file];
    if (at.line < 1 || at.line > f->lines.count) return 0;
    const char *line = f->lines.items[at.line - 1];
    const char *end = f->src.text + f->src.len;
    int units = 0;
    for (int i = 0; i < at.col - 1 && line + i < end; i++) {
        const unsigned char c = (unsigned char)line[i];
        if ((c & 0xC0) == 0x80) continue; // Continuation byte
        units += c >= 0xF0 ? 2 : 1;       // Outside the BMP: a surrogate pair
    }
    return units;
}

static loc from_lsp(const int line, const int character)
{
    loc at = {0, 1, A.doc};
    if (line < 0 || line >= DOC->lines.count) return at;
    at.line = line + 1;
    const char *p = DOC->lines.items[line];
    const char *end = DOC->src.text + DOC->src.len;
    int units = 0;
    while (p < end && *p != '\n' && units < character) {
        const unsigned char c = (unsigned char)*p;
        const int len = c < 0xC0 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        units += c >= 0xF0 ? 2 : 1;
        const int bytes = (size_t)len <= (size_t)(end - p) ? len : (int)(end - p);
        p += bytes;
        at.col += bytes;
    }
    return at;
}

static void write_position(jbuf *out, const loc at)
{
    jb_printf(out, "{\"line\":%d,\"character\":%d}", at.line > 0 ? at.line - 1 : 0, utf16_col(at));
}

static void write_range(jbuf *out, const loc at, const int len)
{
    jb_put(out, "{\"start\":");
    write_position(out, at);
    jb_put(out, ",\"end\":");
    write_position(out, (loc){at.line, at.col + len, at.file});
    jb_put(out, "}");
}

// Index of the token starting at `at` in its file, or -1.
static int token_at(const loc at)
{
    if (at.file < 0 || at.file >= A.file_count) return -1;
    const afile *f = &A.files[at.file];
    int lo = 0;
    int hi = f->tok_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int c = loc_cmp(f->toks[mid].at, at);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

static int token_len(const token *t)
{
    return t->kind == T_STRING ? t->text.len + 2 : t->text.len;
}

// ---------------------------------------------------------------------------
// Running the compiler

// Whether the editor shows diagnostics' notes about other places there
// (relatedInformation). From its capabilities, at initialization.
static bool related_information;

void analysis_set_related_information(const bool shows)
{
    related_information = shows;
}

static void collect(void *user, const diag_severity severity, const loc at, const char *message)
{
    (void)user;
    if (severity == DIAG_NOTE) {
        if (A.diags.count == 0) return;
        diagnostic *d = &A.diags.items[A.diags.count - 1];
        if (at.line > 0) {
            const related_note note = {at, str_to_cstr(str_from(message))};
            vec_push(d->related, note);
            if (related_information) return;
        }
        sb_printf(&d->message, "\nnote: %s", message);
        return;
    }
    diagnostic d = {severity, at, {0}, {0}, {0, 0, 0}, 0, {NULL, 0}, NULL, -1};
    d.port = graph_hole_port(&d.port_index);
    sb_put(&d.message, message);
    vec_push(A.diags, d);
}

static str last_part(str text);

// A "did you mean" for the last diagnostic: the name written, where it's a
// slice of a file's text, and the one meant, which a quick fix puts there.
static void collect_suggestion(void *user, const str wrong, const str best)
{
    (void)user;
    if (A.diags.count == 0) return;
    for (int f = 0; f < A.file_count; f++) {
        const afile *file = &A.files[f];
        if (wrong.ptr < file->src.text || wrong.ptr + wrong.len > file->src.text + file->src.len) continue;
        // Combat.Helth for Health: its last part. Nothing in its place: the whole of it goes
        const str written = best.len == 0 || memchr(best.ptr, '.', (size_t)best.len) ? wrong : last_part(wrong);
        int line = 0;
        while (line + 1 < file->lines.count && file->lines.items[line + 1] <= written.ptr) line++;
        diagnostic *d = &A.diags.items[A.diags.count - 1];
        d->fix_at = (loc){line + 1, (int)(written.ptr - file->lines.items[line]) + 1, f};
        d->fix_len = written.len;
        d->fix = best;
        return;
    }
}

// A declaration's fields as its source has them: its own, then its local
// ones, which the checker moves to its local part (decl.local_part).
static int local_field_count(const decl *d)
{
    return d->local_part ? d->local_part->fields.count : 0;
}

static const field *field_of(const decl *d, const int i)
{
    return i < d->fields.count ? &d->fields.items[i] : &d->local_part->fields.items[i - d->fields.count];
}

static type numeric_role(const str role)
{
    return (type){str_eq_c(role, "float") ? TY_FLOAT : str_eq_c(role, "float2") ? TY_FLOAT2
                  : str_eq_c(role, "float4") ? TY_FLOAT4 : str_eq_c(role, "int") ? TY_INT : TY_COLOR, NULL};
}

// A command's code: the handler `command(int slot) PickCard(mut Hand hand) { ... }` declares with its type, or
// an override of one.
static bool command_code(const decl *d)
{
    return d && d->kind == DECL_SYSTEM && d->is_handler && d->is_command;
}

// The command a command's code runs for: the type declared with it, or for an override, the one it replaces
// the code of. NULL for other code, and for an override that names no command.
static const decl *command_type(const decl *code)
{
    if (!command_code(code)) return NULL;
    if (!code->is_override) return code->written_payload;
    return code->event && code->event->is_command ? code->event : NULL;
}

// The code a command is declared with, or NULL.
static const decl *command_code_of(const decl *command)
{
    for (int i = 0; command && i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (command_code(d) && !d->is_override && d->written_payload == command) return d;
    }
    return NULL;
}

// The command's code whose name is written at `at`: its own, or an override's.
static const decl *command_code_at(const loc at)
{
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (command_code(d) && loc_cmp(d->at, at) == 0) return d;
    }
    return NULL;
}

// What an instantiation of a generic, or something of one, is as code writes it: the generic's own declaration (a
// type parameter, a method of a generic struct), so a name is one thing however many instantiations have it, and
// is renamed, found and highlighted as one. Anything else is itself.
static const decl *written_generic(const decl *d)
{
    if (!d) return d;
    if (d->kind == DECL_ALIAS && d->type_param && d->generic_of) { // T, in each instantiation
        const decl *g = written_generic(d->generic_of);
        return d->type_param_index < g->param_decls.count ? g->param_decls.items[d->type_param_index] : d;
    }
    if (d->kind == DECL_STRUCT && d->generic_of) return d->generic_of; // Pair<int>: Pair
    if (d->generic_of) return written_generic(d->generic_of);          // Max<int>: Max, and a method's
    const decl *owner = d->owner;
    if (owner && owner->kind == DECL_STRUCT && owner->generic_of) { // A method of Pair<int>: Pair's, in the same place
        const decl *g = owner->generic_of;
        for (int i = 0; d->kind == DECL_GENERIC && i < owner->generic_methods.count && i < g->generic_methods.count; i++) {
            if (owner->generic_methods.items[i] == d) return g->generic_methods.items[i];
        }
        for (int i = 0; d->kind != DECL_GENERIC && i < owner->methods.count && i < g->methods.count; i++) {
            if (owner->methods.items[i] == d) return g->methods.items[i];
        }
    }
    return d;
}

// Two declared things one name is, seen in two instantiations of a generic: each of those reads the generic's
// code again, with names of its own, so what's declared in the same place is the same thing.
static bool declared_together(const loc a, const loc b)
{
    return a.line > 0 && loc_cmp(a, b) == 0;
}

static void add_occ(occurrence o)
{
    // A command is one name: its code's, where an order or an override names it, is the command's
    if (o.kind == OCC_SYSTEM && command_type(o.decl)) {
        o.kind = OCC_TYPE;
        o.decl = command_type(o.decl);
        o.type = (type){TY_EVENT, (decl *)o.decl};
    }
    if (o.decl && o.decl->placement_of) o.decl = o.decl->placement_of;
    if (o.decl && o.decl->accessor) {
        const property *prop = o.decl->accessor;
        o.write |= o.decl->is_mut_method;
        o.decl = prop->get ? prop->get : prop->set;
    }
    o.order = A.occs.count;
    if (o.at.line > 0 && o.len > 0) vec_push(A.occs, o);
}

// A type's method as the type's body writes it: where an override replaced
// one, the program has the override there, and the source the one replaced.
static const decl *method_written(const decl *m)
{
    if (!m->body_checked && m->placement_method && m->placement_method->body_checked) return m->placement_method;
    return m->replaces ? m->replaces : m;
}

// Whether a name finds `d`: an override that found nothing to replace declares
// none, and nothing can name it.
static bool has_name(const decl *d)
{
    if (d->generic_of && !d->type_param) return false; // An instantiation: its generic's name, with types, names it
    return !d->is_override || d->placed;
}

// A generic struct as completion writes it, its type parameters to fill in: Pair<${1:T}>, Map2<${1:K}, ${2:V}>.
static const char *generic_snippet(const decl *g, const char *name)
{
    sb b = {0};
    sb_printf(&b, "%s<", name);
    for (int k = 0; k < g->type_params.count; k++) sb_printf(&b, "%s${%d:" STR_FMT "}", k ? ", " : "", k + 1, STR_ARG(g->type_params.items[k]));
    sb_put(&b, ">");
    return b.data;
}

// What an override and the declaration it replaced are, as one thing a name
// means: the one that was replaced.
static const decl *replaced_or_self(const decl *d)
{
    return d && d->replaces ? d->replaces : d;
}

// The probes of generic `d`, and of its generic methods: the code of generics nothing instantiates.
static void list_probes(const decl *d)
{
    if (d->probe) vec_push(A.probes, d->probe);
    for (int k = 0; k < d->generic_methods.count; k++) {
        if (d->generic_methods.items[k]->probe) vec_push(A.probes, d->generic_methods.items[k]->probe);
    }
    for (int k = 0; d->probe && d->kind == DECL_GENERIC_STRUCT && k < d->probe->generic_methods.count; k++) {
        const decl *m = d->probe->generic_methods.items[k];
        if (m->probe) vec_push(A.probes, m->probe);
    }
}

static void list_written(void)
{
    for (int i = 0; i < A.prog->decls.count; i++) if (!A.prog->decls.items[i]->placement_of && A.prog->decls.items[i] != A.prog->startup_create) vec_push(A.written, A.prog->decls.items[i]);
    for (int i = 0; i < A.prog->replaced.count; i++) {
        const decl *v = A.prog->replaced.items[i];
        vec_push(A.written, v->owner ? v->replaced_by : v); // A method that was replaced is in its type's body
    }
    for (int i = 0; i < A.prog->decls.count; i++) list_probes(A.prog->decls.items[i]);
}

// A type written by name: of a field, parameter or local.
// The last part of "Game.Combat.Health".
static str last_part(const str text)
{
    int dot = text.len - 1;
    while (dot >= 0 && text.ptr[dot] != '.') dot--;
    return (str){text.ptr + dot + 1, text.len - dot - 1};
}

// Each part of the namespace `path` written at `at`: Game and Game.Combat in
// `namespace Game.Combat;`. A part is named by the path up to it, so the Combat
// in Game.Combat is never another namespace's Combat.
static void namespace_parts_from(const loc at, const str path, const int from, const bool declaration)
{
    int t = token_at(at);
    if (t < 0) return;
    const afile *f = &A.files[at.file];
    for (int start = from; start < path.len && t < f->tok_count; start++) {
        int end = start;
        while (end < path.len && path.ptr[end] != '.') end++;
        const token *part = &f->toks[t];
        if (part->kind != T_IDENT || !str_eq(part->text, (str){path.ptr + start, end - start})) return;
        add_occ((occurrence){.at = part->at, .len = part->text.len, .kind = OCC_NAMESPACE, .declaration = declaration,
                             .name = {path.ptr, end}});
        if (end < path.len && (t + 1 >= f->tok_count || f->toks[t + 1].kind != T_DOT)) return;
        t += 2; // And the dot
        start = end;
    }
}

// The parts of a namespace's name written at `at`, each the namespace it names: Game, then Game.Combat.
static void namespace_parts(const loc at, const str path, const bool declaration)
{
    namespace_parts_from(at, path, 0, declaration);
}

// The namespace in front of a qualified name written at `qual_at`: Combat in
// Combat.Health. Nothing for a plain name.
static void qualifier_ref(const loc qual_at, const loc name_at, const str text)
{
    const str name = last_part(text);
    if (name.len == text.len || qual_at.line == 0 || loc_cmp(qual_at, name_at) == 0) return;
    namespace_parts(qual_at, (str){text.ptr, text.len - name.len - 1}, false);
}

// The namespace a part of Game.Combat.Health names in code: Game.Combat for Combat.
static str namespace_path(const expr *e)
{
    if (e->kind != E_MEMBER) return e->name;
    const str left = namespace_path(e->object);
    char *text = arena_alloc((size_t)left.len + (size_t)e->member.len + 2);
    memcpy(text, left.ptr, (size_t)left.len);
    text[left.len] = '.';
    memcpy(text + left.len + 1, e->member.ptr, (size_t)e->member.len);
    return (str){text, left.len + 1 + e->member.len};
}

// A type written by name alone, maybe qualified: `qual_at` is where it
// starts, `at` its last part. For the names the parser keeps as text (an
// override's, an enum's in an attribute); a type with a tree goes through
// type_tree.
static void type_written(const loc qual_at, const loc at, const str text, const type t)
{
    if (text.len == 0) return;
    if (t.kind == TY_WORLD) { // The engine's World, a parameter's type
        add_occ((occurrence){.at = at, .len = text.len, .kind = OCC_TYPE, .name = text, .type = t});
        return;
    }
    qualifier_ref(qual_at, at, text);
    const str name = last_part(text);
    occurrence o = {.at = at, .len = name.len, .kind = OCC_TYPE, .name = name, .type = t};
    if (t.kind == TY_COMPONENT || t.kind == TY_SINGLETON || t.kind == TY_INPUT || t.kind == TY_RECORD
        || t.kind == TY_STRUCT || t.kind == TY_EVENT || t.kind == TY_ENUM) {
        o.decl = t.decl->binding_of ? t.decl->binding_of : t.decl;
    } else if (!builtin_type_named(name, &o.type)) {
        // Unresolved, for example a component used as a field type: still a type.
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind != DECL_SYSTEM && str_eq(d->name, name)) o.decl = d;
        }
        if (!o.decl) return;
    }
    add_occ(o);
}

// A type as written (type_ref, ast.h): a generic name, each type in its <>
// and the one a T? holds, each where it's written.
static void type_tree(const type_ref *r, const type t)
{
    if (r->failure) {
        type_ref plain = *r;
        plain.failure = NULL;
        type_tree(&plain, t.kind == TY_FAILABLE && t.decl ? t.decl->fields.items[0].type : (type){TY_ERROR, NULL});
        type_tree(r->failure, t.kind == TY_FAILABLE && t.decl ? t.decl->fields.items[1].type : (type){TY_ERROR, NULL});
        return;
    }
    if (r->optional) { // int?: the type it holds
        const type inner = t.kind == TY_OPTIONAL && t.decl ? t.decl->fields.items[0].type : (type){TY_ERROR, NULL};
        type_ref plain = *r;
        plain.optional = false;
        plain.text = (str){r->text.ptr, r->text.len - 1};
        type_tree(&plain, inner);
        return;
    }
    if (r->sizes.count > 0) { // int[32]: the name is the element's
        type inner = t;
        for (int i = 0; i < r->sizes.count && inner.kind == TY_ARRAY && inner.decl; i++) inner = inner.decl->fields.items[0].type;
        type_ref plain = *r;
        plain.sizes.count = 0;
        plain.text = r->name;
        type_tree(&plain, r->sizes.count > 0 && inner.kind != TY_ARRAY ? inner : (type){TY_ERROR, NULL});
        return;
    }
    if (r->args.count > 0 && t.kind == TY_STRUCT && t.decl && t.decl->generic_of) { // Pair<int>: the game's generic struct
        qualifier_ref(r->at, r->name_at, r->name);
        const str name = last_part(r->name);
        add_occ((occurrence){.at = r->name_at, .len = name.len, .kind = OCC_TYPE, .decl = t.decl, .name = name, .type = t});
        for (int i = 0; i < r->args.count; i++) {
            type_tree(r->args.items[i], i < t.decl->type_args.count ? t.decl->type_args.items[i] : (type){TY_ERROR, NULL});
        }
        return;
    }
    if (r->args.count > 0) { // List<T>, Map<K, V>, Set<K>, Grid2<T>, Grid3<T>: the generic type, then what it holds
        add_occ((occurrence){.at = r->at, .len = r->name.len, .kind = OCC_TYPE, .name = r->name, .type = t});
        const bool holds = (t.kind == TY_LIST || t.kind == TY_MAP || t.kind == TY_SET || t.kind == TY_GRID || t.kind == TY_MESH) && t.decl;
        for (int i = 0; i < r->args.count; i++) {
            const type part = t.kind == TY_STRUCT && t.decl && t.decl->callable && i < t.decl->call_types.count
                ? t.decl->call_types.items[i]
                : t.kind == TY_STRUCT && t.decl && t.decl->task_handle && i == 0 ? t.decl->task_value
                : t.kind == TY_STRUCT && t.decl && t.decl->asset_ref_of && i == 0
                    ? str_eq_c(r->name, "Mesh") && t.decl->asset_ref_of->kind == DECL_MESH
                        ? t.decl->asset_ref_of->fields.items[0].type : type_asset_reference_value(t.decl)
                : t.kind == TY_STRUCT && t.decl && t.decl->skin_kind == SKIN_MESH
                ? i == 0 ? t.decl->skin_vertex : t.decl->skin_contract ? (type){TY_STRUCT, t.decl->skin_contract} : (type){TY_ERROR, NULL}
                : holds && i < t.decl->fields.count ? t.decl->fields.items[i].type : (type){TY_ERROR, NULL};
            type_tree(r->args.items[i], part);
        }
        return;
    }
    if (r->alias) {
        qualifier_ref(r->at, r->name_at, r->name);
        const str name = last_part(r->name);
        add_occ((occurrence){.at = r->name_at, .len = name.len, .kind = OCC_TYPE,
                             .decl = r->alias, .name = name, .type = t});
    } else type_written(r->at, r->name_at, r->name, t);
}

// A type where the parser kept a tree, or only its text (one the checker made).
static void type_place(const type_ref *r, const loc qual_at, const loc at, const str text, const type t)
{
    if (r) type_tree(r, t);
    else type_written(qual_at, at, text, t);
}

// A declaration as the type a name of it is: a component's, an enum's.
static type type_of_decl(const decl *d)
{
    if (!d) return (type){TY_ERROR, NULL};
    if (d->kind == DECL_ALIAS) return d->alias_type;
    const type_kind kind = d->kind == DECL_COMPONENT ? TY_COMPONENT
                         : d->kind == DECL_SINGLETON ? TY_SINGLETON
                         : d->kind == DECL_INPUT     ? TY_INPUT
                         : d->kind == DECL_STRUCT    ? TY_STRUCT
                         : d->kind == DECL_EVENT     ? TY_EVENT
                         : d->kind == DECL_ENUM      ? TY_ENUM
                                                     : TY_ERROR;
    return (type){kind, kind == TY_ERROR ? NULL : (decl *)d};
}

// Whose fields plain names refer to in the code being walked: the input in its
// Sample and Sanitize, a type in its methods.
static const decl *walk_fields_of;

// The system, view, handler, method or function being walked: whose `this` it is.
static const decl *walk_code;

// What the assignment being walked changes: a name or a member.
static const expr *walk_written;

// The name or member an assignment to `target` changes: cells for cells[x].
static const expr *written_place(const expr *target)
{
    while (target && target->kind == E_INDEX) target = target->object;
    return target;
}

// A game's method, function or operator, which calls and declarations point at.
static bool is_routine(const decl *d)
{
    return d && (d->kind == DECL_METHOD || d->kind == DECL_FUNCTION || d->kind == DECL_GENERIC);
}

static bool is_operator_decl(const decl *d)
{
    return is_routine(d) && d->is_operator;
}

// Whose function a draw call on a render target is: Draw's, as a target has the window's methods.
static str target_owner(const expr *e)
{
    (void)e;
    return str_from("Draw");
}

static bool is_shader(const decl *d)
{
    return d && d->kind == DECL_SHADER;
}

// How many characters an operator token has: 1 for +, 2 for == and +=, 3 for <<=.
static int operator_len(const tok_kind kind)
{
    switch (kind) {
    case T_EQ: case T_NE: case T_LE: case T_GE: case T_SHL: case T_SHR: case T_AND: case T_OR: case T_PLUS_ASSIGN:
    case T_MINUS_ASSIGN: case T_STAR_ASSIGN: case T_SLASH_ASSIGN: case T_PERCENT_ASSIGN: case T_AMP_ASSIGN:
    case T_PIPE_ASSIGN: case T_CARET_ASSIGN:
        return 2;
    case T_SHL_ASSIGN: case T_SHR_ASSIGN:
        return 3;
    default:
        return 1;
    }
}

static void walk_stmt(const stmt *s);

// The query that supplies this compiler-only row type, and one of its bindings.
static const param *query_for_row(const decl *row)
{
    return row && row->query_row ? row->query_source : NULL;
}

static const param *query_binding(const param *query, const str name)
{
    for (int i = 0; query && i < query->query.count; i++) {
        const param *p = &query->query.items[i];
        if (p->name.len && str_eq(p->name, name)) return p;
    }
    return NULL;
}

// Card(2) or Combat.Stance(2): a call that names an enum, converting an int
// to it. The checker says which enum even where it refused the argument.
static bool converts_enum(const expr *e)
{
    return e->ctor == CTOR_ENUM && (e->call == CALL_NONE || e->call == CALL_CONSTRUCT) && e->type_decl;
}

static void walk_expr(const expr *e);

// A call's arguments as its code wrote them. Where a call names arguments or
// leaves some out, the checker puts `args` in the parameters' order, with
// their defaults, and keeps what was written apart.
// A command's call keeps what was written apart too: its one argument is the
// payload the checker made of them.
static int written_count(const expr *call)
{
    return call->settled || call->command_call ? call->written.count : call->args.count;
}

static const expr *written_arg(const expr *call, const int i)
{
    return call->settled || call->command_call ? call->written.items[i] : call->args.items[i];
}

// The command a call calls, `PickCard(0)` or `fighter.PickCard(0)`, or NULL for another call.
static const decl *called_command(const expr *call)
{
    return call->command_call && call->args.count == 1 ? call->args.items[0]->command_value : NULL;
}

// The name a written argument has, `crit` in `crit: true`, or empty.
static str written_name(const expr *call, const int i)
{
    return i < call->arg_names.count ? call->arg_names.items[i] : (str){"", 0};
}

// The parameter a written argument goes to, by its place among them.
static int written_param(const expr *call, const int i)
{
    if (call->skinned) return i; // The hidden geometry arguments replace mesh/pose; editor labels stay source ordered.
    const decl *command = called_command(call);
    if (command) { // A value the command is called with: by its name, or by its place
        const str name = written_name(call, i);
        for (int k = 0; name.len > 0 && k < command->fields.count; k++) {
            if (str_eq(command->fields.items[k].name, name)) return k;
        }
        return i;
    }
    if (!call->settled) return i;
    for (int k = 0; k < call->args.count; k++) {
        if (call->args.items[k] == call->written.items[i]) return k;
    }
    return i;
}

// The parameter of the game's that the argument being walked is for, and
// whose it is: an `out` argument's word says which.
static const param *walk_arg_param;
static const decl *walk_arg_of;

// A call's arguments, and the names the game's own parameters are passed by:
// each is a use of its parameter.
static void walk_args(const expr *e)
{
    const decl *m = e->call == CALL_METHOD || e->call == CALL_FUNCTION || e->call == CALL_EFFECT ? e->method : NULL;
    const decl *command = called_command(e);
    for (int i = 0; i < written_count(e); i++) {
        const str name = written_name(e, i);
        const int k = written_param(e, i);
        const param *p = m && k < m->params.count ? &m->params.items[k] : NULL;
        if (name.len > 0 && p && str_eq(p->name, name)) {
            add_occ((occurrence){.at = e->arg_name_at.items[i], .len = name.len, .kind = OCC_PARAM, .param = p,
                                 .param_of = m, .name = name, .type = p->type});
        }
        // PickCard(slot: 0): a value the command is called with, by its name
        const field *value = command && k < command->fields.count ? &command->fields.items[k] : NULL;
        if (name.len > 0 && value && str_eq(value->name, name)) {
            add_occ((occurrence){.at = e->arg_name_at.items[i], .len = name.len, .kind = OCC_FIELD, .field = value,
                                 .decl = command, .name = name, .type = value->type});
        }
        walk_arg_param = p;
        walk_arg_of = m;
        walk_expr(written_arg(e, i));
        walk_arg_param = NULL;
        walk_arg_of = NULL;
    }
}

static void walk_value(const expr *e);

// An expression, and for an argument written with `out`, its word and the
// variable the call makes. `out var half` and `out int half` declare that
// variable where they're written, as a statement does: its type, when it
// writes one, and its name. `out _` makes a place nothing names, so there's
// only a type it may write. Anything else is a variable or a field the code
// has, which the call writes as an assignment would.
static void walk_expr(const expr *e)
{
    if (!e) return;
    if (e->kind == E_NAME && e->bind == BIND_PARAM && e->param
        && str_eq_c(e->param->name, "tide_preparation_scene")) return;
    if (e->task_source) { walk_expr(e->task_source); return; }
    // A local worker call's `priority:`, which the checker keeps off its arguments
    if ((e->kind == E_CALL || e->kind == E_METHOD) && e->mesh_lod && e->method && e->method->is_worker) walk_expr(e->mesh_lod);
    if (!e->is_out) {
        walk_value(e);
        return;
    }
    const stmt *local = e->out_local;
    if (e->out_at.line > 0) {
        add_occ((occurrence){.at = e->out_at, .len = 3, .kind = OCC_OUT, .param = walk_arg_param, .param_of = walk_arg_of,
                             .local = local, .name = str_from("out"), .type = e->type});
    }
    if (!local) {
        const expr *outer = walk_written;
        walk_written = written_place(e);
        walk_value(e);
        walk_written = outer;
        return;
    }
    type_place(local->type_ref, local->type_qual_at.line ? local->type_qual_at : local->type_at, local->type_at, local->type_name, local->type);
    if (local->discard) return;
    add_occ((occurrence){.at = local->name_at, .len = local->name.len, .kind = OCC_LOCAL, .declaration = true, .local = local,
                         .name = local->name, .type = local->type});
}

static void walk_value(const expr *e)
{
    if (e->callable_receiver) {
        walk_expr(e->callable_receiver);
        for (int i = 1; i < e->args.count; i++) walk_expr(e->args.items[i]);
        return;
    }
    if (e->callable_source) {
        const expr *source = e->callable_source;
        if (source->kind == E_MEMBER) walk_expr(source->object);
        const str name = source->kind == E_MEMBER ? source->member : source->name;
        add_occ((occurrence){.at = source->at, .len = name.len, .kind = OCC_FUNCTION,
                             .decl = source->method, .name = name, .type = e->type});
        return;
    }
    switch (e->kind) {
    case E_INT:
    case E_FLOAT:
    case E_BOOL:
    case E_HAS: // An uninstantiated generic's: the checker makes the others bools
    case E_STRING:
        break;

    case E_THIS:
        if (walk_code) {
            add_occ((occurrence){.at = e->at, .len = 4, .kind = OCC_THIS, .decl = walk_code, .name = str_from("this"),
                                 .type = e->type});
        }
        break;

    case E_DEFAULT:
        if (e->type.kind != TY_ERROR) {
            add_occ((occurrence){.at = e->at, .len = 7, .kind = OCC_DEFAULT, .name = str_from("default"), .type = e->type});
        }
        break;

    case E_NULL:
        if (e->type.kind == TY_OPTIONAL) {
            add_occ((occurrence){.at = e->at, .len = 4, .kind = OCC_DEFAULT, .name = str_from("null"), .type = e->type});
        }
        break;

    case E_COALESCE:
    case E_TRY:
    case E_DEFAULTED:
    case E_AWAIT:
    case E_STEP:
        walk_expr(e->lhs);
        walk_expr(e->rhs);
        break;

    case E_IS: // x is int score, x is ParseError.Empty
        walk_expr(e->lhs);
        if (e->looks_for == IS_MEMBER && e->enum_member) {
            const str type_part = {e->pattern.ptr, e->pattern.len - e->enum_member->name.len - 1};
            const str type_name_ = last_part(type_part);
            const loc type_at = {e->pattern_at.line, e->pattern_at.col - 1 - type_name_.len, e->pattern_at.file};
            type_written(e->pattern_qual_at, type_at, type_part, (type){TY_ENUM, e->type_decl});
            add_occ((occurrence){.at = e->pattern_at, .len = e->enum_member->name.len, .kind = OCC_ENUM_MEMBER,
                                 .decl = e->type_decl, .name = e->enum_member->name});
        } else {
            type_place(e->pattern_ref, e->pattern_qual_at, e->pattern_at, e->pattern, e->binding ? e->binding->type : (type){TY_ERROR, NULL});
        }
        if (e->binding) {
            const stmt *b = e->binding;
            add_occ((occurrence){.at = b->name_at, .len = b->name.len, .kind = OCC_LOCAL, .declaration = true, .local = b,
                                 .name = b->name, .type = b->type});
        }
        break;

    case E_NAME: {
        if (e->type_arg_ref) {
            type_tree(e->type_arg_ref, e->type);
            break;
        }
        occurrence o = {.at = e->at, .len = e->name.len, .name = e->name, .type = e->type, .write = e == walk_written};
        if (e->bind == BIND_PARAM && e->param->capture_source) {
            const expr *source = e->param->capture_source;
            o.kind = source->bind == BIND_LOCAL ? OCC_LOCAL : source->bind == BIND_FIELD ? OCC_FIELD : OCC_PARAM;
            o.local = source->local;
            o.param = source->param;
            o.field = source->field;
            add_occ(o);
            break;
        }
        switch (e->bind) {
        case BIND_PARAM:
            o.kind = OCC_PARAM;
            o.param = e->param;
            break;
        case BIND_LOCAL:
            o.kind = OCC_LOCAL;
            o.local = e->local;
            break;
        case BIND_TYPE:
            o.kind = OCC_TYPE;
            o.decl = e->type_alias ? e->type_alias : e->type_decl;
            break;
        case BIND_FIELD:
            o.kind = OCC_FIELD;
            o.field = e->field;
            o.decl = walk_fields_of;
            break;
        case BIND_NAMESPACE:
            o.kind = OCC_NAMESPACE;
            break;
        case BIND_DEVICES: // This machine's devices, like Screen
            o.kind = OCC_OWNER;
            o.owner = e->name;
            break;
        case BIND_CONST:
        case BIND_TWEAK: // A tweak read in code: its declaration, as a constant's
        case BIND_ASSET: // An asset read by name: its declaration, as a constant's
            o.kind = OCC_CONST;
            o.decl = e->constant;
            break;
        case BIND_SHADER: // The vert or frag a Draw.Mesh names, maybe with its parameters' types: Shade(BoxVertex, Color)
            o.kind = OCC_SYSTEM;
            o.decl = e->type_decl;
            for (int i = 0; i < e->args.count; i++) walk_expr(e->args.items[i]);
            break;
        case BIND_NONE:
            // The owner in Math.Dot(...) or quaternion.identity, which the checker doesn't bind.
            if (!builtin_owner(e->name)) return;
            if (builtin_type_named(e->name, &o.type)) {
                o.kind = OCC_TYPE;
            } else {
                o.kind = OCC_OWNER;
                o.owner = e->name;
            }
            break;
        }
        if (o.kind == OCC_TYPE && e->type_alias) {
            o.decl = e->type_alias;
            o.name = e->type_alias->name;
            o.len = o.name.len;
        }
        add_occ(o);
        break;
    }

    case E_MEMBER: {
        // `slot` in a command's code is a value of its payload, which the code has no name for
        if (!e->enum_shorthand && !e->object->binding_object && !e->payload_value) walk_expr(e->object);
        occurrence o = {.at = e->at, .len = e->member.len, .name = e->member, .type = e->type,
                        .object_type = e->object->type, .write = e == walk_written};
        const decl *stage = e->object->type.kind == TY_STRUCT ? e->object->type.decl->binding_of : NULL;
        if (stage && e->field) {
            for (int i = 0; i < stage->params.count; i++) {
                const param *p = &stage->params.items[i];
                if (!p->call_binding || !str_eq(p->name, e->member)) continue;
                o.kind = OCC_PARAM;
                o.param = p;
                o.param_of = stage;
                add_occ(o);
                break;
            }
            break;
        }
        if (e->bind == BIND_TYPE && (e->type_decl || e->type_alias)) { // Combat.Health, in Spawn(Combat.Health)
            o.kind = OCC_TYPE;
            o.decl = e->type_alias ? e->type_alias : e->type_decl;
        } else if (e->bind == BIND_SHADER && e->type_decl) { // Effects.Shade, in Draw.Mesh(..., Effects.Shade)
            o.kind = OCC_SYSTEM;
            o.decl = e->type_decl;
            for (int i = 0; i < e->args.count; i++) walk_expr(e->args.items[i]); // Its parameters' types, where it's written with them
        } else if (e->enum_member) { // Title in Page.Title
            o.kind = OCC_ENUM_MEMBER;
            o.decl = e->type_decl;
        } else if (e->bind == BIND_NAMESPACE) { // Combat in Game.Combat.Health
            o.kind = OCC_NAMESPACE;
            o.name = namespace_path(e);
        } else if (e->bind == BIND_CONST || e->bind == BIND_ASSET) { // MAX_HEALTH in Combat.MAX_HEALTH, or an asset
            o.kind = OCC_CONST;
            o.decl = e->constant;
        } else if (e->c_constant && e->object->type.kind != TY_ARRAY) {
            o.kind = OCC_CONSTANT;
            o.owner = e->object->name;
            o.c_name = e->c_constant;
        } else if (e->field && e->object->type.decl && e->object->type.decl->query_row) {
            o.param = query_binding(query_for_row(e->object->type.decl), e->member);
            o.kind = o.param ? OCC_PARAM : OCC_MEMBER; // entity is built into the row
        } else if (e->field) {
            o.kind = OCC_FIELD;
            o.field = e->field;
            o.decl = e->object->type.decl;
        } else if (e->type.kind != TY_ERROR) {
            o.kind = OCC_MEMBER;
        } else {
            break;
        }
        add_occ(o);
        break;
    }

    case E_CALL: {
        occurrence o = {.at = e->at, .len = e->name.len, .name = e->name, .type = e->type, .call = e->call, .write = e == walk_written};
        if (e->type_alias) {
            o.name = e->type_alias->name;
            o.len = o.name.len;
        }
        // cells[x, y] is cells[int2(x, y)] to the checker: that int2 isn't in the source.
        const int name = token_at(e->at);
        const bool in_source = name >= 0 && str_eq(A.files[e->at.file].toks[name].text, o.name);
        if (e->call != CALL_NONE && in_source) vec_push(A.calls, e);
        if (called_command(e)) { // PickCard(0): the command
            o.kind = OCC_TYPE;
            o.decl = called_command(e);
            o.type = type_of_decl(o.decl);
            add_occ(o);
        } else if (converts_enum(e) && in_source) { // Card(2): the enum, even where its argument is refused
            o.kind = OCC_TYPE;
            o.decl = e->type_alias ? e->type_alias : e->type_decl;
            add_occ(o);
        } else if ((e->call == CALL_CONSTRUCT || e->call == CALL_NEW_GRID || (e->resource_operation && (e->type.kind == TY_RENDER_TARGET || e->type.kind == TY_TEXTURE3D))) && in_source) {
            o.kind = OCC_TYPE;
            o.decl = e->type_alias;
            add_occ(o);
        } else if (e->call == CALL_SPAWN || e->call == CALL_SEND) {
            o.kind = OCC_FUNCTION;
            add_occ(o);
        } else if (e->call == CALL_BUILTIN && in_source && e->type.kind == TY_STRUCT && e->type.decl == A.prog->random) {
            o.kind = OCC_TYPE; // Random(seed): the type it makes
            o.decl = e->type_alias ? e->type_alias : A.prog->random;
            add_occ(o);
        } else if (e->call == CALL_METHOD || e->call == CALL_FUNCTION || e->call == CALL_EFFECT) { // IsDead() in a method, or Heal(...)
            o.kind = e->call == CALL_METHOD ? OCC_METHOD : OCC_FUNCTION;
            o.decl = e->method;
            add_occ(o);
        } else if (e->call == CALL_ACTION) { // content(): the Action parameter
            o.kind = OCC_PARAM;
            o.param = e->param;
            add_occ(o);
        }
        walk_args(e);
        walk_stmt(e->block);
        break;
    }

    case E_METHOD: {
        walk_expr(e->object);
        for (int k = 0; k < 2; k++) { // items.Sort(a, b) { ... }: its two elements, declared by the call
            const stmt *local = e->compare[k];
            if (!local) continue;
            add_occ((occurrence){.at = local->name_at, .len = local->name.len, .kind = OCC_LOCAL, .declaration = true, .local = local,
                                 .name = local->name, .type = local->type});
        }
        occurrence o = {.at = e->at, .len = e->name.len, .name = e->name, .type = e->type, .object_type = e->object->type,
                        .call = e->call, .write = e == walk_written};
        if (e->type_alias) {
            o.name = e->type_alias->name;
            o.len = o.name.len;
        }
        if (e->call != CALL_NONE) vec_push(A.calls, e);
        // world.Get<Health>(e): the component in <>; Json.Read<LobbyInfo>(text): the type its T? holds
        if (e->type_arg.len > 0) {
            const type read = e->call == CALL_JSON && e->type.kind == TY_OPTIONAL ? e->type.decl->fields.items[0].type : type_of_decl(e->type_decl);
            type_place(e->type_arg_ref, e->type_arg_qual_at, e->type_arg_at, e->type_arg, read);
        }
        if (called_command(e)) { // fighter.PickCard(0): the command, for that entity
            o.kind = OCC_TYPE;
            o.decl = called_command(e);
            o.type = type_of_decl(o.decl);
            o.object_type = (type){TY_ERROR, NULL};
            add_occ(o);
        } else if (e->call == CALL_TASK) {
            o.kind = OCC_METHOD;
            add_occ(o);
        } else if (e->call == CALL_VISIBILITY) {
            o.kind = (e->visibility_operation & VISIBILITY_RECEIVER) ? OCC_METHOD : OCC_FUNCTION;
            if (o.kind == OCC_FUNCTION) {
                o.owner = e->object->name;
                if (!builtin_owner(o.owner)) {
                    add_occ((occurrence){.at = e->object->at, .len = o.owner.len, .kind = OCC_OWNER,
                                         .owner = o.owner, .name = o.owner});
                }
            }
            add_occ(o);
        } else if (converts_enum(e) || (e->type_alias && (e->call == CALL_CONSTRUCT || e->call == CALL_NEW_GRID
                   || (e->call == CALL_BUILTIN && e->type.kind == TY_STRUCT && e->type.decl == A.prog->random)))) {
            // A qualified constructor: its namespace is walked above, its authored alias here.
            o.kind = OCC_TYPE;
            o.decl = e->type_alias ? e->type_alias : e->type_decl;
            o.object_type = (type){TY_ERROR, NULL};
            add_occ(o);
        } else if (e->call == CALL_ENUM_COUNT || e->call == CALL_ENUM_VALUES || e->call == CALL_SKINNED || e->call == CALL_MESH_DECODE
                   || (e->resource_operation && (e->object->type.kind == TY_RENDER_TARGET || e->object->type.kind == TY_CUBEMAP
                                                 || e->object->type.kind == TY_TEXTURE_ARRAY))) {
            o.kind = OCC_METHOD;
            add_occ(o);
        } else if (e->call == CALL_BUILTIN || e->call == CALL_DRAW || e->call == CALL_AUDIO || e->call == CALL_GUI
                   || e->call == CALL_TEXT || e->call == CALL_RANDOM || e->call == CALL_ROLL || e->call == CALL_JSON) {
            o.kind = OCC_FUNCTION;
            o.owner = e->call == CALL_TEXT ? str_from("string") : e->call == CALL_RANDOM || e->call == CALL_ROLL ? str_from("Random")
                      : e->targeted ? target_owner(e) : e->object->name;
            o.c_name = e->c_callee;
            add_occ(o);
        } else if (e->call == CALL_ADD || e->call == CALL_REMOVE || e->call == CALL_DESTROY || e->call == CALL_SEND
                   || e->call == CALL_PARENT || e->call == CALL_TRANSFORM
                   || e->call == CALL_LIST || e->call == CALL_MAP || e->call == CALL_GRID || e->call == CALL_GRID_BYTES || e->call == CALL_SNAP
                   || e->call == CALL_DISCARD || e->call == CALL_NORMAL || e->call == CALL_DERIVATIVE || e->call == CALL_COVER) {
            // e.Destroy(), items.Add(x), scores.TryGet(k, out v), cells.Clear(), this.Snap(), this.Discard(), instance.Normal(n)
            o.kind = OCC_METHOD;
            if (e->call == CALL_TRANSFORM) o.component = e->type_decl;
            add_occ(o);
        } else if (e->call == CALL_LOAD || e->call == CALL_UNLOAD || e->call == CALL_IS_PREPARED) {
            add_occ((occurrence){.at = e->object->at, .len = 5, .kind = OCC_OWNER, .owner = str_from("Scene"),
                                 .name = str_from("Scene")});
            o.kind = OCC_FUNCTION;
            o.owner = str_from("Scene");
            add_occ(o);
        } else if (e->call == CALL_SESSION) {
            add_occ((occurrence){.at = e->object->at, .len = 7, .kind = OCC_OWNER, .owner = str_from("Session"),
                                 .name = str_from("Session")});
            o.kind = OCC_FUNCTION;
            o.owner = str_from("Session");
            add_occ(o);
        } else if (e->call == CALL_CLIPBOARD) {
            add_occ((occurrence){.at = e->object->at, .len = 9, .kind = OCC_OWNER, .owner = str_from("Clipboard"),
                                 .name = str_from("Clipboard")});
            o.kind = OCC_FUNCTION;
            o.owner = str_from("Clipboard");
            add_occ(o);
        } else if (e->call == CALL_QUIT) {
            add_occ((occurrence){.at = e->object->at, .len = 11, .kind = OCC_OWNER, .owner = str_from("Application"),
                                 .name = str_from("Application")});
            o.kind = OCC_FUNCTION;
            o.owner = str_from("Application");
            add_occ(o);
        } else if (e->call == CALL_WAIT) {
            add_occ((occurrence){.at = e->object->at, .len = 4, .kind = OCC_OWNER, .owner = str_from("Wait"),
                                 .name = str_from("Wait")});
            o.kind = OCC_FUNCTION;
            o.owner = str_from("Wait");
            add_occ(o);
        } else if (e->call == CALL_METHOD || e->call == CALL_FUNCTION || e->call == CALL_EFFECT) { // stats.IsDead(), Combat.Heal(...)
            o.kind = e->call == CALL_METHOD ? OCC_METHOD : OCC_FUNCTION;
            o.decl = e->method;
            add_occ(o);
        } else if (e->object->type.kind == TY_WORLD) { // world.Get<Health>(e), even one the checker refused
            o.kind = OCC_METHOD;
            o.call = CALL_WORLD;
            // world.GetPrevious<Health>(e): the checker keeps Get, Has or TryGet as the call's name
            if (e->world_previous) {
                o.name = str_from(str_eq_c(e->name, "Get") ? "GetPrevious" : str_eq_c(e->name, "Has") ? "HasPrevious" : "TryGetPrevious");
                o.len = o.name.len;
            }
            o.component = e->type_decl && e->type_decl->kind == DECL_COMPONENT ? e->type_decl : NULL;
            add_occ(o);
        }
        walk_args(e);
        walk_stmt(e->block);
        break;
    }

    case E_LITERAL:
        if (e->command_value) break; // What a command's call makes of its arguments, which the call walks as written
        if (e->type_decl && e->type_arg_ref) { // Pair<int> { ... }: the type as written, with what's in its <>
            type_tree(e->type_arg_ref, (type){TY_STRUCT, e->type_decl});
        } else if (e->type_decl) {
            qualifier_ref(e->qual_at, e->at, e->name);
            const str name = last_part(e->name);
            const decl *d = e->type_alias ? e->type_alias : e->type_decl->binding_of ? e->type_decl->binding_of : e->type_decl;
            add_occ((occurrence){.at = e->at, .len = name.len, .kind = OCC_TYPE, .decl = d, .name = name, .type = e->type});
        }
        for (int i = 0; i < e->inits.count; i++) {
            const field_init *init = &e->inits.items[i];
            const decl *stage = e->type_decl ? e->type_decl->binding_of : NULL;
            if (stage && init->field) {
                for (int j = 0; j < stage->params.count; j++) {
                    const param *p = &stage->params.items[j];
                    if (str_eq(p->name, init->name))
                        add_occ((occurrence){.at = init->at, .len = init->name.len, .kind = OCC_PARAM, .param = p,
                                             .param_of = stage, .name = init->name, .type = init->field->type});
                }
            } else if (init->field) {
                add_occ((occurrence){.at = init->at, .len = init->name.len, .kind = OCC_FIELD, .field = init->field,
                                     .decl = e->type_decl, .name = init->name, .type = init->field->type});
            }
            walk_expr(init->value);
        }
        break;

    case E_BINARY:
    case E_UNARY:
        if (e->method) { // A struct's operator
            add_occ((occurrence){.at = e->at, .len = operator_len(e->op), .kind = OCC_METHOD, .decl = e->method,
                                 .name = e->method->name, .type = e->type});
        }
        walk_expr(e->lhs);
        walk_expr(e->rhs);
        break;

    case E_CONDITIONAL:
        walk_expr(e->cond);
        walk_expr(e->lhs);
        walk_expr(e->rhs);
        break;

    case E_SWITCH:
        walk_expr(e->object);
        for (int i = 0; i < e->args.count; i++) {
            walk_expr(e->inits.items[i].value);
            walk_expr(e->args.items[i]);
        }
        break;

    case E_INTERP:
    case E_LIST:
        for (int i = 0; i < e->args.count; i++) walk_expr(e->args.items[i]);
        break;

    case E_INDEX:
        walk_expr(e->object);
        walk_expr(e->lhs);
        break;
    }
}

static void walk_stmt(const stmt *s)
{
    if (!s) return;
    switch (s->kind) {
    case S_BLOCK:
        for (int i = 0; i < s->stmts.count; i++) walk_stmt(s->stmts.items[i]);
        break;
    case S_IF:
        walk_expr(s->cond);
        walk_stmt(s->then_stmt);
        walk_stmt(s->else_stmt);
        break;
    case S_RETURN:
    case S_FAIL:
        walk_expr(s->value);
        break;
    case S_VAR:
        type_place(s->type_ref, s->type_qual_at.line ? s->type_qual_at : s->type_at, s->type_at, s->type_name, s->type);
        if (!s->discard)
            add_occ((occurrence){.at = s->name_at, .len = s->name.len, .kind = OCC_LOCAL, .declaration = true, .local = s,
                                 .name = s->name, .type = s->type});
        walk_expr(s->value);
        break;
    case S_ASSIGN:
        if (s->operator_decl) { // `+=` with a struct's +
            add_occ((occurrence){.at = s->at, .len = operator_len(s->op), .kind = OCC_METHOD, .decl = s->operator_decl,
                                 .name = s->operator_decl->name});
        }
        walk_written = written_place(s->target);
        walk_expr(s->target);
        walk_written = NULL;
        walk_expr(s->value);
        break;
    case S_EXPR:
        walk_expr(s->value);
        break;
    case S_SWITCH:
        walk_expr(s->cond);
        for (int i = 0; i < s->cases.count; i++) {
            const switch_case *section = &s->cases.items[i];
            for (int k = 0; k < section->labels.count; k++) walk_expr(section->labels.items[k]);
            for (int k = 0; k < section->body.count; k++) walk_stmt(section->body.items[k]);
        }
        break;
    case S_BREAK:
    case S_CONTINUE:
        break;
    case S_WHILE:
        walk_expr(s->cond);
        walk_stmt(s->then_stmt);
        break;
    case S_FOREACH:
    case S_PARALLEL:
        type_place(s->type_ref, s->type_qual_at.line ? s->type_qual_at : s->type_at, s->type_at, s->type_name, s->type);
        add_occ((occurrence){.at = s->name_at, .len = s->name.len, .kind = OCC_LOCAL, .declaration = true, .local = s,
                             .name = s->name, .type = s->type});
        walk_expr(s->value);
        walk_expr(s->by);
        walk_expr(s->offset);
        walk_stmt(s->then_stmt);
        break;
    case S_FOR:
        walk_stmt(s->init);
        walk_expr(s->cond);
        walk_stmt(s->step);
        walk_stmt(s->then_stmt);
        break;
    }
}

static void walk_param(const param *p, const decl *d)
{
    if (p->capture_source) return;
    if (p->sample_role.len) {
        const int at = token_at(p->at);
        const afile *f = p->at.file >= 0 && p->at.file < A.file_count ? &A.files[p->at.file] : NULL;
        if (f && at >= 0 && at + 3 < f->tok_count && f->toks[at].kind == T_LBRACKET) {
            add_occ((occurrence){.at = f->toks[at + 1].at, .len = 3, .kind = OCC_ATTRIBUTE,
                                 .name = str_from("Raw"), .param = p, .param_of = d});
            type_written(f->toks[at + 3].at, f->toks[at + 3].at, p->sample_role, numeric_role(p->sample_role));
        }
    }
    if (p->mode == PARAM_QUERY) {
        const int keyword = token_at(p->at);
        if (keyword >= 0) A.files[p->at.file].query_keywords[keyword] = true;
        for (int i = 0; i < p->query.count; i++) walk_param(&p->query.items[i], d);
    } else {
        // `verified Health health`, `with verified Dead`, `event(verified Died died)`: the word, where the parser
        // read it as one, whatever the checker then made of it
        if (p->verified_at.line > 0) {
            add_occ((occurrence){.at = p->verified_at, .len = 8, .kind = OCC_VERIFIED, .param = p, .param_of = d,
                                 .name = str_from("verified")});
        }
        // `previous Trooper other`, in a query: the word, whatever the checker then made of it
        if (p->previous_at.line > 0) {
            add_occ((occurrence){.at = p->previous_at, .len = 8, .kind = OCC_PREVIOUS, .param = p, .param_of = d,
                                 .name = str_from("previous")});
        }
        // `out Health health`, a function's or method's: the word, whatever the checker then made of it
        if (p->out_at.line > 0) {
            add_occ((occurrence){.at = p->out_at, .len = 3, .kind = OCC_OUT, .declaration = true, .param = p, .param_of = d,
                                 .name = str_from("out"), .type = p->type});
        }
        if (p->ownership) { // A word of its own there, not a type's name
            add_occ((occurrence){.at = p->type_at, .len = p->type_name.len, .kind = OCC_OWNERSHIP, .param = p,
                                 .param_of = d, .name = p->type_name});
            return;
        }
        // `event(Changed<Health.value> change)`: the component or singleton as a type is, then each field as a member is
        if (p->changed) {
            const decl *event = p->type.kind == TY_EVENT ? p->type.decl : NULL;
            if (event && event->watches) {
                int end = p->type_name.len; // Where the component's or singleton's name ends
                for (int n = 0; n < event->watch_path.count && end > 0; n++) {
                    end--;
                    while (end > 0 && p->type_name.ptr[end] != '.') end--;
                }
                int last = end; // ...and its last part starts
                while (last > 0 && p->type_name.ptr[last - 1] != '.') last--;
                const loc name_at = {p->type_qual_at.line, p->type_qual_at.col + last, p->type_qual_at.file};
                const type watched = {event->watches->kind == DECL_SINGLETON ? TY_SINGLETON : TY_COMPONENT, event->watches};
                type_written(p->type_qual_at, name_at, (str){p->type_name.ptr, end}, watched);
                const decl *owner = event->watches;
                int at = end + 1;
                for (int n = 0; n < event->watch_path.count; n++) {
                    const field *f = event->watch_path.items[n];
                    add_occ((occurrence){.at = {p->type_qual_at.line, p->type_qual_at.col + at, p->type_qual_at.file},
                                         .len = f->name.len, .kind = OCC_FIELD, .field = f, .decl = owner, .name = f->name,
                                         .type = f->type});
                    at += f->name.len + 1;
                    owner = f->type.decl;
                }
            }
            if (p->name.len > 0) {
                add_occ((occurrence){.at = p->name_at, .len = p->name.len, .kind = OCC_PARAM, .declaration = true, .param = p,
                                     .param_of = d, .name = p->name, .type = p->type});
            }
            return;
        }
        // `with scene Arena`: the scene's name, as a type's is, for its hover and its renames
        const type placed = p->scene && p->scene_of ? (type){TY_COMPONENT, p->scene_of}
                         : p->call_binding ? p->call_binding->type : p->type;
        type_place(p->type_ref, p->type_qual_at, p->type_at, p->type_name, placed);
    }
    if (p->name.len > 0) {
        add_occ((occurrence){.at = p->name_at, .len = p->name.len, .kind = OCC_PARAM, .declaration = true, .param = p,
                             .param_of = d, .name = p->name, .type = p->type});
    }
}

static void walk_params(const decl *d)
{
    for (int i = d->preparation_owner ? 2 : 0; i < d->params.count; i++) {
        if (d->params.items[i].command_payload) continue; // A command's payload has no name: its values do, the command's
        walk_param(&d->params.items[i], d);
    }
}

// What an override of a command's code says the command is called with, `override command(int slot)
// Cards.PickCard(...)`: each value's type, and its name, which is the command's own value of that name.
static void walk_override_payload(const decl *code)
{
    const decl *command = command_type(code);
    const decl *written = code->written_payload;
    if (!code->is_override || !command || !written || written == command) return;
    for (int i = 0; i < written->fields.count; i++) {
        const field *said = &written->fields.items[i];
        const field *value = NULL;
        for (int k = 0; k < command->fields.count && !value; k++) {
            if (str_eq(command->fields.items[k].name, said->name)) value = &command->fields.items[k];
        }
        type_place(said->type_ref, said->type_qual_at.line ? said->type_qual_at : said->type_at, said->type_at, said->type_name,
                   value ? value->type : (type){TY_ERROR, NULL});
        if (value) {
            add_occ((occurrence){.at = said->at, .len = said->name.len, .kind = OCC_FIELD, .field = value, .decl = command,
                                 .name = said->name, .type = value->type});
        }
    }
}

// A generic as written: its name, its type parameters and what `where` says of them. Its code is its
// instantiations', and its probe's when nothing instantiates it (A.probes), which are walked as declarations are.
static void walk_generic(const decl *g)
{
    const occ_kind kind = g->kind == DECL_GENERIC_STRUCT ? OCC_TYPE : g->owner ? OCC_METHOD : OCC_FUNCTION;
    add_occ((occurrence){.at = g->at, .len = g->name.len, .kind = kind, .declaration = true, .decl = g, .name = g->name});
    for (int k = 0; k < g->type_params.count && k < g->param_decls.count; k++) {
        add_occ((occurrence){.at = g->type_param_at.items[k], .len = g->type_params.items[k].len, .kind = OCC_TYPE,
                             .declaration = true, .decl = g->param_decls.items[k], .name = g->type_params.items[k]});
    }
    for (int i = 0; i < g->type_rules.count; i++) {
        const type_rule *r = &g->type_rules.items[i];
        for (int k = 0; k < g->type_params.count && k < g->param_decls.count; k++) {
            if (!str_eq(g->type_params.items[k], r->param)) continue;
            add_occ((occurrence){.at = r->param_at, .len = r->param.len, .kind = OCC_TYPE, .decl = g->param_decls.items[k],
                                 .name = r->param});
            break;
        }
    }
}

static void walk_routine(const decl *m)
{
    // An operator's `at` is its `operator` keyword.
    if (!m->accessor || !m->is_mut_method || !m->accessor->get)
        add_occ((occurrence){.at = m->at, .len = m->is_operator ? 8 : m->name.len, .kind = m->owner ? OCC_METHOD : OCC_FUNCTION,
                             .declaration = true, .decl = m, .name = m->name});
    if (!str_eq_c(m->return_type_name, "void")) {
        type_place(m->return_type_ref, m->return_type_qual_at, m->return_type_at, m->return_type_name, m->return_type);
    }
    type_place(m->fails_ref, m->fails_type_qual_at, m->fails_type_at, m->fails_name, m->fails);
    if (!m->accessor) walk_params(m); // A setter's `value` is implicit, with no declaration token.
    walk_code = m;
    walk_stmt(m->body);
    walk_code = NULL;
}

// The types a declaration's name is written with, where others share it:
// [After(Move(Position, with Player))]. Each is its parameter's.
static void signature_refs(const sig_item *items, const int count)
{
    for (int i = 0; i < count; i++) {
        const sig_item *item = &items[i];
        if (item->mode == PARAM_QUERY) signature_refs(item->query.items, item->query.count);
        else if (item->param && !item->param->ownership) {
            const param *p = item->param;
            type_place(item->type_ref, item->type_qual_at, item->type_at, item->type_name,
                       p->scene && p->scene_of ? (type){TY_COMPONENT, p->scene_of} : p->type);
        }
    }
}

// `virtual` and `override` before a declaration, and what an override's name
// is written with: the namespace of what it replaces, or a method's type.
static void replace_refs(const decl *d)
{
    if (d->virtual_at.line > 0) {
        add_occ((occurrence){.at = d->virtual_at, .len = 7, .kind = OCC_REPLACE, .decl = d, .name = str_from("virtual")});
    }
    if (d->override_at.line == 0) return;
    add_occ((occurrence){.at = d->override_at, .len = 8, .kind = OCC_REPLACE, .decl = d, .name = str_from("override")});
    const str name = last_part(d->override_name);
    if (name.len == d->override_name.len) return;
    const str before = {d->override_name.ptr, d->override_name.len - name.len - 1};
    const int name_token = token_at(d->at);
    if (d->owner && name_token >= 2) { // Combat.Stats.Hurt: the type, maybe with its namespace
        type_written(d->override_qual_at, A.files[d->at.file].toks[name_token - 2].at, before, type_of_decl(d->owner));
    } else if (!d->owner) {
        namespace_parts(d->override_qual_at, before, false);
    }
}

static void walk_prefab_bases(const prefab_node *node)
{
    if (!node) return;
    if (node->base_decl) {
        qualifier_ref(node->base_qual_at, node->base_at, node->base);
        const str name = last_part(node->base);
        add_occ((occurrence){.at = node->base_at, .len = name.len, .kind = OCC_TYPE, .decl = node->base_decl, .name = name});
    }
    // Merged values keep the inherited component's location. Its written
    // override still names the component; checked copies supply fields/values.
    for (int i = 0; i < node->components.count; i++) {
        const expr *written = node->components.items[i];
        if (!written->type_decl) continue;
        qualifier_ref(written->qual_at, written->at, written->name);
        const str name = last_part(written->name);
        add_occ((occurrence){.at = written->at, .len = name.len, .kind = OCC_TYPE, .decl = written->type_decl, .name = name});
    }
    for (int i = 0; i < node->children.count; i++) walk_prefab_bases(node->children.items[i]);
}

// In source order, and at one position in the order they were found: qsort
// leaves ties in any order.
static int occ_order(const void *a, const void *b)
{
    const occurrence *x = a;
    const occurrence *y = b;
    const int c = loc_cmp(x->at, y->at);
    return c != 0 ? c : x->order - y->order;
}

// Attribute qnames keep the canonical enum for scheduling and asset sampling.
// Recover its authored alias with the declaration's namespace lookup order.
static const decl *attribute_enum_alias(const unit *u, const str text, const decl *enumeration)
{
    const bool qualified = memchr(text.ptr, '.', (size_t)text.len) != NULL;
    str ns = u ? u->ns : (str){"", 0};
    for (;;) {
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (!has_name(d) || d->kind == DECL_SYSTEM || d->kind == DECL_FUNCTION || d->kind == DECL_METHOD
                || d->kind == DECL_CONST || d->kind == DECL_ASSET || d->kind == DECL_SHADER || d->kind == DECL_PREFAB) continue;
            const str home = decl_home(d) ? decl_home(d)->ns : (str){"", 0};
            if (qualified ? !str_eq(d->qualified, text) : !str_eq(d->name, text) || !str_eq(home, ns)) continue;
            return d->kind == DECL_ALIAS && d->alias_type.kind == TY_ENUM && d->alias_type.decl == enumeration ? d : NULL;
        }
        if (qualified || ns.len == 0) break;
        while (ns.len > 0 && ns.ptr[ns.len - 1] != '.') ns.len--;
        if (ns.len > 0) ns.len--;
    }
    for (int k = 0; !qualified && u && k < u->usings.count; k++) {
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_ALIAS && str_eq(d->name, text) && decl_home(d) && str_eq(decl_home(d)->ns, u->usings.items[k])
                && d->alias_type.kind == TY_ENUM && d->alias_type.decl == enumeration) return d;
        }
    }
    return NULL;
}

static void index_program(void)
{
    // `namespace X;` and `using Y;` at the top of each file, and each
    // `namespace X { ... }`, whose name is written without the namespace it's in
    A.blocks.count = 0;
    for (int i = 0; i < A.prog->units.count; i++) {
        const unit *u = A.prog->units.items[i];
        if (u->outer) {
            vec_push(A.blocks, u);
            namespace_parts_from(u->ns_at, u->ns, u->ns.len - u->ns_written.len, true);
            continue;
        }
        if (u->ns.len > 0) namespace_parts(u->ns_at, u->ns, true);
        for (int k = 0; k < u->usings.count; k++) namespace_parts(u->using_at.items[k], u->usings.items[k], false);
    }

    for (int i = 0; i < A.written.count + A.probes.count; i++) {
        const decl *d = i < A.written.count ? A.written.items[i] : A.probes.items[i - A.written.count];
        if (d->kind == DECL_GENERIC || d->kind == DECL_GENERIC_STRUCT) { // Its code is its instantiations'
            walk_generic(d);
            continue;
        }
        if (d->generated_callable && d->named_in) {
            walk_params(d);
            walk_code = d;
            walk_stmt(d->body);
            walk_code = NULL;
            continue;
        }
        if (d->builtin) continue;
        replace_refs(d);
        // Scheduling attributes: declarations or an enum and its phase member. An override in place has
        // those of what it replaced, which are walked with that one, where they're written
        for (int a = 0; a < (d->placed ? 0 : d->attributes.count); a++) {
            const attribute *at = &d->attributes.items[a];
            add_occ((occurrence){.at = at->at, .len = at->name.len, .kind = OCC_ATTRIBUTE, .name = at->name});
            for (int k = 0; k < d->attributes.items[a].args.count; k++) {
                const qname *q = &d->attributes.items[a].args.items[k];
                if (!q->decl) continue;
                const str name = last_part(q->text);
                if (q->enum_member) {
                    const str enum_name = {q->text.ptr, q->text.len - name.len - 1};
                    const int member_token = token_at(q->name_at);
                    if (member_token >= 2) {
                        const loc enum_at = A.files[q->at.file].toks[member_token - 2].at;
                        const decl *alias = attribute_enum_alias(decl_home(d), enum_name, q->decl);
                        if (alias) {
                            qualifier_ref(q->at, enum_at, enum_name);
                            const str alias_name = last_part(enum_name);
                            add_occ((occurrence){.at = enum_at, .len = alias_name.len, .kind = OCC_TYPE,
                                                 .decl = alias, .name = alias_name, .type = alias->alias_type});
                        } else type_written(q->at, enum_at, enum_name, (type){TY_ENUM, q->decl});
                    }
                    add_occ((occurrence){.at = q->name_at, .len = name.len, .kind = OCC_ENUM_MEMBER,
                                         .decl = q->decl, .name = name});
                } else {
                    qualifier_ref(q->at, q->name_at, q->text);
                    add_occ((occurrence){.at = q->name_at, .len = name.len, .kind = OCC_SYSTEM,
                                         .decl = q->decl, .name = name});
                    signature_refs(q->signature.items, q->signature.count); // Move(Position, with Player): the types it's written with
                }
            }
            for (int v = 0; v < at->values.count; v++) walk_expr(at->values.items[v]);
            if (at->call) for (int v = 0; v < at->call->args.count; v++) walk_expr(at->call->args.items[v]);
        }
        if (d->kind == DECL_SYSTEM || d->kind == DECL_SHADER) {
            if (!d->preparation_owner)
                add_occ((occurrence){.at = d->at, .len = d->name.len, .kind = OCC_SYSTEM, .declaration = true, .decl = d,
                                     .name = d->name});
            walk_override_payload(d);
            walk_params(d);
            walk_code = d;
            walk_stmt(d->body);
            walk_code = NULL;
            continue;
        }
        if (d->kind == DECL_FUNCTION || d->kind == DECL_METHOD) { // A method here is an override of one, outside its type
            walk_fields_of = d->owner;
            walk_routine(d);
            walk_fields_of = NULL;
            continue;
        }
        if (d->kind == DECL_CONST || d->kind == DECL_ASSET) {
            add_occ((occurrence){.at = d->at, .len = d->name.len, .kind = OCC_CONST, .declaration = true, .decl = d,
                                 .name = d->name, .type = d->return_type});
            type_place(d->return_type_ref, d->return_type_qual_at, d->return_type_at, d->return_type_name, d->return_type);
            walk_expr(d->value);
            if (d->code_value) walk_expr(d->code_value); // A tweak's own, where a .tweaks file gives another
            continue;
        }
        add_occ((occurrence){.at = d->at, .len = d->generic_of ? d->generic_of->name.len : d->name.len, .kind = OCC_TYPE, .declaration = true, .decl = d,
                             .name = d->name, .type = type_of_decl(d)});
        if (d->kind == DECL_ALIAS) {
            if (d->alias_ref) type_tree(d->alias_ref, d->alias_type);
            continue;
        }
        if (d->kind == DECL_PREFAB && d->prefab_checked) {
            walk_prefab_bases(d->prefab_root);
            for (int n = 0; n < d->prefab_checked->entities.count; n++) {
                const expr *spawn = d->prefab_checked->entities.items[n].spawn;
                for (int c = 0; c < spawn->args.count; c++) walk_expr(spawn->args.items[c]);
            }
            continue;
        }
        if (d->kind == DECL_ENUM && d->backing.len > 0) { // enum Voxel : byte
            if (d->backing_ref && d->backing_ref->alias) type_tree(d->backing_ref, d->backing_ref->alias->alias_type);
            else add_occ((occurrence){.at = d->backing_at, .len = d->backing.len, .kind = OCC_TYPE, .name = d->backing,
                                      .type = {TY_INT, NULL}, .backing = true});
        }
        for (int m = 0; m < d->members.count; m++) {
            const enum_member *member = &d->members.items[m];
            add_occ((occurrence){.at = member->at, .len = member->name.len, .kind = OCC_ENUM_MEMBER, .declaration = true,
                                 .decl = d, .name = member->name});
            walk_expr(member->value);
        }
        // Its fields, then its local ones (`local List<int> faces;`), which the
        // checker keeps apart, in its local part
        for (int f = 0; f < d->fields.count + local_field_count(d); f++) {
            const field *fl = field_of(d, f);
            if (fl->hidden) continue;
            type_place(fl->type_ref, fl->type_qual_at.line ? fl->type_qual_at : fl->type_at, fl->type_at, fl->type_name, fl->type);
            add_occ((occurrence){.at = fl->at, .len = fl->name.len, .kind = OCC_FIELD, .declaration = true, .field = fl,
                                 .decl = d, .name = fl->name, .type = fl->type});
            walk_expr(fl->default_value);
            for (int a = 0; a < fl->attributes.count; a++) {
                const attribute *at = &fl->attributes.items[a];
                add_occ((occurrence){.at = at->at, .len = at->name.len, .kind = OCC_ATTRIBUTE, .name = at->name});
                for (int v = 0; v < at->values.count; v++) walk_expr(at->values.items[v]);
            }
        }
        walk_fields_of = d;
        if (d->body) { // The input's Sample
            add_occ((occurrence){.at = d->body_at, .len = 6, .kind = OCC_METHOD, .decl = d, .name = str_from("Sample")});
            walk_params(d);
            walk_stmt(d->body);
        }
        if (d->sanitize) {
            add_occ((occurrence){.at = d->sanitize_at, .len = 8, .kind = OCC_METHOD, .decl = d,
                                 .name = str_from("Sanitize")});
            walk_stmt(d->sanitize);
        }
        if (d->predict) {
            add_occ((occurrence){.at = d->predict_at, .len = 7, .kind = OCC_METHOD, .decl = d,
                                 .name = str_from("Predict")});
            walk_stmt(d->predict);
        }
        for (int k = 0; k < d->methods.count; k++) {
            replace_refs(method_written(d->methods.items[k]));
            walk_routine(method_written(d->methods.items[k]));
        }
        for (int k = 0; k < d->generic_methods.count; k++) walk_generic(d->generic_methods.items[k]);
        walk_fields_of = NULL;
    }

    for (int b = 0; b < A.prog->settings.count; b++) {
        const decl *block = A.prog->settings.items[b];
        for (int f = 0; f < block->fields.count; f++) {
            const field *fl = &block->fields.items[f];
            if (setting_named(fl->name)) {
                add_occ((occurrence){.at = fl->at, .len = fl->name.len, .kind = OCC_SETTING, .name = fl->name,
                                     .type = fl->type});
            }
            walk_expr(fl->default_value);
        }
    }

    // In source order, one per position: the first found there.
    // A .tweaks file's entry names its tweak, as code does: going to it, renaming it, finding it
    for (int i = 0; i < A.prog->decls.count; i++) {
        decl *d = A.prog->decls.items[i];
        if (!d->is_tweak || !d->tweaked_file || d->tweaked_at.file < 0 || d->tweaked_at.file >= A.file_count) continue;
        const int prefix = d->unit && d->unit->ns.len ? d->unit->ns.len + 1 : 0; // Gun.kick's kick
        add_occ((occurrence){.at = {d->tweaked_at.line, d->tweaked_at.col + prefix, d->tweaked_at.file}, .len = d->name.len,
                             .kind = OCC_CONST, .decl = d, .name = d->name});
    }
    if (A.occs.count > 0) qsort(A.occs.items, (size_t)A.occs.count, sizeof(occurrence), occ_order); // None is no array to hand it
    int n = 0;
    for (int i = 0; i < A.occs.count; i++) {
        if (n > 0 && loc_cmp(A.occs.items[n - 1].at, A.occs.items[i].at) == 0) continue;
        A.occs.items[n++] = A.occs.items[i];
    }
    A.occs.count = n;
}

// A member probe of a graph (analysis_set_graph_probe): the document, the node, and where its '.' went
static const char *probe_uri;
static int probe_node;
static int probe_offset = -1;
static bool probe_dot; // The '.' after it: without, the node is only written where nothing reads it, for its type
static const char *probe_type; // ...or a type's name, for what a value of it has where no node has one yet
static bool probe_named;       // ...or what the name itself has: an enum's choices, a namespace's functions
static bool probe_operators;   // ...or which operators take a value of the type (and one of probe_other on the right)
static const char *probe_other;

// An operator probe's statements: one operator each, on a line of its own, and the lines of what's before them
typedef struct operator_line {
    const char *group, *op;
    int line;
} operator_line;
static operator_line probe_op_lines[48];
static int probe_op_count;
static int probe_op_file = -1, probe_op_head; // The file, and the line of the probe's function (its body's first two)

// Its Tide with a function after it that takes a value of the type and reads it with a '.', where completion goes on
static void probe_graph_type(afile *f)
{
    probe_offset = -1;
    for (const char *c = probe_type; *c; c++) { // A type's text and no more code than that
        if (!isalnum((unsigned char)*c) && !strchr("_<>,.?[] ", *c)) return;
    }
    sb text = {0};
    sb_putn(&text, f->src.text, f->src.len);
    if (probe_named) sb_printf(&text, "\nvoid _graphProbe()\n{\n    _ = %s.", probe_type);
    else sb_printf(&text, "\nvoid _graphProbe(%s _graphOf)\n{\n    _ = _graphOf.", probe_type);
    probe_offset = (int)text.len;
    sb_put(&text, ";\n}\n");
    f->src.text = text.data;
    f->src.len = text.len;
}

static bool type_text(const char *type)
{
    if (!type || !*type) return false;
    for (const char *c = type; *c; c++) { // A type's text and no more code than that
        if (!isalnum((unsigned char)*c) && !strchr("_<>,.?[] ", *c)) return false;
    }
    return true;
}

// Its Tide with a function after it that has a statement for each of the schema's operators, each on a line of its
// own: `c op= b;` (`c++;`), `_ = a op b;`, `_ = op a;`. An operator is taken where its line has no error
static void probe_graph_operators(afile *f, const int file)
{
    probe_op_count = 0;
    probe_op_file = -1;
    const char *other = probe_other && *probe_other ? probe_other : probe_type;
    if (!type_text(probe_type) || !type_text(other)) return;
    source schema_src = {.path = "<graph schema>"};
    schema_src.text = graph_schema_text(&schema_src.len);
    const graph_json *ops = graph_json_get(graph_json_parse(&schema_src), "operators");
    if (!ops) return;
    int line = 1;
    for (size_t k = 0; k < f->src.len; k++) line += f->src.text[k] == '\n';
    sb text = {0};
    sb_putn(&text, f->src.text, f->src.len);
    sb_printf(&text, "\nvoid _graphOperators(%s _graphA, %s _graphB)\n{\n    mut var _graphC = _graphA;\n", probe_type, other);
    probe_op_head = line + 1; // The function's line; its '{' and the copy are the next two
    line += 4;
    static const char *const groups[] = {"assign", "binary", "unary"};
    for (int g = 0; g < 3; g++) {
        const graph_json *list = graph_json_get(ops, groups[g]);
        for (int i = 0; list && list->kind == GJ_ARRAY && i < list->count; i++) {
            const graph_json *item = list->items[i];
            if (item->kind == GJ_OBJECT) item = graph_json_get(item, "op");
            if (!item || item->kind != GJ_STRING || probe_op_count >= (int)(sizeof probe_op_lines / sizeof *probe_op_lines)) continue;
            const char *op = str_to_cstr(item->text);
            const bool step = g == 0 && (strcmp(op, "++") == 0 || strcmp(op, "--") == 0);
            if (step) sb_printf(&text, "    _graphC%s;\n", op);
            else if (g == 0) sb_printf(&text, "    _graphC %s _graphB;\n", op);
            else if (g == 1) sb_printf(&text, "    _ = _graphA %s _graphB;\n", op);
            else sb_printf(&text, "    _ = %s_graphA;\n", op);
            probe_op_lines[probe_op_count++] = (operator_line){step ? "step" : groups[g], op, line++};
        }
    }
    sb_put(&text, "}\n");
    f->src.text = text.data;
    f->src.len = text.len;
    probe_op_file = file;
}

// Its Tide with a '.' just after the node's text, which completion goes on from as after `value.` in a .tide file
static void probe_graph(afile *f)
{
    probe_offset = -1;
    const graph_map *map = f->src.graph;
    for (int i = 0; map && i < map->spans.count; i++) {
        const graph_span *s = &map->spans.items[i];
        if (s->id != probe_node) continue;
        char *text = arena_alloc(f->src.len + 2);
        memcpy(text, f->src.text, (size_t)s->end);
        text[s->end] = '.';
        memcpy(text + s->end + 1, f->src.text + s->end, f->src.len - (size_t)s->end);
        text[f->src.len + 1] = '\0';
        f->src.text = text;
        f->src.len++;
        probe_offset = s->end + 1;
        return;
    }
}

void analysis_set_graph_probe(const char *uri, const int node, const bool dot)
{
    probe_uri = uri;
    probe_node = node;
    probe_dot = dot;
    probe_type = NULL;
    probe_operators = false;
    probe_other = NULL;
    probe_offset = -1;
}

void analysis_set_graph_type_probe(const char *uri, const char *type, const bool named)
{
    analysis_set_graph_probe(uri, 0, false);
    probe_type = type;
    probe_named = named;
}

void analysis_set_graph_operators_probe(const char *uri, const char *type, const char *other)
{
    analysis_set_graph_probe(uri, 0, false);
    probe_type = type;
    probe_other = other;
    probe_operators = true;
    probe_op_count = 0;
    probe_op_file = -1;
}

void analysis_graph_operators(jbuf *out)
{
    if (probe_op_file < 0 || probe_op_count == 0) {
        jb_put(out, "null");
        return;
    }
    bool wrong[48] = {0};
    for (int i = 0; i < A.diags.count; i++) {
        const diagnostic *d = &A.diags.items[i];
        if (d->severity != DIAG_ERROR || d->at.file != probe_op_file || d->at.line < probe_op_head) continue;
        if (d->at.line <= probe_op_head + 2) { // The type isn't one there, or a value of it can't be copied
            jb_put(out, "null");
            return;
        }
        for (int k = 0; k < probe_op_count; k++) wrong[k] |= probe_op_lines[k].line == d->at.line;
    }
    static const char *const groups[] = {"assign", "step", "binary", "unary"};
    jb_put(out, "{");
    for (int g = 0; g < 4; g++) {
        jb_printf(out, "%s\"%s\":[", g ? "," : "", groups[g]);
        int written = 0;
        for (int k = 0; k < probe_op_count; k++) {
            if (wrong[k] || strcmp(probe_op_lines[k].group, groups[g]) != 0) continue;
            if (written++) jb_put(out, ",");
            jb_string(out, probe_op_lines[k].op);
        }
        jb_put(out, "]");
    }
    jb_put(out, "}");
}

int analysis_graph_probe_offset(void)
{
    return probe_offset;
}

void analysis_run(const analysis_file *given, const int given_count)
{
    arena_reset();
    memset(&A, 0, sizeof A);
    // Web.Request's types are Tide's own code, a file of the game's for as long as the game names them
    const analysis_file *files = given;
    int count = given_count;
    // ...and so are fills', for as long as it shows one
    bool web = false, fills = false, baked = false;
    unsigned stored = 0;
    for (int i = 0; i < given_count && !web; i++) web = web_prelude_wanted(given[i].text, given[i].len);
    for (int i = 0; i < given_count; i++) stored |= storage_prelude_wanted(given[i].text, given[i].len);
    if (given_count > 0) {
        const char **texts = arena_alloc(sizeof(char *) * (size_t)given_count);
        size_t *lens = arena_alloc(sizeof(size_t) * (size_t)given_count);
        for (int i = 0; i < given_count; i++) {
            texts[i] = given[i].text;
            lens[i] = given[i].len;
        }
        fills = draw_prelude_wanted(texts, lens, given_count);
        baked = baked_prelude_wanted(texts, lens, given_count);
    }
    if (web || fills || baked || stored) {
        analysis_file *all = arena_alloc(sizeof(analysis_file) * (size_t)(given_count + 4));
        if (given_count > 0) memcpy(all, given, sizeof(analysis_file) * (size_t)given_count);
        count = given_count;
        if (web) {
            analysis_file prelude = {"tide:///web.tide", WEB_PRELUDE_PATH, NULL, 0, NULL};
            prelude.text = web_prelude(&prelude.len);
            all[count++] = prelude;
        }
        if (stored) {
            analysis_file prelude = {"tide:///storage.tide", STORAGE_PRELUDE_PATH, NULL, 0, NULL};
            prelude.text = storage_prelude(stored, &prelude.len);
            all[count++] = prelude;
        }
        if (fills) {
            analysis_file prelude = {"tide:///draw.tide", DRAW_PRELUDE_PATH, NULL, 0, NULL};
            prelude.text = draw_prelude(&prelude.len);
            all[count++] = prelude;
        }
        if (baked) {
            analysis_file prelude = {"tide:///baked.tide", BAKED_PRELUDE_PATH, NULL, 0, NULL};
            prelude.text = baked_prelude(&prelude.len);
            all[count++] = prelude;
        }
        files = all;
    }
    diag_reset();
    diag_set_sink(collect, NULL);
    diag_set_suggestion_sink(collect_suggestion, NULL);

    A.file_count = given_count; // The game's own: Web.Request's file is behind them, for what its declarations point to
    A.files = arena_alloc(sizeof(afile) * (size_t)(count > 0 ? count : 1));
    A.prog = program_new();
    A.prog->game_folder = asset_roots.game_folder; // The checker keeps the assets' hashes and fetched URLs there
    A.prog->asset_metadata_only = true; // Checked model names never need geometry, side buffers or a network request.
    // The symbols #if lines read, as `tide run` has them: DEBUG, and the game's packages. What a
    // command line would --define isn't known here, and reads as not defined.
    lex_symbols_reset();
    lex_define("DEBUG");
    for (int i = 0; i < count; i++) {
        if (files[i].package) lex_define_package(files[i].package);
    }
    for (int i = 0; i < count; i++) {
        afile *f = &A.files[i];
        char *copy = arena_alloc(files[i].len + 1);
        memcpy(copy, files[i].text, files[i].len);
        f->src = (source){.path = files[i].path, .text = copy, .len = files[i].len, .package = files[i].package};
        f->uri = files[i].uri;
        diag_add_source(&f->src);
        // A graph is read as the Tide it stands for; one whose JSON doesn't read, as no code
        if (graph_is_path(files[i].path)) {
            f->graph = true;
            for (const char *q = copy, *start = copy; q <= copy + files[i].len; q++) {
                if (q == copy + files[i].len || *q == '\n') {
                    vec_push(f->json_lines, start);
                    start = q + 1;
                }
            }
            const bool probed = probe_uri && strcmp(probe_uri, f->uri) == 0;
            if (!graph_lower_with(&f->src, probed ? probe_node : 0)) {
                f->src.text = "";
                f->src.len = 0;
            } else if (probed && probe_operators) {
                probe_graph_operators(f, i);
            } else if (probed && probe_type) {
                probe_graph_type(f);
            } else if (probed && probe_dot) {
                probe_graph(f);
            }
            copy = (char *)f->src.text;
        }

        const char *p = copy;
        if (f->src.len >= 3 && memcmp(p, "\xEF\xBB\xBF", 3) == 0) p += 3; // The lexer counts columns after it.
        vec_push(f->lines, p);
        for (; p < copy + f->src.len; p++) {
            if (*p == '\n') vec_push(f->lines, p + 1);
        }

        const int errors_before = diag_error_count();
        lex_spans spans = {0};
        f->toks = lex_all_spans(&f->src, &spans);
        f->lex_errors = diag_error_count() - errors_before;
        f->inactive = arena_alloc((size_t)f->lines.count + 2);
        memset(f->inactive, 0, (size_t)f->lines.count + 2);
        for (int k = 0; k < spans.count; k++) {
            for (int l = spans.items[k].first; l <= spans.items[k].last && l <= f->lines.count; l++) {
                f->inactive[l] = spans.items[k].directive ? LINE_DIRECTIVE : LINE_LEFT_OUT;
            }
        }
        while (f->toks[f->tok_count].kind != T_EOF) f->tok_count++;
        f->query_keywords = arena_alloc(sizeof(bool) * ((size_t)f->tok_count + 1));
        // A .tweaks file is the game's too, but not its code: tweaks_read reads it as the checker begins
        const size_t path_len = strlen(files[i].path);
        if (path_len >= 7 && strcmp(files[i].path + path_len - 7, ".tweaks") == 0) vec_push(A.prog->given_tweaks, &f->src);
        else if (f->graph && !f->src.graph->lowered) continue; // Said what's wrong with its JSON
        else parse_file(A.prog, &f->src, f->toks, true);
    }
    A.syntax_errors = diag_error_count();
    // The values the .tweaks files give, for lenses and hovers: beside the game's code, in its folder, or the first file's
    const char *tweaks_folder = asset_roots.game_folder;
    if (!tweaks_folder && given_count > 0 && A.files[0].src.path) {
        const char *first = A.files[0].src.path;
        const char *slash = NULL;
        for (const char *ch = first; *ch; ch++) {
            if (*ch == '/' || *ch == '\\') slash = ch;
        }
        if (slash) {
            char *dir = arena_alloc((size_t)(slash - first) + 1);
            memcpy(dir, first, (size_t)(slash - first));
            dir[slash - first] = '\0';
            tweaks_folder = dir;
        }
    }
    tweaks_read(A.prog, &tweaks_folder, tweaks_folder ? 1 : 0, asset_roots.game_folder != NULL);
    check(A.prog);
    diag_set_sink(NULL, NULL);
    diag_set_suggestion_sink(NULL, NULL);

    list_written();
    index_program();
    collect_assets();
    check_assets();
}

bool analysis_select(const char *uri)
{
    for (int i = 0; i < A.file_count; i++) {
        if (strcmp(A.files[i].uri, uri) == 0) {
            A.doc = i;
            return true;
        }
    }
    return false;
}

int analysis_file_count(void)
{
    return A.file_count;
}

const char *analysis_file_uri(const int file)
{
    return A.files[file].uri;
}

const char *analysis_file_path(const int file)
{
    return A.files[file].src.path;
}

// ---------------------------------------------------------------------------
// Diagnostics

static void write_token_range(jbuf *out, const loc at)
{
    const int t = token_at(at);
    write_range(out, at, t >= 0 ? token_len(&A.files[at.file].toks[t]) : 1);
}

// Whether a warning is about a local nothing reads. Editors fade it out.
static bool unused_local(const diagnostic *d)
{
    for (int i = 0; d->severity == DIAG_WARNING && i < A.prog->fixes.count; i++) {
        const fix *f = &A.prog->fixes.items[i];
        if (f->kind != FIX_UNUSED_LOCAL && f->kind != FIX_REMOVE_LOCAL && f->kind != FIX_KEEP_CALL && f->kind != FIX_DISCARD_OUT) continue;
        if (loc_cmp(d->at, f->at) == 0) return true;
    }
    return false;
}

// Whether a warning is about access a system, frag or vert declares and
// doesn't use: a parameter never used, or mut and never written. Editors fade
// it out.
static bool unused_param(const diagnostic *d, const param *p)
{
    if (p->mode == PARAM_QUERY) {
        for (int i = 0; i < p->query.count; i++) {
            if (unused_param(d, &p->query.items[i])) return true;
        }
    }
    if (p->name.len == 0 || (p->type.kind != TY_COMPONENT && p->type.kind != TY_SINGLETON
                            && p->type.kind != TY_WORLD && p->type.kind != TY_QUERY)) return false;
    if (!p->read && loc_cmp(d->at, p->name_at) == 0) return true;
    return p->read && p->mode == PARAM_MUT && !p->written && loc_cmp(d->at, p->at) == 0;
}

static bool unused_access(const diagnostic *d)
{
    for (int i = 0; d->severity == DIAG_WARNING && i < A.prog->decls.count; i++) {
        const decl *sys = A.prog->decls.items[i];
        for (int k = 0; (sys->kind == DECL_SYSTEM || is_shader(sys)) && k < sys->params.count; k++) {
            if (unused_param(d, &sys->params.items[k])) return true;
        }
    }
    return false;
}

// A graph's diagnostic: on the line of the element it's about, in the file's JSON, with that element's id
static void write_graph_place(jbuf *out, const afile *f, const loc at, const diagnostic *d)
{
    const bool with_id = d != NULL;
    const graph_map *map = f->src.graph;
    const int id = !map ? 0 : map->lowered ? graph_id_at(map, at) : graph_id_at_json(map, at);
    const loc json = map && map->lowered ? graph_json_at(map, id) : at;
    const int line = json.line > 0 && json.line <= f->json_lines.count ? json.line - 1 : 0;
    const char *start = f->json_lines.count ? f->json_lines.items[line] : "";
    int len = 0;
    while (start[len] && start[len] != '\n' && start[len] != '\r') len++;
    const int col = json.col > 0 && json.col - 1 <= len ? json.col - 1 : 0;
    jb_printf(out, "{\"start\":{\"line\":%d,\"character\":%d},\"end\":{\"line\":%d,\"character\":%d}}", line, col, line,
              len > col ? len : col + 1);
    if (id && with_id) {
        jb_printf(out, ",\"data\":{\"node\":%d", id);
        if (d->port) {
            jb_put(out, ",\"port\":");
            jb_string(out, d->port);
            if (d->port_index >= 0) jb_printf(out, ",\"index\":%d", d->port_index);
        }
        jb_put(out, "}");
    }
}

static void write_diagnostic(jbuf *out, const diagnostic *d)
{
    const loc at = d->at.line > 0 ? d->at : (loc){1, 1, d->at.file};
    jb_put(out, "{\"range\":");
    if (at.file >= 0 && at.file < A.file_count && A.files[at.file].graph) write_graph_place(out, &A.files[at.file], at, d);
    else write_token_range(out, at);
    jb_printf(out, ",\"severity\":%d,\"source\":\"tidec\",\"message\":",
              d->severity == DIAG_ERROR ? 1 : d->severity == DIAG_INFO ? 3 : 2);
    const char *message = d->message.data ? d->message.data : "";
    // A graph's lowering names the node a problem is about, "node 41 declares...", for tidec's output; an editor
    // shows it on that node, where its id says nothing: "This node declares..."
    const bool graph = at.file >= 0 && at.file < A.file_count && A.files[at.file].graph;
    size_t digits = 0;
    if (graph && strncmp(message, "node ", 5) == 0) {
        while (message[5 + digits] >= '0' && message[5 + digits] <= '9') digits++;
    }
    if (digits && (message[5 + digits] == ' ' || message[5 + digits] == '\'')) {
        sb plain = {0};
        sb_printf(&plain, "This node%s", message + 5 + digits); // ...and "node 12's 'target'": "This node's 'target'"
        jb_string(out, plain.data);
    } else {
        jb_string(out, message);
    }
    if (unused_access(d) || unused_local(d)) jb_put(out, ",\"tags\":[1]"); // Unnecessary
    if (d->related.count > 0) {
        jb_put(out, ",\"relatedInformation\":[");
        for (int i = 0; i < d->related.count; i++) {
            const related_note *note = &d->related.items[i];
            jb_put(out, i ? ",{\"location\":{\"uri\":" : "{\"location\":{\"uri\":");
            jb_string(out, A.files[note->at.file].uri);
            jb_put(out, ",\"range\":");
            if (A.files[note->at.file].graph) write_graph_place(out, &A.files[note->at.file], note->at, NULL);
            else write_token_range(out, note->at);
            jb_put(out, "},\"message\":");
            jb_string(out, note->message);
            jb_put(out, "}");
        }
        jb_put(out, "]");
    }
    jb_put(out, "}");
}

void analysis_diagnostics(const int file, jbuf *out)
{
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; i < A.diags.count; i++) {
        if (A.diags.items[i].at.file != file) continue;
        if (written++) jb_put(out, ",");
        write_diagnostic(out, &A.diags.items[i]);
    }
    jb_put(out, "]");
}

// ---------------------------------------------------------------------------
// Descriptions, for hovers and completion details

static const char *builtin_type_doc(const type_kind kind)
{
    switch (kind) {
    case TY_BOOL: return "true or false.";
    case TY_BYTE: return "An unsigned 8-bit integer, from 0 to 255. Stored as one byte; arithmetic promotes to int. "
                         "byte(x) keeps the low 8 bits. Converts to int, long and float by itself.";
    case TY_CHAR: return "One character: a Unicode code point, written in single quotes like `'a'`. It's what `text[i]` and a "
                         "foreach over text give, and `'\\0'`, its zero, is no character. It goes where an int does, as its "
                         "code point, so `c >= '0'` and `c - '0'` work; `char(n)` makes an int the character.";
    case TY_INT: return "A 32-bit integer. Arithmetic wraps on overflow; dividing by zero gives 0.";
    case TY_LONG: return "A 64-bit integer. Arithmetic wraps on overflow; dividing by zero gives 0. An int converts to it "
                         "by itself; floats convert with long(x) and float(x), and int(x) keeps its low 32 bits.";
    case TY_DOUBLE: return "A 64-bit IEEE float. Use d literals for full precision; float(x) explicitly narrows for rendering.";
    case TY_DOUBLE2X2: case TY_DOUBLE3X3: case TY_DOUBLE4X4: return "A column-major matrix of 64-bit doubles. Convert explicitly to a float matrix before drawing.";
    case TY_DOUBLE2: case TY_DOUBLE3: case TY_DOUBLE4: return "A vector of 64-bit doubles: x, y, z, w, with ordinary swizzles. Convert to a float vector before drawing.";
    case TY_FLOAT: return "A 32-bit float. Results are identical on every platform.";
    case TY_INT2: case TY_INT3: case TY_INT4: return "A vector of ints: x, y, z, w.";
    case TY_FLOAT2: case TY_FLOAT3: case TY_FLOAT4: return "A vector of floats: x, y, z, w. Swizzles like `v.xz` work.";
    case TY_QUATERNION: return "A rotation. a * b combines rotations (b's, then a's) and q * v rotates a float3.";
    case TY_FLOAT2X2: case TY_FLOAT3X3: case TY_FLOAT4X4: return "A matrix, stored column by column (c0, c1, ...).";
    case TY_ENTITY: return "A handle to an entity. It stays safe to use after the entity is destroyed.";
    case TY_LOCAL_ENTITY: return "A handle to an entity of the local world: this machine's own, which only local code holds.";
    case TY_PLAYER: return "A player, independent of connections. `PlayerID(0)` names a player by index.";
    case TY_COLOR: return "A color: r, g, b and a from 0 to 1. Its constructor takes numbers and vectors totaling 3 or 4 channels, in order: `Color(uv.xy, 0)` or `Color(rgb)` has alpha 1; `Color(rgb, a)` or `Color(rgba)` supplies it. Ints and int vectors widen to floats.";
    case TY_TEXTURE: return "A local image reference, sampled on the GPU with `Sample(uv[, filter[, wrap]])`. A frag's or vert's read-only Texture parameters receive the textures a draw gives after its mesh's arguments, or a Blit's source and those after it, in order: the frag's first, then the vert's own. A function a frag or vert calls takes one as a parameter, and samples the texture its call names, or takes the component or singleton that holds one, and samples its field: `Tint(look, uv)` reading `look.albedo`.";
    case TY_DEPTH_TEXTURE: return "A local reference to a render target's depth, `target.depth`, which a frag or vert reads where it's a field of a component or singleton it takes: `Sample(uv)` gives how far the nearest thing drawn there is, 0 at the near plane to 1 at the far limit, and `Compare(uv, value)` how much of what's stored around there isn't nearer than `value`, 0 to 1, as a shadow wants. A function they call takes one as a parameter, `float Lit(DepthTexture shadow, float3 at)`, and reads the depth its call names, `Lit(lamp.shadow, at)`, or takes the component or singleton that holds it, `float Lit(Lamp lamp, float3 at)`, and reads `lamp.shadow`.";
    case TY_CUBEMAP: return "A local reference to a cube of six images, which a frag or vert reads by a direction from its middle, `Sample(direction)`, where it's an asset by its name or a field of a component or singleton it takes; a function they call takes one as a parameter, and reads the cube its call names, or takes the component or singleton that holds it, and reads its field (`stage.sky`). An asset's is six files a glob matches, named for their faces: `asset Cubemap sky = \"art/sky_??.png\";`. `Cubemap(size)` is one a view draws into, a face at a time: `cube.faces[0]` to `cube.faces[5]` are RenderTargets, in the order +x, -x, +y, -y, +z, -z.";
    case TY_TEXTURE3D: return "A machine-local volume. Create Texture3D(int3 size[, Format format]), Sample(float3 uvw[, Filter[, Wrap]]) in GPU code, or read an exact cell with [int3]. Kernels write cells without mut; writes outside the volume go nowhere. Size is in texels; Resize(int3), Dispose() and contentRevision follow render targets. No mipmaps or slice drawing.";
    case TY_TEXTURE_ARRAY: return "A local reference to layers of images of one size, which a frag or vert reads by a uv and a layer, `Sample(uv, layer)`, where it's an asset by its name or a field of a component or singleton it takes; a function they call takes one as a parameter, and reads the array its call names, or takes the component or singleton that holds it, and reads its field. The layer is an int of any expression, and one past the layers reads the nearest. An asset's is the files a glob matches, in path order, or a list of paths, in its order: `asset TextureArray ground = \"art/ground/*.png\";`. `TextureArray(width, height, layers)` is one a view draws into, a layer at a time: `array.layers[0]` is a RenderTarget, and `array.depth` each layer's depth. On the CPU, `array.size` is a layer's pixels and `array.count` how many layers it has.";
    case TY_DEPTH_TEXTURE_ARRAY: return "A local reference to a TextureArray's depth, `array.depth`, each layer's, which a frag or vert reads where it's a field of a component or singleton it takes: `Sample(uv, layer)` gives how far the nearest thing drawn there is, 0 at the near plane to 1 at the far limit, and `Compare(uv, layer, value)` how much of what's stored around there isn't nearer than `value`, 0 to 1, as a shadow's cascades want. A function they call takes one as a parameter, and reads the depths its call names, or takes the component or singleton that holds it, and reads its field. On the CPU, `size` is a layer's pixels and `count` how many layers it has.";
    case TY_DEPTH_CUBEMAP: return "A local reference to a depth cube's depth, `cube.depth` of `Cubemap(size, Format.Depth)`, six faces of it, which a frag or vert reads where it's a field of a component or singleton it takes: `Sample(direction)` gives how far the nearest thing drawn that way from the cube's middle is, 0 at the near plane to 1 at the far limit, and `Compare(direction, value)` how much of what's stored around there isn't nearer than `value`, 0 to 1, as a lamp that shines every way wants for its shadows. A function they call takes one as a parameter, and reads the depths its call names, or takes the component or singleton that holds it, and reads its field. A default one reads as the far limit.";
    case TY_RENDER_TARGET: return "A local drawing destination. `RenderTarget(width, height)` is one of that size in logical pixels, like the window's, at the display's full resolution; `RenderTarget(width, height, 1)` has exactly that many pixels, whatever the display; `RenderTarget.Window()` is always the window's size. `samples: 4`, after everything else, draws each of its pixels with that many samples, which smooths the edges of the triangles drawn into it. Each says last what it holds when that isn't one color image: `Format.Depth` is depth alone, and a format for each makes several, `RenderTarget(width, height, Format.Rgba8, Format.Rgba16f)`, which a frag's Color, float, float2, float4 or int outputs go to in order. Numeric outputs must fit their Format and replace the stored value without tint or alpha multiplication. Drawing into one is as drawing into the window. Copies share the image; `Resize(width, height)` discards its contents and `Dispose()` releases it. Color and depth persist across frames. `target.color` is its Texture, `target.colors[1]` its second color image's, and `target.depth` its DepthTexture; `Draw.window` is the window destination.";
    case TY_RECT: return "A rectangle on the screen, for the GUI: x and y from the top left, y down, then width and height.";
    case TY_MESH: return "An asset's mesh: `asset Mesh<Corner> tree = \"art/tree.glb\";` is a glTF, FBX or OBJ file as vertices of the struct in its `<>`, which the file fills by its fields' names (`position`, `normal`, `uv`, `uv2`, `color`, `tangent`). `Draw.Mesh(tree, transform, ...)` and `Draw.Instanced(tree, instances, ...)` draw it; `tree.vertices` and `tree.indices` are its lists, read-only, which any code reads. Fields, lists, arrays, maps, parameters and results keep its stable asset ID; geometry stays shared and resolves on access. `Mesh(vertices, indices)` makes one of the game's own lists, a copy nothing changes after, which goes everywhere an asset's does.";
    case TY_FONT: return "A font text is drawn in, this machine's: `Font.Regular` (the engine's, and a `Font`'s default), `Font.Bold` (its bold weight, a file a game carries only when it says so), an `asset Font` of a TrueType file (`asset Font title = \"fonts/Title.ttf\";`), or one `Font.Decode(bytes)` read from a file's bytes as the game runs. `Draw.Text` and `Draw.MeasureText` take one after their other arguments, and `GUITheme.font` is the GUI's. A character a font has no glyph for is drawn in `Font.Regular`. The match can't use one.";
    case TY_CLIP: return "A sound of the game's pack, this machine's to play: an `asset Clip` by its name, or a copy of one. `Audio.Play(clip[, position][, volume[, pitch]])` plays it once, from views, local handlers and the functions they call; a `Sound` field keeps one playing. The match can't use it.";
    case TY_UNITY_MESH: return "In a game made in Unity: one of Unity's own meshes, this machine's. A local field holds one, set in Unity's inspector, and `Draw.UnityMesh(mesh, material, transform)` has Unity draw it with a `UnityEngine.Material`. Tide reads nothing of it (for vertices code reads, declare an `asset Mesh<V>`). The match can't use it.";
    case TY_UNITY_MATERIAL: return "In a game made in Unity: one of Unity's own materials, this machine's. A local field holds one, set in Unity's inspector, and `Draw.UnityMesh(mesh, material, transform)` draws a `UnityEngine.Mesh` with it, by Unity. It draws no mesh of Tide's (a `frag` does). The match can't use it.";
    case TY_UNITY_CLIP: return "In a game made in Unity: one of Unity's own AudioClips, this machine's. A local field holds one, set in Unity's inspector, and `Audio.Play(clip, volume)` plays it once through Unity's audio, apart from Tide's mixer, buses and effects. The match can't use it.";
    case TY_STRING: return "Text, written in double quotes.";
    case TY_ACTION: return "Code the caller writes in braces after the call, run with `content();`.";
    case TY_DRAW_LIST: return "The frame's draw list, for a game's C to draw into with tide/draw.h: an extern "
                              "function takes one, and a view passes it `Draw.list`.";
    case TY_ARRAY: return "An array: a fixed number of values side by side in whatever holds it, with nothing in the heap. "
                          "`cells[i]`, `cells[i] = x`, `count`, `foreach`; past the end a read gives zero and a write does nothing.";
    case TY_GPU_LIST: return "A list that lives on the GPU, this machine's: `GPUList<Blade>(capacity)` makes one, empty, in local code, and a local field or a local singleton keeps it. Kernels write it (`list[i] = v`, `list.Add(v)` in invocation order, and atomics on a `GPUList<int>`); kernels, frags and verts read `list[i]`, `count`, `capacity` and `foreach`. Local code sends elements with `Set(items)`, `Clear()` and `SetCount(n)` in frame order with draws and runs, and reads it back with `await list.Read()` and `await list.ReadCount()`. Copies share the list; `contentRevision` changes when it was made again empty (a lost device, `Resize`).";
    case TY_LIST: return "A list of values, which grows and shrinks: `Count`, `items[i]`, `Add`, `RemoveAt`, `foreach`, "
                         "and `parallel` through its elements by index.";
    case TY_MAP: return "Values by key, in the order the keys were added: `scores[key]` reads (the value type's zero when "
                        "the key isn't there) and `scores[key] = value` writes, `Has`, `Get` (a `V?`), `Remove`, `Clear`, "
                        "`count`, and `foreach` through its entries, each with `key` and `value`. Keys are ints, longs, "
                        "enums, entities, players or text.";
    case TY_SET: return "Keys, each once, in the order they were added: `Add` (whether it was new), `Has`, `Remove`, "
                        "`Clear`, `count`, and `foreach` through them. `[a, b]` makes one where a set goes.";
    case TY_GRID: return "Cells at positions, kept in chunks only where something's set: `cells[x, y]`, `size`, `Clear()`, "
                         "and `foreach` or `parallel` through its cells. "
                         "Its size is given when it's made, `Grid2(1024, 1024)`; 0 or nothing is open.";
    case TY_WORLD: return "Any entity's components, by its handle, for a system, view or event handler that takes "
                          "`World world`, and for the functions and methods it passes it on to: "
                          "`world.Get<Health>(entity)` is a copy of that entity's `Health` (its zero value "
                          "when it has none), `world.Has<Health>(entity)` tells, `world.TryGet<Health>(entity, out var "
                          "health)` is both in one, and with `mut World`, "
                          "`world.Set<Health>(entity, value)` puts one back. What the code reaches this way, itself or "
                          "through a function, counts as access to every entity's component: the schedule shows it.";
    default: return NULL;
    }
}

static const char *decl_keyword(const decl *d)
{
    switch (d->kind) {
    case DECL_PREFAB: return "prefab";
    case DECL_COMPONENT: return d->is_scene ? "scene" : "component";
    case DECL_SINGLETON: return "singleton";
    case DECL_INPUT: return "input";
    case DECL_RECORD: return "record";
    case DECL_STRUCT: return "struct";
    case DECL_METHOD: return "method";
    case DECL_FUNCTION: return "function";
    case DECL_GENERIC: return "function";
    case DECL_GENERIC_STRUCT: return "struct";
    case DECL_EVENT: return d->is_command ? "command" : "event";
    case DECL_ENUM: return "enum";
    case DECL_LIST: return "list";
    case DECL_MAP: return "map";
    case DECL_GRID: return "grid";
    case DECL_ARRAY: return "array";
    case DECL_MESH: return "mesh";
    case DECL_RESULT: return "result";
    case DECL_CONST: return "const";
    case DECL_ASSET: return "asset";
    case DECL_ALIAS: return "using";
    case DECL_SETTINGS: return "settings";
    case DECL_SHADER: return d->is_compute ? "compute" : d->is_frag ? "frag" : "vert";
    case DECL_GPU_LIST: return "GPU list";
    case DECL_SYSTEM: return d->is_view ? "view" : d->is_handler ? d->is_command ? "command" : "event" : "system";
    }
    return "";
}

// What a declaration is, in words: "event handler" rather than the keyword,
// and "local component" for what's local.
static const char *decl_what(const decl *d)
{
    if (d->kind == DECL_ALIAS) return "type alias";
    if (d->is_worker) return "local worker";
    const char *what = d->kind == DECL_SYSTEM && d->is_handler ? d->is_command ? "command" : "event handler"
                     : d->extern_system                        ? "extern system" // Written in C
                                                               : decl_keyword(d);
    if (!d->is_local) return what;
    sb b = {0};
    sb_printf(&b, "local %s", what);
    return b.data;
}

// What each member of the built-in WorkerPriority says of a local worker's call (`priority:`).
static const char *priority_member_doc(const str name)
{
    if (str_eq_c(name, "Urgent"))
        return "The call starts before the normal and background ones that wait for a thread, in the order the urgent ones "
               "came, and finds room when the worker's waiting calls are at their limit.";
    if (str_eq_c(name, "Normal"))
        return "What a call that says no priority has: it starts in the order it came, after the urgent ones, and after "
               "four urgent starts while it waits.";
    if (str_eq_c(name, "Background"))
        return "The call starts once nothing more urgent waits, or after sixteen starts of other calls while it waits, so "
               "it never waits for ever. Background calls take at most half of the room for waiting calls.";
    return NULL;
}

static const char *enum_member_doc(const decl *d, const str name);

static const char *format_member_doc(const str name)
{
    static const struct { const char *name, *doc; } formats[] = {
        {"Rgba8", "Four unsigned byte channels (4 bytes per pixel). Takes Color outputs and Color clears; the default target format."},
        {"Depth", "Depth and stencil without a color image. Use this as the target's only format; a Cubemap of it holds six faces of depth alone, which a frag reads through 'cube.depth', a DepthCubemap, by a direction (a lamp's shadow that shines every way)."},
        {"Rgba16f", "Four 16-bit floats (8 bytes per pixel). Takes Color or float4 outputs and clears. A float4 preserves four independent channels, and a [Raw(float4)] read blends on every device, and reads mipmaps but in a Texture3D, which has none; Color keeps its alpha and blend behavior."},
        {"R8", "One unsigned byte channel (1 byte per pixel). Takes float outputs and clears, clamped to 0–1. Read through a [Raw(float)] Texture, TextureArray layer or Cubemap face: nearest by default, and Filter.Bilinear, Trilinear, Anisotropic, SampleLevel and SampleGrad blend it and read its mipmaps on every device."},
        {"Rg8", "Two unsigned byte channels (2 bytes per pixel). Takes float2 outputs and clears, clamped to 0–1. Read through a [Raw(float2)] Texture, TextureArray layer or Cubemap face: nearest by default, and Filter.Bilinear, Trilinear, Anisotropic, SampleLevel and SampleGrad blend it and read its mipmaps on every device."},
        {"R16f", "One 16-bit float (2 bytes per pixel). Takes float outputs and clears. Read through a [Raw(float)] Texture, TextureArray layer or Cubemap face: nearest by default, and Filter.Bilinear, Trilinear, Anisotropic, SampleLevel and SampleGrad blend it and read its mipmaps on every device."},
        {"Rg16f", "Two 16-bit floats (4 bytes per pixel). Takes float2 outputs and clears. Read through a [Raw(float2)] Texture, TextureArray layer or Cubemap face: nearest by default, and Filter.Bilinear, Trilinear, Anisotropic, SampleLevel and SampleGrad blend it and read its mipmaps on every device."},
        {"R32f", "One 32-bit float (4 bytes per pixel). Takes float outputs and clears, including values past one. Read through a [Raw(float)] Texture, Texture3D, TextureArray layer or Cubemap face, loaded exactly: the nearest pixel, or with Filter.Bilinear the four around blended in the shader, the same bits on every device (a cube's faces nearest only). No mipmaps: Trilinear, Anisotropic, SampleLevel and SampleGrad need R16f. One sample only; kernels can write it."},
        {"Rgba32f", "Four 32-bit floats (16 bytes per pixel). Takes float4 outputs and clears, with four independent channels. Read through a [Raw(float4)] Texture, Texture3D, TextureArray layer or Cubemap face, loaded exactly: the nearest pixel, or with Filter.Bilinear the four around blended in the shader, the same bits on every device (a cube's faces nearest only). No mipmaps: Trilinear, Anisotropic, SampleLevel and SampleGrad need Rgba16f. One sample only; kernels can write it."},
        {"R32i", "One signed 32-bit integer (4 bytes per pixel). Takes int outputs and clears, exactly. Read through a [Raw(int)] Texture, Texture3D, TextureArray layer or Cubemap face at its nearest pixel. One sample only; kernels can write it."},
    };
    for (size_t i = 0; i < sizeof formats / sizeof formats[0]; i++) {
        if (str_eq_c(name, formats[i].name)) return formats[i].doc;
    }
    return NULL;
}

static const char *enum_member_doc(const decl *d, const str name)
{
    if (d == A.prog->format) return format_member_doc(name);
    if (d == A.prog->worker_priority) return priority_member_doc(name);
    return NULL;
}

// Writing an instantiation of a generic: each type as it's bound (int), rather than as the generic writes it (T).
static bool format_bound;

static void format_param(const param *p, sb *out)
{
    if (p->sample_role.len) sb_printf(out, "[Raw(" STR_FMT ")] ", STR_ARG(p->sample_role));
    if (p->mode == PARAM_QUERY) {
        sb_put(out, "query (");
        for (int i = 0; i < p->query.count; i++) {
            if (i) sb_put(out, ", ");
            format_param(&p->query.items[i], out);
        }
        sb_printf(out, ") " STR_FMT, STR_ARG(p->name));
        return;
    }
    switch (p->mode) {
    case PARAM_MUT: sb_put(out, p->out_at.line > 0 ? "out " : "mut "); break; // As written, where the checker refused it too
    case PARAM_IN: sb_put(out, "in "); break;
    case PARAM_WITH: sb_put(out, "with "); break;
    case PARAM_WITHOUT: sb_put(out, "without "); break;
    case PARAM_READ: case PARAM_EVENT: case PARAM_QUERY: case PARAM_SENDER: break;
    }
    if (p->verified_at.line > 0) sb_put(out, "verified "); // As written, where the checker refused it too
    if (p->previous_at.line > 0) sb_put(out, "previous ");
    if (p->placement_local) sb_put(out, "local ");
    if (p->changed) sb_printf(out, "Changed<" STR_FMT ">", STR_ARG(p->type_name));
    else if (format_bound && p->type.kind != TY_ERROR) sb_put(out, type_name(p->type));
    else sb_printf(out, STR_FMT, STR_ARG(p->type_name));
    if (p->name.len > 0) sb_printf(out, " " STR_FMT, STR_ARG(p->name));
    if (p->default_value) sb_printf(out, " = " STR_FMT, STR_ARG(p->default_text)); // One a call can leave out
}

static void format_value_after(loc name_at, bool argument, sb *out);

// What a command is called with, as its declaration writes it: `string name, int times = 1`.
static void format_command_values(const decl *payload, sb *out)
{
    for (int i = 0; payload && i < payload->fields.count; i++) {
        const field *f = &payload->fields.items[i];
        if (f->hidden) continue;
        if (i) sb_put(out, ", ");
        sb_printf(out, STR_FMT " " STR_FMT, STR_ARG(f->type_name), STR_ARG(f->name));
        format_value_after(f->at, true, out);
    }
}

// A command as a call of it reads: `Rename(string name, int times = 1)`.
static void format_command_call(const decl *command, sb *out)
{
    sb_printf(out, STR_FMT "(", STR_ARG(command->name));
    format_command_values(command, out);
    sb_put(out, ")");
}

// How many parameters a command's code takes of the match, its second parentheses: all but its payload.
static int command_param_count(const decl *code)
{
    return code->params.count > 0 ? code->params.count - 1 : 0;
}

// The `i`th of them, in the order written. The checker keeps the sender after the payload, wherever it was
// written among them.
static const param *command_param(const decl *code, const int i)
{
    const param *sender = code->params.count > 1 && code->params.items[1].mode == PARAM_SENDER ? &code->params.items[1] : NULL;
    if (!sender) return &code->params.items[i + 1];
    int before = 0; // How many were written before the sender
    for (int k = 2; k < code->params.count; k++) before += loc_cmp(code->params.items[k].at, sender->at) < 0;
    return i < before ? &code->params.items[i + 2] : i == before ? sender : &code->params.items[i + 1];
}

// `command(string name) Rename(mut Name mine, PlayerID sender)`: what it's called with, then what its code takes
// of the match.
static void format_command(const decl *code, sb *out)
{
    if (code->is_virtual) sb_put(out, "virtual ");
    if (code->is_override) sb_put(out, "override ");
    sb_put(out, "command(");
    format_command_values(code->written_payload, out);
    sb_printf(out, ") " STR_FMT "(", STR_ARG(code->is_override && code->override_name.len ? code->override_name : code->name));
    for (int i = 0; i < command_param_count(code); i++) {
        if (i) sb_put(out, ", ");
        format_param(command_param(code, i), out);
    }
    sb_put(out, ")");
}

// `system Move(mut Body body)`, or a handler's `event(Hit hit) TakeHit(mut Health health)`.
static void format_header(const decl *d, sb *out)
{
    if (command_code(d)) {
        format_command(d, out);
        return;
    }
    if (d->preparation_owner) {
        sb_put(out, "prepare(");
        for (int i = 2; i < d->params.count; i++) {
            if (i > 2) sb_put(out, ", ");
            format_param(&d->params.items[i], out);
        }
        sb_put(out, ")");
        return;
    }
    int first = 0;
    if (d->is_virtual) sb_put(out, "virtual ");
    if (d->is_override) sb_put(out, "override ");
    if (d->is_local) sb_put(out, "local ");
    if (d->is_async) sb_put(out, "async ");
    if (d->is_handler && d->params.count > 0) {
        sb_put(out, "event(");
        format_param(&d->params.items[0], out);
        sb_printf(out, ") " STR_FMT "(", STR_ARG(d->name));
        first = 1;
    } else {
        sb_printf(out, "%s%s " STR_FMT "(", d->extern_system ? "extern " : "", decl_keyword(d), STR_ARG(d->name));
    }
    for (int i = first; i < d->params.count; i++) {
        if (i > first) sb_put(out, ", ");
        format_param(&d->params.items[i], out);
    }
    sb_put(out, ")");
}

// Which of an extern system's parameters `p` is, as its C function counts
// them: its components from 0 (tide/rows.h), and its singletons from 0, each
// an argument after the rows. -1 for a filter.
static int extern_param_number(const decl *sys, const param *p)
{
    int number = 0;
    for (int i = 0; i < sys->params.count; i++) {
        const param *q = &sys->params.items[i];
        if (q->mode != PARAM_READ && q->mode != PARAM_MUT) continue;
        if (q == p) return number;
        if (q->type.kind == p->type.kind) number++;
    }
    return -1;
}

static const char *builtin_event_doc(const program *prog, const decl *d)
{
    if (d == prog->spawned) return "Sent to each entity as it's spawned: its handlers set new entities up.";
    if (d == prog->destroyed) return "Sent to each entity as it's destroyed, while its components can still be read.";
    if (d == prog->shown) {
        return "A local availability notification: the match entity and the components this handler needs became available "
               "to this machine. Use it to initialize presentation on joins, reveals and genuine spawns. Existing unrelated "
               "components aren't shown again when another component appears.";
    }
    if (d == prog->hidden) {
        return "A local availability notification: the match entity or components this handler needs became unavailable "
               "to this machine. It reads only the last permitted state, before local fields are Forgotten. Concealment "
               "is distinct from genuine Destroyed; a hidden entity's later destruction is not disclosed.";
    }
    if (d == prog->player_joined) return "Sent to the world when a player joins.";
    if (d == prog->player_left) return "Sent to the world when a player leaves.";
    if (d == prog->forgotten) {
        return "Sent as an entity's local fields go: the entity is in neither the world views draw nor the last one the "
               "server confirmed, or lost the component, or the match is over. A local handler takes the component (or "
               "singleton) whose local fields are going, and reads them one last time, to let go of what they hold.";
    }
    return NULL;
}

// `mut void Damage(float amount)`: a method's or function's signature.
// A generic's type parameters as its declaration writes them: <T, U>.
static void format_type_params(const decl *g, sb *out)
{
    if (g->type_params.count == 0) return;
    sb_put(out, "<");
    for (int k = 0; k < g->type_params.count; k++) sb_printf(out, "%s" STR_FMT, k ? ", " : "", STR_ARG(g->type_params.items[k]));
    sb_put(out, ">");
}

// ...and what its `where` says of them: where T : comparable, hashable where U : equatable.
static void format_where(const decl *g, sb *out)
{
    for (int i = 0; i < g->type_rules.count; i++) {
        const type_rule *r = &g->type_rules.items[i];
        const bool same = i > 0 && str_eq(g->type_rules.items[i - 1].param, r->param);
        if (same) sb_printf(out, ", " STR_FMT, STR_ARG(r->rule));
        else sb_printf(out, " where " STR_FMT " : " STR_FMT, STR_ARG(r->param), STR_ARG(r->rule));
    }
}

static void format_routine(const decl *m, sb *out)
{
    if (m->accessor) {
        const property *p = m->accessor;
        sb_printf(out, STR_FMT " " STR_FMT " { %s%s}", STR_ARG(p->type_ref->text), STR_ARG(p->name),
                  p->get ? "get; " : "", p->set ? "set; " : "");
        return;
    }
    // An instantiation of a generic, or a method of one, with its types bound: int Max<int>(int a, int b)
    const bool bound = m->generic_of || (m->owner && m->owner->generic_of);
    const bool was_bound = format_bound;
    format_bound = bound;
    sb_printf(out, "%s%s%s%s%s", m->is_virtual ? "virtual " : m->is_override ? "override " : "",
              m->is_extern ? "extern " : "", m->is_worker ? "local worker " : m->is_async ? "async " : "", m->is_cached ? "cached " : "",
              m->is_mut_method ? "mut " : "");
    if (bound && m->return_type.kind != TY_ERROR) sb_put(out, m->return_type.kind == TY_VOID ? "void" : type_name(m->return_type));
    else sb_printf(out, STR_FMT, STR_ARG(m->return_type_name));
    if (m->generic_of && m->generic_name) sb_printf(out, " %s(", m->generic_name);
    else {
        sb_printf(out, " " STR_FMT, STR_ARG(m->name));
        format_type_params(m, out);
        sb_put(out, "(");
    }
    for (int i = 0; i < m->params.count; i++) {
        if (i) sb_put(out, ", ");
        format_param(&m->params.items[i], out);
    }
    sb_put(out, ")");
    if (m->fails_name.len > 0) sb_printf(out, " fails " STR_FMT, STR_ARG(m->fails_name));
    format_where(m, out);
    format_bound = was_bound;
}

// The source text of a value after a name, from the tokens between '=' and
// ';': a field's default, or a constant's value. With `argument`, the default
// of a value in parentheses, `command(int times = 1)`, which ends at its ','
// or at the ')' that closes them.
static void format_value_after(const loc name_at, const bool argument, sb *out)
{
    const int name = token_at(name_at);
    if (name < 0) return;
    const token *toks = A.files[name_at.file].toks;
    if (toks[name + 1].kind != T_ASSIGN) return;
    const int first = name + 2;
    int last = first;
    // To the ';', or the '}' that closes the type the field is in: not one of a
    // value's own, like Stats { armor = 2 }.
    for (int depth = 0; toks[last].kind != T_EOF; last++) {
        const tok_kind k = toks[last].kind;
        if (depth == 0 && (k == T_SEMI || k == T_RBRACE)) break;
        if (argument && depth == 0 && (k == T_COMMA || k == T_RPAREN || k == T_RBRACKET)) break;
        if (k == T_LBRACE || (argument && (k == T_LPAREN || k == T_LBRACKET))) depth++;
        else if (k == T_RBRACE || (argument && (k == T_RPAREN || k == T_RBRACKET))) depth--;
    }
    if (last == first) return;
    const char *start = toks[first].text.ptr - (toks[first].kind == T_STRING ? 1 : 0);
    const token *end_tok = &toks[last - 1];
    const char *end = end_tok->text.ptr + token_len(end_tok) - (end_tok->kind == T_STRING ? 1 : 0);
    sb_put(out, " = ");
    sb_putn(out, start, (size_t)(end - start));
}

static void format_default(const field *f, sb *out)
{
    format_value_after(f->at, false, out);
}

// How many lines of a prefab its hover shows: a big one's first ones, then its closing brace
#define PREFAB_HOVER_LINES 24

// A prefab as its file writes it, from its `prefab` line to its closing brace: its entities and components are
// what it is, where a struct's fields are a struct's
static void format_prefab(const decl *d, sb *out)
{
    const source *src = d->unit ? d->unit->src : NULL;
    if (!src || !src->text || d->end.line < d->at.line) {
        sb_printf(out, "prefab " STR_FMT, STR_ARG(d->name));
        return;
    }
    const char *at = src->text, *end = src->text + src->len;
    for (int line = 1; at < end && line < d->at.line; at++) line += *at == '\n';
    size_t indent = 0;
    while (at + indent < end && (at[indent] == ' ' || at[indent] == '\t')) indent++;
    const int lines = d->end.line - d->at.line + 1;
    for (int line = 0; at < end && line < lines; line++) {
        const char *eol = memchr(at, '\n', (size_t)(end - at));
        if (!eol) eol = end;
        const bool shown = lines <= PREFAB_HOVER_LINES || line < PREFAB_HOVER_LINES - 2 || line == lines - 1;
        if (shown) {
            const char *text = at;
            for (size_t k = 0; k < indent && text < eol && (*text == ' ' || *text == '\t'); k++) text++;
            size_t n = (size_t)(eol - text);
            if (n > 0 && text[n - 1] == '\r') n--;
            if (line > 0) sb_put(out, "\n");
            sb_putn(out, text, n);
        } else if (line == PREFAB_HOVER_LINES - 2) {
            sb_printf(out, "\n    // ...%d more lines", lines - PREFAB_HOVER_LINES + 1);
        }
        at = eol < end ? eol + 1 : end;
    }
}

// A prefab tide made of a Unity prefab or scene (Library/Tide/prefabs/<asset>.tprefab): the asset's path, or NULL
static const char *unity_prefab_asset(const decl *d)
{
    const char *path = d->unit && d->unit->src ? d->unit->src->path : NULL;
    if (!path) return NULL;
    const char *found = NULL;
    for (const char *p = path; *p; p++) {
        if (strncmp(p, "Tide/prefabs/", 13) == 0 || strncmp(p, "Tide\\prefabs\\", 13) == 0) found = p + 13;
    }
    if (!found) return NULL;
    const size_t n = strlen(found);
    if (n <= 8 || strcmp(found + n - 8, ".tprefab") != 0) return NULL;
    char *asset = str_to_cstr((str){found, (int)n - 8});
    for (char *p = asset; *p; p++) {
        if (*p == '\\') *p = '/';
    }
    return asset;
}

static void format_data_decl(const decl *d, sb *out)
{
    if (d->kind == DECL_ALIAS) {
        sb_printf(out, "using " STR_FMT " = %s;", STR_ARG(d->name),
                  d->alias_ref ? str_to_cstr(d->alias_ref->text) : type_name(d->alias_type));
        return;
    }
    if (d->kind == DECL_PREFAB) {
        format_prefab(d, out);
        return;
    }
    sb_printf(out, "%s%s " STR_FMT, d->is_local ? "local " : "", decl_keyword(d), STR_ARG(d->name));
    if (d->kind == DECL_GENERIC_STRUCT) { // struct Pair<T> where T : comparable
        format_type_params(d, out);
        format_where(d, out);
    }
    if (d->kind == DECL_ENUM && d->backing.len > 0) sb_printf(out, " : " STR_FMT, STR_ARG(d->backing));
    sb_put(out, "\n{\n");
    for (int i = 0; i < d->members.count; i++) {
        sb_printf(out, "    " STR_FMT " = %lld,\n", STR_ARG(d->members.items[i].name), (long long)d->members.items[i].number);
    }
    for (int i = 0; i < d->fields.count + local_field_count(d); i++) {
        const field *f = field_of(d, i);
        if (f->hidden) continue;
        // An instantiation's fields have their types bound: Pair<int>'s first is an int
        const char *type = f->type_name.len > 0 && !(d->generic_of && f->type.kind != TY_ERROR) ? NULL : type_name(f->type);
        sb_printf(out, "    %s", f->is_local ? "local " : "");
        if (type) sb_printf(out, "%s " STR_FMT, type, STR_ARG(f->name));
        else sb_printf(out, STR_FMT " " STR_FMT, STR_ARG(f->type_name), STR_ARG(f->name));
        if (!d->builtin) format_default(f, out);
        sb_put(out, ";\n");
    }
    for (int i = 0; i < d->methods.count; i++) {
        if (d->methods.items[i]->accessor && d->methods.items[i]->is_mut_method && d->methods.items[i]->accessor->get) continue;
        if (d->methods.items[i]->generic_of) continue; // An instantiation of a generic method: the generic is below
        sb_put(out, i == 0 && d->fields.count > 0 ? "\n    " : "    ");
        format_routine(d->methods.items[i], out);
        sb_put(out, ";\n");
    }
    for (int i = 0; i < d->generic_methods.count; i++) {
        sb_put(out, i == 0 && d->methods.count == 0 && d->fields.count > 0 ? "\n    " : "    ");
        format_routine(d->generic_methods.items[i], out);
        sb_put(out, ";\n");
    }
    if (d == A.prog->pixel) { // Its methods (pixel_calls)
        sb_put(out, "\n    void Discard();\n    void WriteDepth(float value);\n    void Cutout(float alpha);\n    void Coverage(float share);\n"
                    "    T Ddx<T>(T v);\n    T Ddy<T>(T v);\n    T Fwidth<T>(T v);\n");
    }
    if (d == A.prog->instance) sb_put(out, "\n    float3 Normal(float3 normal);\n"); // ...and an Instance's (instance_calls)
    sb_put(out, "}");
}

static void code_block(sb *out, const char *code)
{
    sb_printf(out, "```tide\n%s\n```", code);
}

static void describe_order(const decl *d, sb *out);

// What a Button's fields mean. Engines disagree on these names (raylib's
// "down" is Unity's "pressed"), so hovers and completions spell it out.
static const char *button_field_doc(const decl *d, const str name)
{
    if (!d || d->kind != DECL_RECORD || !str_eq_c(d->name, "Button")) return NULL;
    if (str_eq_c(name, "pressed")) {
        return "True while the button is held: down at any point since the last tick, so a quick tap is never missed.";
    }
    if (str_eq_c(name, "down")) return "True on the tick the button went down.";
    if (str_eq_c(name, "up")) return "True on the tick the button went up.";
    return NULL;
}

#define KEYBOARD_TEXT_DOC \
    "What was typed since the last frame, as text. Unlike keys, it follows the keyboard's layout, and what's " \
    "pasted comes through it too. Views read it, and the functions they call: it's never in the input. It's " \
    "empty while the GUI or another view has the keyboard."

static bool keyboard_text(const type object, const str name)
{
    return object.kind == TY_RECORD && object.decl && str_eq_c(object.decl->name, "Keyboard") && str_eq_c(name, "text");
}

// A built-in call the checker takes by name, for hovers, completion, signature
// help and inlay hints: its form and what it does.
typedef struct method_form {
    const char *name;
    const char *form; // In a list's and a grid's methods, T is the element or the cell
    const char *doc;
} method_form;

// "Start, Open and Close": the names of the calls in `forms`.
static void put_names(sb *out, const method_form *forms, const size_t count)
{
    for (size_t i = 0; i < count; i++) {
        sb_printf(out, "%s%s", i == 0 ? "" : i + 1 == count ? " and " : ", ", forms[i].name);
    }
}

static const method_form scene_calls[] = {
    {"Load", "Scene.Load(scene, components...)",
     "Loads a scene and returns its entity. Optional root components are present before its `Spawned` handlers run at the end of the tick. A root `Visibility` group restricts the entire scene."},
    {"Switch", "Scene.Switch(scene, components...)",
     "Unloads every scene loaded in this world, then loads this one and returns its entity, at the end of the tick. Entities in no scene stay."},
    {"Unload", "Scene.Unload(scene)", "Unloads a scene at the end of the tick, destroying every entity in it."},
    {"IsPrepared", "Scene.IsPrepared(scene[, PlayerID player]) -> bool",
     "Whether this machine has prepared the scene, or the server has acknowledged a player's readiness. Games choose their own waiting and timeout policy."},
};

#define AUDIENCE_DOC "A set of players permitted to receive state. All and None are values; Only(player) and From(players) select players."
#define VISIBILITY_DOC "An entity's visibility policy. Its group supplies a shared audience; a scene root's group restricts all entities in that scene. Set<T> restricts a whole component and Reset<T> restores inheritance. Enclosing scene and entity audiences remain limits."
#define VISIBILITY_GROUP_DOC "A shared visibility audience handle. Visibility.Set(group, audience) updates every member; groups don't own entities or their lifetime."

static const method_form audience_static_calls[] = {
    {"Only", "Audience.Only(PlayerID player) -> Audience", "An audience containing this player."},
    {"From", "Audience.From(List<PlayerID> players) -> Audience", "An audience containing the listed players; duplicate players count once."},
};
static const method_form visibility_static_calls[] = {
    {"CreateGroup", "Visibility.CreateGroup(Audience audience) -> VisibilityGroup", "Creates a match-owned shared audience. Group changes are made by match code."},
    {"Set", "Visibility.Set(VisibilityGroup group, Audience audience)", "Changes the shared group's audience for every member, retaining individual component restrictions."},
    {"DestroyGroup", "Visibility.DestroyGroup(VisibilityGroup group)", "Releases the shared group. Stale group handles remain restricted rather than becoming public."},
};
// The server's store, from match code (storage_check.inc), and Flush from local async code
static const method_form storage_calls[] = {
    {"Save", "Storage.Save(string key, List<byte> bytes)",
     "Asks the machine that runs the match to keep the bytes under the key, replacing what it kept there. Nothing of the "
     "match changes; the file is written at the tick's end."},
    {"Load", "Storage.Load(string key)",
     "Asks for what the machine that runs the match keeps under the key. Its answer is a `Loaded` event in a later tick: "
     "its bytes, whether they were found, and whether reading them failed."},
    {"Load", "Storage.Load(string key, Entity entity)",
     "Asks for what is kept under the key, answered by a `Loaded` event to the entity in a later tick."},
    {"Delete", "Storage.Delete(string key)", "Asks the machine that runs the match to forget what it keeps under the key."},
    {"List", "Storage.List(string prefix)",
     "Asks for the keys the machine that runs the match keeps that start with the prefix. Its answer is a `Listed` event "
     "in a later tick: the keys, sorted by their bytes, 1,024 at the most, whether there are `more` past the last, and "
     "whether listing them `failed`."},
    {"List", "Storage.List(string prefix, string after)",
     "Asks for the keys that start with the prefix and come after `after`: the last key of the answer before, to go on "
     "from it. Answered by a `Listed` event in a later tick."},
    {"List", "Storage.List(string prefix, Entity entity)",
     "Asks for the keys that start with the prefix, answered by a `Listed` event to the entity in a later tick."},
    {"List", "Storage.List(string prefix, string after, Entity entity)",
     "Asks for the keys that start with the prefix and come after `after`, answered by a `Listed` event to the entity "
     "in a later tick."},
};
// ...and what a match task awaits of it, the answer its value: the task goes on in the tick the answer is given to,
// on every machine
static const method_form storage_awaited_calls[] = {
    {"Load", "await Storage.Load(string key) -> List<byte> fails IOError",
     "Waits, in a match task, for what the machine that runs the match keeps under the key: its bytes, or "
     "`IOError.NotFound` where nothing is kept there and `IOError.Failed` where what's kept couldn't be read. The task "
     "goes on in the tick the answer is given to, on every machine. A key that's empty or past 256 bytes fails at once "
     "with `IOError.InvalidPath`."},
    {"List", "await Storage.List(string prefix) -> StorageKeys fails IOError",
     "Waits, in a match task, for the keys that start with the prefix: a `StorageKeys`, whose `keys` are sorted by their "
     "bytes, 1,024 at the most, and whose `more` says whether there are keys past the last. Fails with `IOError.Failed` "
     "where the store couldn't be listed, and at once with `IOError.InvalidPath` for a prefix past 256 bytes."},
    {"List", "await Storage.List(string prefix, string after) -> StorageKeys fails IOError",
     "Waits, in a match task, for the keys that start with the prefix and come after `after`: the last key of the page "
     "before, to go on from it. Either past 256 bytes fails at once with `IOError.InvalidPath`."},
};
static const method_form audience_calls[] = {
    {"Add", "Add(PlayerID player)", "Adds a player to this writable audience value."},
    {"Remove", "Remove(PlayerID player)", "Removes a player from this writable audience value."},
    {"Contains", "Contains(PlayerID player) -> bool", "Whether this audience includes the player."},
};
static const method_form visibility_calls[] = {
    {"Set", "Set<T>(Audience audience)", "Restricts whole component T's audience further than the entity and scene permit; fields aren't independent visibility scopes."},
    {"Set", "Set<T>(VisibilityGroup group)", "Restricts component T to the live audience of a shared group, within the entity and scene limits."},
    {"Reset", "Reset<T>()", "Removes the component override so its audience follows the entity again."},
};

// Session's calls, from views and local handlers, and the functions they call.
static const method_form session_calls[] = {
    {"Start", "Session.Start(scene = Main)",
     "Starts a match on this machine, in `scene`, or in `Main` with nothing named: it runs the server, and no one else "
     "joins until it's opened. It leaves the match it's in first."},
    {"Open", "Session.Open(int port = 7777)",
     "Lets others join the match this machine runs: in a room, whose code is `Session.room`, and on `port` too (7777 "
     "unless it says), except on the web."},
    {"Close", "Session.Close()", "No one else joins the match this machine runs from now on; the players in it stay."},
    {"Kick", "Session.Kick(PlayerID player, string message = \"\")",
     "Sends a player on another machine out of the match this machine runs. They get `Disconnected` with `Kicked` and "
     "`message`, and `PlayerLeft` follows. They can join again while the match is open."},
    {"KickAll", "Session.KickAll(string message = \"\")",
     "Sends every player on another machine out of the match this machine runs, with `message`, as `Kick` does."},
    {"Ban", "Session.Ban(PlayerID player, string message = \"\")",
     "Kicks a player of the match this machine runs and keeps them out for the rest of it: they get `Disconnected` "
     "with `Banned` and `message`, now and each time they try to join again. Their PlayerID stays theirs. A ban holds "
     "the player's cookie (and, on a server with accounts, the account): a machine that comes with neither is someone "
     "new."},
    {"Unban", "Session.Unban(PlayerID player)",
     "Lifts `Session.Ban`: the player can join the match again, as the same player, while it's open."},
    {"Join", "Session.Join(string code)",
     "Joins the match in the room with `code`, like \"K7QF2M\": its host's `Session.room`. On a network of the game's "
     "own (tide/network.h), `code` is the text that network takes. It leaves the match it's in first."},
    {"Connect", "Session.Connect(string address, int port = 7777)",
     "Joins the match at `address`, like \"192.168.1.5\" or \"localhost\", on `port` (7777 unless it says). It leaves the "
     "match it's in first."},
    {"Leave", "Session.Leave()",
     "Leaves the match: `Disconnected` follows, and views stop seeing it. With host migration, a match this machine "
     "runs goes on, with another machine as its server."},
    {"End", "Session.End()",
     "Ends the match this machine runs, for everyone: every player goes offline with `Ended`, and no other machine "
     "takes it over. On a client, it does nothing."},
    {"Watch", "Session.Watch(float3 center, float3 size)",
     "Sees an area of a sharded world wherever this machine's player is, like a camera zoomed out over it: this machine "
     "follows the shards owning it, and views draw what they own. Call it as the area moves; it holds until "
     "`Session.Unwatch`. A float2 center and size in a 2D game. A world that isn't sharded has all of itself anyway."},
    {"Unwatch", "Session.Unwatch()", "Stops watching the area `Session.Watch` asked for: this machine sees what's near its player."},
};

#define GRID_SIZE_DOC                                                                                                  \
    "A grid of that size, in cells, whose cell type comes from where it goes: 0 or nothing leaves an axis open."
#define GRID_SIZE_FIELD_DOC "The grid's size, 0 on the axes where it's open."
#define TEXTURE_SIZE_DOC "Base-level width and height in physical pixels, as int2. Reads metadata without copying or uploading pixels. Missing images give (0, 0); render targets use the current frame's display scale and device limit."
#define TEXTURE_ARRAY_SIZE_DOC "A layer's width and height in physical pixels, as int2: every layer's is the same. Zeros for no array."
#define TEXTURE_ARRAY_COUNT_DOC "How many layers it has, as int. Zero for no array."
#define TEXTURE_ARRAY_DEPTH_DOC                                                                                        \
    "Each layer's depth, as a DepthTextureArray, for a frag to read: kept in a field of a component or singleton "    \
    "the frag takes, and read there with `Sample(uv, layer)` or `Compare(uv, layer, value)`. An asset's array has none."
#define CUBEMAP_DEPTH_DOC                                                                                              \
    "A cube of depth alone's six faces of depth (`Cubemap(size, Format.Depth)`), as a DepthCubemap, for a frag to "  \
    "read by a direction: kept in a field of a component or singleton the frag takes, and read there with "         \
    "`Sample(direction)` or `Compare(direction, value)`. A cube of colors keeps no depth to read."
#define TEXTURE_ARRAY_LAYERS_DOC                                                                                       \
    "The layers of an array made with `TextureArray(width, height, layers)`, each a target to draw into: "            \
    "`layers[0]` is the first, as a RenderTarget, with its own camera, clip and settings. Only indexed."
// The built-in struct Random (its methods' docs are in builtins.c).
#define RANDOM_DOC                                                                                                     \
    "A random number generator's state, 8 bytes that live where the game puts them: a field of a component (a "       \
    "sequence for each entity), of a singleton (one for the match) or of local state, or a local. Each `Next` call "  \
    "steps it, so the code needs it `mut`, and its numbers are the same on every machine. One the game leaves "        \
    "unseeded in a component or a singleton is seeded by the engine, from the match's seed and its entity; "          \
    "`Random(seed)` is one for a seed of the game's."
#define RANDOM_SEEDED_DOC                                                                                              \
    "A generator for a seed: the same seed, the same numbers. Seeds next to each other (1, 2, 3) give sequences that " \
    "have nothing to do with each other."
#define RANDOM_SEED_DOC     "The match's seed, from 0 to 2147483647: the machine that starts the match picks it, so no two matches go the "     "same, and every player has it with the world. `Random`'s rolls in the match come from it, and the engine "     "seeds the match's `Random` fields from it. 0 where no host picks one, as in tests."

#define COMPUTE_DOC "A kernel: code the GPU runs over a size, tied to no draw, run with `GPU.Run(Name, over[, values])` " \
    "in drawing code, in order with the draws around it. It takes components and singletons, as a frag does, and one " \
    "struct of values; `this.index`, `this.at`, `this.local`, `this.group` and `this.count` say which invocation it is. " \
    "`[Group(x[, y[, z]])]` before it sets its group's size, 64 when it says none."
#define GPU_RUN_DOC "Runs a kernel over `over`: a count (an int), a size (an int2 or int3), a List<T> (its count) or " \
    "a GPUList<T> (its count on the GPU, so kernels chain without reading back), with the struct of values it takes " \
    "after. Draws recorded after it see what it wrote; ones before it don't."
#define GPU_BARRIER_DOC "Waits until every invocation of the kernel's group reaches it, with what they wrote to shared " \
    "memory and GPU lists seen. Every invocation reaches it: it goes in no branch, and in loops only of a constant count."
#define LIST_COUNT_DOC "How many elements the list has."
#define ARRAY_COUNT_DOC "How many elements the array holds: its length, a constant."
#define MAP_COUNT_DOC "How many keys it has."
#define DEVICE_ARRAY_COUNT_DOC "How many fingers the touchscreen follows at once: every slot, touching or not."
#define TEXT_LENGTH_DOC "How many characters the text has."

#define APPLICATION_QUIT_FORM "Application.Quit()"
#define APPLICATION_QUIT_DOC                                                                                       \
    "Ends the program after this frame, as closing its window does: it leaves its match, and its exit code is 0. "  \
    "On the web the page stops running the game; inside another program (Unity) that program decides. Views, "     \
    "local handlers and the functions they call; the match can't quit."
#define CLIPBOARD_COPY_FORM "Clipboard.Copy(string text)"
#define CLIPBOARD_COPY_DOC                                                                                             \
    "Puts `text` on this machine's clipboard, after the frame: up to 255 bytes for now. A browser takes it only "     \
    "shortly after a click or a key, as when a button is pressed. Pasting needs no call: Ctrl+V types what's on the " \
    "clipboard into the text field that has the focus."

// The build's symbols read by code, as constants (the language's, in no table of the engine's).
#define DEFINED_DOC                                                                                                    \
    "Whether the symbol is defined here, as `#if NAME` reads it: the file's own `#define`, the build's `--define`, "  \
    "`DEBUG`, a package's `PACKAGE_<NAME>` or a version of tide. A constant bool."
#define DEFINE_DOC                                                                                                     \
    "The value the build's `--define NAME=value` gives the symbol, or `default`, a constant, when it gives none. It "  \
    "reads as the default's type, or as the type of where it goes when the default converts to that: a bool, byte, " \
    "int, long, float, double, string or an enum's member. Editors know no command line, so here it's the default."

// Json's calls and string's own: in no table of the engine's, as they take and give types of the game's.
#define JSON_READ_DOC                                                                                                  \
    "Reads JSON as a `T`: a struct, a `List<T>`, a `Set<T>` or a `Map<K, T>` of what JSON holds (bool, the "           \
    "integers, float, double, char, string, enums by their member's name, vectors, quaternions and colors as arrays "  \
    "of their numbers, structs, lists, sets and arrays as arrays, and maps by text, a byte, an int, a long or an "     \
    "enum). A field's key "                                                                                            \
    "is its name, or what `[Json(\"key\")]` before it says. A key the JSON leaves out keeps its field's default, and " \
    "so does a `null`; a key no field has is skipped. Nothing, unwrapped with `??` or `is`, when the text isn't JSON, " \
    "a value isn't its field's kind, a vector has the wrong number of numbers, or a number doesn't fit its field. The " \
    "same on every machine, so the match can read what a command brought."
#define JSON_WRITE_DOC                                                                                                 \
    "The value as JSON, with no spaces: a struct, a `List<T>`, a `Set<T>` or a `Map<K, T>` of what JSON holds. A "    \
    "float is written with the fewest digits that read back as the same float, and `null` where it's NaN or "         \
    "infinite. `Json.Read<T>` of the text gives the value back."
static const method_form json_calls[] = {
    {"Read", "Json.Read<T>(string json) -> T?", JSON_READ_DOC},
    {"Read", "Json.Read<T>(List<byte> json) -> T?", JSON_READ_DOC},
    {"Write", "Json.Write(T value) -> string", JSON_WRITE_DOC},
};
#define FROM_BYTES_FORM "string.FromBytes(List<byte> bytes) -> string?"
#define FROM_BYTES_DOC                                                                                                 \
    "The text those bytes are, as UTF-8, or nothing when they aren't: unwrapped with `??` or `is`. What "             \
    "`text.ToBytes()` gives reads back as the text."

// What async code waits for, after `await`.
static const method_form wait_calls[] = {
    {"Ticks", "await Wait.Ticks(int ticks)",
     "Waits for the match's ticks: the task goes on `ticks` ticks later, in the task pass at the end of the tick. "
     "Match code only."},
    {"Frames", "await Wait.Frames(int frames)",
     "Waits for this machine's frames: the task goes on `frames` frames later, at the end of the frame. Local code only."},
    {"Seconds", "await Wait.Seconds(float seconds)",
     "Waits for `seconds`: in the match, the nearest whole number of ticks, the same on every machine; in local code, "
     "this machine's time, frame by frame."},
};

static const method_form task_calls[] = {
    {"Cancel", "Cancel() -> void",
     "Requests cooperative cancellation of this operation and ends its waiters. Cancelling one awaiting task preserves other consumers. Completed and stale handles are harmless."},
};

// A list's methods, as the checker takes them.
static const method_form list_calls[] = {
    {"Add", "Add(T item)", "Adds an element at the end."},
    {"Insert", "Insert(int index, T item)", "Adds an element at `index`, moving the ones after it along."},
    {"RemoveAt", "RemoveAt(int index)", "Removes the element at `index`, moving the ones after it back."},
    {"Remove", "Remove(T item) -> bool", "Removes the first element equal to `item`, if there is one, and says whether it did."},
    {"Clear", "Clear()", "Removes every element."},
    {"Resize", "Resize(int count)", "Makes the list `count` elements long, in one go: new ones are the element type's zero, and with fewer, the rest go. A count under 0 is 0."},
    {"Contains", "Contains(T item) -> bool", "Whether an element is equal to `item`."},
    {"IndexOf", "IndexOf(T item) -> int", "Where the first element equal to `item` is, or -1."},
    {"Sort", "Sort(a, b) { ... }", "Sorts the elements, stable: the block says whether `a` goes before `b`, as `return a.x < b.x;`. It changes nothing else."},
};

// A map's and a set's methods, as the checker takes them: reading and writing values is indexing.
static const method_form map_calls[] = {
    {"Has", "Has(K key) -> bool", "Whether the key is in the map."},
    {"Get", "Get(K key) -> V?", "The key's value, or nothing when it isn't there."},
    {"TryGet", "TryGet(K key, out V value) -> bool",
     "Whether the key is in the map, and through `out`, its value, or the value type's default when it isn't there: "
     "`if (scores.TryGet(key, out var score)) { ... }`."},
    {"Remove", "Remove(K key) -> bool", "Removes the key and its value, if it's there, and says whether it was."},
    {"Clear", "Clear()", "Removes every key."},
};

static const method_form set_calls[] = {
    {"Add", "Add(K key) -> bool", "Adds the key, and says whether it was new."},
    {"Has", "Has(K key) -> bool", "Whether the key is in the set."},
    {"Remove", "Remove(K key) -> bool", "Removes the key, if it's there, and says whether it was."},
    {"Clear", "Clear()", "Removes every key."},
};

static const method_form grid_calls[] = {
    {"Clear", "Clear()", "Sets every cell back to zero, keeping the size."},
    {"ToBytes", "ToBytes() -> List<byte>",
     "The grid as bytes, its size and its cells, which `FromBytes` reads back: for the server's store (`Storage.Save`), a "
     "command or a file. Only the chunks with something in them are written, and runs of one cell short, so a chunk of air "
     "is nothing and a chunk of one block a few bytes. The same cells are the same bytes on every machine, so match code "
     "can make them."},
    {"FromBytes", "FromBytes(List<byte> bytes) -> GridN<T> fails IOError",
     "The type's own, `Grid3<Block>.FromBytes(bytes)`: the grid that bytes `ToBytes` wrote are, a grid of its own. Bytes "
     "from anywhere are safe: what isn't a grid of these cells (cut short, spoiled, saying more than a grid can be) fails "
     "with `IOError.InvalidData`, and a part of a cell that's no value of its type (a float that isn't finite, an enum "
     "that's none of its members, a bool that's neither) reads as its zero."},
    {"Sample", "Sample(float2 uv, Filter filter = the grid's, Wrap wrap = the grid's) -> Color",
     "Reads the grid as the texture it is, in a frag or vert: its color at `uv`, from (0, 0) at its first cell to "
     "(1, 1) past its last, blended between cells (`Filter.Bilinear`), the nearest cell's (`Filter.Point`), or "
     "blended between the grid's smaller images too where it's drawn smaller than it is (`Filter.Trilinear`, in a "
     "frag, of a `uv` the frag can work out as it starts; `Filter.Anisotropic` is that and several reads along "
     "what a pixel covers, for a floor or ground seen at a shallow angle). A "
     "`uv` past 0 or 1 reads the cells at the grid's edge (`Wrap.Clamp`), the grid again (`Wrap.Repeat`), or again "
     "the other way round each time (`Wrap.Mirror`). A Sample that leaves one out has what the grid's declaration "
     "says (`[Filter]`, `[Wrap]`), and blended and clamped without one. A `Grid2<float>` is a texture of one "
     "channel: its number is the color's `r`, with `g` and `b` 0 and `a` 1. The grid is a field of a component or "
     "singleton the frag or vert takes, or an asset by its name, and the filter and the wrap are written there: the "
     "GPU is told all three before any pixel runs."},
};

static const method_form texture_calls[] = {
    {"Sample", "Sample(float2 uv, Filter filter = the texture's, Wrap wrap = the texture's) -> Color",
     "Samples this texture in a frag or vert, with top-left UVs from (0, 0) to (1, 1). A `uv` past them reads the "
     "pixels at its edge (`Wrap.Clamp`), the texture again (`Wrap.Repeat`), or again the other way round each time "
     "(`Wrap.Mirror`). A Sample that leaves the filter or the wrap out reads the texture as it says itself: what "
     "its declaration says (`[Filter]`, `[Wrap]`), or what the draw that gave it says, and blended and clamped with "
     "neither. Written here, they're fixed for the draw. `Filter.Trilinear` also reads the texture's smaller "
     "images (its mipmaps) where it's drawn smaller than it is, so it doesn't shimmer: in a frag, of a `uv` made of "
     "the frag's parameters, constants and variables that are never assigned again. `Filter.Anisotropic` is "
     "Trilinear that also reads several times along the longer side of what a pixel covers, so a floor or ground "
     "seen at a shallow angle keeps its detail where Trilinear blurs it; it costs more reads there, and is "
     "Trilinear on a device without it. A vert reads the texture's own "
     "pixels, and so does a function they call, which samples a texture it takes as a parameter, the one its call "
     "names, or an asset by its name."},
    {"SampleGrad", "SampleGrad(float2 uv, float2 dx, float2 dy, Filter filter = the texture's, Wrap wrap = the texture's) -> Color",
     "Samples this texture in a frag or a helper it calls, using explicit UV changes per destination pixel: "
     "`dx` toward the right and `dy` downward. The gradients select mipmaps for `Filter.Trilinear`, including "
     "when UVs change inside a loop, and for `Filter.Anisotropic` they are what a pixel covers: it reads along "
     "the longer of the two. Point and Bilinear still read the base image. Omitted filter and wrap "
     "use the texture's settings, as Sample does. Verts and CPU code cannot call SampleGrad."},
    {"SampleLevel", "SampleLevel(float2 uv, float level, Filter filter = Filter.Trilinear, Wrap wrap = the texture's) -> Color", "Reads an explicit mip level in a frag, vert, kernel or GPU helper, between the two levels nearest it (Trilinear, which a filter left out is). Levels clamp to the available images; `Filter.Point` and `Filter.Bilinear` read level 0, and a level written 0 reads it as `Filter.Bilinear` does, with no smaller images made."},
};

static const method_form depth_calls[] = {
    {"Sample", "Sample(float2 uv) -> float",
     "Reads a render target's depth in a frag or vert: how far the nearest thing drawn at `uv` is, from 0 at the "
     "camera's near plane to 1 at its far limit, as `this.depth` in a frag is, and 1 where nothing was drawn since the target "
     "was cleared. `uv` is from (0, 0) at the top left to (1, 1). It's the nearest pixel's: a depth blended between "
     "two would be neither's. A function they call reads the depth it takes as a parameter the same way."},
    {"Compare", "Compare(float2 uv, float value) -> float",
     "Compares a render target's depth with `value` in a frag or vert: how much of what's stored around `uv` isn't "
     "nearer than `value`, from 0 to 1, which the GPU blends between pixels. For a shadow map, `value` is how far "
     "the pixel is from the lamp, a little less, so what the lamp sees isn't in its own shadow: 1 is lit, 0 in shadow. "
     "A function they call compares the depth it takes as a parameter the same way."},
};

static const method_form cube_calls[] = {
    {"Sample", "Sample(float3 direction, Filter filter = Filter.Bilinear) -> Color",
     "Reads this cube in a frag or vert, towards `direction` from its middle, of any length: a sky's color that "
     "way, or what a reflection sees. One face goes on in the next, so there's no edge and no wrap. "
     "`Filter.Trilinear` also reads its smaller images, where a pixel covers many of its own, in a frag, of a "
     "direction made of the frag's parameters, constants and variables that are never assigned again, and "
     "`Filter.Anisotropic` along what a pixel covers too. The cube "
     "is an asset by its name, or a field of a component or singleton the frag or vert takes; in a function "
     "they call, a parameter of its own, which is the cube its call names."},
    {"Resize", "Resize(float size)",
     "Another side for all six faces of a cube made with `Cubemap(size)`, in pixels, and empty images."},
    {"Dispose", "Dispose()",
     "Lets a cube made with `Cubemap(size)` go, its six faces with it. Every copy of it then names no cube."},
    {"SampleLevel", "SampleLevel(float3 direction, float level, Filter filter = Filter.Trilinear) -> Color", "Reads an explicit mip level in a frag, vert, kernel or GPU helper, between the two levels nearest it (Trilinear, which a filter left out is): a blurred reflection's roughness. Levels clamp to the available images; `Filter.Point` and `Filter.Bilinear` read level 0, and a level written 0 reads it as `Filter.Bilinear` does, with no smaller images made."},
};

static const method_form depth_cube_calls[] = {
    {"Sample", "Sample(float3 direction) -> float",
     "Reads a depth cube's depth in a frag or vert, towards `direction` from the cube's middle, of any length: how far "
     "the nearest thing drawn that way is, from 0 at the near plane to 1 at the far limit, as a DepthTexture's Sample "
     "reads one. It's the nearest pixel's, on the face the direction points at."},
    {"Compare", "Compare(float3 direction, float value) -> float",
     "Compares a depth cube's depth with `value` in a frag or vert, as a DepthTexture's Compare does: how much of what's "
     "stored around `direction` isn't nearer than `value`, from 0 to 1, blended within the face it points at. A lamp "
     "that shines every way: 1 is lit, 0 in shadow."},
};

static const method_form volume_calls[] = {
    {"Sample", "Sample(float3 uvw, Filter filter = the role's, Wrap wrap = Wrap.Clamp) -> Color", "Reads a volume in GPU code. Color volumes blend all three axes. A typed Raw volume returns its declared float, float2, float4 or int, at the nearest cell where no filter is named; `Filter.Bilinear` blends a float volume's eight cells around (through the GPU's sampler for Rgba16f and a Grid3<float>, loaded exactly and blended in the shader for R32f and Rgba32f). Int volumes read the nearest cell. Volumes have no mipmaps."},
    {"Resize", "Resize(int3 size)", "Changes the volume size in texels, discarding contents. Copies share the resource."},
    {"Dispose", "Dispose()", "Releases this volume and leaves all references empty."},
    {"Read", "Read<T>([int3 from, int3 size]) -> Grid3<T> fails IOError", "Await in local async code for an owned copy of the volume's cells, a frame or more later, as a render target's image is read: without `<T>` a `Grid3<Color>` of an Rgba8 or Rgba16f volume, `Read<float>()` for R32f, `Read<float4>()` for Rgba32f (and an Rgba16f volume's numbers), `Read<int>()` for R32i, bit for bit. A box of it: its first cell and how many along each axis, `Read(int3(0), int3(8))`, clamped to the volume. The volume's format must be fixed where it's made, as `Texture3D(int3(32), Format.R32f)`; a volume made from a Grid3 isn't read back (read the grid); device loss fails."},
};

static const method_form array_calls[] = {
    {"Sample", "Sample(float2 uv, int layer, Filter filter = the array's, Wrap wrap = the array's) -> Color",
     "Reads layer `layer` of this array in a frag or vert, at top-left UVs from (0, 0) to (1, 1), as a texture's "
     "Sample reads it. The layer is an int of any expression, so it can differ from pixel to pixel; one past the "
     "layers reads the nearest. A filter and a wrap are the whole array's for this read, never a layer's: left out, "
     "they're what its declaration says (`[Filter]`, `[Wrap]`), or blended and clamped. The array is an asset by its "
     "name, or a field of a component or singleton the frag or vert takes; in a function they call, a parameter of "
     "its own, which is the array its call names."},
    {"SampleGrad", "SampleGrad(float2 uv, float2 dx, float2 dy, int layer, Filter filter = the array's, Wrap wrap = the array's) -> Color",
     "Reads layer `layer` of this array in a frag or a function it calls, using explicit UV changes per destination "
     "pixel: `dx` toward the right and `dy` downward, as a texture's SampleGrad does. Verts and CPU code cannot call "
     "SampleGrad."},
    {"Resize", "Resize(float width, float height)",
     "Another size for every layer of an array made with `TextureArray(width, height, layers)`, in logical pixels, "
     "and empty images. It keeps its layers and its pixels per unit."},
    {"Dispose", "Dispose()",
     "Lets an array made with `TextureArray(width, height, layers)` go, its layers and depth with it. Every copy of "
     "it then names no array."},
    {"SampleLevel", "SampleLevel(float2 uv, int layer, float level, Filter filter = Filter.Trilinear, Wrap wrap = the array's) -> Color", "Reads an explicit mip level of a layer in a frag, vert, kernel or GPU helper, between the two levels nearest it (Trilinear, which a filter left out is). Levels clamp to the available images; `Filter.Point` and `Filter.Bilinear` read level 0, and a level written 0 reads it as `Filter.Bilinear` does, with no smaller images made."},
};

static const method_form depth_array_calls[] = {
    {"Sample", "Sample(float2 uv, int layer) -> float",
     "Reads layer `layer` of an array's depth in a frag or vert, as a DepthTexture's Sample reads one: how far the "
     "nearest thing drawn at `uv` is, from 0 at the near plane to 1 at the far limit. One past the layers reads the "
     "nearest."},
    {"Compare", "Compare(float2 uv, int layer, float value) -> float",
     "Compares layer `layer` of an array's depth with `value` in a frag or vert, as a DepthTexture's Compare does: "
     "how much of what's stored around `uv` isn't nearer than `value`, from 0 to 1. For shadow cascades, the layer "
     "is the cascade: `cascades.depth.Compare(uv, cascade, value)`."},
};

static const method_form target_calls[] = {
    {"Resize", "Resize(float width, float height)", "Changes the shared image's size, in logical pixels, and discards its contents, even at the same size. It keeps its pixels per unit. Not for a target made with `RenderTarget.Window`, which follows the window."},
    {"Dispose", "Dispose()", "Releases the shared image. All target and color aliases become invalid; repeated disposal is harmless."},
    {"Read", "Read<T>([int image][, int2 from, int2 size]) -> Grid2<T> fails IOError", "Await in local async code for an owned copy of one resolved color image, a frame or more later: `await target.Read()` its first, `Read(1)` its second, with a constant int. Without `<T>` it's a `Grid2<Color>` of an Rgba8 or Rgba16f image, straight Color values, including HDR. An image of numbers is read as its own type, bit for bit: `Read<float>()` for R8, R16f and R32f, `Read<float2>()` for Rg8 and Rg16f, `Read<float4>()` for Rgba32f (and an Rgba16f image's four numbers as stored), `Read<int>()` for R32i. The target's formats must be fixed where it's made. A part of it: its first pixel and how many pixels across and down, `Read(int2(x, y), int2(16, 16))`, in the image's own pixels, clamped to it (none of it there fails). A cube's face and an array's layer are read the same way: `await cube.faces[0].Read()`. Any size of image; what reads hold together is at most 512 MiB; device loss fails."},
    {"ReadDepth", "ReadDepth([int2 from, int2 size]) -> Grid2<float> fails IOError", "Await in local async code for an owned copy of the target's depth, a frame or more later: 0 at the near plane and 1 at the far one, as `this.depth` and `DepthTexture.Sample` give it, whatever the device stores. One depth a pixel for a multisampled target. Also for a target of depth alone, a cube's face and an array's layer. A part of it as `Read`'s: its first pixel and how many, int2s, clamped to the image. Any size; device loss fails."},
};

#define BLIT_FORM "Draw.Blit(Texture source[, Texture textures...], RenderTarget destination[, Blend blend], frag shader[, values])"
#define BLIT_DOC "Runs the frag over the whole destination, supplying its Texture parameter from source. A frag that takes several is given them in its order, before the destination: `Draw.Blit(source, lut, destination, Grade)`. No setting changes it: not the camera, the clip, the transform, the tint nor Draw.Blend. It replaces the destination's color, or goes over it as `blend` says (`Blend.Add`), and preserves depth. Source cannot be destination.color. A struct's value after the frag is this blit's values, which the frag reads through a parameter of its type: `Draw.Blit(source, destination, Blur, BlurStep { along = float2(1, 0) })`."

// What Draw.Mesh takes beside the built-in signatures' lists of Vertex and
// Vertex3 (builtins.c): the checker takes those itself.
#define MESH_SHADER_DOC                                                                                                \
    "`vertices` can be a list of a struct of the game's too, one with a `position`: a float2 for a 2D mesh, a float3 " \
    "for a 3D one. A vert and a frag, named last, run on the GPU for each of the mesh's vertices and pixels: "         \
    "`Draw.Mesh(vertices, indices, transform, Wave, Shade)`. A struct's value after them is the draw's values, "       \
    "which they read through a parameter of its type, the same for the whole draw: "                                   \
    "`Draw.Mesh(vertices, indices, transform, Wave, Shade, Swell { height = 2 })`. A kernel's geometry draws the same " \
    "way from GPU lists: `vertices` a `GPUList` of the struct, and `indices` a `List<int>` or a `GPUList<int>`, as "   \
    "many as the GPU has, with nothing read back."

static bool is_mesh_draw(const str owner, const str name)
{
    return builtin_draw_owner(owner) && (str_eq_c(name, "Mesh") || str_eq_c(name, "Instanced") || str_eq_c(name, "SkinnedMesh"));
}

static const method_form pixel_calls[] = {
    {"Discard", "Discard()",
     "Leaves the pixel undrawn, and ends the frag there: what's behind it stays. A statement of its own, in the frag "
     "itself."},
    {"Cutout", "Cutout(float alpha)",
     "Makes the frag a cut-out, like a leaf, grass or hair: the pixel is there where `alpha` is 0.5 or more, in place "
     "of `this.Discard()`. Its edge is as smooth as the target's samples (`RenderTarget.Window(samples: 4)`): the "
     "alpha, sharpened to a pixel by how fast it changes, is the share of the pixel's samples it covers (alpha to "
     "coverage), each with its color whole and its depth. Into a target of one sample, a shadow map's too, it's cut "
     "at 0.5. A cut-out isn't see-through: its color's own alpha isn't read. A statement of its own, in the frag."},
    {"Coverage", "Coverage(float share)",
     "Makes the frag a cut-out that covers this share of the pixel, from 0 to 1, as it's given: with samples, that "
     "share of them, which dithers a fade or a soft edge; into a target of one sample, it's there from 0.5. "
     "`this.Fwidth` sharpens it the frag's own way. A statement of its own, in the frag."},
    {"Ddx", "Ddx(float v) -> float",
     "How much `v` changes from this pixel to the next one across: a float or a float vector, of the same type. The "
     "frag works `v` out as it starts and asks there, as a GPU answers only outside branches, so `v` is made of the "
     "frag's parameters, constants and variables never assigned again."},
    {"Ddy", "Ddy(float v) -> float",
     "How much `v` changes from this pixel to the next one down, as `Ddx` across."},
    {"Fwidth", "Fwidth(float v) -> float",
     "How much `v` changes across this pixel: `Math.Abs(this.Ddx(v)) + Math.Abs(this.Ddy(v))`. A signed distance "
     "over it is a smooth edge one pixel wide at any size, turned, scaled or in 3D: "
     "`Math.Saturate(0.5 - d / this.Fwidth(d))`."},
    {"WriteDepth", "WriteDepth(float value)", "Writes forward depth from 0 near to 1 far. Values clamp, NaN becomes zero; a path without a write retains triangle depth. Call in the frag itself."},
};

static const method_form instance_calls[] = {
    {"Normal", "Normal(float3 normal) -> float3",
     "A normal of the mesh as it is in the world, of length 1: `instance.Normal(vertex.normal)`. It's right however "
     "the draw's transform scales the mesh, where `Math.Rotate(instance.transform, normal)` leans a normal over on "
     "a mesh scaled more one way than another: a ball drawn as an egg, a cylinder as a flat disc. A mirrored mesh's "
     "normals point out of it, and a mesh flattened along an axis has that axis for its normals. Nothing more is "
     "sent for it: the GPU works it out from the transform, once a vertex. A 2D mesh has no transform, so its normal "
     "comes back as it is, of length 1."},
};

// A frag's implicit pixel and a frag's or vert's Instance parameter.
static const char *shader_record_doc(const decl *d)
{
    if (d && d == A.prog->invocation) {
        return "A kernel's `this`: which invocation of its run it is. `index` is its place in the whole run, `at` "
               "where it is in the run's size, `local` where it is in its group, `group` which group it's in, and "
               "`count` the run's size. The GPU says them, so nothing is sent for it.";
    }
    if (d && d == A.prog->pixel) {
        return "A frag's `this`: where its pixel is, on the screen and in the world, and `this.Discard()`, which leaves "
               "it undrawn. Its read-only fields are `position`, `depth`, `world` and `front`. The GPU says `position`, `depth` "
               "and a 2D draw's `front`; `world`, and `front` in 3D (the side corrected for mirrored transforms), are each "
               "one of the 15 values carried from the mesh's corners, where the frag reads them.";
    }
    if (d && d == A.prog->placed) {
        return "A vert's `this`: its vertex as the engine would place it. Its one read-only field is `clip`, where the "
               "draw's transform and the camera put the vertex's `position` as the vert has it at that line, in clip "
               "space. A vert that puts its vertex somewhere else takes `out float4 clip` and writes that.";
    }
    if (d && d == A.prog->instance) {
        return "A frag's or vert's parameter: how the mesh was drawn. Its `transform` is sent to the GPU for each "
               "instance, and `Normal(normal)` gives a normal of the mesh as it is in the world.";
    }
    return NULL;
}

#define HUMANOID_RIG_DOC "Reusable humanoid bone assignments and an explicit reference pose. Auto suggests assignments; " \
    "inspect GetStatus and override a role with rig[HumanoidBone.LeftHand] = bone."
#define RETARGET_MAP_DOC "A prepared source-to-target retargeting map. Create it once for the actual animation skeleton " \
    "and both characterized rigs, then reuse it with Pose.Retarget or Bake an ordinary animation for repeated sampling."
#define HUMANOID_ASSET_DOC "A reusable .humanoid.json profile with an explicit reference model or sampled reference clip, " \
    "automatic bone discovery, manual bone assignments and reference edits. Copy the asset to edit a profile at runtime."
#define RETARGET_ATTRIBUTE_FORM "Retarget(HumanoidRig sourceRig, HumanoidRig targetRig, float rootScale = automatic, " \
    "float3 rootOffset = default, float headingDegrees = 0, float spineDistribution = 1, float twistDistribution = 1, float sampleRate = 60)"
#define RETARGET_ATTRIBUTE_DOC "Bakes an Animation or AnimationCatalog into the target rig during the build. " \
    "The first two arguments name HumanoidRig assets; optional settings are named build-time constants. " \
    "The result uses ordinary animation sampling with no per-frame retargeting. Sampling between baked keys is approximate."

static const char *retarget_type_doc(const decl *d)
{
    if (!d) return NULL;
    if (d == A.prog->humanoid_rig) return HUMANOID_RIG_DOC;
    if (d == A.prog->retarget_map) return RETARGET_MAP_DOC;
    if (d == A.prog->humanoid_bone) return "An anatomical role in a HumanoidRig, independent of the skeleton's original bone names.";
    if (d == A.prog->humanoid_status) return "Whether a role is Missing, Automatic, Uncertain or manually assigned. Check uncertain assignments before preparing a map.";
    if (d == A.prog->retarget_error) return "Why RetargetMap.Create could not prepare the rigs. Correct the assignments, reference poses or source skeleton before trying again.";
    return NULL;
}

// What the fields of the engine's own types are: Time's, Pixel's and Instance's.
static const char *builtin_field_doc(const decl *d, const str name)
{
    if (d && d == A.prog->humanoid_rig && str_eq_c(name, "referencePose"))
        return "The explicit calibration pose. Edit its bone transforms to correct calibration, then create the mapping again. An animation export's defaults may be its first frame rather than a neutral pose.";
    if (d && d == A.prog->retarget_map) {
        if (str_eq_c(name, "rootScale")) return "Multiplier for source root travel, initialized from the rigs' leg-length ratio. Changes affect subsequent retargets.";
        if (str_eq_c(name, "rootOffset")) return "Additional root position offset in the target's model space.";
        if (str_eq_c(name, "headingDegrees")) return "Additional heading correction in degrees about the target's up axis.";
        if (str_eq_c(name, "spineDistribution")) return "How much rotation is distributed across additional spine and neck nodes, from 0 to 1. A prepared map starts at 1.";
        if (str_eq_c(name, "twistDistribution")) return "How much longitudinal twist is distributed to limb helper bones, from 0 to 1. A prepared map starts at 1; elbow and knee bends are not distributed as twist.";
    }
    if (d && d == A.prog->time) {
        if (str_eq_c(name, "dt")) return "The length of a tick in seconds: the same every tick.";
        if (str_eq_c(name, "tick")) return "The tick the match is at, counting from 0.";
        if (str_eq_c(name, "t")) {
            return "The seconds since the match started: `tick * dt`. Views see it blended between ticks, so it moves "
                   "every frame. A float gets coarser as it grows: what has to be exact counts in `tick`.";
        }
        if (str_eq_c(name, "tickRate")) return "The ticks in a second: 1 / `dt` to the nearest whole number.";
    }
    if (d && d == A.prog->random && str_eq_c(name, "state")) {
        return "All there is to the generator: copy it to keep where a sequence is, and set it to go on from there. 0 "
               "is one nothing seeded yet.";
    }
    if (d && d == A.prog->pixel) {
        if (str_eq_c(name, "position")) return "Where the pixel is on the screen: its pixels, from the top left.";
        if (str_eq_c(name, "depth")) {
            return "How deep the pixel is, as the depth test has it: from 0, the nearest the camera draws, to 1, the farthest.";
        }
        if (str_eq_c(name, "front")) return "Whether this pixel is on the triangle's front, as Draw.Cull sees it, including mirrored transforms.";
        if (str_eq_c(name, "world")) return "Where the pixel is in the world.";
    }
    if (d && d == A.prog->invocation) {
        if (str_eq_c(name, "index")) return "Its place in the whole run: x + y * count.x + z * count.x * count.y.";
        if (str_eq_c(name, "at")) return "Where it is in the run's size, along each axis.";
        if (str_eq_c(name, "local")) return "Where it is in its group ([Group(x, y, z)]), along each axis.";
        if (str_eq_c(name, "group")) return "Which of the run's groups it's in, along each axis.";
        if (str_eq_c(name, "count")) return "The run's size: how many invocations along each axis, as GPU.Run was given.";
    }
    if (d && d == A.prog->placed && str_eq_c(name, "clip")) {
        return "Where the engine would put the vertex, in clip space: the camera's `WorldToClip()` times the draw's "
               "transform times the vertex's `position` as the vert has it at this line, and for a 2D mesh the 2D camera "
               "alone. `x / w` and `y / w` go from -1 to 1 across the destination, y up, and `z / w` from -1 at the near "
               "plane to 1 at the far limit.";
    }
    if (d && d == A.prog->instance && str_eq_c(name, "transform")) {
        return "The transform `Draw.Mesh` was given, which places the mesh in the world.";
    }
    if (d && d == A.prog->shape) {
        if (str_eq_c(name, "center")) return "Its middle, in the units the 2D draws are in: the world's under a camera, pixels on the screen.";
        if (str_eq_c(name, "size")) return "Its width and height. A shape with none draws nothing.";
        if (str_eq_c(name, "rotation")) {
            return "How far it's turned about its center, in radians, from +x towards +y: counterclockwise under a "
                   "camera, clockwise on the screen.";
        }
        if (str_eq_c(name, "radius")) {
            return "Its corners' radius, up to half its smaller side: that much makes a pill, or a circle of a square.";
        }
        if (str_eq_c(name, "ellipse")) return "Whether it's the ellipse that fits `size`, rather than a box.";
        if (str_eq_c(name, "color")) return "Its fill: at its top, when `color2` is another.";
        if (str_eq_c(name, "color2")) {
            return "Its fill at its bottom, for a fill that goes from `color` at its top to this one, as it is before "
                   "it's turned. `Color.none`, its default, is one color all over.";
        }
        if (str_eq_c(name, "outline")) return "How wide its outline is, inside its edge. 0 is none.";
        if (str_eq_c(name, "outlineColor")) return "Its outline's color.";
        if (str_eq_c(name, "soft")) {
            return "How far its edge fades. Above 0, outwards: its color goes on past its edge, as a glow or a shadow. "
                   "Under 0, inwards from its edge, leaving its middle clear. 0 is a sharp edge, smooth over a pixel.";
        }
    }
    if (d && d == A.prog->gui_theme) {
        if (str_eq_c(name, "text")) return "Text, and a slider's thumb.";
        if (str_eq_c(name, "panel")) return "An area's background.";
        if (str_eq_c(name, "control")) return "A button, a toggle's box, a slider's rail and a color field's frame.";
        if (str_eq_c(name, "hot")) return "A button, a toggle's box or a slider's rail with the pointer on it.";
        if (str_eq_c(name, "pressed")) return "A button while it's held down.";
        if (str_eq_c(name, "field")) return "A field to type into.";
        if (str_eq_c(name, "fieldHot")) return "A field with the pointer on it.";
        if (str_eq_c(name, "accent")) return "The outline of the widget that has the focus, a toggle's check and a slider's filled part.";
        if (str_eq_c(name, "radius")) {
            return "How round the widgets' corners are, in pixels, up to half a part's smaller side. 0, its default, is "
                   "square corners.";
        }
    }
    if (d && d == A.prog->gui_control) {
        if (str_eq_c(name, "hovered")) return "Whether the pointer is on it, with nothing of the GUI's over it.";
        if (str_eq_c(name, "pressed")) {
            return "Whether the pointer holds it: from a press on it until it lets go, wherever it goes meanwhile. A "
                   "button looks down while it's `pressed` and `hovered`; a handle follows the pointer while it's `pressed`.";
        }
        if (str_eq_c(name, "focused")) {
            return "Whether the keyboard and the gamepad are on it: Tab, the arrows, the d-pad and the left stick move "
                   "the focus between widgets.";
        }
        if (str_eq_c(name, "clicked")) {
            return "Whether it was clicked this frame: a press on it let go on it, or Enter, Space or the gamepad's "
                   "south button went down while it had the focus.";
        }
        if (str_eq_c(name, "down")) return "This frame's pointer press belongs to this control. Follow pressed while it is held.";
        if (str_eq_c(name, "up")) return "This control's pointer was released this frame, even outside its rect.";
        if (str_eq_c(name, "cancelled")) return "Its held gesture was aborted because the control became disabled, covered by a modal or taken by touch scrolling.";
        if (str_eq_c(name, "position")) return "The pointer's position in GUI pixels from the top left, including while held outside the rect.";
    }
    return NULL;
}

// A field's own, `f.since.Snap()`, in match code.
#define FIELD_SNAP_FORM "Snap()"
#define FIELD_SNAP_DOC "This field jumped, like a timer that started over: views draw it as it is this tick, not blended from " \
    "where it was. The rest of its component or singleton still blends; `entity.Snap()` is the whole entity's."

// An entity's methods, in match code for an Entity and in local code for a LocalEntity.
static const method_form entity_calls[] = {
    {"SetParent", "SetParent(Entity parent, bool worldPositionStays = true)",
     "Changes the parent at the end of the tick or frame. Null detaches. Preserves world placement by default; cycles and invalid handles are rejected."},
    {"Add", "Add(components...)", "Adds components, or replaces their values. Applied at the end of the tick."},
    {"Remove", "Remove(components...)", "Removes components. Applied at the end of the tick."},
    {"Destroy", "Destroy()", "Destroys the entity and its descendants at the end of the tick or frame."},
    {"Send", "Send(event)",
     "Sends an event to the entity: handlers that take its components run for it, at the end of the tick."},
    {"Snap", "Snap()",
     "It jumped, like a respawn or a portal: views draw it as it is this tick, not blended from where it was."},
};

// The World's methods, in code that takes `World world`: T is the component in <>.
static const method_form world_calls[] = {
    {"ParentToWorld", "ParentToWorld(Entity entity) -> float4x4", "Maps the entity's parent space into the world, including a retained visibility anchor. Identity for an ordinary root."},
    {"LocalToWorld", "LocalToWorld(Entity entity) -> float4x4", "Reads the entity's composed world transform, including its ancestors."},
    {"Parent", "Parent(Entity entity) -> Entity", "Reads the entity's parent, or the null handle for a root."},
    {"Get", "Get<T>(Entity entity) -> T",
     "A copy of the entity's component as it is right now, or the component's zero value when the entity has none. It "
     "counts as reading every entity's, so systems that write the component run before or after."},
    {"Has", "Has<T>(Entity entity) -> bool",
     "Whether the entity has the component. It counts as reading every entity's."},
    {"TryGet", "TryGet<T>(Entity entity, out T value) -> bool",
     "Whether the entity has the component, and through `out`, a copy of it, or the component's default when the "
     "entity has none: `if (world.TryGet<Health>(target, out var health)) ...`. It counts as reading every entity's."},
    {"GetPrevious", "GetPrevious<T>(Entity entity) -> T",
     "A copy of the entity's component as it was when this tick started, whatever has run since, or the component's "
     "zero value when the entity had none then. Nothing in the tick can change it, so no system waits over it and it "
     "never keeps a system on one thread. In a system or a match handler."},
    {"HasPrevious", "HasPrevious<T>(Entity entity) -> bool",
     "Whether the entity had the component when this tick started: false for one spawned this tick. No system waits over it."},
    {"TryGetPrevious", "TryGetPrevious<T>(Entity entity, out T value) -> bool",
     "Whether the entity had the component when this tick started, and through `out`, a copy of it as it was then, or "
     "the component's default: `if (world.TryGetPrevious<Body>(target, out var was)) ...`. No system waits over it."},
    {"Set", "Set<T>(Entity entity, T value)",
     "Puts the component back on the entity, right away; nothing happens when the entity has none. It needs "
     "`mut World`, counts as writing every entity's, and keeps a system on one thread."},
    {"Edit", "Edit<T>(Entity entity, name) { ... }",
     "Changes the entity's component where it is: `name` is new, declared by the call, and in the block it's the "
     "component itself, as a `mut` parameter is. What the block changes is put back on the entity as the block ends, "
     "however it's left (`return`, `break`, `continue`, `try`, `fail`). An entity that's gone, or has none, skips the block: "
     "`world.Edit<Health>(target, health) { health.value -= 5; }`. Like `Set`, it needs `mut World`, counts as "
     "writing every entity's, and keeps a system on one thread."},
};

static const method_form singleton_calls[] = {
    {"Snap", "Snap()", "It jumped, like a camera cut: views draw it as it is this tick, not blended from where it was."},
};

static const method_form animation_catalog_calls[] = {
    {"TryGetByName", "TryGetByName(string name, out Animation result) -> bool", "Looks up an animation by its exact original name. Returns false and assigns default for missing, empty or ambiguous names."},
    {"TryGetAt", "TryGetAt(int index, out Animation result) -> bool", "Reads an animation in source order, counting from 0. Returns false and assigns default for an index outside the catalog."},
};

#define BONE_INDEX_DOC "This bone's place in its skeleton, counting from 0: skeleton.bones.TryGetAt(index, out bone) gives it back. Its name is skeleton.NameOf(bone)."
#define BONE_NAME_OF_DOC "This skeleton's original source name for the bone, or empty text for a bone of another skeleton or a default Bone."

static const method_form bone_catalog_calls[] = {
    {"NameOf", "NameOf(Bone bone) -> string", BONE_NAME_OF_DOC},
    {"TryGetByName", "TryGetByName(string name, out Bone result) -> bool", "Looks up a skeleton node by its exact original name. Returns false and assigns default for missing, empty or ambiguous names."},
    {"TryGetAt", "TryGetAt(int index, out Bone result) -> bool", "Reads a skeleton node in skeleton order, counting from 0. Returns false and assigns default for an index outside the catalog."},
};

static const method_form skeleton_calls[] = {
    {"NameOf", "NameOf(Bone bone) -> string", BONE_NAME_OF_DOC},
    {"RestPose", "RestPose() -> Pose", "Makes an owned pose with this skeleton's authored rest transforms."},
    {"TryGetByName", "TryGetByName(string name, out Bone result) -> bool", "Looks up a skeleton node by its exact original name. Returns false and assigns default for missing, empty or ambiguous names."},
};

static const method_form animation_calls[] = {
    {"Sample", "Sample(float seconds, Playback playback = Playback.Clamp) -> Pose",
     "Samples an owned pose on the CPU with deterministic math. Clamp keeps the endpoints; Loop wraps seconds by the duration."},
};

static const method_form pose_calls[] = {
    {"Sample", "Sample(Animation animation, float seconds, Playback playback = Playback.Clamp)",
     "Fills a writable pose with this animation, reusing its storage. Each sample starts from the target's authored rest pose. "
     "A separate animation file binds matching named nodes and their ancestors to the target skeleton."},
    {"Blend", "Blend(Pose other, float weight)",
     "Blends a writable pose toward a compatible pose in parent-local space. Weight is clamped to 0 through 1."},
    {"Model", "Model(Bone bone) -> float4x4",
     "Returns a node's accumulated transform in model space, without inverse-bind offsets. Use it for sockets and hitboxes."},
    {"Models", "Models() -> List<float4x4>",
     "Returns every bone's model matrix at once, indexed by bone.index: what Model gives for each, in one pass from the root."},
    {"Retarget", "Retarget(Pose source, RetargetMap mapping) -> bool",
     "Transfers a source pose through a prepared mapping into this writable target pose with deterministic CPU math. "
     "Returns false and leaves the target unchanged for incompatible or invalid input. The result keeps the target skeleton for blending and sockets."},
};

// Static creation is first; only GetStatus belongs to a rig value.
static const method_form humanoid_rig_calls[] = {
    {"Auto", "Auto(Pose referencePose) -> HumanoidRig",
     "Suggests humanoid bone assignments from a rig's explicit reference pose. Inspect GetStatus and override uncertain or missing roles with rig[HumanoidBone]. "
     "Use a known reference pose: animation-only export defaults can be the first frame of a take."},
    {"GetStatus", "GetStatus(HumanoidBone bone) -> HumanoidBoneStatus",
     "Reports whether this role is Missing, Automatic, Uncertain or Manual. Assign a Bone to rig[bone] to override automatic discovery."},
};

#define RETARGET_BAKE_DOC "Bakes a source Animation or AnimationCatalog through this prepared map into the target skeleton, " \
    "using the map's current root and distribution settings. Returns an ordinary owned animation or catalog for repeated sampling, " \
    "with no per-frame retargeting. sampleRate defaults to 60 samples per second; interpolation between baked keys is approximate. " \
    "Invalid input, incompatible skeletons or invalid settings fail with IOError.InvalidData and a diagnostic explaining why."

static const method_form retarget_map_calls[] = {
    {"Create", "Create(Skeleton source, HumanoidRig sourceRig, HumanoidRig targetRig) -> RetargetMap fails RetargetError",
     "Prepares retargeting once for the actual animation skeleton and both rigs' assignments and reference poses. "
     "The source may be a separate animation export of the reference rig. Invalid assignments, calibration, hierarchy or scale fail with RetargetError."},
    {"Bake", "Bake(Animation source, Skeleton target, float sampleRate = 60) -> Animation fails IOError", RETARGET_BAKE_DOC},
    {"Bake", "Bake(AnimationCatalog source, Skeleton target, float sampleRate = 60) -> AnimationCatalog fails IOError", RETARGET_BAKE_DOC},
};

static bool retarget_bake_catalog_result(type result)
{
    // The method occurrence keeps its failable result even when the enclosing
    // expression unwraps it with '!'. Its first field is the successful value.
    if (result.kind == TY_FAILABLE && result.decl && result.decl->fields.count)
        result = result.decl->fields.items[0].type;
    return result.kind == TY_STRUCT && result.decl && result.decl->skin_kind == SKIN_ANIMATIONS;
}

#define BLEND_SHAPES_DOC "The model's blend shapes (morph targets) in their order, with their source names and the file's default weights. " \
    "Find one with TryGetByName or TryGetAt; Shaped(weights) applies weights in this order."
#define BLEND_SHAPE_WEIGHT_DOC "The file's default weight for this shape, which the model's vertices already have."
#define BLEND_SHAPED_DOC "Returns the model with these blend shape weights applied on the CPU: weight i is blendShapes' shape i, " \
    "0 to 1 the authored range and values outside it extrapolating; a missing or non-finite weight keeps the file's default. " \
    "Positions, normals and tangents move; other vertex fields, the skeleton, animations and indices are the model's."

// Decode first: it's the type's own (SkinnedMesh<V>.Decode), the rest a model's.
static const method_form skinned_mesh_calls[] = {
    {"Decode", "Decode(List<byte> bytes) -> SkinnedMesh<V, Contract> fails IOError",
     "Decodes a self-contained GLB from bytes with deterministic CPU math. Invalid data or a missing contract member fails with IOError.InvalidData. External resources are never fetched."},
    {"Shaped", "Shaped(List<float> weights) -> SkinnedMesh<V, Contract>",
     BLEND_SHAPED_DOC},
};

// Mesh<V>.Decode, the type's own: a static mesh read from a file's bytes.
static const method_form mesh_calls[] = {
    {"Decode", "Decode(List<byte> bytes) -> Mesh<V> fails IOError",
     "Reads a static mesh from a file's bytes (a .glb, a .gltf with its buffers inside it, or an .obj) as an asset of the file reads: "
     "the same vertices, by their fields' names, on every machine, so match code can decode. Data that isn't a mesh, a file past a "
     "limit and an FBX (read at build time only) fail with IOError.InvalidData. External resources are never fetched."},
};

static const method_form blend_shape_catalog_calls[] = {
    {"TryGetByName", "TryGetByName(string name, out BlendShape result) -> bool", "Looks up a blend shape by its exact original name. Returns false and assigns default for missing, empty or unnamed names."},
    {"TryGetAt", "TryGetAt(int index, out BlendShape result) -> bool", "Reads a blend shape in the model's order, counting from 0: the order Shaped's weights are in. Returns false and assigns default for an index outside the catalog."},
};

// The built-in methods of what has the type `t`, or NULL: a list's, a grid's,
// an entity's, a singleton's or a frag's Pixel's. Text's are in builtins.c,
// with Math's.
static const method_form *methods_of(const type t, size_t *count)
{
    const method_form *forms = NULL;
    *count = 0;
    if (t.kind == TY_STRUCT && t.decl && t.decl->task_handle) { *count = sizeof task_calls / sizeof task_calls[0]; return task_calls; }
    if (t.decl && t.decl == A.prog->audience) { *count = sizeof audience_calls / sizeof audience_calls[0]; return audience_calls; }
    if (t.decl && t.decl == A.prog->visibility) { *count = sizeof visibility_calls / sizeof visibility_calls[0]; return visibility_calls; }
    if (t.kind == TY_STRUCT && t.decl) {
        switch (t.decl->skin_kind) {
        case SKIN_MESH: forms = skinned_mesh_calls; *count = sizeof skinned_mesh_calls / sizeof skinned_mesh_calls[0]; break;
        case SKIN_BLEND_SHAPES: forms = blend_shape_catalog_calls; *count = sizeof blend_shape_catalog_calls / sizeof blend_shape_catalog_calls[0]; break;
        case SKIN_ANIMATIONS: forms = animation_catalog_calls; *count = sizeof animation_catalog_calls / sizeof animation_catalog_calls[0]; break;
        case SKIN_BONES: forms = bone_catalog_calls; *count = sizeof bone_catalog_calls / sizeof bone_catalog_calls[0]; break;
        case SKIN_SKELETON: forms = skeleton_calls; *count = sizeof skeleton_calls / sizeof skeleton_calls[0]; break;
        case SKIN_ANIMATION: forms = animation_calls; *count = sizeof animation_calls / sizeof animation_calls[0]; break;
        case SKIN_POSE: forms = pose_calls; *count = sizeof pose_calls / sizeof pose_calls[0]; break;
        case SKIN_HUMANOID_RIG: forms = humanoid_rig_calls; *count = sizeof humanoid_rig_calls / sizeof humanoid_rig_calls[0]; break;
        case SKIN_RETARGET_MAP: forms = retarget_map_calls; *count = sizeof retarget_map_calls / sizeof retarget_map_calls[0]; break;
        default: break;
        }
        if (forms) return forms;
        if (t.decl->asset_ref_geometry) { *count = sizeof mesh_calls / sizeof mesh_calls[0]; return mesh_calls; }
    }
    switch (t.kind) {
    case TY_LIST: forms = list_calls; *count = sizeof list_calls / sizeof list_calls[0]; break;
    case TY_MAP: forms = map_calls; *count = sizeof map_calls / sizeof map_calls[0]; break;
    case TY_SET: forms = set_calls; *count = sizeof set_calls / sizeof set_calls[0]; break;
    case TY_GRID: forms = grid_calls; *count = sizeof grid_calls / sizeof grid_calls[0]; break;
    case TY_TEXTURE: forms = texture_calls; *count = sizeof texture_calls / sizeof texture_calls[0]; break;
    case TY_DEPTH_TEXTURE: forms = depth_calls; *count = sizeof depth_calls / sizeof depth_calls[0]; break;
    case TY_CUBEMAP: forms = cube_calls; *count = sizeof cube_calls / sizeof cube_calls[0]; break;
    case TY_TEXTURE3D: forms = volume_calls; *count = sizeof volume_calls / sizeof volume_calls[0]; break;
    case TY_TEXTURE_ARRAY: forms = array_calls; *count = sizeof array_calls / sizeof array_calls[0]; break;
    case TY_DEPTH_TEXTURE_ARRAY: forms = depth_array_calls; *count = sizeof depth_array_calls / sizeof depth_array_calls[0]; break;
    case TY_DEPTH_CUBEMAP: forms = depth_cube_calls; *count = sizeof depth_cube_calls / sizeof depth_cube_calls[0]; break;
    case TY_RENDER_TARGET: forms = target_calls; *count = sizeof target_calls / sizeof target_calls[0]; break;
    case TY_ENTITY: case TY_LOCAL_ENTITY: forms = entity_calls; *count = sizeof entity_calls / sizeof entity_calls[0]; break;
    case TY_SINGLETON: forms = singleton_calls; *count = sizeof singleton_calls / sizeof singleton_calls[0]; break;
    case TY_WORLD: forms = world_calls; *count = sizeof world_calls / sizeof world_calls[0]; break;
    case TY_RECORD:
        if (t.decl == A.prog->instance) {
            forms = instance_calls;
            *count = sizeof instance_calls / sizeof instance_calls[0];
        } else if (t.decl == A.prog->pixel) {
            forms = pixel_calls;
            *count = sizeof pixel_calls / sizeof pixel_calls[0];
        }
        break;
    default: break;
    }
    return forms;
}

// "World.Get<Health>(Entity entity) -> Health" for the World's method `form`
// of `component`, with a LocalEntity for a local one; "World.Get<T>(...)"
// where the component isn't known.
static void format_world_method(const method_form *form, const decl *component, sb *out)
{
    sb_put(out, "World.");
    for (const char *p = form->form; *p; p++) {
        const bool alone = (p == form->form || !isalnum((unsigned char)p[-1])) && !isalnum((unsigned char)p[1]);
        if (*p == 'T' && alone && component) {
            sb_printf(out, STR_FMT, STR_ARG(component->name));
        } else if (component && component->is_local && strncmp(p, "Entity", 6) == 0 && !isalnum((unsigned char)p[6])) {
            sb_put(out, "LocalEntity");
            p += 5;
        } else {
            sb_putn(out, p, 1);
        }
    }
}

// "List<int>.Add(int item)" for the method `form` called on a value of type
// `t`; "items.Add(T item)" where its type isn't known.
static void format_method(const method_form *form, const type t, sb *out)
{
    if (t.kind == TY_WORLD) {
        format_world_method(form, NULL, out);
        return;
    }
    const bool generic = (t.kind == TY_LIST || t.kind == TY_MAP || t.kind == TY_SET || t.kind == TY_GRID) && t.decl;
    const char *element = generic ? type_name(t.decl->fields.items[0].type) : "T";
    const char *value = generic && t.kind == TY_MAP ? type_name(t.decl->fields.items[1].type) : "V";
    sb_put(out, t.kind == TY_RECORD && t.decl == A.prog->pixel ? "this"
                : generic || t.kind == TY_RECORD || (t.decl && (t.decl->skin_kind || t.decl->asset_ref_geometry || t.decl == A.prog->audience || t.decl == A.prog->visibility)) || t.kind == TY_TEXTURE || t.kind == TY_DEPTH_TEXTURE || t.kind == TY_CUBEMAP
                  || t.kind == TY_TEXTURE3D || t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY || t.kind == TY_DEPTH_CUBEMAP ? type_name(t)
                : t.kind == TY_LIST ? "items"
                : t.kind == TY_MAP || t.kind == TY_SET ? "keys"
                : t.kind == TY_GRID ? "cells"
                : t.kind == TY_SINGLETON ? "singleton"
                : "entity");
    sb_put(out, ".");
    for (const char *p = form->form; *p; p++) {
        if (t.decl && t.decl->skin_kind == SKIN_MESH && strncmp(p, "SkinnedMesh<V, Contract>", 24) == 0) {
            sb_put(out, type_name(t));
            p += 23;
            continue;
        }
        if (t.decl && t.decl->asset_ref_geometry && strncmp(p, "Mesh<V>", 7) == 0) {
            sb_put(out, type_name(t));
            p += 6;
            continue;
        }
        if (t.kind == TY_GRID && strncmp(p, "GridN<T>", 8) == 0) { // FromBytes: the grid type it's called on
            sb_put(out, type_name(t));
            p += 7;
            continue;
        }
        const bool alone = (p == form->form || !isalnum((unsigned char)p[-1])) && !isalnum((unsigned char)p[1]);
        if (t.kind == TY_LOCAL_ENTITY && strncmp(p, "Entity", 6) == 0 && !isalnum((unsigned char)p[6])) {
            sb_put(out, "LocalEntity"); p += 5;
        } else if ((*p == 'T' || *p == 'K') && alone) sb_put(out, element);
        else if (*p == 'V' && alone) sb_put(out, value);
        else sb_putn(out, p, 1);
    }
}

// A [Raw(T)] image's Sample, SampleLevel or SampleGrad as the checker types it: the role's numbers, the nearest pixel
// where a Sample names no filter, and between two levels where SampleLevel or SampleGrad names none. False for a
// call the image hasn't (a volume's SampleLevel, a cube's SampleGrad).
static bool format_numeric_read(const type image, const str name, const type result, sb *out)
{
    const bool cube = image.kind == TY_CUBEMAP, volume = image.kind == TY_TEXTURE3D;
    const char *where = cube ? "float3 direction" : volume ? "float3 uvw" : "float2 uv";
    const char *layer = image.kind == TY_TEXTURE_ARRAY ? ", int layer" : "";
    const char *wrap = cube ? "" : ", Wrap wrap = Wrap.Clamp";
    if (str_eq_c(name, "Sample")) {
        sb_printf(out, "%s.Sample(%s%s, Filter filter = Filter.Point%s) -> %s", type_name(image), where, layer, wrap,
                  type_name(result));
    } else if (str_eq_c(name, "SampleLevel") && !volume) {
        sb_printf(out, "%s.SampleLevel(%s%s, float level, Filter filter = Filter.Trilinear%s) -> %s", type_name(image),
                  where, layer, wrap, type_name(result));
    } else if (str_eq_c(name, "SampleGrad") && !volume && !cube) {
        sb_printf(out, "%s.SampleGrad(float2 uv, float2 dx, float2 dy%s, Filter filter = Filter.Trilinear%s) -> %s",
                  type_name(image), layer, wrap, type_name(result));
    } else {
        return false;
    }
    return true;
}

// Whether a [Raw(T)] image of this kind has the read (format_numeric_read's cases)
static bool numeric_read_named(const type image, const str name)
{
    if (str_eq_c(name, "Sample")) return true;
    if (image.kind == TY_TEXTURE3D) return false;
    return str_eq_c(name, "SampleLevel") || (str_eq_c(name, "SampleGrad") && image.kind != TY_CUBEMAP);
}

// What a [Raw(T)] image's read does, by the image's kind and the call, as the checker and shader.c have it
static const char *numeric_read_doc(const type image, const str name)
{
    if (str_eq_c(name, "SampleLevel") && image.kind == TY_CUBEMAP) {
        return "Reads a mip level of a cube towards `direction` as its declared numeric type, without alpha conversion, "
               "between the two levels nearest it where no filter is named: 0 is the faces themselves, each level after "
               "it half the size. R8, Rg8, R16f, Rg16f and Rgba16f faces have mipmaps. R32f and Rgba32f faces have none "
               "and are read only at their nearest pixel: name Filter.Point, which reads the faces themselves at any "
               "level; with no filter (even at level 0) or another filter it is an error at the draw. An int cube has no "
               "levels: use Sample.";
    }
    if (str_eq_c(name, "SampleLevel")) {
        return "Reads a mip level as the image's declared numeric type, without alpha conversion, between the two levels "
               "nearest it where no filter is named: 0 is the image itself, each level after it half the size. R8, Rg8, "
               "R16f, Rg16f and Rgba16f have mipmaps; R32f and Rgba32f have none, so level 0, or a level read naming "
               "Filter.Point or Filter.Bilinear, is their image itself and any other is an error at the draw. A level "
               "written 0 with no filter reads the image itself as Filter.Bilinear does, with no smaller images made. "
               "An int image has no levels: use Sample.";
    }
    if (str_eq_c(name, "SampleGrad")) {
        return "Reads an R8, Rg8, R16f, Rg16f or Rgba16f image as its declared numeric type with the uv's change a pixel "
               "across (`dx`) and down (`dy`), which picks the mip level (between two, Filter.Trilinear, where no filter "
               "is named). In a frag or a function a frag calls.";
    }
    switch (image.kind) {
    case TY_TEXTURE3D:
        return "Reads a volume's declared numeric type, without alpha conversion: the nearest cell where no filter is named, "
               "or blended across all three axes with Filter.Bilinear, through the GPU's sampler for Rgba16f and a "
               "Grid3<float>, and as the eight nearest cells loaded exactly and blended in the shader for R32f and "
               "Rgba32f. A volume has no mipmaps, and an R32i volume reads its nearest cell.";
    case TY_CUBEMAP:
        return "Reads a cube's declared numeric type towards `direction`, without alpha conversion: the nearest pixel where "
               "no filter is named. R8, Rg8, R16f, Rg16f and Rgba16f faces also blend and read mipmaps through the GPU's "
               "sampler; R32f, Rgba32f and R32i faces are read at their nearest pixel, and a filter other than Filter.Point "
               "on them is an error.";
    case TY_TEXTURE_ARRAY:
        return "Reads layer `layer` as its declared numeric type, without alpha conversion: the nearest pixel where no "
               "filter is named. R8, Rg8, R16f, Rg16f and Rgba16f layers also blend and read mipmaps through the GPU's "
               "sampler; R32f and Rgba32f layers blend with Filter.Bilinear, four exact loads blended in the shader, and "
               "have no mipmaps; int layers are read at their nearest pixel.";
    default:
        return "Reads its declared numeric type, without alpha conversion: the nearest pixel where no filter is named. "
               "R8, Rg8, R16f, Rg16f and Rgba16f also blend and read mipmaps through the GPU's sampler (SampleLevel, "
               "SampleGrad); R32f and Rgba32f blend with Filter.Bilinear, four exact loads blended in the shader, the same "
               "bits on every device, and have no mipmaps; ints are read at their nearest pixel. Wrap.Clamp, Wrap.Repeat "
               "and Wrap.Mirror apply to every axis.";
    }
}

static bool numeric_image_kind(const type t)
{
    return t.kind == TY_TEXTURE || t.kind == TY_TEXTURE3D || t.kind == TY_TEXTURE_ARRAY || t.kind == TY_CUBEMAP;
}

static const method_form *find_form(const method_form *forms, const size_t count, const str name)
{
    for (size_t i = 0; i < count; i++) {
        if (str_eq_c(name, forms[i].name)) return &forms[i];
    }
    return NULL;
}

// What `default` is for type `t`, in words.
static void describe_default(const type t, sb *out)
{
    switch (t.kind) {
    case TY_BOOL: sb_put(out, "`false`"); break;
    case TY_BYTE: case TY_INT: case TY_LONG: case TY_FLOAT: case TY_DOUBLE: sb_put(out, "`0`"); break;
    case TY_CHAR: sb_put(out, "`'\\0'`, which is no character"); break;
    case TY_ENTITY: case TY_LOCAL_ENTITY: sb_put(out, "The null entity"); break;
    case TY_PLAYER: sb_put(out, "No player"); break;
    case TY_STRING: sb_put(out, "Empty text"); break;
    case TY_LIST: sb_put(out, "An empty list"); break;
    case TY_MAP: sb_put(out, "An empty map"); break;
    case TY_SET: sb_put(out, "An empty set"); break;
    case TY_GRID: sb_put(out, "An empty grid, open every way"); break;
    case TY_TEXTURE: case TY_RENDER_TARGET: sb_put(out, "An invalid image reference"); break;
    case TY_DEPTH_TEXTURE: sb_put(out, "No target's depth: it reads as the far limit, 1"); break;
    case TY_CUBEMAP: sb_put(out, "No cube: it reads as black"); break;
    case TY_TEXTURE_ARRAY: sb_put(out, "No array: its size and count are zeros"); break;
    case TY_DEPTH_TEXTURE_ARRAY: sb_put(out, "No array's depth: its size and count are zeros"); break;
    case TY_DEPTH_CUBEMAP: sb_put(out, "No cube's depth: it reads as the far limit, 1"); break;
    case TY_ENUM: {
        const enum_member *zero = NULL;
        for (int i = 0; i < t.decl->members.count && !zero; i++) {
            if (t.decl->members.items[i].number == 0) zero = &t.decl->members.items[i];
        }
        if (zero) sb_printf(out, "`" STR_FMT "." STR_FMT "`, the member that's 0", STR_ARG(t.decl->name), STR_ARG(zero->name));
        else sb_put(out, "0, which isn't one of its members");
        break;
    }
    case TY_COMPONENT: case TY_SINGLETON: case TY_INPUT: case TY_STRUCT: case TY_EVENT:
        sb_printf(out, "`" STR_FMT " { }`: each field's default, and zero where it has none", STR_ARG(t.decl->name));
        break;
    case TY_OPTIONAL: sb_put(out, "Nothing"); break;
    default: sb_put(out, "All zeros"); break;
    }
    sb_printf(out, ": the default value of `%s`, the type where it goes.", type_name(t));
}

static const decl *decl_of_param(const param *p);

// Whether the checker worked out what a frag or vert reads, which it does
// once the game has no errors: a game with one plans no shaders.
static bool shader_planned(const decl *d)
{
    return d->gpu_state == 2;
}

// The fields of its parameter `p` a frag or vert reads, each in backquotes
// with `prefix` before it, onto the list `out`: the match's, then the local
// ones of a match component or singleton, which this machine keeps beside
// them. Grids aren't read: they're sampled (put_samples). Of a frag's vertex
// and of what its vert hands it, the corners pass on ints too, flat.
static void put_reads(const param *p, const char *prefix, sb *out)
{
    const decl *t = p->type.decl;
    for (int k = 0; t && k < t->fields.count; k++) {
        const field *f = &t->fields.items[k];
        if (f->hidden || f->type.kind == TY_GRID || !(p->whole || (p->reads && p->reads[k]))) continue;
        sb_printf(out, "%s`%s" STR_FMT "`", out->len ? ", " : "", prefix, STR_ARG(f->name));
    }
    const decl *part = t && p->local_reads ? t->local_part : NULL;
    for (int k = 0; part && k < part->fields.count; k++) {
        const field *f = &part->fields.items[k];
        if (f->type.kind == TY_GRID || !p->local_reads[k]) continue;
        sb_printf(out, "%s`%s" STR_FMT "`", out->len ? ", " : "", prefix, STR_ARG(f->name));
    }
}

// The grids of its parameter `index` a frag or vert samples, likewise.
static void put_samples(const decl *d, const int index, const char *prefix, sb *out)
{
    const decl *t = d->params.items[index].type.decl;
    for (int i = 0; i < d->samples.count; i++) {
        const shader_sample *s = &d->samples.items[i];
        if (s->param != index) continue;
        const field *f = &(s->local ? t->local_part : t)->fields.items[s->field];
        static const char *const wraps[] = {"", " (`Wrap.Repeat`)", " (`Wrap.Mirror`)"}; // By its number
        sb_printf(out, "%s`%s" STR_FMT "`%s%s", out->len ? ", " : "", prefix, STR_ARG(f->name),
                  s->filter == 0 ? " (`Filter.Point`)" : s->filter == 2 ? " (`Filter.Trilinear`)" : s->filter == 3 ? " (`Filter.Anisotropic`)" : "", wraps[s->wrap >= 0 && s->wrap < 3 ? s->wrap : 0]);
    }
}

// "Box." for a parameter of type Box: what its fields are listed with.
static const char *type_prefix(const param *p)
{
    sb prefix = {0};
    sb_printf(&prefix, STR_FMT ".", STR_ARG(p->type.decl->name));
    return prefix.data;
}

// Whether a vertex struct is a 3D mesh's: its position is a float3.
static bool vertex_is_3d(const decl *vertex)
{
    for (int i = 0; vertex && i < vertex->fields.count; i++) {
        const field *f = &vertex->fields.items[i];
        if (str_eq_c(f->name, "position")) return f->type.kind == TY_FLOAT3;
    }
    return false;
}

// Whether a struct is one a vert of the game writes for its frag, `out
// FromLamp lamp`: a frag's parameter of that type is what the vert it's drawn
// with hands it, and one of any other type an instance's.
static bool vert_writes(const decl *type)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        for (int k = 1; is_shader(d) && !d->is_frag && k < d->params.count; k++) {
            const param *p = &d->params.items[k];
            if (p->is_out && p->type.kind == TY_STRUCT && p->type.decl == type) return true;
        }
    }
    return false;
}

// A frag's struct that the vert it's drawn with writes for it.
static bool handed_param(const decl *d, const param *p)
{
    return d->is_frag && p->type.kind == TY_STRUCT && !p->is_out && vert_writes(p->type.decl);
}

// Whether a struct is one a draw of the game gives after its vert and frag,
// `Draw.Blit(source, destination, Blur, BlurStep { ... })`: a frag's or vert's
// parameter of that type is the draw's values, sent once for the draw.
static bool draw_gives(const decl *type)
{
    for (int i = 0; i < A.prog->mesh_draws.count; i++) {
        if (A.prog->mesh_draws.items[i].call->values_type == type) return true;
    }
    return false;
}

// A frag's or vert's struct that the draws it's drawn with give as their values.
static bool values_param(const decl *d, const param *p)
{
    return p->type.kind == TY_STRUCT && !p->is_out && !handed_param(d, p) && draw_gives(p->type.decl);
}

// A frag or vert: when it runs, and what it reads, grouped as the engine
// sends it to the GPU: components' fields for each instance drawn,
// singletons' for each draw, grids as textures, and of a frag's vertex and of
// what its vert wrote for it, the fields the mesh's corners pass on to its
// pixels.
static void describe_shader(const decl *d, sb *out)
{
    const bool three_d = d->params.count && vertex_is_3d(d->params.items[0].type.decl);
    bool instanced = false;
    bool hands = false;
    for (int i = 1; i < d->params.count; i++) {
        const param *p = &d->params.items[i];
        instanced |= p->type.kind == TY_STRUCT && !p->is_out && !handed_param(d, p) && !values_param(d, p);
        hands |= p->type.kind == TY_STRUCT && p->is_out;
    }
    sb_printf(out, d->is_frag ? "\n\nRuns on the GPU, for each pixel of a mesh a view draws through it: `Draw.%s(..., "
                                STR_FMT ")`, a %s one. Its `out` parameters write the target's images in order."
                              : "\n\nRuns on the GPU, for each vertex of a mesh a view draws through it: `Draw.%s(..., "
                                STR_FMT ")`, a %s one. It changes the vertex in place, before its triangles are drawn.",
              instanced ? "Instanced" : "Mesh", STR_ARG(d->name), three_d ? "3D" : "2D");
    if (hands) sb_put(out, " What it writes to a struct it takes as `out`, the frag it's drawn with reads: floats blended across the triangle, integral fields flat from its first corner.");
    if (d->place) {
        sb_printf(out, " It puts its vertex itself, where it writes `" STR_FMT "`, in the place of the draw's transform and "
                       "the camera.", STR_ARG(d->place->name));
    }
    if (!shader_planned(d)) {
        sb_put(out, "\n\nWhat it reads is worked out once the game has no errors.");
        return;
    }
    sb instance = {0};
    sb draw = {0};
    sb textures = {0};
    sb vertex = {0};
    sb handed = {0};
    for (int i = 0; i < d->params.count; i++) {
        const param *p = &d->params.items[i];
        if (i == 0) { // A vert has its whole vertex
            if (d->is_frag) put_reads(p, "", &vertex);
            continue;
        }
        if (p->type.kind == TY_STRUCT && p->is_out) continue; // What a vert writes for its frag: nothing sends it
        if (handed_param(d, p)) { // ...and what the frag reads of it comes from the mesh's corners
            put_reads(p, type_prefix(p), &handed);
            continue;
        }
        const bool component = p->type.kind == TY_COMPONENT;
        const bool transform = p->type.kind == TY_RECORD && p->type.decl == A.prog->instance;
        const bool values = values_param(d, p); // The draw's own, once for the draw, as a singleton's
        const bool data = p->type.kind == TY_STRUCT && !values;
        if (!component && !transform && !data && !values && p->type.kind != TY_SINGLETON) continue; // Its pixel, which nothing sends
        put_reads(p, type_prefix(p), component || transform || data ? &instance : &draw);
        put_samples(d, i, type_prefix(p), &textures);
    }
    if (!instance.len && !draw.len && !textures.len && !vertex.len && !handed.len) {
        sb_put(out, "\n\nIt reads nothing the engine sends.");
        return;
    }
    sb_put(out, "\n\nOnly what it reads is sent to the GPU:");
    if (instance.len) sb_printf(out, "\n- for each instance: %s", instance.data);
    if (draw.len) sb_printf(out, "\n- for each draw: %s", draw.data);
    if (textures.len) sb_printf(out, "\n- as textures: %s", textures.data);
    if (vertex.len) sb_printf(out, "\n- of its vertex, floats blended across the triangle and integral fields flat from its first corner: %s", vertex.data);
    if (handed.len) sb_printf(out, "\n- of what its vert wrote for it, floats blended across the triangle and integral fields flat from its first corner: %s", handed.data);
}

// A frag's or vert's parameter: what it is to the GPU, and for a component
// or singleton, how often it's sent and which of its fields this code reads.
static void describe_shader_param(const decl *d, const param *p, sb *out)
{
    const decl *t = p->type.decl;
    const int index = (int)(p - d->params.items);
    const bool planned = shader_planned(d);
    sb fields = {0};
    sb grids = {0};
    if (index == 0 && d->is_frag) {
        sb_put(out, "\n\nThe vertex, its floats blended across the triangle from its three corners and its integral fields flat from its first corner. A frag reads it.");
        if (planned) put_reads(p, "", &fields);
        if (fields.len) sb_printf(out, " Fields this code reads, which the corners pass on: %s.", fields.data);
        return;
    }
    if (index == 0) {
        sb_put(out, "\n\nThe vertex the vert runs for, which it changes in place: what it leaves in it is what the "
                    "triangle is drawn with, and what a frag reads of it, blended.");
        return;
    }
    if (p->is_out && d->is_frag && p->type.kind != TY_COLOR) {
        static const char *const which[] = {"first", "second", "third", "fourth"};
        const int at = p->output < 4 ? p->output : 3;
        sb_printf(out, "\n\nThe frag's %s output: numbers written into the image at `target.colors[%d]`. "
                       "Its type must match that image's format. It replaces the stored value, whatever blend is set, "
                       "with no tint or alpha multiplication. It starts with no value: write it on every path that ends, "
                       "before reading it. An output with no image in its place goes nowhere.", which[at], at);
        return;
    }
    if (p->mode == PARAM_MUT && p->type.kind == TY_COLOR && d->is_frag && p->output > 0) {
        static const char *const which[] = {"first", "second", "third", "fourth"};
        const int at = p->output < 4 ? p->output : 3;
        sb_printf(out, "\n\nThe frag's %s output: a color it writes beside the pixel's. It goes to the %s color image of "
                       "a target made to hold as many, `RenderTarget(width, height, Format.Rgba8, Format.Rgba16f)`, which "
                       "`target.colors[%d]` reads; in the window, or in a target with fewer images, it goes nowhere. It "
                       "starts with no value: the frag writes it on every path that ends, before it reads it. It's "
                       "blended over what's in its image by its alpha, as the pixel's color is: `Color(x, y, z)` has "
                       "an alpha of 1, and replaces it.", which[at], which[at], at);
        return;
    }
    if (p->mode == PARAM_MUT && p->type.kind == TY_COLOR) {
        sb_put(out, "\n\nThe pixel's color, which the frag writes. It starts with no value: the frag writes it on every "
                    "path that ends, before it reads it, and a path that ends in `this.Discard()` draws no pixel. It "
                    "isn't what's on the screen already, which a GPU doesn't let a frag read. What the frag wrote is "
                    "blended over what's behind it by its alpha.");
        return;
    }
    if (p->place) {
        sb_put(out, "\n\nWhere the vert puts its vertex, in clip space, in the place of the draw's transform and the "
                    "camera. It starts with no value: the vert writes it on every path. `this.clip` is where the engine "
                    "would put the vertex, so `clip = this.clip;` leaves it there. What a frag reads as `this.world` is "
                    "still the vertex's own place in the world.");
        return;
    }
    if (p->is_out && p->type.kind == TY_STRUCT) {
        sb_printf(out, "\n\nWhat the vert writes for the frag it's drawn with. It starts with no value: the vert writes each "
                       "of its fields, on every path. A frag that takes a `" STR_FMT "` reads its floats blended across the "
                       "triangle from its three corners and its integral fields flat from its first corner, and only the fields it reads go from the corners to the pixels.",
                  STR_ARG(t->name));
        return;
    }
    if (handed_param(d, p)) {
        sb_put(out, "\n\nWhat the vert this frag is drawn with wrote for it, an `out` parameter of the vert's, floats blended "
                    "across the triangle from its three corners and integral fields flat from its first corner. A draw whose vert writes none is an error at the draw.");
        if (planned) put_reads(p, "", &fields);
        if (fields.len) sb_printf(out, " Fields this code reads, which the corners pass on: %s.", fields.data);
        return;
    }
    if (shader_record_doc(t)) {
        sb_printf(out, "\n\n%s", shader_record_doc(t));
        return;
    }
    if (p->type.kind != TY_COMPONENT && p->type.kind != TY_SINGLETON && p->type.kind != TY_STRUCT) {
        sb_put(out, "\n\nParameter, read-only.");
        return;
    }
    sb_put(out, values_param(d, p)        ? "\n\nThe values of the draw: the struct a `Draw.Mesh`, `Draw.Instanced` or `Draw.Blit` "
                                            "gives after its vert and frag, sent to the GPU once for the draw."
              : p->type.kind == TY_STRUCT ? "\n\nAn element of the draw's instance list, sent to the GPU for each instance drawn."
              : p->type.kind == TY_COMPONENT ? "\n\nA component supplied by the drawing view or function, sent "
                                               "to the GPU for each instance drawn."
                                             : "\n\nA singleton, sent to the GPU once for each draw.");
    if (!planned) {
        sb_put(out, " Which of its fields this code reads is worked out once the game has no errors.");
        return;
    }
    put_reads(p, "", &fields);
    put_samples(d, index, "", &grids);
    if (fields.len) sb_printf(out, " Fields this code reads, the only ones sent: %s.", fields.data);
    if (grids.len) sb_printf(out, " Grids it samples, sent as textures: %s.", grids.data);
    if (!fields.len && !grids.len) sb_put(out, " This code reads none of its fields, so nothing of it is sent.");
}

// Global component access through its World or query candidate sets.
static void describe_world(const decl *d, sb *out)
{
    sb reads = {0};
    sb writes = {0};
    const int read_count = world_use_names(d, false, "`", d, &reads);
    const int write_count = world_use_names(d, true, "`", d, &writes);
    sb before = {0};
    if (previous_read_names(d, "`", d, &before)) {
        sb_printf(out, "\n\nIt reads any entity's %s as the tick started: it waits for no system over that, and none waits "
                       "for it.", before.data);
    }
    if (read_count + write_count == 0) return;
    bool world = false;
    bool query = false;
    for (int i = 0; i < d->params.count; i++) {
        world |= d->params.items[i].type.kind == TY_WORLD;
        query |= d->params.items[i].mode == PARAM_QUERY;
    }
    sb_put(out, world && query ? "\n\nThrough its `World` and queries, it "
                : query ? "\n\nThrough its queries, it " : "\n\nThrough its `World`, it ");
    if (read_count) sb_printf(out, "reads any entity's %s", reads.data);
    if (read_count && write_count) sb_put(out, " and ");
    if (write_count) sb_printf(out, "writes any entity's %s", writes.data);
    sb_put(out, ".");
}

static const char *name_for(const decl *d);

// How many handlers `event` has: its local handlers that hear the match's
// (decl.listens), or the handlers its own world runs. From the program's
// handlers rather than the event's lists, which the checker only fills once
// the game has no errors.
static int handler_count(const decl *event, const bool listens)
{
    int count = 0;
    for (int i = 0; i < A.prog->handlers.count; i++) {
        const decl *h = A.prog->handlers.items[i];
        count += h->event == event && h->listens == listens;
    }
    return count;
}

// A match event's local handlers, after what its hover says of the match's:
// who hears it on each machine, and which of them wait for the server.
static void describe_listeners(const decl *event, sb *out)
{
    int count = 0;
    for (int i = 0; i < A.prog->handlers.count; i++) {
        const decl *h = A.prog->handlers.items[i];
        if (h->event != event || !h->listens) continue;
        sb_put(out, count++ ? ", " : "\n\nLocal handlers hear it on each machine, at the start of a frame: ");
        put_decl_name(out, h, "`", event);
        if (h->listens_verified) sb_put(out, " (once the server confirmed it)");
    }
    if (count) sb_put(out, ".");
}

// `verified` where it is: before a view's component or singleton, after its
// `with` or `without`, or before a local handler's event.
static void describe_verified(const param *p, const decl *of, sb *out)
{
    const bool heard = p->mode == PARAM_EVENT && of && of->is_handler && of->is_local;
    const bool seen = p->mode != PARAM_EVENT && of && of->is_view;
    if (!p->verified || (!heard && !seen)) { // Somewhere it can't be, which the error there explains
        code_block(out, "verified");
        sb_put(out, "\n\nFrom the world the server has confirmed. It goes before a component or singleton of the match "
                    "in a view's parameters, after a view's `with` or `without`, and before a local handler's event.");
        return;
    }
    sb code = {0};
    if (heard) sb_put(&code, "event(");
    format_param(p, &code);
    if (heard) sb_put(&code, ")");
    code_block(out, code.data);
    const str type = last_part(p->type_name);
    if (heard) {
        sb_printf(out, "\n\nThe handler hears each `" STR_FMT "` once, when the server confirmed the tick that sent it: "
                       "never one this machine only predicted. What it takes of the match is as that tick left it.",
                  STR_ARG(type));
    } else if (p->query_source && p->mode == PARAM_WITH) { // In a view's query, the same of the entities it goes through
        sb_printf(out, "\n\nFilter: the query goes through the entities that have `" STR_FMT "` in the world the server "
                       "has confirmed, whatever this machine predicts.", STR_ARG(type));
    } else if (p->query_source && p->mode == PARAM_WITHOUT) {
        sb_printf(out, "\n\nFilter: the query goes through the entities that are in the world the server has confirmed "
                       "and don't have `" STR_FMT "` there, whatever this machine predicts.", STR_ARG(type));
    } else if (p->query_source) {
        sb_printf(out, "\n\nThe entity's `" STR_FMT "` as the last tick the server confirmed has it: not as this machine "
                       "predicts it, and not blended between ticks. %s", STR_ARG(type),
                  p->query_source->query_verified_entities
                      ? "Everything in the query is `verified`, so it goes through the confirmed world's entities."
                      : "The query goes through the entities the view draws that are the same entity in the confirmed "
                        "world too.");
    } else if (p->mode == PARAM_WITH) {
        sb_printf(out, "\n\nFilter: the view runs for the entities that have `" STR_FMT "` in the world the server has "
                       "confirmed, whatever this machine predicts.", STR_ARG(type));
    } else if (p->mode == PARAM_WITHOUT) {
        sb_printf(out, "\n\nFilter: the view runs for the entities that are in the world the server has confirmed and "
                       "don't have `" STR_FMT "` there, whatever this machine predicts.", STR_ARG(type));
    } else if (p->type.kind == TY_SINGLETON) {
        sb_printf(out, "\n\n`" STR_FMT "` as the last tick the server confirmed has it: not as this machine predicts it, "
                       "and not blended between ticks.", STR_ARG(type));
    } else {
        sb_printf(out, "\n\nThe entity's `" STR_FMT "` as the last tick the server confirmed has it: not as this machine "
                       "predicts it, and not blended between ticks. %s", STR_ARG(type),
                  of->verified_entities ? "All the view's components are `verified`, so it runs for the confirmed world's "
                                          "entities."
                                        : "The view runs for the entities it draws that are the same entity in the "
                                          "confirmed world too.");
    }
}

// `previous` where it is: before a binding of a system's query.
static void describe_previous(const param *p, const decl *of, sb *out)
{
    if (!p->previous) { // Somewhere it can't be, which the error there explains
        code_block(out, "previous");
        sb_put(out, "\n\nAs the tick started. It goes before a binding of a system's query: `query (previous Body other) "
                    "others` reads every entity's `Body` as it was when this tick started, whatever has run since.");
        return;
    }
    sb code = {0};
    format_param(p, &code);
    code_block(out, code.data);
    const str type = last_part(p->type_name);
    sb_printf(out, "\n\nThe entity's `" STR_FMT "` as it was when this tick started: as the tick before left it, whatever "
                   "has run since in this tick, this system's own changes too. Nothing can change what it reads, so the "
                   "system waits for no system that changes `" STR_FMT "`, none waits for it", STR_ARG(type), STR_ARG(type));
    if (of && of->per_entity) sb_put(out, ", and reading it never keeps its entities on one thread");
    sb_put(out, ". A loop that starts by skipping rows by one of its numbers goes through an index made once a tick, "
                "shared by every system that searches the same way.\n\nThe query has the entities the world has now, "
                "which while systems run are the ones the tick started with.");
}

// What Card(number) gives, for its hover and its signature.
static void describe_enum_conversion(const decl *d, sb *out)
{
    const char *name = name_for(d);
    sb_printf(out, "`%s(number)` is the `%s` with that number, as `int(value)` is a value's number. A number none of its "
                   "members has stays as it is", name, name);
    if (d->width == 1 || d->width == 2) {
        sb_printf(out, ", cut to the %s the enum is stored in: its low %d bits, as `byte(x)` keeps an int's low 8",
                  d->width == 1 ? "byte" : "ushort", d->width * 8);
    }
    sb_put(out, ".");
}

// What an `out` parameter of `of` is: the caller's variable, which the call
// makes. An extern function's is C's to make: a list through its writer, and
// anything else through a pointer.
static void describe_out_param(const param *p, const decl *of, sb *out)
{
    if (is_shader(of)) { // What a frag or a vert writes: nothing calls it with an argument
        describe_shader_param(of, p, out);
        return;
    }
    if (of && of->is_extern && p->type.kind == TY_LIST) {
        sb_put(out, "\n\nParameter, the caller's list, which C makes: it gets a `tide_list_out`, asks it for room, fills it, "
                    "and says how many elements there are (`tide/list.h`). What the list held isn't passed.");
    } else if (of && of->is_extern) {
        sb_put(out, "\n\nParameter, the caller's variable, which C makes: it gets a pointer, and writes the value through "
                    "it. What the variable held isn't passed.");
    } else {
        sb_put(out, "\n\nParameter, the caller's variable, which the call makes: it starts unassigned here, so the code "
                    "assigns it before it reads it, and on every path that returns. What the variable held isn't passed.");
    }
    sb_printf(out, " A call says `out` before its argument: `out var " STR_FMT "` declares the variable there, `out` before "
                   "one the code has assigns it, and `out _` leaves it out.", STR_ARG(p->name));
}

static void describe_replacing(const occurrence *o, sb *out);

// A command, on its name where it's declared, where an override or an order names it, and where it's called:
// its header, how it's called and when its code runs. Where it's declared, the code is that declaration's;
// elsewhere, the command's own.
static void describe_command(const occurrence *o, sb *out)
{
    const decl *command = o->decl;
    const decl *code = o->declaration ? command_code_at(o->at) : NULL;
    if (!code) code = command_code_of(command);
    sb header = {0};
    if (code) format_command(code, &header);
    else {
        sb_put(&header, "command(");
        format_command_values(command, &header);
        sb_printf(&header, ") " STR_FMT "(...)", STR_ARG(command->name));
    }
    code_block(out, header.data);
    sb call = {0};
    format_command_call(command, &call);
    const bool entity = code && code->per_entity;
    sb_printf(out, "\n\nA command, called as a function is: `%s%s`. From a view or a local handler the call asks the "
                   "match: the server runs the command's code at the end of a tick, with what it was called with and "
                   "the player the connection says sent it. Both are untrusted, so the code checks what that player "
                   "may do before it changes the match. A system or a match handler can call it too, with no player "
                   "and no network: it's queued for the end of the tick, and its `sender` is `default`.",
              entity ? "entity." : "", call.data);
    if (entity) {
        sb_put(out, "\n\nIts code runs for an entity that matches its parameters: the one it's called on, or, with none "
                    "named, the one the calling code runs for.");
    }
    if (!code) return;
    describe_world(code, out);
    describe_order(code, out);
    describe_replacing(&(occurrence){.kind = OCC_SYSTEM, .decl = code}, out);
}

// A type parameter in its generic: what it is, what `where` says of it, and in an instantiation, what it's bound to.
static void describe_type_param(const decl *t, sb *out)
{
    const decl *g = written_generic(t->generic_of);
    sb code = {0};
    sb_printf(&code, STR_FMT, STR_ARG(t->name));
    code_block(out, code.data);
    sb_printf(out, "\n\nA type parameter of `" STR_FMT, STR_ARG(g->name));
    format_type_params(g, out);
    sb_printf(out, "`: each of its instantiations has a type in its place.");
    const int rules = t->type_param_index < g->param_rules.count ? g->param_rules.items[t->type_param_index] : 0;
    if (rules) {
        sb_printf(out, " It's%s%s%s, as its `where` says.", rules & RULE_EQUATABLE ? " equatable (== takes it)" : "",
                  rules & RULE_COMPARABLE ? (rules & RULE_EQUATABLE ? ", comparable (< takes it)" : " comparable (< takes it)") : "",
                  rules & RULE_HASHABLE ? (rules & (RULE_EQUATABLE | RULE_COMPARABLE) ? ", hashable (a map's key)" : " hashable (a map's key)") : "");
    }
    // What the program's instantiations bind it to, as far as a few go
    int said = 0;
    for (int i = 0; i < g->generic_instances.count && said < 4; i++) {
        const decl *made = g->generic_instances.items[i];
        if (t->type_param_index >= made->type_args.count) continue;
        const type bound = made->type_args.items[t->type_param_index];
        bool before = false;
        for (int j = 0; j < i && !before; j++) {
            const decl *other = g->generic_instances.items[j];
            before = t->type_param_index < other->type_args.count && other->type_args.items[t->type_param_index].kind == bound.kind
                  && other->type_args.items[t->type_param_index].decl == bound.decl;
        }
        if (before) continue;
        sb_printf(out, "%s`%s`", said++ ? ", " : " Instantiated with ", type_name(bound));
    }
    if (said) sb_put(out, ".");
}

static void describe(const occurrence *o, sb *out)
{
    sb code = {0};
    switch (o->kind) {
    case OCC_DEFAULT: // `default`, or `null`
        sb_printf(&code, STR_FMT ": %s", STR_ARG(o->name), type_name(o->type));
        code_block(out, code.data);
        sb_put(out, "\n\n");
        describe_default(o->type, out);
        break;
    case OCC_TYPE:
        if (o->backing) {
            code_block(out, str_to_cstr(o->name));
            sb_put(out, "\n\nWhat the enum is stored as: ");
            sb_put(out, str_eq_c(o->name, "byte")     ? "one byte, so its members go from 0 to 255."
                      : str_eq_c(o->name, "ushort") ? "two bytes, so its members go from 0 to 65535."
                                                    : "four bytes, as it is without one.");
        } else if (o->decl && o->decl->kind == DECL_EVENT && o->decl->is_command) {
            describe_command(o, out);
        } else if (o->decl && o->decl->kind == DECL_ALIAS && o->decl->type_param && o->decl->generic_of) {
            describe_type_param(o->decl, out);
        } else if (o->decl) {
            format_data_decl(o->decl, &code);
            code_block(out, code.data);
            if (o->decl->kind == DECL_ALIAS) {
                sb_printf(out, "\n\nTransparent type alias for `%s`; it has the same type and restrictions.", type_name(o->decl->alias_type));
            } else if (o->decl->kind == DECL_PREFAB && unity_prefab_asset(o->decl)) {
                sb_printf(out, "\n\nFrom `%s` in the Unity project, as tide read it.", unity_prefab_asset(o->decl));
            } else if (o->decl->kind == DECL_EVENT && o->decl->builtin) sb_printf(out, "\n\n%s", builtin_event_doc(A.prog, o->decl));
            else if (shader_record_doc(o->decl)) sb_printf(out, "\n\n%s", shader_record_doc(o->decl));
            else if (o->decl == A.prog->shape) {
                sb_put(out, "\n\nWhat `Draw.Shape` draws: a box with round corners, or an ellipse, turned, with a fill "
                            "of one color or from one to another, an outline, and an edge that's sharp or fades. "
                            "`Draw.RoundRect`, `Ellipse` and the thick outlines and lines are short for it.");
            } else if (o->decl == A.prog->gui_theme) {
                sb_put(out, "\n\nHow the GUI's own widgets look: their colors, and how round their corners are. Its "
                            "defaults are the look they have without one, so a theme names what it changes: "
                            "`GUITheme { control = panel, radius = 10 }`. `GUI.SetTheme(theme)` sets it for the widgets "
                            "that follow, and `GUI.Theme(theme) { ... }` for those in its block.");
            } else if (o->decl == A.prog->gui_control) {
                sb_put(out, "\n\nWhat `GUI.Control(rect)` says of a widget the view draws itself: whether it's hovered, "
                            "held, focused and clicked.");
            } else if (o->decl == A.prog->random) sb_put(out, "\n\n" RANDOM_DOC);
            else if (o->decl == A.prog->audience) sb_put(out, "\n\n" AUDIENCE_DOC);
            else if (o->decl == A.prog->visibility) sb_put(out, "\n\n" VISIBILITY_DOC);
            else if (o->decl == A.prog->visibility_group) sb_put(out, "\n\n" VISIBILITY_GROUP_DOC);
            else if (retarget_type_doc(o->decl)) sb_printf(out, "\n\n%s", retarget_type_doc(o->decl));
            else if (o->decl == A.prog->anchor) {
                sb_put(out, "\n\nA place of a box, as Unity's `TextAnchor`: where `GUILayout.Area` puts an area on "
                            "the screen, and which place of a text's box is at the position `Draw.Text` takes "
                            "(`Anchor.MiddleCenter` centers it there). Upper is towards the top of the screen.");
            }
            else if (o->decl->builtin) sb_put(out, "\n\nBuilt into the engine.");
            else if (o->decl->is_scene) {
                sb_put(out, o->decl->is_local ? "\n\nA local scene: loaded with `Scene.Load` from views, on this machine only."
                                              : "\n\nA scene: its entities load and unload together. Load it with `Scene.Load`; "
                                                "systems that take it run once per loaded one.");
            } else if (o->decl->kind == DECL_EVENT && o->decl->is_local) {
                sb_put(out, "\n\nLocal: sent with `Send` from views, and handled by `local event(...)` handlers at the end of the frame.");
            } else if (o->decl->kind == DECL_EVENT) {
                // One that only local handlers take is the match's to send, and nothing of the match's to handle
                const bool heard_only = handler_count(o->decl, true) > 0 && handler_count(o->decl, false) == 0;
                sb_put(out, heard_only ? "\n\nSent with `Send`, and only for local code: no handler in the match takes it, "
                                         "so it costs the match nothing."
                                       : "\n\nSent with `Send`, and handled by `event(...)` handlers at the end of the tick.");
            } else if (o->decl->is_local) {
                sb_put(out, "\n\nLocal: this machine's own, never sent, rolled back or hashed. Views change it; the match can't see it.");
            }
            if (o->decl->kind == DECL_EVENT && !o->decl->is_local && !o->decl->is_command) describe_listeners(o->decl, out);
            if (o->decl->kind == DECL_ENUM && o->call == CALL_CONSTRUCT) { // Card(2)
                sb_put(out, "\n\n");
                describe_enum_conversion(o->decl, out);
            }
        } else {
            code_block(out, type_name(o->type));
            const char *doc = builtin_type_doc(o->type.kind);
            if (doc) sb_printf(out, "\n\n%s", doc);
        }
        break;
    case OCC_SYSTEM:
        if (o->decl->extern_system && o->decl->c_name && !str_eq_c(o->decl->name, o->decl->c_name)) {
            sb_printf(&code, "[NativeName(\"%s\")]\n", o->decl->c_name);
        }
        format_header(o->decl, &code);
        code_block(out, code.data);
        if (is_shader(o->decl)) { // Where it's declared, and where a Draw.Mesh names it
            describe_shader(o->decl, out);
            break;
        }
        if (o->decl->extern_system) { // Its code is C's: what C is called with, and how the tick takes it
            sb_printf(out, "\n\nA system written in C: the C function `%s`, which the game's C files or libraries define. ",
                      o->decl->c_name ? o->decl->c_name : "?");
            if (o->decl->per_entity) {
                sb_put(out, "It's called once per tick for each run of rows of the entities that match, a chunk of them or a "
                            "piece of one, and reads and writes their components as arrays (`tide/rows.h`), a field a lane. ");
            } else {
                sb_put(out, "It's called once per tick, with no rows. ");
            }
            sb_put(out, "The singletons it takes follow the rows, each a pointer. The tick takes it to read and write what "
                        "its declaration says.");
            describe_order(o->decl, out);
            break;
        }
        if (o->decl->is_handler && o->decl->event) {
            if (o->decl->is_command) sb_put(out, "\n\nA command's code: what it's called with is a player's, untrusted. The connection supplies its sender; check permissions and game rules before changing match state.");
            const str event = o->decl->event->name;
            const char *when = o->decl->is_local ? "frame" : "tick";
            const char *to = o->decl->per_entity ? " to an entity that matches its parameters" : "";
            const decl *watched = o->decl->event->watches;
            if (o->decl->listens && watched) {
                const field *f = o->decl->event->watch_path.items[o->decl->event->watch_path.count - 1];
                sb_printf(out, "\n\nA local handler of a change: it runs on this machine at the start of a frame, before the "
                               "views, ");
                if (watched->kind == DECL_SINGLETON) sb_printf(out, "each time a tick%s changed `" STR_FMT "`'s `" STR_FMT "`",
                                                               o->decl->listens_verified ? " the server confirmed" : "",
                                                               STR_ARG(watched->name), STR_ARG(f->name));
                else sb_printf(out, "for each entity whose `" STR_FMT "` a tick%s changed", STR_ARG(f->name),
                               o->decl->listens_verified ? " the server confirmed" : "");
                sb_printf(out, ", with what it was (`old`) and what it is (`value`). A change is the tick's, from its start "
                               "to its end; spawns, destroys and added or removed components change nothing. It hears each "
                               "once, %s.", o->decl->listens_verified ? "when the server confirmed its tick"
                                                                      : "whatever ticks are run again");
            } else if (o->decl->listens && o->decl->listens_verified) {
                sb_printf(out, "\n\nA local handler of the match's `" STR_FMT "`: it runs on this machine at the start of a "
                               "frame, before the views, for each `" STR_FMT "` sent%s in the ticks the server confirmed "
                               "since the last frame. It hears each once, when the server confirmed its tick, with what it "
                               "takes of the match as that tick left it.", STR_ARG(event), STR_ARG(event), to);
            } else if (o->decl->listens) {
                sb_printf(out, "\n\nA local handler of the match's `" STR_FMT "`: it runs on this machine at the start of a "
                               "frame, before the views, for each `" STR_FMT "` the ticks since the last frame sent%s. It "
                               "hears each once, whatever ticks are run again, with what it takes of the match as the "
                               "event's turn left it.", STR_ARG(event), STR_ARG(event), to);
            } else if (o->decl->per_entity) {
                sb_printf(out, "\n\nRuns when a `" STR_FMT "` is sent to an entity that matches its parameters, "
                               "at the end of the %s.", STR_ARG(event), when);
            } else {
                sb_printf(out, "\n\nRuns once for every `" STR_FMT "` sent, at the end of the %s.", STR_ARG(event), when);
            }
        } else {
            sb_put(out, o->decl->is_view ? "\n\nRuns once per frame. It reads the match and changes local state, never the match."
                                         : o->decl->per_entity ? "\n\nRuns once per tick for every matching entity."
                                         : "\n\nRuns once per tick.");
        }
        describe_world(o->decl, out);
        describe_order(o->decl, out);
        break;
    case OCC_OWNERSHIP: {
        const bool with = o->param->mode == PARAM_WITH;
        const bool listener = o->param_of && o->param_of->listens;
        code_block(out, with ? "with ownership" : "without ownership");
        if (o->param_of && o->param_of->is_handler && !o->param_of->is_local && o->param_of->event && o->param_of->event->is_command) {
            sb_put(out, with ? "\n\nFilter: the command's code runs for the entities the player who sent the command owns: "
                               "those with an `Owner` whose `player` is the sender. A player's call for any other entity is "
                               "dropped, as a guard would drop it. For entities any player owns, write `with Owner`."
                             : "\n\nFilter: the command's code runs for the entities the player who sent the command doesn't "
                               "own: another player's, and those with no `Owner`. A player's call for the sender's own is dropped.");
            sb_put(out, " A call the match's own code makes has no player, and runs whoever owns the entity.");
            break;
        }
        sb_printf(out, "\n\nFilter: the %s runs for ", listener ? "local handler" : "view");
        sb_put(out, with ? "the entities this machine's player owns: those with an `Owner` "
                           "whose `player` is `Session.player`. For entities any player owns, write `with Owner`."
                         : "the entities this machine's player doesn't own: another "
                           "player's, and those with no `Owner`. With `with Owner` too, only another player's.");
        if (listener) sb_put(out, "\n\nOwnership is captured at the event's turn, after match handlers; later transfers don't redirect delivery. Shown and Hidden use their delivered availability endpoints.");
        break;
    }
    case OCC_VERIFIED:
        describe_verified(o->param, o->param_of, out);
        break;
    case OCC_PREVIOUS:
        describe_previous(o->param, o->param_of, out);
        break;
    case OCC_OUT: {
        if (o->declaration) { // On a parameter: what the parameter is
            format_param(o->param, &code);
            code_block(out, code.data);
            describe_out_param(o->param, o->param_of ? o->param_of : decl_of_param(o->param), out);
            break;
        }
        // Before an argument: what the call makes there
        const stmt *made = o->local;
        if (made && made->discard) {
            code_block(out, "out _");
            sb_put(out, "\n\nLeaves out what the call makes there: no variable takes it.");
        } else if (made) {
            sb_printf(&code, "out %s%s " STR_FMT, made->is_mut ? "mut " : "", type_name(made->type), STR_ARG(made->name));
            code_block(out, code.data);
            sb_printf(out, "\n\nDeclares `" STR_FMT "` here, a local the call makes: %s.", STR_ARG(made->name),
                      made->is_mut ? "the code can change it afterwards" : "read-only afterwards, unless it's declared `out mut`");
        } else {
            sb_printf(&code, "out %s", type_name(o->type));
            code_block(out, code.data);
            sb_put(out, "\n\nThe call makes the variable after it: it's written, as by an assignment, and what it held "
                        "isn't passed.");
        }
        if (o->param && o->param_of) {
            sb_printf(out, " For `" STR_FMT "`'s `", STR_ARG(o->param_of->name));
            format_param(o->param, out);
            sb_put(out, "`.");
        }
        break;
    }
    case OCC_SETTING: {
        const setting *st = setting_named(o->name);
        sb_printf(&code, "%s %s", type_name((type){st->kind, NULL}), st->name);
        code_block(out, code.data);
        sb_printf(out, "\n\nSetting: %s Without it: %s.", st->doc, st->otherwise);
        break;
    }
    case OCC_CONST:
        if (o->decl->kind == DECL_ASSET) {
            sb_printf(&code, "asset " STR_FMT " " STR_FMT, STR_ARG(o->decl->return_type_name), STR_ARG(o->decl->name));
            format_value_after(o->decl->at, false, &code);
            code_block(out, code.data);
            sb_put(out, "\n\nAsset: the file's contents, read as the game is built and packed with it, the same on every machine. "
                        "Any code can read it, and nothing can change it.");
            if (o->decl->asset_kind == ASSET_CUBEMAP) {
                sb_put(out, " A `Cubemap` is six images, the files its glob matches, each named for its face by how "
                            "its name ends before the extension (`px`, `nx`, `py`, `ny`, `pz`, `nz`): squares of one "
                            "size, this machine's to draw with. A frag reads it by a direction, "
                            "`Sample(direction)`.");
            }
            if (o->decl->asset_kind == ASSET_TEXTURE_ARRAY) {
                sb_put(out, " A `TextureArray` is images of one size as its layers: the files its glob matches, in path "
                            "order, or its list's, in its order. A frag reads it by a uv and a layer, `Sample(uv, layer)`; "
                            "this machine's to draw with, and the match can't use it.");
            }
            if (o->decl->asset_kind == ASSET_TEXTURE) {
                sb_put(out, o->decl->sample_raw
                                ? " A `Texture` is an image resource local to this machine; the match can't use it."
                                : " A `Texture` is an image to draw with, this machine's: no code reads its pixels, and the match "
                                  "can't use it. For cells code reads, the same file is a `Grid2<Color>`, which is a Texture "
                                  "too wherever one is drawn with.");
            }
            if (o->decl->asset_kind == ASSET_CLIP) {
                sb_put(out, " A `Clip` is a sound to play, this machine's (WAV, Ogg Vorbis, MP3 or FLAC): `Audio.Play(name)` in a view "
                            "or a local handler plays it, and the match can't use it.");
            }
            if (o->decl->asset_kind == ASSET_FONT) {
                sb_put(out, " A `Font` is a TrueType font file (`.ttf`, an `.otf` of TrueType outlines, or a `.ttc`'s first "
                            "font) to draw text in, this machine's: `Draw.Text(text, position, size, color, name)`, or "
                            "`GUITheme { font = name }` for the GUI. The match can't use it.");
            }
            if (o->decl->asset_kind == ASSET_MESH) {
                sb_put(out, " A `Mesh` is a glTF (`.glb`, `.gltf`), FBX or OBJ file as one mesh of its vertex struct: the file "
                            "fills the struct's `position`, `normal`, `uv`, `uv2`, `color` and `tangent` by those names, "
                            "and a field of any other name keeps its default. `Draw.Mesh(name, transform, ...)` draws it, and "
                            "`name.vertices` and `name.indices` are its two lists, which any code reads.");
                const asset_value *v = o->decl->asset;
                if (v && v->count == 1) { // What the file has: what a vertex struct can ask of it
                    const mesh_file *m = &v->items[0].mesh;
                    sb_printf(out, "\n\nThe file has %u vertices and %u triangles%s, with %s", (unsigned)m->vertices,
                              (unsigned)(m->indices / 3u), m->parts > 1 ? ", of its parts as one" : "",
                              m->has_normals ? "normals" : "no normals (each triangle gets its own)");
                    sb_printf(out, ", %s, %s and %s.", m->has_uvs ? (m->has_uvs2 ? "two sets of uvs" : "uvs") : "no uvs",
                              m->has_colors ? "colors" : "no colors (white)", m->has_tangents ? "tangents" : "no tangents");
                } else if (v) {
                    sb_printf(out, "\n\nIts path matches %d files.", v->count);
                }
            }
            if (o->decl->asset_kind == ASSET_SKINNED) {
                sb_put(out, " A `SkinnedMesh` is a glTF or FBX model with immutable geometry, a skeleton and an animation catalog. "
                            "Systems and views sample deterministic CPU poses; `Draw.SkinnedMesh` applies a pose to its vertices, "
                            "or uses the authored rest pose when the pose argument is omitted.");
                sb_put(out, "\n\nThe editor inspects the glTF JSON or FBX catalog without importing geometry or animation samples. "
                            "Side buffers and uncached URLs are read by a build.");
            }
            if (o->decl->asset_kind == ASSET_ANIMATIONS) {
                sb_put(out, " An `AnimationCatalog` asset imports a combined catalog from glTF or FBX paths, file lists or globs without typed render geometry. "
                            "Its cleaned clip names appear directly on the asset; filenames distinguish collisions. "
                            "TryGetByName uses original source names and TryGetAt uses flattened source order.");
                sb_put(out, "\n\nThe editor inspects the glTF JSON or FBX catalog without importing geometry or animation samples. "
                            "Side buffers and uncached URLs are read by a build.");
            }
            if (o->decl->asset_kind == ASSET_ANIMATION) {
                sb_put(out, " An `Animation` asset imports the only clip in a glTF or FBX file, or the exact clip selected by [Name(\"source name\")].");
            }
            if (o->decl->asset_kind == ASSET_HUMANOID) sb_put(out, " " HUMANOID_ASSET_DOC);
            for (int a = 0; a < o->decl->attributes.count; a++) {
                if (str_eq_c(o->decl->attributes.items[a].name, "Retarget")) sb_put(out, "\n\n" RETARGET_ATTRIBUTE_DOC);
            }
            if (o->decl->sample_linear) {
                sb_put(out, "\n\nIt's `[Linear]`: sRGB color storage, sampled and filtered in linear light. "
                            "Alpha is unchanged. Keep it in `[Linear]` fields, `[Linear]` parameters and locals that aren't `mut`, or "
                            "borrow its source in a read-only GPU helper.");
            }
            if (o->decl->sample_raw) {
                sb_put(out, "\n\nIt's `[Raw]`: its pixels are numbers, kept as the file has them. It can initialize "
                            "`[Raw] Texture` fields and be borrowed by GPU sampling and metadata helpers, preserving the "
                            "original source's Raw role, and goes on through `[Raw]` parameters and locals that aren't `mut`. "
                            "`.size` is readable on the CPU and GPU. It cannot be drawn by the engine's own shader or "
                            "escape to ordinary Texture storage, unmarked parameters or returns.");
            }
            if (o->decl->sample_filter || o->decl->sample_wrap) { // [Filter] and [Wrap] before it
                sb_put(out, "\n\nWhere a draw or a `Sample` doesn't say, it's sampled with ");
                const decl *enums[2] = {A.prog->filter, A.prog->wrap};
                const int said[2] = {o->decl->sample_filter, o->decl->sample_wrap};
                bool first = true;
                for (int k = 0; k < 2; k++) {
                    for (int m = 0; said[k] && enums[k] && m < enums[k]->members.count; m++) {
                        const enum_member *member = &enums[k]->members.items[m];
                        if (member->number != said[k] - 1) continue;
                        sb_printf(out, "%s`" STR_FMT "." STR_FMT "`", first ? "" : " and ", STR_ARG(enums[k]->name), STR_ARG(member->name));
                        first = false;
                    }
                }
                sb_put(out, ".");
            }
            break;
        }
        if (o->decl->is_tweak) {
            sb_printf(&code, "tweak " STR_FMT " " STR_FMT, STR_ARG(o->decl->return_type_name), STR_ARG(o->decl->name));
            format_value_after(o->decl->at, false, &code);
            code_block(out, code.data);
            if (o->decl->tweaked_text) sb_printf(out, "\n\nIts .tweaks file gives it `%s`, in place of the code's.", o->decl->tweaked_text);
            sb_put(out, "\n\nTweak: a value a .tweaks file can give in place of the code's, which a dev build changes while it "
                        "runs, for everyone in the match. Code reads it; nothing that has to be known while compiling can.");
            break;
        }
        sb_printf(&code, "const " STR_FMT " " STR_FMT, STR_ARG(o->decl->return_type_name), STR_ARG(o->decl->name));
        format_value_after(o->decl->at, false, &code);
        code_block(out, code.data);
        sb_put(out, "\n\nConstant: the same on every machine. Any code can read it, and reading it makes no system wait.");
        break;
    case OCC_FIELD:
        sb_printf(&code, "%s%s " STR_FMT, o->field->is_local ? "local " : "", type_name(o->field->type), STR_ARG(o->field->name));
        if (o->decl && o->decl->kind == DECL_EVENT && o->decl->is_command) { // `slot` of `command(int slot) PickCard(...)`
            format_value_after(o->field->at, true, &code);
            code_block(out, code.data);
            sb_printf(out, "\n\nWhat the command `" STR_FMT "` is called with: a call passes it by its place or by its name, `"
                           STR_FMT "(" STR_FMT ": ...)`%s. Its code reads it by name, read-only; it comes from a player, "
                           "so check it before changing the match.", STR_ARG(o->decl->name), STR_ARG(o->decl->name),
                      STR_ARG(o->field->name), o->field->default_value ? ", or leaves it out for its default" : "");
            break;
        }
        if (o->decl && !o->decl->builtin) format_default(o->field, &code);
        code_block(out, code.data);
        if (o->decl && o->field->is_local) {
            sb_printf(out, "\n\nLocal field of %s `" STR_FMT "`: this machine's, outside the match. It's never sent, hashed or "
                           "rolled back, and starts at its default on every machine. Views read and write it through their "
                           "parameter (`mut " STR_FMT "` to write), and the match can't see it.",
                      decl_keyword(o->decl), STR_ARG(o->decl->name), STR_ARG(o->decl->name));
        } else if (o->decl) {
            sb_printf(out, "\n\nField of %s `" STR_FMT "`.", decl_keyword(o->decl), STR_ARG(o->decl->name));
        }
        if (button_field_doc(o->decl, o->field->name)) sb_printf(out, " %s", button_field_doc(o->decl, o->field->name));
        if (builtin_field_doc(o->decl, o->field->name)) sb_printf(out, " %s", builtin_field_doc(o->decl, o->field->name));
        break;
    case OCC_PARAM: {
        format_param(o->param, &code);
        code_block(out, code.data);
        const decl *of = o->param_of ? o->param_of : decl_of_param(o->param);
        if (o->param->sample_role.len) {
            sb_put(out, "\n\nA numeric image borrowed from its caller, with the same declared role. Sample returns its "
                        "declared type with no alpha conversion, and reads the nearest cell unless it names a filter. "
                        "R8, Rg8, R16f, Rg16f and Rgba16f images blend and read mipmaps (SampleLevel, SampleGrad; a "
                        "Texture3D blends and has no mipmaps); "
                        "32-bit floats blend with Filter.Bilinear, loaded exactly and blended in the shader, and have no "
                        "mipmaps; int images are nearest only.");
        }
        if (o->param->mode == PARAM_QUERY) {
            if (o->param->function_param) {
                sb_put(out, "\n\nA query borrowed from the caller for this call. The caller's selection, "
                            "traversal order and live, blended or recorded data timing are preserved. Bindings match by "
                            "component type; extra bindings and filters are allowed. It can be forwarded to another "
                            "synchronous helper, but cannot be stored, returned or kept across await. In local code, "
                            "rows also reach current attached local fields; a mutable binding requires a mutable source binding.");
                break;
            }
            sb_printf(out, "\n\nA second entity set, independent of the entity this %s runs for. "
                           "`foreach` yields rows with `entity` and the named component values. Traversal follows "
                           "the ECS; it does not sort by entity ID or distance.",
                      of && of->is_view ? "view" : command_code(of) ? "command" : of && of->is_handler ? "handler" : "system");
            // Local code reads the match as it sees it, or this machine's own entities as they are
            if (o->param->query_local && of && (of->is_view || of->is_local)) {
                sb_put(out, " These are this machine's own entities, as they are.");
            } else if (of && of->is_view && o->param->query_verified_entities) {
                sb_put(out, " Everything in it is `verified`: it goes through the entities of the world the server has "
                            "confirmed, interpolated between confirmed ticks.");
            } else if (of && of->is_view && o->param->query_verified_join) {
                sb_put(out, " It goes through the entities the view draws that are the same entity in the world the "
                            "server has confirmed: verified bindings interpolate between confirmed ticks, and the rest "
                            "blended between ticks, like the view's own parameters.");
            } else if (of && of->is_view) {
                sb_put(out, " Its rows are the match as the view draws it: blended between the last two ticks, like the "
                            "view's own parameters, once a frame however often the view runs. Outside a match the view "
                            "doesn't run.");
            } else if (of && of->listens) {
                sb_printf(out, " Its rows are the match as the tick that sent the event left it%s.",
                          of->listens_verified ? ", once the server confirmed that tick" : "");
            } else if (of && of->is_handler) {
                sb_put(out, " Its rows read the current match at this handler's turn in the tick-end queue. "
                            "Events and structural changes recorded by the handler remain deferred.");
            }
            sb_put(out, " Match fields are read-only. In local code, rows reach current attached local fields, with mut required for writes.");
            break;
        }
        if (o->param->query_source) {
            sb_put(out, "\n\nRead-only match data from this query row. Attached local fields use this entity's current local state.");
            if (o->param->mode == PARAM_MUT) sb_put(out, " This binding can write those local fields.");
            if (o->param->verified) sb_put(out, " As the last tick the server confirmed has it.");
            if (o->param->previous) sb_put(out, " As it was when this tick started, whatever has run since.");
            break;
        }
        if (is_shader(of)) {
            describe_shader_param(of, o->param, out);
            break;
        }
        if (o->param->type.kind == TY_WORLD) {
            sb_printf(out, "\n\nThe World: any entity's components by its handle, with `Get<T>(entity)`, `Has<T>(entity)`, "
                           "`TryGet<T>(entity, out value)` and%s `Set<T>(entity, value)`.",
                      o->param->mode == PARAM_MUT ? "" : ", when it's `mut`,");
            const decl *code_of = decl_of_param(o->param);
            if (code_of) describe_world(code_of, out);
            break;
        }
        // An extern system's: which of the rows' components it is, or which pointer after them
        if (of && of->extern_system && o->param->type.kind == TY_COMPONENT && extern_param_number(of, o->param) >= 0) {
            const int number = extern_param_number(of, o->param);
            sb_printf(out, "\n\nComponent %d of the rows C is handed, %s: `tide_rows_floats%s(rows, %d, offsetof(...))` is a "
                           "field of it as an array, a value a row, and `tide_rows_get` a row's whole component.",
                      number, o->param->mode == PARAM_MUT ? "which it can change" : "read-only",
                      o->param->mode == PARAM_MUT ? "_mut" : "", number);
            break;
        }
        if (of && of->extern_system && o->param->type.kind == TY_SINGLETON && extern_param_number(of, o->param) >= 0) {
            sb_printf(out, "\n\nSingleton, %s: C gets a pointer to it, argument %d after the rows.",
                      o->param->mode == PARAM_MUT ? "writable" : "read-only", extern_param_number(of, o->param) + 1);
            break;
        }
        if (o->param->type.kind == TY_INPUT) {
            sb_put(out, o->param->function_param
                ? "\n\nRead-only input borrowed from the caller for this synchronous call. Current and previous tick values "
                  "stay together, preserving .down and .up through helper calls. Pass the input parameter directly; "
                  "copy individual fields to retain ordinary values."
                : "\n\nThe input of the player who owns the entity, or the server's for unowned entities and once-only code.");
        }
        else if (o->param->function_param && type_is_asset_collection(o->param->type))
            sb_put(out, "\n\nRead-only asset collection borrowed for this synchronous CPU call. Pass an asset or forward another "
                        "borrowed parameter; read its count, elements and entries without copying the collection. "
                        "The borrow can't be stored, returned or retained by a task.");
        else if (o->param->mode == PARAM_EVENT) sb_put(out, of && of->is_command ? "\n\nThe untrusted command payload being handled, read-only." : "\n\nThe event being handled, read-only.");
        else if (o->param->mode == PARAM_SENDER) sb_put(out, "\n\nThe command sender's PlayerID, authenticated by the connection. Check its permissions before changing match state. It's `default` for a call the match's own code made, which no player sent.");
        else if (o->param->mode == PARAM_IN) sb_put(out, "\n\nParameter, read-only: C gets a pointer to the value.");
        else if (o->param->is_out) describe_out_param(o->param, of, out);
        else if (o->param->mode == PARAM_MUT) sb_put(out, "\n\nParameter, writable.");
        else sb_put(out, "\n\nParameter, read-only.");
        break;
    }
    case OCC_LOCAL:
        if (o->local->type.decl && o->local->type.decl->query_row) {
            const param *query = query_for_row(o->local->type.decl);
            if (query) format_param(query, &code);
            code_block(out, code.data);
            sb_put(out, "\n\nA read-only query row: `entity` and the named component values.");
            break;
        }
        sb_printf(&code, "%s%s " STR_FMT, o->local->is_mut ? "mut " : "", type_name(o->local->type),
                  STR_ARG(o->local->name));
        code_block(out, code.data);
        sb_put(out, o->local->is_mut ? "\n\nLocal variable." : "\n\nLocal variable, read-only.");
        if (o->local->out_decl) { // F(out var name)
            sb_put(out, " An `out` argument declares it, and the call it's in makes it: it has a value where that call has "
                        "run, from there to the end of the block its statement is in, or of the loop whose condition "
                        "declares it.");
            if (!o->local->is_mut) {
                sb_printf(out, " `out mut %s " STR_FMT "` declares one the code can change afterwards.",
                          o->local->type_name.len > 0 ? str_to_cstr(o->local->type_name) : "var", STR_ARG(o->local->name));
            }
        }
        break;
    case OCC_THIS: {
        const decl *d = o->decl;
        if (o->type.kind == TY_ERROR) {
            code_block(out, "this");
            sb_put(out, "\n\nThe entity the code runs for.");
            break;
        }
        sb_printf(&code, "%s this", type_name(o->type));
        code_block(out, code.data);
        if (is_shader(d) && d->is_compute) {
            sb_printf(out, "\n\nThe invocation `" STR_FMT "` runs as. %s", STR_ARG(d->name), shader_record_doc(A.prog->invocation));
        } else if (is_shader(d) && d->is_frag) {
            sb_printf(out, "\n\nThe pixel `" STR_FMT "` runs for. %s", STR_ARG(d->name), shader_record_doc(A.prog->pixel));
        } else if (is_shader(d)) {
            sb_printf(out, "\n\nThe vertex `" STR_FMT "` runs for. %s", STR_ARG(d->name), shader_record_doc(A.prog->placed));
        } else if (d->kind == DECL_METHOD) {
            sb_printf(out, "\n\nThe entity whose `" STR_FMT "` this is.", STR_ARG(d->owner->name));
        } else if (command_code(d)) {
            sb_printf(out, "\n\nThe entity the command `" STR_FMT "` runs for: the one it was called on, or with none "
                           "named, the one the calling code ran for.", STR_ARG(d->name));
        } else if (d->is_handler && d->event) {
            sb_printf(out, "\n\nThe entity the `" STR_FMT "` was sent to.", STR_ARG(d->event->name));
        } else {
            sb_printf(out, "\n\nThe entity `" STR_FMT "` runs for.", STR_ARG(d->name));
        }
        break;
    }
    case OCC_OWNER:
        code_block(out, str_to_cstr(o->name));
        // Their calls from the tables completion offers, so the two can't disagree
        if (str_eq_c(o->name, "Audience") || str_eq_c(o->name, "Visibility")) {
            sb_put(out, str_eq_c(o->name, "Audience") ? "\n\n" AUDIENCE_DOC : "\n\n" VISIBILITY_DOC);
        } else if (str_eq_c(o->name, "Scene")) {
            sb_put(out, "\n\nLoads and unloads scenes, groups of entities that come and go together: ");
            put_names(out, scene_calls, sizeof scene_calls / sizeof scene_calls[0]);
            sb_put(out, ".");
        } else if (str_eq_c(o->name, "Session")) {
            sb_put(out, "\n\nWhich match this machine is in, and who's in the one it runs: ");
            put_names(out, session_calls, sizeof session_calls / sizeof session_calls[0]);
            sb_put(out, ", from views and local handlers. Take `Session session` to read where it stands.");
        } else if (str_eq_c(o->name, "Wait")) {
            sb_put(out, "\n\nWhat async code waits for, after `await`: ");
            put_names(out, wait_calls, sizeof wait_calls / sizeof wait_calls[0]);
            sb_put(out, ", the match's ticks, this machine's frames, or seconds.");
        } else {
            sb_put(out, builtin_draw_owner(o->name)        ? "\n\nImmediate-mode drawing into the window, in views and the "
                                                         "functions they call: shapes, text, 2D and 3D meshes and primitives, "
                                                         "the cameras and the settings. A render target has the same, as its "
                                                         "methods."
                      : str_eq_c(o->name, "GUI")       ? "\n\nThe GUI's widgets, each at a Rect; `Control`, a widget a view "
                                                         "draws itself; the widgets' theme; and claims of the pointer and "
                                                         "the keyboard for widgets that read the devices themselves. In "
                                                         "views and the functions they call."
                      : str_eq_c(o->name, "GUILayout") ? "\n\nThe GUI's widgets, laid out one after another, and containers "
                                                         "that arrange them. In views and the functions they call."
                      : str_eq_c(o->name, "Screen")    ? "\n\nThe window's logical size and physical pixel scale. `Screen.Flip` gives a "
                                                         "position counted from its other edge: a device's, from "
                                                         "the bottom left, as the screen's, from the top left."
                      : str_eq_c(o->name, "Frame")     ? "\n\nThis machine's frame. `Frame.dt` is the seconds since the "
                                                         "previous one started, for what isn't the match's: particles, "
                                                         "menus, a camera's shake. Local code reads it, and the "
                                                         "functions it calls. The match's is `Time.dt`. There's no "
                                                         "clock beside it: add `Frame.dt` up in a field of local "
                                                         "state, wrapped where it repeats, or read `Time.t`, the "
                                                         "match's seconds."
                      : str_eq_c(o->name, "File") || str_eq_c(o->name, "Directory") ? "\n\nThis machine's filesystem, accessible from local code and its helpers. Fallible operations use IOError."
                      : str_eq_c(o->name, "Application") ? "\n\nPersistent save and temporary cache directories, selected by the game's stable appId, the game's title, and Quit, which ends the program after the frame."
                      : str_eq_c(o->name, "Storage") ? "\n\nThe server's store: match code saves, loads, deletes and lists bytes "
                                                       "under keys on the machine that runs the match, and a load's answer is "
                                                       "a `Loaded` event, a listing's a `Listed` event. Local async code awaits "
                                                       "`Storage.Flush()` to confirm that preceding changes reached persistent "
                                                       "storage."
                      : str_eq_c(o->name, "Web") ? "\n\nThis machine's network: `await Web.Fetch(url)` gives a URL's bytes, from local code, failing with IOError."
                      : str_eq_c(o->name, "Json") ? "\n\nJSON to and from the game's own structs: `Json.Read<T>(json)` gives a `T?`, and `Json.Write(value)` its text. The same on every machine."
                      : str_eq_c(o->name, "Path") ? "\n\nPure lexical path operations, without accessing the filesystem."
                      : str_eq_c(o->name, "Cursor")    ? "\n\nThe mouse's cursor. `Cursor.Lock()` hides it and keeps it in "
                                                         "place, for a camera that looks around: a view calls it every "
                                                         "frame the game wants the mouse. `Cursor.locked` is whether the "
                                                         "window holds it, which the system decides: views read it, and "
                                                         "the input's Sample."
                      : str_eq_c(o->name, "Devices")   ? "\n\nThis machine's keyboard, mouse, gamepad, touchscreen and "
                                                         "pointer. Views read them once per frame, less what the GUI is "
                                                         "using and what other views claimed, and the input's Sample once "
                                                         "per tick. Both take a `Devices` parameter. In match code the "
                                                         "parameter receives the entity owner's devices, or the server's."
                      : str_eq_c(o->name, "Clipboard") ? "\n\nThis machine's clipboard: Copy, from views, local handlers and the functions they call. "
                                                         "Ctrl+V pastes into text fields by itself."
                      : str_eq_c(o->name, "Debug")     ? "\n\nOutput for whoever runs the game: Log prints a line, Assert stops "
                                                         "the program when its condition fails. Neither changes the match."
                                                       : "\n\nMath functions and constants, deterministic on every platform.");
        }
        break;
    case OCC_FUNCTION:
    case OCC_CONSTANT:
        if (is_routine(o->decl)) {
            const decl *m = o->decl;
            if (m->is_extern && m->c_name && !str_eq_c(m->name, m->c_name)) sb_printf(&code, "[NativeName(\"%s\")]\n", m->c_name);
            format_routine(m, &code);
            code_block(out, code.data);
            if (m->is_extern) {
                sb_printf(out, "\n\nC function `%s`, which the game's C files or libraries define.",
                          o->decl->c_name ? o->decl->c_name : "?");
            } else if (m->is_async) {
                sb_put(out, "\n\nAsync function: calling starts the operation and returns a Task or LocalTask handle. "
                            "`await` gives its complete declared result. A discarded call continues by itself.");
            } else {
                sb_put(out, "\n\nFunction: runs when it's called.");
                // What the checker worked out of it (purity.h): pure, or the first thing that keeps it from being
                const char *purity = purity_summary(m);
                if (purity) sb_printf(out, " %s", purity);
            }
            break;
        }
        if (o->call == CALL_VISIBILITY && str_eq_c(o->owner, "Storage")) {
            // Load's and List's forms, every one, as the hover's occurrence doesn't keep how many arguments the call
            // has, and the first's words: an awaited one's (its value is the answer) before the others where it's
            // awaited, after them where it isn't
            const char *doc = NULL;
            sb forms = {0};
            const bool awaited = o->type.kind == TY_FAILABLE;
            for (int pass = 0; pass < 2; pass++) {
                const bool waits = awaited ? pass == 0 : pass == 1;
                const method_form *calls = waits ? storage_awaited_calls : storage_calls;
                const size_t count = waits ? sizeof storage_awaited_calls / sizeof storage_awaited_calls[0]
                                           : sizeof storage_calls / sizeof storage_calls[0];
                for (size_t i = 0; i < count; i++) {
                    if (!str_eq_c(o->name, calls[i].name)) continue;
                    sb_printf(&forms, "%s%s", forms.len ? "\n" : "", calls[i].form);
                    if (!doc) doc = calls[i].doc;
                }
            }
            if (doc) {
                code_block(out, forms.data);
                sb_printf(out, "\n\n%s", doc);
            }
        } else if (o->call == CALL_VISIBILITY || str_eq_c(o->owner, "Audience")) {
            if (o->kind == OCC_CONSTANT) {
                sb_printf(&code, "Audience Audience." STR_FMT, STR_ARG(o->name));
                code_block(out, code.data);
                sb_put(out, str_eq_c(o->name, "All") ? "\n\nEvery player, within enclosing visibility restrictions." : "\n\nNo client; the server still has the state.");
            } else {
                const bool audience = str_eq_c(o->owner, "Audience");
                const method_form *forms = audience ? audience_static_calls : visibility_static_calls;
                const size_t count = audience ? sizeof audience_static_calls / sizeof audience_static_calls[0]
                                              : sizeof visibility_static_calls / sizeof visibility_static_calls[0];
                const method_form *form = find_form(forms, count, o->name);
                if (form) { code_block(out, form->form); sb_printf(out, "\n\n%s", form->doc); }
            }
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Scene")) {
            for (size_t i = 0; i < sizeof scene_calls / sizeof scene_calls[0]; i++) {
                if (!str_eq_c(o->name, scene_calls[i].name)) continue;
                code_block(out, scene_calls[i].form);
                sb_printf(out, "\n\n%s", scene_calls[i].doc);
            }
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Clipboard")) {
            code_block(out, CLIPBOARD_COPY_FORM);
            sb_put(out, "\n\n" CLIPBOARD_COPY_DOC);
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Application") && str_eq_c(o->name, "Quit")) {
            code_block(out, APPLICATION_QUIT_FORM);
            sb_put(out, "\n\n" APPLICATION_QUIT_DOC);
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Draw") && str_eq_c(o->name, "Blit")) {
            code_block(out, BLIT_FORM);
            sb_put(out, "\n\n" BLIT_DOC);
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Draw") && str_eq_c(o->name, "Clear")
                   && o->object_type.kind == TY_RENDER_TARGET) {
            code_block(out, "RenderTarget.Clear(value image0[, value image1, value image2, value image3]) -> void");
            sb_put(out, "\n\nSupply one Color, float, float2, float4 or int per image, in format order. Floats may exceed one, "
                        "and numeric values are not tinted or premultiplied. A single Color retains broadcast clearing for "
                        "ordinary color targets. Also resets depth and stencil within the destination's clip.");
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Session")) {
            for (size_t i = 0; i < sizeof session_calls / sizeof session_calls[0]; i++) {
                if (!str_eq_c(o->name, session_calls[i].name)) continue;
                code_block(out, session_calls[i].form);
                sb_printf(out, "\n\n%s", session_calls[i].doc);
            }
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Wait")) {
            for (size_t i = 0; i < sizeof wait_calls / sizeof wait_calls[0]; i++) {
                if (!str_eq_c(o->name, wait_calls[i].name)) continue;
                code_block(out, wait_calls[i].form);
                sb_printf(out, "\n\n%s", wait_calls[i].doc);
            }
        } else if (o->kind == OCC_FUNCTION && str_eq_c(o->owner, "Json")) {
            bool first = true;
            for (size_t i = 0; i < sizeof json_calls / sizeof json_calls[0]; i++) {
                if (!str_eq_c(o->name, json_calls[i].name)) continue;
                sb_printf(&code, "%s%s", first ? "" : "\n", json_calls[i].form);
                first = false;
            }
            if (!first) {
                code_block(out, code.data);
                sb_printf(out, "\n\n%s", str_eq_c(o->name, "Read") ? JSON_READ_DOC : JSON_WRITE_DOC);
            }
        } else if (o->kind == OCC_FUNCTION && o->call == CALL_JSON && str_eq_c(o->owner, "string")) {
            code_block(out, FROM_BYTES_FORM);
            sb_put(out, "\n\n" FROM_BYTES_DOC);
        } else if (o->kind == OCC_FUNCTION && o->owner.len == 0 && str_eq_c(o->name, "Send")) {
            code_block(out, "Send(event)");
            sb_put(out, "\n\nSends an event to the whole world. Its handlers run at the end of the tick, in the order "
                        "everything was sent.");
        } else if (o->kind == OCC_FUNCTION && o->owner.len == 0) {
            code_block(out, "Spawn(components...) -> Entity");
            sb_put(out, "\n\nCreates an entity with these components. It's added at the end of the tick; the "
                        "handle works right away.");
        } else if (builtin_describe(o->owner, o->name, &code)) {
            // The first lines are signatures, the last paragraph the doc.
            char *doc = strstr(code.data, "\n\n");
            if (doc) *doc = '\0';
            code_block(out, code.data);
            if (doc) sb_printf(out, "\n\n%s", doc + 2);
            if (is_mesh_draw(o->owner, o->name)) sb_put(out, "\n" MESH_SHADER_DOC);
        }
        break;
    case OCC_METHOD:
        if (o->call == CALL_ENUM_COUNT) {
            sb_printf(&code, "%s.Count() -> int", name_for(o->object_type.decl));
            code_block(out, code.data);
            sb_printf(out, "\n\nNumber of declared members, including members with the same numeric value. Compile-time constant: %d.",
                      o->object_type.decl->members.count);
            break;
        }
        if (o->call == CALL_ENUM_VALUES) {
            sb_printf(&code, "%s.Values() -> %s[%d]", name_for(o->object_type.decl), name_for(o->object_type.decl),
                      o->object_type.decl->members.count);
            code_block(out, code.data);
            sb_put(out, "\n\nEvery declared member once, in the order they're declared, as an array of `Count()` of them: "
                        "`foreach (var value in E.Values())`. A member with another's number is there at its own place.");
            break;
        }
        if (is_routine(o->decl)) {
            format_routine(o->decl, &code);
            code_block(out, code.data);
            if (o->decl->accessor) {
                sb_printf(out, "\n\nComputed property of %s `" STR_FMT "`.", decl_keyword(o->decl->owner), STR_ARG(o->decl->owner->name));
                break;
            }
            if (o->decl->is_operator) {
                sb_printf(out, "\n\nOperator of struct `" STR_FMT "`.", STR_ARG(o->decl->owner->name));
                break;
            }
            sb_printf(out, "\n\nMethod of %s `" STR_FMT "`. %s", decl_keyword(o->decl->owner), STR_ARG(o->decl->owner->name),
                      o->decl->is_mut_method ? "It changes the fields, so it's called on something writable."
                                             : "It only reads the fields.");
            if (!o->decl->is_mut_method && purity_summary(o->decl)) sb_printf(out, " %s", purity_summary(o->decl));
            break;
        }
        if (o->call == CALL_NONE && str_eq_c(o->name, "Sample")) {
            sb_put(&code, "Sample(");
            for (int i = 0; o->decl && i < o->decl->params.count; i++) {
                if (i) sb_put(&code, ", ");
                format_param(&o->decl->params.items[i], &code);
            }
            sb_put(&code, ")");
            code_block(out, code.data);
            sb_put(out, "\n\nBuilds the player's input from this machine's `Devices`, once per tick on their machine. "
                        "Fields start at their defaults. It runs outside the simulation, so it only sees the devices and "
                        "the local singletons it takes.");
        } else if (o->call == CALL_NONE && str_eq_c(o->name, "Predict")) {
            code_block(out, "Predict()");
            sb_put(out, "\n\nAdjusts the previous input when a client guesses a future tick. "
                        "[DontPredict] fields start at their declared defaults. Reads only the input's fields; "
                        "real samples stay unchanged, and guesses create no button edges.");
        } else if (o->call == CALL_NONE && str_eq_c(o->name, "Sanitize")) {
            code_block(out, "Sanitize()");
            sb_put(out, "\n\nRuns on every input before the simulation reads it, including input from other "
                        "players, so systems can rely on what it guarantees.");
        } else if (o->call == CALL_SNAP && o->object_type.kind != TY_ENTITY && o->object_type.kind != TY_LOCAL_ENTITY
                   && o->object_type.kind != TY_SINGLETON) { // f.since.Snap(): a field's
            code_block(out, FIELD_SNAP_FORM);
            sb_printf(out, "\n\n%s", FIELD_SNAP_DOC);
        } else {
            // What it's called on decides: items.Clear() is a list's, e.Destroy() an entity's.
            size_t count;
            const method_form *forms = methods_of(o->object_type, &count);
            const method_form *form = find_form(forms, count, o->name);
            if (o->object_type.decl == A.prog->retarget_map && str_eq_c(o->name, "Bake")
                && retarget_bake_catalog_result(o->type))
                form = &retarget_map_calls[2];
            if (!form) break;
            // A [Raw(T)] image's reads give its numbers, with the typed defaults (the checker's type of the call)
            bool numeric = numeric_image_kind(o->object_type) && o->type.kind != TY_COLOR && o->type.kind != TY_ERROR;
            if (o->object_type.kind == TY_WORLD) format_world_method(form, o->component, &code);
            else if (!numeric || !format_numeric_read(o->object_type, o->name, o->type, &code)) {
                numeric = false;
                format_method(form, o->object_type, &code);
            }
            code_block(out, code.data);
            sb_printf(out, "\n\n%s", numeric ? numeric_read_doc(o->object_type, o->name) : form->doc);
        }
        break;
    case OCC_MEMBER:
        if (o->object_type.kind == TY_STRUCT && o->object_type.decl && o->object_type.decl->task_handle) {
            sb_printf(&code, "bool %s." STR_FMT, type_name(o->object_type), STR_ARG(o->name));
            code_block(out, code.data);
            sb_put(out, "\n\nRead-only operation status. isCompleted includes cancellation; a default or stale handle is cancelled. Await the handle for its declared result.");
            break;
        }
        sb_printf(&code, "%s " STR_FMT, type_name(o->type), STR_ARG(o->name));
        code_block(out, code.data);
        if (o->object_type.decl && o->object_type.decl->skin_kind) {
            const decl *d = o->object_type.decl;
            if (d->skin_kind == SKIN_MESH && str_eq_c(o->name, "defaultPose")) {
                sb_put(out, "\n\nMakes an owned pose with this model's authored rest transforms, including models without animation clips.");
            }
            if (d->skin_kind == SKIN_MESH && str_eq_c(o->name, "blendShapes")) sb_put(out, "\n\n" BLEND_SHAPES_DOC);
            if (d->skin_kind == SKIN_BLEND_SHAPE && str_eq_c(o->name, "name")) sb_put(out, "\n\nThis blend shape's original source name, empty for an unnamed one.");
            if (d->skin_kind == SKIN_BLEND_SHAPE && str_eq_c(o->name, "weight")) sb_put(out, "\n\n" BLEND_SHAPE_WEIGHT_DOC);
            for (int i = 0; i < d->skin_catalog.count; i++) {
                const skinned_member *m = &d->skin_catalog.items[i];
                if (str_eq(m->name, o->name)) {
                    sb_printf(out, "\n\nChecked %s member for %s `" STR_FMT "`.",
                              d->skin_kind == SKIN_ANIMATIONS ? "animation" : "bone",
                              m->explicit_name ? "original source name" : "required normalized source identifier", STR_ARG(m->source_name));
                    if (m->source_file.len) sb_printf(out, " Imported from `" STR_FMT "`.", STR_ARG(m->source_file));
                    break;
                }
            }
            if (d->skin_kind == SKIN_ANIMATION && str_eq_c(o->name, "duration")) sb_put(out, "\n\nThe animation's duration in seconds.");
            if (d->skin_kind == SKIN_BONE && str_eq_c(o->name, "index")) sb_put(out, "\n\n" BONE_INDEX_DOC);
            if (d->skin_kind == SKIN_ANIMATION && str_eq_c(o->name, "name")) sb_put(out, "\n\nThis animation's original source name.");
            if ((d->skin_kind == SKIN_ANIMATION || d->skin_kind == SKIN_POSE) && str_eq_c(o->name, "skeleton"))
                sb_put(out, "\n\nThis value's source skeleton. Use the actual animation skeleton when preparing RetargetMap.Create; its authored defaults are not necessarily a neutral reference pose.");
            if ((d->skin_kind == SKIN_ANIMATIONS || d->skin_kind == SKIN_BONES || d->skin_kind == SKIN_BLEND_SHAPES) && str_eq_c(o->name, "count")) sb_put(out, "\n\nHow many entries the immutable catalog has, including entries without checked names.");
        }
        if (o->object_type.decl && o->object_type.decl->query_row) {
            sb_put(out, "\n\nThe entity matched by this query row, read-only.");
        }
        if (str_eq_c(o->name, "down")) sb_put(out, "\n\nTrue on the tick it became true.");
        if (str_eq_c(o->name, "up")) sb_put(out, "\n\nTrue on the tick it became false.");
        if (o->object_type.kind == TY_STRING && str_eq_c(o->name, "length")) sb_put(out, "\n\n" TEXT_LENGTH_DOC);
        if (keyboard_text(o->object_type, o->name)) sb_put(out, "\n\n" KEYBOARD_TEXT_DOC);
        if (o->object_type.kind == TY_LIST && str_eq_c(o->name, "count")) sb_put(out, "\n\n" LIST_COUNT_DOC);
        if (o->object_type.kind == TY_ARRAY && str_eq_c(o->name, "count")) sb_put(out, "\n\n" ARRAY_COUNT_DOC);
        if ((o->object_type.kind == TY_MAP || o->object_type.kind == TY_SET) && str_eq_c(o->name, "count")) sb_put(out, "\n\n" MAP_COUNT_DOC);
        if (o->object_type.kind == TY_RECORD && o->object_type.decl && o->object_type.decl->array_of
            && str_eq_c(o->name, "count")) {
            sb_put(out, "\n\n" DEVICE_ARRAY_COUNT_DOC);
        }
        if (o->object_type.kind == TY_GRID && str_eq_c(o->name, "size")) sb_put(out, "\n\n" GRID_SIZE_FIELD_DOC);
        if ((o->object_type.kind == TY_TEXTURE || o->object_type.kind == TY_DEPTH_TEXTURE) && str_eq_c(o->name, "size"))
            sb_put(out, "\n\n" TEXTURE_SIZE_DOC);
        if (o->object_type.kind == TY_TEXTURE_ARRAY || o->object_type.kind == TY_DEPTH_TEXTURE_ARRAY) {
            if (str_eq_c(o->name, "size")) sb_put(out, "\n\n" TEXTURE_ARRAY_SIZE_DOC);
            if (str_eq_c(o->name, "count")) sb_put(out, "\n\n" TEXTURE_ARRAY_COUNT_DOC);
            if (str_eq_c(o->name, "depth")) sb_put(out, "\n\n" TEXTURE_ARRAY_DEPTH_DOC);
            if (str_eq_c(o->name, "layers")) sb_put(out, "\n\n" TEXTURE_ARRAY_LAYERS_DOC);
        }
        if (o->object_type.kind == TY_CUBEMAP && str_eq_c(o->name, "depth")) sb_put(out, "\n\n" CUBEMAP_DEPTH_DOC);
        break;
    case OCC_ATTRIBUTE: {
        static const struct {
            const char *name;
            const char *form;
            const char *doc;
        } attributes[] = {
            {"Stage", "[Stage(Stages.Phase, offset = 0)]",
             "Places this declaration in an enum phase. Phases follow the enum's declaration order; signed integer "
             "offsets order work within a phase. The enum's numeric values don't affect phase order."},
            {"Before", "[Before(DeclarationOrPhase, ...)]",
             "Runs before the named declarations, or before every declaration in the named enum phases."},
            {"After", "[After(DeclarationOrPhase, ...)]",
             "Runs after the named declarations, or after every declaration in the named enum phases."},
            {"Clamp", "[Clamp(lo, hi)]", "Keeps this input field between lo and hi. The engine applies it to every "
                                         "input, after repairing NaN and before Sanitize."},
            {"Min", "[Min(x)]", "Keeps this input field at least x, before Sanitize runs."},
            {"Max", "[Max(x)]", "Keeps this input field at most x, before Sanitize runs."},
            {"DontPredict", "[DontPredict]", "Resets this input field to its declared default on guessed ticks, before Predict runs."},
            {"Absolute", "[Absolute]", "This input field's default isn't rest, as it says where something is, "
                                       "like an aim or a pointer's place. A machine guesses another player's input by their "
                                       "last one for a while, then as if they'd let go, each field back to its default; an "
                                       "absolute field is kept."},
            {"Snap", "[Snap]", "Views see this field as it is at the latest tick, not blended between the last two: "
                               "for angles that wrap and values that jump."},
            {"Position", "[Position]", "Provisional: a float or double scalar/vector presented with linear tick interpolation and accumulated visual correction error in its own precision."},
            {"Rotation", "[Rotation]", "Provisional: float radians or a quaternion presented through the shortest rotation, with accumulated visual correction error."},
            {"NativeName", "[NativeName(\"c_function\")]",
             "The C function the extern function after it calls, or the extern system after it is, when its name isn't the declaration's own."},
            {"Name", "[Name(\"source name\")]",
             "Selects an exact original clip on an Animation asset, or names the Animation or Bone a SkinnedMesh contract field promises."},
            {"Retarget", "[" RETARGET_ATTRIBUTE_FORM "]", RETARGET_ATTRIBUTE_DOC},
            {"Channel", "[Channel(Channels.Uploads)]",
             "Puts the command after it in a channel of the game's, an enum member: a player's commands are handled in the "
             "order sent within a channel, and in no order against another channel's, so a chat line never waits behind an "
             "upload. Without it a command is in the default channel."},
            {"Unordered", "[Unordered]",
             "The command after it has no order at all: the server handles it in whichever tick it arrives, before or after "
             "commands sent earlier, exactly once."},
            {"Filter", "[Filter(Filter.Point)]",
             "How this texture is read between its cells wherever a draw or a `Sample` doesn't say: `Filter.Point` "
             "for the nearest cell, `Filter.Bilinear` (what's read without it) for the four around, blended, "
             "`Filter.Trilinear` for that and between the texture's smaller images where it's drawn smaller, "
             "`Filter.Anisotropic` for that and along what a pixel covers where it's seen at a shallow angle. It goes "
             "before an asset that's a `Texture` or a `Grid2<Color>` (alone, or a list or a map of them) and before a "
             "field that's a `Grid2<Color>`, a `Grid2<float>` or a `RenderTarget` (for its color). The `Texture` made "
             "there carries it: one kept in a field or a local, or passed to a function, is sampled the same."},
            {"LOD", "[LOD]",
             "Has this mesh's levels of detail made as the game is built: simpler versions of it over its own vertices, each "
             "about half the triangles of the one before. `[LOD(2)]` accepts a positive finite constant multiplier "
             "for the draw's pixel error tolerance, default 1: with `Draw.SetLODPixels(4)` it allows 8 pixels. "
             "Each instance picks its own level. It goes before an asset that's a "
             "`Mesh<V>` or a `SkinnedMesh<V>` (alone, or a list or a map of them). Code still reads the full mesh: "
             "`vertices` and `indices` are what they are without it. `Draw.LOD` names a level, and `Draw.LODCamera` the "
             "camera to pick through."},
            {"BlendShapes", "[BlendShapes(\"name\", \"prefix*\")]",
             "Keeps only the blend shapes of this skinned model whose source names match one of these: a name, or a "
             "pattern where `*` is any run of characters. The others are left out of the import, so the pack doesn't carry "
             "them; the vertices keep every shape at the file's default. `[BlendShapes()]` keeps none, and a pattern no "
             "shape of a file matches is fine. It goes before an asset that's a `SkinnedMesh<V>` (alone, or a list or a "
             "map of them); without it every shape is kept."},
            {"Parts", "[Parts(\"name\", \"prefix*\")]",
             "Keeps only the parts of this skinned model's file whose names match one of these: a part is a node holding a "
             "mesh (an FBX geometry helper's is its parent's), named exactly or by a pattern where `*` is any run of "
             "characters. The others' meshes and skins are left out before they're read, and their nodes with them; every "
             "bone stays. For packs of many outfits on one skeleton, like `[Parts(\"Body_LOD0\", \"Helmet_LOD0\")]`. "
             "A file none of whose parts match is refused, naming some. It goes before an asset that's a `SkinnedMesh<V>`; "
             "a humanoid profile's reference takes the same list as `\"parts\"`."},
            {"Json", "[Json(\"key\")]",
             "This field's key in JSON, where it isn't the field's name: `[Json(\"max_players\")] int maxPlayers;`. "
             "`Json.Read` fills the field from that key and `Json.Write` writes it under it. It goes before a struct's "
             "field, and no two fields of a struct have one key."},
            {"Linear", "[Linear]",
             "This Texture, TextureArray or Cubemap stores sRGB color and GPU reads return linear light. Filtering and "
             "mipmaps operate in linear light; alpha stays coverage. It goes before an asset (one, or a glob's "
             "List<Texture> or Map<string, Texture>, each element marked), a resource field, a read-only image "
             "parameter of a function or a frag's Texture source, not a local: a local that isn't mut keeps its "
             "initializer's mark, and a ?: or switch of marked images keeps it. Keep values in [Linear] fields and "
             "parameters, or borrow their source in a read-only GPU helper. Color grids and RGBA8 runtime images can initialize marked fields. Float, single-channel, "
             "depth and numeric formats have no sRGB counterpart. [Raw] and [Linear] cannot be combined."},
            {"Raw", "[Raw]",
             "This texture's pixels are numbers, not colors to draw: they're kept as the file or the grid has them, with "
             "no alpha worked into them, and a `Sample` gives them as they are. A texture of colors has no color in a "
             "pixel whose alpha is 0, which is what a mask or a lookup table kept beside an alpha can't have. It goes "
             "before an asset that's one `Texture` or one `Grid2<Color>`, or before `Texture` fields and `Grid2<Color>` "
             "fields. `[Raw] Texture` fields accept Raw Texture or Raw Grid2<Color> assets and fields, or `default`, "
             "and keep their Raw role. A frag or a vert samples them directly or through GPU sampling and metadata "
             "helpers that borrow the original source. `.size` is readable on the CPU and GPU. A glob's `List<Texture>` "
             "or `Map<string, Texture>` takes it for every image, read by element or foreach; a local that isn't "
             "`mut` keeps the role of what it's given, a `?:` or switch of Raw images keeps it, and a function or a "
             "frag takes one as a `[Raw] Texture` parameter or source. Raw textures cannot escape to ordinary Texture "
             "storage, unmarked parameters, returns, or the engine's own draws. "
             "On a Texture/Texture3D field or read-only function parameter, [Raw(float)], [Raw(float2)], [Raw(float4)] or [Raw(int)] declares "
             "the image's numeric Sample result, on a Texture, Texture3D, TextureArray or Cubemap. Typed images read "
             "the nearest cell unless a Sample names a filter: R8, Rg8, R16f, Rg16f and Rgba16f blend and read mipmaps on "
             "every device (a Texture3D has none); R32f and Rgba32f blend with Filter.Bilinear, loaded exactly and blended in the shader (a cube's "
             "faces nearest only), with no mipmaps; int images are nearest only. The role must fit their format. A grid of "
             "numbers is a Texture of its role alone: a Grid2<float> takes [Raw(float)] (or none), a Grid2<float2> [Raw(float2)], a "
             "Grid2<float4> [Raw(float4)], a Grid2<int> or Grid2<byte> [Raw(int)], as a field's value, a typed helper's "
             "argument or a typed frag's source, and each is sampled by its own name as those numbers."},
            {"Lossless", "[Lossless]",
             "Keeps this `Texture` asset's pixels exact in the pack, a byte a channel. Without it, an image whose sides are "
             "powers of two and at least 128 pixels is block-compressed as the game is built (BC1, or BC3 with alpha), "
             "`[Raw]` images too: a quarter to an eighth of the bytes, with each pixel off by a little. For numbers that "
             "must be exact, such as a lookup table or a flow map: `[Raw, Lossless]`. It goes before a `Texture` asset, "
             "alone or a glob's list or map."},
            {"Wrap", "[Wrap(Wrap.Repeat)]",
             "What a `uv` past this texture's edges reads wherever a draw or a `Sample` doesn't say: `Wrap.Clamp` "
             "(what's read without it) for the cells at the edge, `Wrap.Repeat` for the texture over again, "
             "`Wrap.Mirror` for it the other way round each time. It goes before an asset that's a `Texture` or a "
             "`Grid2<Color>` and before a field that's a `Grid2<Color>`, a `Grid2<float>` or a `RenderTarget`. The "
             "`Texture` made there carries it, wherever it's kept."},
        };
        for (size_t i = 0; i < sizeof attributes / sizeof attributes[0]; i++) {
            if (!str_eq_c(o->name, attributes[i].name)) continue;
            code_block(out, attributes[i].form);
            sb_printf(out, "\n\n%s", attributes[i].doc);
        }
        break;
    }
    case OCC_ENUM_MEMBER:
        for (int i = 0; o->decl && i < o->decl->members.count; i++) {
            const enum_member *m = &o->decl->members.items[i];
            if (!str_eq(m->name, o->name)) continue;
            sb_printf(&code, STR_FMT "." STR_FMT " = %lld", STR_ARG(o->decl->name), STR_ARG(m->name), (long long)m->number);
            code_block(out, code.data);
            sb_printf(out, "\n\nMember of enum `" STR_FMT "`.", STR_ARG(o->decl->name));
            if (enum_member_doc(o->decl, m->name)) sb_printf(out, " %s", enum_member_doc(o->decl, m->name));
        }
        break;
    case OCC_NAMESPACE: {
        sb_printf(&code, "namespace " STR_FMT, STR_ARG(o->name));
        code_block(out, code.data);
        int count = 0;
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (!d->unit || !str_eq(d->unit->ns, o->name)) continue;
            sb_printf(out, "%s`" STR_FMT "`", count++ ? ", " : "\n\nDeclares ", STR_ARG(d->name));
        }
        break;
    }
    case OCC_REPLACE:
        code_block(out, str_to_cstr(o->name));
        if (str_eq_c(o->name, "virtual")) {
            sb_put(out, "\n\nAnother package can replace this declaration, with an `override` of the same name and "
                        "parameters: the parameters' types in order, with their filters. Nothing is replaced that isn't marked.");
        } else {
            sb_put(out, "\n\nReplaces the `virtual` declaration of this name and these parameters, in another package. "
                        "It's built in that one's place: where it is in the order, with its Stage, Before and After, and "
                        "under its name, for everything that names it.");
        }
        break;
    }
    describe_replacing(o, out);
}

static const char *package_text(const decl *d)
{
    const char *package = d->unit && d->unit->src ? d->unit->src->package : NULL;
    if (!package) return "the game";
    sb text = {0};
    sb_printf(&text, "package %s", package);
    return text.data;
}

// A declaration with its type, when it's a method: "Combat.Move", "Combat.Stats.IsDead".
static const char *code_name(const decl *d)
{
    sb text = {0};
    if (d->owner) sb_printf(&text, STR_FMT "." STR_FMT, STR_ARG(d->owner->qualified), STR_ARG(d->name));
    else sb_printf(&text, STR_FMT, STR_ARG(d->qualified.len ? d->qualified : d->name));
    return text.data;
}

// What an override replaced and what replaced a declaration, after what the
// declaration is: on its name, a reference to it, and the word before it.
static void describe_replacing(const occurrence *o, sb *out)
{
    const decl *d = o->decl;
    if (!d || (o->kind != OCC_SYSTEM && o->kind != OCC_FUNCTION && o->kind != OCC_METHOD && o->kind != OCC_REPLACE)) return;
    if (!out->data) return;
    if (d->replaces) {
        sb_printf(out, "\n\nOverrides `%s` of %s: this is what's built under that name, and what was there isn't in the "
                       "build.", code_name(d->replaces), package_text(d->replaces));
    } else if (d->replaced_by) {
        sb_printf(out, "\n\n**Replaced** by %s's override: this code isn't in the build. It's still checked for errors.",
                  package_text(d->replaced_by));
    } else if (d->is_virtual && o->kind != OCC_REPLACE) {
        sb_put(out, "\n\n`virtual`: another package can replace it. Nothing does.");
    } else if (d->is_virtual) {
        sb_put(out, "\n\nNothing replaces it.");
    }
}

static const char *ordinal(const int n)
{
    static char buf[16];
    const int tens = n % 100;
    const char *suffix = tens >= 11 && tens <= 13 ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th";
    snprintf(buf, sizeof buf, "%d%s", n, suffix);
    return buf;
}

static void describe_order(const decl *d, sb *out)
{
    if (d->order_enum && d->order_member) {
        sb_printf(out, "\n\nPhase `" STR_FMT "." STR_FMT "`, offset %d.",
                  STR_ARG(d->order_enum->qualified), STR_ARG(d->order_member->name), d->order_offset);
    }
    if (d->is_handler) {
        if (!d->event) return;
        // A match event's local handlers hear it among themselves, apart from the handlers the tick runs
        const int count = d->listens ? d->event->listeners.count : d->event->handlers.count;
        decl *const *among = d->listens ? d->event->listeners.items : d->event->handlers.items;
        int index = 0;
        while (index < count && among[index] != d) index++;
        if (count < 2 || index == count) return;
        sb_printf(out, "\n\nRuns %s of %d %shandlers of `" STR_FMT "`", ordinal(index + 1), count, d->listens ? "local " : "",
                  STR_ARG(d->event->name));
        for (int i = 0; i < d->after.count; i++) {
            sb_printf(out, "%s`" STR_FMT "`", i ? ", " : ", after ", STR_ARG(d->after.items[i]->qualified));
        }
        sb_put(out, ".");
        return;
    }
    const int count = d->is_view ? A.prog->views.count : A.prog->systems.count;
    sb_printf(out, "\n\nRuns %s of %d %s", ordinal(d->index + 1), count,
              d->is_view ? "views each frame (later views draw on top)" : "systems each tick");
    for (int i = 0; i < d->after.count; i++) {
        sb_printf(out, "%s`" STR_FMT "`", i ? ", " : ", after ", STR_ARG(d->after.items[i]->qualified));
    }
    sb_put(out, ".");
    if (d->is_view || d->stage == 0) return;

    sb one = {0};
    loc one_at;
    if (system_one_thread(d, "`", d, &one, &one_at)) {
        sb_printf(out, "\n\nIts entities go one after another, on one thread: %s", one.data);
        if (one_at.line > 0) sb_printf(out, " (line %d)", one_at.line);
        sb_put(out, ".");
    } else if (system_splits(d) || system_splits_in_order(d)) {
        sb_put(out, "\n\nIts entities can go across threads.");
    }
    sb_printf(out, "\n\n**Stage %d.** ", d->stage);
    if (d->waits.count == 0) sb_put(out, "It doesn't wait for any system.");
    else sb_put(out, "It waits for:");
    for (int i = 0; i < d->waits.count; i++) {
        const system_wait *w = &d->waits.items[i];
        sb_put(out, "\n- ");
        put_decl_name(out, w->on, "`", d);
        sb_put(out, ": ");
        describe_wait(d, w, "`", out);
    }
    if (d->waits_unlisted) sb_printf(out, "\n- %d more, through those", d->waits_unlisted);
    if (d->alongside_count == 0) {
        sb_put(out, "\n\nNo other system can run at the same time.");
    } else {
        // The analysis lists the first few
        const int more = d->alongside_count - d->alongside.count;
        sb_put(out, "\n\nCan run at the same time as ");
        for (int i = 0; i < d->alongside.count; i++) {
            sb_put(out, i == 0 ? "" : i == d->alongside.count - 1 && !more ? " and " : ", ");
            put_decl_name(out, d->alongside.items[i], "`", d);
        }
        if (more) sb_printf(out, " and %d more", more);
        sb_put(out, ".");
    }
}

// ---------------------------------------------------------------------------
// Code lenses: above each system, its stage, each system it waits for and why,
// and what runs alongside it; above each local handler of a match event, when
// it hears it; above a declaration an override replaced, and the override,
// which is which; above a declaration, how many places name it; and above a
// helper, the entry points that can reach it. Each is a
// lens of its own, so the ones that name declarations go to them when clicked

static const char *package_text(const decl *d);
static const char *code_name(const decl *d);
static bool same_symbol(const occurrence *a, const occurrence *b);
static void write_entry_point_lenses(jbuf *out, int *written);

static void write_location(jbuf *out, const loc at, const int len)
{
    jb_put(out, "{\"uri\":");
    jb_string(out, A.files[at.file].uri);
    jb_put(out, ",\"range\":");
    write_range(out, at, len);
    jb_put(out, "}");
}

// A place in a .tweaks file, which isn't one of the analysis's files (tweaks_read reads it from disk)
static void write_tweaks_location(jbuf *out, const char *path, const loc at, const int len)
{
    jb_put(out, "{\"uri\":");
    sb uri = {0};
    sb_put(&uri, path[0] == '/' ? "file://" : "file:///");
    for (const char *ch = path; *ch; ch++) {
        const unsigned char u = (unsigned char)*ch;
        if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || strchr("/-._~:", u)) sb_putn(&uri, ch, 1);
        else sb_printf(&uri, "%%%02X", u);
    }
    jb_string(out, uri.data);
    // Its columns as the file's bytes: no analysed text to count UTF-16 by, and a tweak's name is ASCII
    jb_printf(out, ",\"range\":{\"start\":{\"line\":%d,\"character\":%d},\"end\":{\"line\":%d,\"character\":%d}}}",
              at.line - 1, at.col - 1, at.line - 1, at.col - 1 + len);
}

// A lens with `title` over the name at `at`, up to what its click does.
static void open_lens(jbuf *out, int *written, const loc at, const int len, const char *title)
{
    if ((*written)++) jb_put(out, ",");
    jb_put(out, "{\"range\":");
    write_range(out, at, len);
    jb_put(out, ",\"command\":{\"title\":");
    jb_string(out, title);
}

// A lens with `title` above `d`'s name. It only says: it runs no command.
static void write_lens(jbuf *out, int *written, const decl *d, const char *title)
{
    open_lens(out, written, d->at, d->name.len, title);
    jb_put(out, ",\"command\":\"\"}}");
}

// The editor's own command, as VS Code names it and LSP4IJ implements it, from the name at `at`: the
// document, the position, and then the places, which the caller lists and closes.
static void open_lens_command(jbuf *out, const char *command, const loc at)
{
    jb_printf(out, ",\"command\":\"%s\",\"arguments\":[", command);
    jb_string(out, A.files[at.file].uri);
    jb_put(out, ",");
    write_position(out, at);
    jb_put(out, ",[");
}

// A lens with `title` above `d`'s name, which goes to `to` when clicked: there, for one, and for several
// a list of them to pick from.
static void write_lens_to(jbuf *out, int *written, const decl *d, const char *title, decl *const *to, const int count)
{
    open_lens(out, written, d->at, d->name.len, title);
    open_lens_command(out, "editor.action.goToLocations", d->at);
    for (int i = 0; i < count; i++) {
        if (i) jb_put(out, ",");
        write_location(out, to[i]->at, to[i]->name.len);
    }
    jb_printf(out, "],\"%s\"]}}", count == 1 ? "goto" : "peek");
}

// Whether a declaration nothing names says so, "0 references": what code has to name to use. Not what
// the engine runs or reads by itself, where none is the usual: a system, view or handler (which only
// [Before] and [After] name), the input, a scene, an operator, a type's Interpolate.
static bool unused_is_said(const occurrence *o)
{
    const decl *d = o->decl;
    switch (o->kind) {
    case OCC_SYSTEM: return is_shader(d);
    case OCC_TYPE: return d->kind != DECL_INPUT && !d->is_scene;
    case OCC_FUNCTION:
    case OCC_METHOD: return !d->is_operator && !d->is_interpolate;
    default: return true;
    }
}

static bool reference_lens_kind(const occ_kind kind)
{
    return kind == OCC_TYPE || kind == OCC_SYSTEM || kind == OCC_FUNCTION || kind == OCC_METHOD || kind == OCC_CONST;
}

// Reference lenses have declaration-backed symbols. Routines and systems
// share their virtual declaration's identity, as same_symbol does.
static const decl *reference_lens_symbol(const occurrence *o)
{
    return o->kind == OCC_SYSTEM || o->kind == OCC_FUNCTION || o->kind == OCC_METHOD ? replaced_or_self(o->decl) : o->decl;
}

static int reference_lens_key_order(const occurrence *a, const occurrence *b)
{
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    const uintptr_t x = (uintptr_t)reference_lens_symbol(a), y = (uintptr_t)reference_lens_symbol(b);
    return x < y ? -1 : x > y;
}

static int reference_lens_order(const void *left, const void *right)
{
    const occurrence *const *a = left, *const *b = right;
    const int order = reference_lens_key_order(*a, *b);
    // Occurrences are in source order in one stable array: keep locations in
    // their existing order within each symbol's group.
    return order ? order : *a < *b ? -1 : *a > *b;
}

// "3 references" above each declaration of the document, which lists them when clicked.
static void write_reference_lenses(jbuf *out, int *written)
{
    const occurrence **uses = A.occs.count ? malloc(sizeof(*uses) * (size_t)A.occs.count) : NULL;
    if (A.occs.count && !uses) abort();
    int use_count = 0;
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!o->declaration && o->decl && reference_lens_kind(o->kind)) uses[use_count++] = o;
    }
    if (use_count > 1) qsort(uses, (size_t)use_count, sizeof(*uses), reference_lens_order);
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!o->declaration || o->at.file != A.doc || !o->decl || o->decl->builtin) continue;
        if (!reference_lens_kind(o->kind)) continue;
        int first = 0, end = use_count;
        while (first < end) {
            const int middle = first + (end - first) / 2;
            if (reference_lens_key_order(uses[middle], o) < 0) first = middle + 1;
            else end = middle;
        }
        end = first;
        int count = 0;
        while (end < use_count && reference_lens_key_order(uses[end], o) == 0) count += same_symbol(o, uses[end++]);
        if (count == 0 && !unused_is_said(o)) continue;
        char title[32]; // An int's decimal count and " references", including the NUL
        snprintf(title, sizeof title, "%d reference%s", count, count == 1 ? "" : "s");
        open_lens(out, written, o->at, o->len, title);
        if (count == 0) {
            jb_put(out, ",\"command\":\"\"}}");
            continue;
        }
        open_lens_command(out, "editor.action.showReferences", o->at);
        int listed = 0;
        for (int k = first; k < end; k++) {
            const occurrence *use = uses[k];
            if (!same_symbol(o, use)) continue;
            if (listed++) jb_put(out, ",");
            write_location(out, use->at, use->len);
        }
        jb_put(out, "]]}}");
    }
    free(uses);
}

// What code reads and writes of every entity's through its World and its
// queries, for the line above it: "World/query: reads Body; writes Health",
// after `before`. False, with nothing written, when it reaches none.
static bool put_world_lens(sb *title, const decl *d, const char *before)
{
    sb reads = {0};
    sb writes = {0};
    const int read_count = world_use_names(d, false, "", d, &reads);
    const int write_count = world_use_names(d, true, "", d, &writes);
    sb started = {0};
    const int before_count = previous_read_names(d, "", d, &started);
    if (read_count + write_count + before_count == 0) return false;
    if (read_count + write_count == 0) { // Only the tick's start
        sb_printf(title, "%s%s: reads %s as the tick started", before, d->previous_read_at.line ? "World/query" : "Query", started.data);
        return true;
    }
    bool world = false;
    bool query = false;
    for (int i = 0; i < d->params.count; i++) {
        world |= d->params.items[i].type.kind == TY_WORLD;
        query |= d->params.items[i].mode == PARAM_QUERY;
    }
    sb_printf(title, "%s%s", before, world && query ? "World/query: " : query ? "Query: " : "World: ");
    if (read_count) sb_printf(title, "reads %s", reads.data);
    if (read_count && write_count) sb_put(title, "; ");
    if (write_count) sb_printf(title, "writes %s", writes.data);
    if (before_count) sb_printf(title, "; reads %s as the tick started", started.data);
    return true;
}

typedef struct loop_lenses {
    jbuf *out;
    int *written;
} loop_lenses;

// "indexed by b.other.position.x, ..." or "not indexed: <why>" above a loop that skips rows.
static void write_loop_lens(void *user, const decl *code, const stmt *loop)
{
    (void)code;
    const loop_lenses *lenses = user;
    if (loop->at.file != A.doc) return;
    open_lens(lenses->out, lenses->written, loop->at, loop->kind == S_PARALLEL ? 8 : 7, loop_index_summary(loop));
    jb_put(lenses->out, ",\"command\":\"\"}}");
}

void analysis_code_lenses(jbuf *out)
{
    // Lens builders only read the analysis. Their strings are copied into
    // the heap-owned JSON buffer before these temporary allocations go away.
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; i < A.prog->systems.count; i++) {
        const decl *d = A.prog->systems.items[i];
        if (d->at.file != A.doc || d->stage == 0) continue;
        sb title = {0};
        sb_printf(&title, "stage %d", d->stage);
        if (d->extern_system) sb_put(&title, " \u00B7 in C"); // Scheduled by what it declares: its code isn't read
        put_world_lens(&title, d, " \u00B7 "); // Access to every entity's, which its signature doesn't say
        if (d->alongside_count == 0 && A.prog->systems.count > 1) sb_put(&title, " \u00B7 nothing runs alongside");
        if (system_splits(d) || system_splits_in_order(d)) sb_put(&title, " · its entities go across threads");
        write_lens(out, &written, d, title.data);
        // What keeps a per-entity system's entities on one thread, and the place in its code
        sb one = {0};
        loc one_at;
        sb_put(&one, "on one thread: ");
        if (system_one_thread(d, "", d, &one, &one_at)) {
            if (one_at.line <= 0) {
                write_lens(out, &written, d, one.data);
            } else {
                open_lens(out, &written, d->at, d->name.len, one.data);
                open_lens_command(out, "editor.action.goToLocations", d->at);
                write_location(out, one_at, 1);
                jb_put(out, "],\"goto\"]}}");
            }
        }
        for (int k = 0; k < d->waits.count; k++) {
            const system_wait *w = &d->waits.items[k];
            if (w->through) continue; // Shown on the system it goes through
            sb wait = {0};
            sb_put(&wait, "after ");
            put_decl_name(&wait, w->on, "", d);
            sb_put(&wait, ": ");
            describe_wait(d, w, "", &wait);
            write_lens_to(out, &written, d, wait.data, (decl *const[]){(decl *)w->on}, 1);
        }
        if (d->alongside_count > 0) {
            sb alongside = {0};
            sb_put(&alongside, "alongside ");
            const int shown = d->alongside.count > 3 ? 3 : d->alongside.count;
            for (int k = 0; k < shown; k++) {
                if (k) sb_put(&alongside, ", ");
                put_decl_name(&alongside, d->alongside.items[k], "", d);
            }
            if (d->alongside_count > shown) sb_printf(&alongside, " and %d more", d->alongside_count - shown);
            write_lens_to(out, &written, d, alongside.data, d->alongside.items, d->alongside.count);
        }
    }
    // A tweak a .tweaks file gives another value: what it gives, which a click opens there
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (!d->is_tweak || !d->tweaked_text || !d->tweaked_file || d->at.file != A.doc) continue;
        const char *file = d->tweaked_file;
        for (const char *ch = d->tweaked_file; *ch; ch++) {
            if (*ch == '/') file = ch + 1;
        }
        sb title = {0};
        sb_printf(&title, "%s: %s", file, d->tweaked_text);
        open_lens(out, &written, d->at, d->name.len, title.data);
        open_lens_command(out, "editor.action.goToLocations", d->at);
        // The name it gives the value under
        const int named = (d->unit && d->unit->ns.len ? d->unit->ns.len + 1 : 0) + d->name.len;
        if (d->tweaked_at.file >= 0 && d->tweaked_at.file < A.file_count) write_location(out, d->tweaked_at, named);
        else write_tweaks_location(out, d->tweaked_file, d->tweaked_at, named);
        jb_put(out, "],\"goto\"]}}");
    }
    loop_lenses lenses = {out, &written};
    each_guarded_loop(A.prog, write_loop_lens, &lenses);
    // A view's access to every entity's, which its signature doesn't say either
    for (int i = 0; i < A.prog->views.count; i++) {
        const decl *d = A.prog->views.items[i];
        sb title = {0};
        if (d->at.file == A.doc && put_world_lens(&title, d, "")) write_lens(out, &written, d, title.data);
    }
    // What replaces a virtual declaration, above it, and what an override replaces
    for (int i = 0; i < A.prog->replaced.count; i++) {
        const decl *v = A.prog->replaced.items[i];
        const decl *o = v->replaced_by;
        if (v->at.file == A.doc) {
            sb title = {0};
            sb_printf(&title, "replaced by %s: not in the build", package_text(o));
            write_lens_to(out, &written, v, title.data, (decl *const[]){(decl *)o}, 1);
        }
        if (o->at.file == A.doc) {
            sb title = {0};
            sb_printf(&title, "replaces %s of %s", code_name(v), package_text(v));
            write_lens_to(out, &written, o, title.data, (decl *const[]){(decl *)v}, 1);
        }
    }
    // The program's handlers rather than each event's listeners, which the
    // checker only lists once the game has no errors
    for (int i = 0; i < A.prog->handlers.count; i++) {
        const decl *h = A.prog->handlers.items[i];
        if (h->at.file != A.doc || !h->event) continue;
        sb title = {0};
        if (!h->listens) {
            if (put_world_lens(&title, h, "")) write_lens(out, &written, h, title.data);
            continue;
        }
        sb_put(&title, "hears ");
        put_decl_name(&title, h->event, "", h);
        sb_put(&title, h->listens_verified ? " once the server confirmed it" : " at the start of a frame");
        put_world_lens(&title, h, " \u00B7 ");
        if (h->event->builtin) write_lens(out, &written, h, title.data); // The engine's own: nowhere to go
        else write_lens_to(out, &written, h, title.data, (decl *const[]){h->event}, 1);
    }
    write_reference_lenses(out, &written);
    write_entry_point_lenses(out, &written);
    jb_put(out, "]");
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Quick fixes

static loc type_start(const param *p)
{
    return p->type_qual_at.line > 0 ? p->type_qual_at : p->type_at;
}

// Where a parameter's `mut` goes, and what follows one it has: its `verified`
// (`mut verified Target target`), or its type.
static loc mut_end(const param *p)
{
    return p->verified_at.line > 0 ? p->verified_at : type_start(p);
}

static void write_edit_range(jbuf *out, const loc start, const loc end)
{
    jb_put(out, "{\"start\":");
    write_position(out, start);
    jb_put(out, ",\"end\":");
    write_position(out, end);
    jb_put(out, "}");
}

// The text of line `line` (1-based) of the document, without its line break.
static str doc_line(const int line)
{
    if (line < 1 || line > DOC->lines.count) return (str){"", 0};
    const char *start = DOC->lines.items[line - 1];
    const char *end = start;
    const char *text_end = DOC->src.text + DOC->src.len;
    while (end < text_end && *end != '\n') end++;
    if (end > start && end[-1] == '\r') end--;
    return (str){start, (int)(end - start)};
}

static bool blank_line(const int line)
{
    const str text = doc_line(line);
    for (int i = 0; i < text.len; i++) {
        if (!isspace((unsigned char)text.ptr[i])) return false;
    }
    return true;
}

static bool comment_line(const int line)
{
    str text = doc_line(line);
    while (text.len > 0 && isspace((unsigned char)text.ptr[0])) {
        text.ptr++;
        text.len--;
    }
    return text.len >= 2 && text.ptr[0] == '/' && text.ptr[1] == '/';
}

static bool can_create_files = true;

void analysis_set_can_create_files(const bool can)
{
    can_create_files = can;
}

// Refactoring: moves a type, function, frag or vert into a file of its own,
// named after it, next to this one. A game is every .tide file in its folder,
// so the program stays the same. Systems and views stay put: moving one would
// change the order they run in, which follows the files.
static void move_to_file_action(const int line, jbuf *out, int *written)
{
    for (int i = 0; can_create_files && i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (d->builtin || d->at.file != A.doc || d->kind == DECL_SYSTEM || d->kind == DECL_CONST) continue;
        if (d->is_override) continue; // It's where its package has it, and names what it replaces from there
        // Its lines: the attributes and comments just above it, to its closing brace.
        int first = d->at.line;
        for (int a = 0; a < d->attributes.count; a++) {
            if (d->attributes.items[a].at.line < first) first = d->attributes.items[a].at.line;
        }
        while (first > 1 && comment_line(first - 1)) first--;
        const int last = d->end.line > 0 ? d->end.line : d->at.line;
        if (line + 1 < first || line + 1 > last) continue;

        // Beside this file: file:///D:/game/main.tide -> file:///D:/game/Health.tide
        const char *uri = DOC->uri;
        const char *slash = strrchr(uri, '/');
        if (!slash) return;
        sb target = {0};
        sb_printf(&target, "%.*s/" STR_FMT ".tide", (int)(slash - uri), uri, STR_ARG(d->name));
        if (strcmp(target.data, uri) == 0) return; // Already in its own file
        for (int f = 0; f < A.file_count; f++) {
            if (A.files[f].uri && strcmp(A.files[f].uri, target.data) == 0) return; // Taken
        }

        // The new file: this file's namespace and usings, then the declaration.
        sb text = {0};
        const unit *u = d->unit;
        if (u && u->ns.len > 0) sb_printf(&text, "namespace " STR_FMT ";\n", STR_ARG(u->ns));
        for (int k = 0; u && k < u->usings.count; k++) sb_printf(&text, "using " STR_FMT ";\n", STR_ARG(u->usings.items[k]));
        if (text.len > 0) sb_put(&text, "\n");
        const int indent = u ? u->decl_col - 1 : 0; // In a namespace block: the new file has it at column 1
        for (int l = first; l <= last; l++) {
            str line_text = doc_line(l);
            for (int k = 0; k < indent && line_text.len > 0 && line_text.ptr[0] == ' '; k++) {
                line_text.ptr++;
                line_text.len--;
            }
            sb_putn(&text, line_text.ptr, (size_t)line_text.len);
            sb_put(&text, "\n");
        }
        // What's left here: no double blank line where it was.
        int remove_to = last + 1;
        if (blank_line(remove_to) && (first == 1 || blank_line(first - 1))) remove_to++;

        if ((*written)++) jb_put(out, ",");
        sb title = {0};
        sb_printf(&title, "Move '" STR_FMT "' to " STR_FMT ".tide", STR_ARG(d->name), STR_ARG(d->name));
        jb_put(out, "{\"title\":");
        jb_string(out, title.data);
        jb_put(out, ",\"kind\":\"refactor.move\",\"edit\":{\"documentChanges\":[{\"kind\":\"create\",\"uri\":");
        jb_string(out, target.data);
        jb_put(out, ",\"options\":{\"overwrite\":false,\"ignoreIfExists\":false}},{\"textDocument\":{\"uri\":");
        jb_string(out, target.data);
        jb_put(out, ",\"version\":null},\"edits\":[{\"range\":");
        write_edit_range(out, (loc){1, 1, A.doc}, (loc){1, 1, A.doc});
        jb_put(out, ",\"newText\":");
        jb_string(out, text.data);
        jb_put(out, "}]},{\"textDocument\":{\"uri\":");
        jb_string(out, uri);
        jb_put(out, ",\"version\":null},\"edits\":[{\"range\":");
        write_edit_range(out, (loc){first, 1, A.doc}, (loc){remove_to, 1, A.doc});
        jb_put(out, ",\"newText\":\"\"}]}]}}");
        return;
    }
}

// Where text added at the end of the document goes, and what comes before it
// so a declaration there stands apart from what's above.
static loc doc_end(const char **separator)
{
    const int last = DOC->lines.count > 0 ? DOC->lines.count : 1;
    const bool ends_with_newline = DOC->src.len > 0 && DOC->src.text[DOC->src.len - 1] == '\n';
    *separator = DOC->src.len == 0 ? "" : ends_with_newline ? "\n" : "\n\n";
    return (loc){last, doc_line(last).len + 1, A.doc};
}

// A parameter name for an argument of a function to create: the name of what's
// passed (unit.stats: stats), or its type's (Stats: stats, float: value).
static void argument_name(const expr *arg, sb *out)
{
    if (arg->kind == E_NAME) {
        sb_printf(out, STR_FMT, STR_ARG(arg->name));
    } else if (arg->kind == E_MEMBER && arg->field) {
        sb_printf(out, STR_FMT, STR_ARG(arg->member));
    } else if (arg->type.decl) {
        const str name = arg->type.decl->name;
        sb_printf(out, "%c%.*s", tolower((unsigned char)name.ptr[0]), name.len - 1, name.ptr + 1);
    } else {
        sb_put(out, "value");
    }
}

static loc token_end(const token *t)
{
    return (loc){t->at.line, t->at.col + token_len(t), t->at.file};
}

// An Entity, LocalEntity or legacy Pixel parameter: removes it, with the comma between it
// and its neighbor, and writes `this` where the code uses it.
static void use_this_action(const param *p, jbuf *out, int *written)
{
    const int first = token_at(p->at);
    const int name = token_at(p->name_at);
    if (first < 0 || name < 0) return;
    const token *toks = DOC->toks;
    loc start = p->at;
    loc end = token_end(&toks[name]);
    if (toks[name + 1].kind == T_COMMA) {
        end = toks[name + 2].at; // Up to the next parameter
    } else if (first > 1 && toks[first - 1].kind == T_COMMA) {
        start = token_end(&toks[first - 2]); // From the end of the one before
    }
    if ((*written)++) jb_put(out, ",");
    sb title = {0};
    sb_printf(&title, "Use 'this' instead of '" STR_FMT "'", STR_ARG(p->name));
    jb_put(out, "{\"title\":");
    jb_string(out, title.data);
    jb_put(out, ",\"kind\":\"quickfix\",\"isPreferred\":true,\"edit\":{\"changes\":{");
    jb_string(out, A.files[A.doc].uri);
    jb_put(out, ":[{\"range\":");
    write_edit_range(out, start, end);
    jb_put(out, ",\"newText\":\"\"}");
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (o->kind != OCC_PARAM || o->param != p || o->declaration || o->at.file != A.doc) continue;
        jb_put(out, ",{\"range\":");
        write_range(out, o->at, o->len);
        jb_put(out, ",\"newText\":\"this\"}");
    }
    jb_put(out, "]}}}");
}

static const diagnostic *diagnostic_at(const loc at)
{
    for (int i = 0; i < A.diags.count; i++) {
        if (loc_cmp(A.diags.items[i].at, at) == 0) return &A.diags.items[i];
    }
    return NULL;
}

// A quick fix that replaces `start` to `end` in the document with `text`, and
// fixes `d`, if it says which diagnostic.
static void quick_fix(jbuf *out, int *written, const char *title, const bool preferred, const diagnostic *d,
                      const loc start, const loc end, const char *text)
{
    if ((*written)++) jb_put(out, ",");
    jb_put(out, "{\"title\":");
    jb_string(out, title);
    jb_printf(out, ",\"kind\":\"quickfix\",\"isPreferred\":%s", preferred ? "true" : "false");
    if (d) {
        jb_put(out, ",\"diagnostics\":[");
        write_diagnostic(out, d);
        jb_put(out, "]");
    }
    jb_put(out, ",\"edit\":{\"changes\":{");
    jb_string(out, A.files[A.doc].uri);
    jb_put(out, ":[{\"range\":");
    write_edit_range(out, start, end);
    jb_put(out, ",\"newText\":");
    jb_string(out, text);
    jb_put(out, "}]}}}");
}

typedef struct text_edit {
    loc start;
    loc end;
    const char *text;
} text_edit;

typedef VEC(text_edit) text_edits;

static void quick_fix_edits(jbuf *out, int *written, const char *title, const bool preferred, const diagnostic *d,
                            const text_edits *edits)
{
    if ((*written)++) jb_put(out, ",");
    jb_put(out, "{\"title\":");
    jb_string(out, title);
    jb_printf(out, ",\"kind\":\"quickfix\",\"isPreferred\":%s", preferred ? "true" : "false");
    if (d) {
        jb_put(out, ",\"diagnostics\":[");
        write_diagnostic(out, d);
        jb_put(out, "]");
    }
    jb_put(out, ",\"edit\":{\"changes\":{");
    int files = 0;
    for (int file = 0; file < A.file_count; file++) {
        int in_file = 0;
        for (int i = 0; i < edits->count; i++) {
            const text_edit *e = &edits->items[i];
            if (e->start.file != file) continue;
            if (in_file++ == 0) {
                if (files++) jb_put(out, ",");
                jb_string(out, A.files[file].uri);
                jb_put(out, ":[");
            } else {
                jb_put(out, ",");
            }
            jb_put(out, "{\"range\":");
            write_edit_range(out, e->start, e->end);
            jb_put(out, ",\"newText\":");
            jb_string(out, e->text);
            jb_put(out, "}");
        }
        if (in_file) jb_put(out, "]");
    }
    jb_put(out, "}}}");
}

static loc expr_start(const expr *e);
static loc expr_end(const expr *e);
static const unit *doc_unit(void);
static bool visible_by_name(const decl *d);

// A failable call's or a T?'s value that nothing handles: carry on with its
// default (`!`), or in a function that fails with the same error, pass it on
// (`try`), as the checker's note says.
static void unwrap_actions(const fix *f, jbuf *out, int *written)
{
    const diagnostic *d = diagnostic_at(f->at);
    const loc end = expr_end(f->call);
    quick_fix(out, written, "Carry on with the default if there's none: add '!'", true, d, end, end, "!");
    if (!f->method) return;
    sb title = {0};
    sb_printf(&title, "Pass the error on to the caller of '" STR_FMT "': add 'try'", STR_ARG(f->method->name));
    const loc start = expr_start(f->call);
    quick_fix(out, written, title.data, false, d, start, start, "try ");
}

// A local nothing reads, as the checker's note says: its declaration goes, or
// when its value is a call that does something, only the local does and the
// call stays, a statement of its own.
static void unused_local_action(const fix *f, jbuf *out, int *written)
{
    const stmt *s = f->local;
    const token *toks = DOC->toks;
    const int first = token_at(s->at);
    const int name = token_at(s->name_at);
    if (first < 0 || name < 0 || name + 2 >= DOC->tok_count || toks[name + 1].kind != T_ASSIGN) return;
    const diagnostic *d = diagnostic_at(f->at);
    sb title = {0};
    if (f->kind == FIX_KEEP_CALL) {
        sb_printf(&title, "Keep the call, without '" STR_FMT "'", STR_ARG(s->name));
        quick_fix(out, written, title.data, true, d, s->at, toks[name + 2].at, "");
        return;
    }
    // The ';' that ends it: its value has no other outside brackets
    int last = name + 2;
    for (int depth = 0; last < DOC->tok_count; last++) {
        const tok_kind k = toks[last].kind;
        if (k == T_EOF || (k == T_SEMI && depth == 0)) break;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if (k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) depth--;
    }
    if (last >= DOC->tok_count || toks[last].kind != T_SEMI) return;
    // Only a statement of a block: the body of an `if` without braces has to stay a statement
    const tok_kind before = first > 0 ? toks[first - 1].kind : T_EOF;
    if (before != T_LBRACE && before != T_RBRACE && before != T_SEMI && before != T_COLON) return;
    loc start = s->at;
    loc end = token_end(&toks[last]);
    const str first_line = doc_line(start.line);
    const str last_line = doc_line(end.line);
    bool alone = true; // On its lines: they go with it
    for (int i = 0; i < start.col - 1 && i < first_line.len; i++) alone &= isspace((unsigned char)first_line.ptr[i]) != 0;
    for (int i = end.col - 1; i < last_line.len; i++) alone &= isspace((unsigned char)last_line.ptr[i]) != 0;
    if (alone && end.line < DOC->lines.count) {
        start = (loc){start.line, 1, A.doc};
        end = (loc){end.line + 1, 1, A.doc};
    } else {
        while (end.col - 1 < last_line.len && last_line.ptr[end.col - 1] == ' ') end.col++;
    }
    sb_printf(&title, "Remove '" STR_FMT "'", STR_ARG(s->name));
    quick_fix(out, written, title.data, true, d, start, end, "");
}

// "did you mean" in a diagnostic, as the checker suggested it: the name meant
// in the place of the one written.
static void suggestion_actions(const int start_line, const int end_line, jbuf *out, int *written)
{
    for (int i = 0; i < A.diags.count; i++) {
        const diagnostic *d = &A.diags.items[i];
        if (d->fix_len == 0 || d->fix_at.file != A.doc || d->at.line - 1 < start_line || d->at.line - 1 > end_line) continue;
        sb title = {0};
        if (d->fix.len > 0) {
            sb_printf(&title, "Change to '" STR_FMT "'", STR_ARG(d->fix));
        } else { // What's written goes: a word, with the space after it
            const char *text = DOC->lines.items[d->fix_at.line - 1] + d->fix_at.col - 1;
            int len = d->fix_len;
            while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == '\t')) len--;
            sb_printf(&title, "Remove '%.*s'", len, text);
        }
        const loc end = {d->fix_at.line, d->fix_at.col + d->fix_len, d->fix_at.file};
        quick_fix(out, written, title.data, true, d, d->fix_at, end, str_to_cstr(d->fix));
    }
}

// An unknown name that another namespace declares: write it with its
// namespace, or add a `using` for it.
static void namespace_actions(const int start_line, const int end_line, jbuf *out, int *written)
{
    const unit *u = doc_unit();
    for (int i = 0; i < A.diags.count; i++) {
        const diagnostic *d = &A.diags.items[i];
        if (d->severity != DIAG_ERROR || d->at.file != A.doc) continue;
        if (d->at.line - 1 < start_line || d->at.line - 1 > end_line) continue;
        A.from = d->at; // In a namespace block, what the block can name
        const int t = token_at(d->at);
        if (t < 0 || DOC->toks[t].kind != T_IDENT || (t > 0 && DOC->toks[t - 1].kind == T_DOT)) continue;
        // The name means something there already: the error's about something else. A type nothing
        // resolved is shown as the declaration of that name wherever it is, which is what's offered here.
        bool known = false;
        for (int k = 0; k < A.occs.count && !known; k++) {
            const occurrence *o = &A.occs.items[k];
            known = loc_cmp(o->at, d->at) == 0 && !(o->kind == OCC_TYPE && o->decl && !o->decl->builtin && !visible_by_name(o->decl));
        }
        const str name = DOC->toks[t].text;
        VEC(str) offered = {0};
        for (int k = 0; !known && k < A.prog->decls.count; k++) {
            const decl *other = A.prog->decls.items[k];
            if (other->builtin || !other->unit || other->unit->ns.len == 0 || !str_eq(other->name, name)) continue;
            if (visible_by_name(other)) continue;
            bool repeated = false;
            for (int j = 0; j < offered.count; j++) repeated |= str_eq(offered.items[j], other->unit->ns);
            if (repeated) continue;
            vec_push(offered, other->unit->ns);
        }
        for (int k = 0; k < offered.count; k++) {
            const str ns = offered.items[k];
            sb title = {0};
            sb text = {0};
            sb_printf(&text, STR_FMT "." STR_FMT, STR_ARG(ns), STR_ARG(name));
            sb_printf(&title, "Write '%s'", text.data);
            const loc end = {d->at.line, d->at.col + name.len, d->at.file};
            quick_fix(out, written, title.data, false, d, d->at, end, text.data);
            // After the file's usings, or its namespace, or at its top
            int line = 1;
            const char *after = "\n";
            for (int j = 0; u && j < u->using_at.count; j++) {
                if (u->using_at.items[j].line >= line) line = u->using_at.items[j].line + 1;
            }
            if (u && u->using_at.count == 0 && u->ns.len > 0) line = u->ns_at.line + 1;
            if (u && (u->using_at.count > 0 || u->ns.len > 0)) after = "";
            sb using_text = {0};
            sb title_using = {0};
            sb_printf(&using_text, "using " STR_FMT ";\n%s", STR_ARG(ns), after);
            sb_printf(&title_using, "Add 'using " STR_FMT ";'", STR_ARG(ns));
            const loc at = {line, 1, A.doc};
            quick_fix(out, written, title_using.data, offered.count == 1, d, at, at, using_text.data);
        }
    }
    A.from = (loc){0};
}

// An `out` parameter read before it's assigned, as the checker's note says:
// its default as the function starts, which keeps what its calls write, or
// the parameter as `mut`, to read what the caller has, with the word gone
// from every call. The second isn't offered where a call declares the
// variable there (`out var x`, `out _`), which a `mut` parameter can't take.
// What fills an `out` parameter where the code has nothing to give: its type's
// default, or for a frag's color white, which is what `mut Color color` started as.
// A vert's place is where the engine would have put its vertex.
static const char *filler(const decl *code, const param *p)
{
    if (is_shader(code) && p->place) return "this.clip";
    if (is_shader(code) && code->is_frag) {
        if (p->type.kind == TY_FLOAT || p->type.kind == TY_INT) return "0";
        if (p->type.kind == TY_FLOAT2) return "float2(0)";
        if (p->type.kind == TY_FLOAT4) return "float4(0)";
    }
    return is_shader(code) && code->is_frag && p->type.kind == TY_COLOR ? "Color.white" : "default";
}

static void assign_first_actions(const fix *f, jbuf *out, int *written)
{
    const param *p = f->param;
    const decl *m = f->method;
    const diagnostic *d = diagnostic_at(f->at);
    const int open = m->body && m->body->at.file == A.doc ? token_at(m->body->at) : -1;
    if (open >= 0 && open + 1 < DOC->tok_count) {
        const token *next = &DOC->toks[open + 1]; // The body's first statement
        sb title = {0};
        sb text = {0};
        const char *value = filler(m, p);
        if (is_shader(m)) sb_printf(&title, "Write '" STR_FMT " = %s;' first", STR_ARG(p->name), value);
        else sb_printf(&title, "Assign '" STR_FMT " = %s;' first", STR_ARG(p->name), value);
        if (next->at.line > m->body->at.line) { // On a line of its own, as far in as the statement after it
            const str line = doc_line(next->at.line);
            const int indent = next->at.col - 1 < line.len ? next->at.col - 1 : line.len;
            sb_printf(&text, "%.*s" STR_FMT " = %s;\n", indent, line.ptr, STR_ARG(p->name), value);
            const loc at = {next->at.line, 1, A.doc};
            quick_fix(out, written, title.data, true, d, at, at, text.data);
        } else {
            sb_printf(&text, STR_FMT " = %s; ", STR_ARG(p->name), value);
            quick_fix(out, written, title.data, true, d, next->at, next->at, text.data);
        }
    }
    if (p->out_at.line == 0 || is_shader(m)) return; // What a frag or a vert writes is `out`, and nothing else
    const int k = (int)(p - m->params.items);
    text_edits edits = {0};
    const text_edit word = {p->out_at, {p->out_at.line, p->out_at.col + 3, p->out_at.file}, "mut"};
    vec_push(edits, word);
    int calls = 0;
    for (int i = 0; i < A.calls.count; i++) {
        const expr *call = A.calls.items[i];
        if ((call->call != CALL_FUNCTION && call->call != CALL_METHOD && call->call != CALL_EFFECT) || call->method != m || k >= call->args.count) continue;
        const expr *arg = call->args.items[k];
        if (!arg->is_out) continue; // Wrong already, and said so
        if (arg->out_local) return; // It makes the variable there
        const int t = token_at(arg->out_at);
        if (t < 0 || t + 1 >= A.files[arg->out_at.file].tok_count) return;
        const text_edit gone = {arg->out_at, A.files[arg->out_at.file].toks[t + 1].at, ""};
        vec_push(edits, gone);
        calls++;
    }
    sb title = {0};
    sb_printf(&title, "Take '" STR_FMT "' as 'mut'%s", STR_ARG(p->name), calls == 0 ? "" : calls == 1 ? ", at its call too" : ", at its calls too");
    quick_fix_edits(out, written, title.data, false, d, &edits);
}

// Where a declaration's header starts: its first word, before its name (`system`,
// `local`, a function's type), past a handler's trigger.
static loc header_start(const decl *d)
{
    const afile *f = &A.files[d->at.file];
    int i = token_at(d->at);
    if (i < 0) return (loc){0, 0, 0};
    int depth = 0;
    while (i > 0) {
        const tok_kind k = f->toks[i - 1].kind;
        if (k == T_RPAREN) depth++;
        else if (k == T_LPAREN) depth--;
        else if (depth == 0 && (k == T_RBRACE || k == T_SEMI || k == T_RBRACKET || k == T_LBRACE)) break;
        i--;
    }
    return f->toks[i].at;
}

// `virtual` before the declaration an override names, which may be in another
// file, or `override` before one that repeats a virtual declaration.
static void replace_word_action(const fix *f, jbuf *out, int *written)
{
    const decl *d = f->method;
    const loc start = header_start(d);
    if (start.line == 0) return;
    const bool virtual = f->kind == FIX_ADD_VIRTUAL;
    text_edits edits = {0};
    vec_push(edits, ((text_edit){start, start, virtual ? "virtual " : "override "}));
    sb title = {0};
    if (virtual) sb_printf(&title, "Mark '" STR_FMT "' virtual", STR_ARG(d->name));
    else sb_printf(&title, "Make it an override of '" STR_FMT "'", STR_ARG(d->qualified));
    quick_fix_edits(out, written, title.data, true, diagnostic_at(f->at), &edits);
}

// Removes a parameter that's never used, with the comma that joins it to the others
static void remove_param_action(const fix *f, jbuf *out, int *written)
{
    const param *p = f->param;
    const int first = token_at(p->at);
    const int name = token_at(p->name_at);
    if (first < 0 || name < 0) return;
    const token *toks = DOC->toks;
    loc start = p->at;
    loc end = token_end(&toks[name]);
    if (toks[name + 1].kind == T_COMMA) {
        end = toks[name + 2].at; // Up to the next parameter
    } else if (first > 1 && toks[first - 1].kind == T_COMMA) {
        start = token_end(&toks[first - 2]); // From the end of the one before
    }
    sb title = {0};
    sb_printf(&title, "Remove '" STR_FMT "'", STR_ARG(p->name));
    quick_fix(out, written, title.data, true, diagnostic_at(f->at), start, end, "");
}

static void asset_fix_actions(int start_line, int end_line, jbuf *out, int *written);

void analysis_code_actions(const int start_line, const int end_line, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    int written = 0;
    suggestion_actions(start_line, end_line, out, &written);
    namespace_actions(start_line, end_line, out, &written);
    asset_fix_actions(start_line, end_line, out, &written);
    for (int i = 0; i < A.prog->fixes.count; i++) {
        const fix *f = &A.prog->fixes.items[i];
        if (f->at.file != A.doc || f->at.line - 1 < start_line || f->at.line - 1 > end_line) continue;
        if (f->kind == FIX_USE_THIS) {
            use_this_action(f->param, out, &written);
            continue;
        }
        if (f->kind == FIX_REMOVE_PARAM) {
            remove_param_action(f, out, &written);
            continue;
        }
        if (f->kind == FIX_UNWRAP) {
            unwrap_actions(f, out, &written);
            continue;
        }
        if (f->kind == FIX_REMOVE_LOCAL || f->kind == FIX_KEEP_CALL) {
            unused_local_action(f, out, &written);
            continue;
        }
        if (f->kind == FIX_UNUSED_LOCAL) continue; // Nothing to offer: the note says what to do
        if (f->kind == FIX_ASSIGN_FIRST) {
            assign_first_actions(f, out, &written);
            continue;
        }
        if (f->kind == FIX_ADD_VIRTUAL || f->kind == FIX_ADD_OVERRIDE) {
            replace_word_action(f, out, &written);
            continue;
        }
        const param *p = f->param;
        sb title = {0};
        sb text = {0};
        loc start = p ? mut_end(p) : f->at;
        loc end = start;
        bool preferred = true;
        const char *separator = "";
        const diagnostic *fixed = NULL; // The diagnostic it fixes, where the fix is at it
        switch (f->kind) {
        case FIX_ADD_MUT:
            sb_printf(&title, "Declare '" STR_FMT "' as mut", STR_ARG(p->name));
            sb_put(&text, "mut ");
            break;
        case FIX_REMOVE_MUT:
            sb_printf(&title, "Remove 'mut' from '" STR_FMT "'", STR_ARG(p->name));
            start = p->at;
            sb_put(&text, "");
            break;
        case FIX_USE_WITH: // A view's `verified Health health` is still the confirmed world's: `with verified Health`
            sb_printf(&text, "with %s" STR_FMT, p->verified_at.line > 0 ? "verified " : "", STR_ARG(p->type_name));
            sb_printf(&title, "Only require it: '%s'", text.data);
            start = p->at;
            end = (loc){p->name_at.line, p->name_at.col + p->name.len, p->name_at.file};
            break;
        case FIX_MUT_LOCAL:
            sb_printf(&title, "Declare '" STR_FMT "' as mut", STR_ARG(f->local->name));
            start = end = f->local->at;
            sb_put(&text, "mut ");
            break;
        case FIX_MUT_METHOD:
            if (f->method->at.file != A.doc) continue;
            sb_printf(&title, "Make '" STR_FMT "' mut", STR_ARG(f->method->name));
            start = end = f->method->return_type_qual_at;
            sb_put(&text, "mut ");
            break;
        case FIX_CREATE_FUNCTION: {
            const expr *call = f->call;
            bool known = true;
            for (int k = 0; k < call->args.count; k++) known &= call->args.items[k]->type.kind != TY_ERROR;
            if (!known) continue;
            sb_printf(&title, "Create function '" STR_FMT "'", STR_ARG(call->name));
            start = end = doc_end(&separator);
            sb_printf(&text, "%svoid " STR_FMT "(", separator, STR_ARG(call->name));
            VEC(char *) names = {0};
            for (int k = 0; k < call->args.count; k++) {
                sb name = {0};
                if (written_name(call, k).len > 0) sb_printf(&name, STR_FMT, STR_ARG(written_name(call, k))); // Foo(count: 3)
                else argument_name(call->args.items[k], &name);
                for (int j = 0; j < names.count; j++) {
                    if (strcmp(names.items[j], name.data) == 0) sb_printf(&name, "%d", k + 1); // Two of the same
                }
                vec_push(names, name.data);
                sb_printf(&text, "%s%s%s %s", k ? ", " : "", call->args.items[k]->is_out ? "out " : "",
                          type_name(call->args.items[k]->type), name.data);
            }
            sb_put(&text, ")\n{\n");
            for (int k = 0; k < call->args.count; k++) { // What it makes through `out`, so it's whole as it's made
                if (call->args.items[k]->is_out) sb_printf(&text, "    %s = default;\n", names.items[k]);
            }
            sb_put(&text, "}\n");
            preferred = false;
            break;
        }
        case FIX_CREATE_STRUCT:
        case FIX_CREATE_COMPONENT: {
            if (memchr(f->name.ptr, '.', (size_t)f->name.len)) continue; // Another namespace's
            const char *keyword = f->kind == FIX_CREATE_STRUCT ? "struct" : "component";
            sb_printf(&title, "Create %s '" STR_FMT "'", keyword, STR_ARG(f->name));
            start = end = doc_end(&separator);
            sb_printf(&text, "%s%s " STR_FMT "\n{\n}\n", separator, keyword, STR_ARG(f->name));
            preferred = false;
            break;
        }
        case FIX_LOCAL_WORD: { // `local` on a field of a declaration that's local already: up to the field's type
            const int t = token_at(f->at);
            if (t < 0) continue;
            sb_put(&title, "Remove 'local'");
            end = DOC->toks[t + 1].at;
            sb_put(&text, "");
            break;
        }
        case FIX_ADD_OUT: // An argument for an `out` parameter: the word before it
            sb_put(&title, "Add 'out'");
            start = end = f->at;
            sb_put(&text, "out ");
            fixed = diagnostic_at(f->at);
            break;
        case FIX_REMOVE_OUT: { // `out` where no `out` parameter takes it: the word, up to the argument
            const int t = token_at(f->at);
            if (t < 0) continue;
            sb_put(&title, "Remove 'out'");
            start = f->at;
            end = DOC->toks[t + 1].at;
            sb_put(&text, "");
            fixed = diagnostic_at(f->at);
            break;
        }
        case FIX_DISCARD_OUT: { // `out var rest` that nothing reads: `out _`, from its `var`, `mut` or type to its name
            const stmt *l = f->local;
            sb_printf(&title, "Leave '" STR_FMT "' out: 'out _'", STR_ARG(l->name));
            start = l->at;
            end = (loc){l->name_at.line, l->name_at.col + l->name.len, l->name_at.file};
            sb_put(&text, "_");
            fixed = diagnostic_at(f->at);
            break;
        }
        case FIX_ASSIGN_OUT: { // A return, or a function's end, that leaves an `out` parameter unassigned
            const bool at_end = loc_cmp(f->at, f->method->at) == 0;
            const loc where = at_end ? f->method->end : f->at; // Its closing brace, or the return
            const int t = where.file == A.doc ? token_at(where) : -1;
            if (t <= 0) continue;
            const char *value = filler(f->method, p);
            sb_printf(&title, "%s '" STR_FMT " = %s;'", is_shader(f->method) ? "Write" : "Assign", STR_ARG(p->name), value);
            fixed = diagnostic_at(f->at);
            // A return that's an if's or a loop's body with no braces has to stay one statement: in braces, with
            // the assignment before it
            const tok_kind before = DOC->toks[t - 1].kind;
            if (before != T_LBRACE && before != T_RBRACE && before != T_SEMI && before != T_COLON) {
                int last = t; // The ';' that ends it
                for (int depth = 0; last < DOC->tok_count; last++) {
                    const tok_kind k = DOC->toks[last].kind;
                    if (k == T_EOF || (k == T_SEMI && depth == 0)) break;
                    if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
                    else if (k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) depth--;
                }
                if (at_end || last >= DOC->tok_count || DOC->toks[last].kind != T_SEMI) continue;
                sb_printf(&text, "{ " STR_FMT " = %s; ", STR_ARG(p->name), value);
                const loc after = token_end(&DOC->toks[last]);
                text_edits both = {0};
                const text_edit opens = {where, where, text.data};
                const text_edit closes = {after, after, " }"};
                vec_push(both, opens);
                vec_push(both, closes);
                quick_fix_edits(out, &written, title.data, true, fixed, &both);
                continue;
            }
            const str line = doc_line(where.line);
            const int indent = where.col - 1 < line.len ? where.col - 1 : line.len;
            bool first = true; // On its line: the assignment gets a line of its own
            for (int i = 0; i < indent; i++) first &= isspace((unsigned char)line.ptr[i]) != 0;
            start = end = where;
            if (first && at_end) { // A step in from the brace
                start = end = (loc){where.line, 1, A.doc};
                sb_printf(&text, "%.*s    " STR_FMT " = %s;\n", indent, line.ptr, STR_ARG(p->name), value);
            } else if (first) {
                sb_printf(&text, STR_FMT " = %s;\n%.*s", STR_ARG(p->name), value, indent, line.ptr);
            } else {
                sb_printf(&text, STR_FMT " = %s; ", STR_ARG(p->name), value);
            }
            break;
        }
        case FIX_USE_THIS: case FIX_REMOVE_PARAM: case FIX_UNWRAP: case FIX_UNUSED_LOCAL: case FIX_REMOVE_LOCAL: case FIX_KEEP_CALL:
        case FIX_ASSIGN_FIRST: case FIX_ADD_VIRTUAL: case FIX_ADD_OVERRIDE:
            continue; // Their own actions, above
        }
        quick_fix(out, &written, title.data, preferred, fixed, start, end, text.data ? text.data : "");
    }
    move_to_file_action(start_line, out, &written);
    jb_put(out, "]");
    arena_rewind(temporary);
}

static const occurrence *occurrence_at(const loc at)
{
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (o->at.file == at.file && o->at.line == at.line && o->at.col <= at.col && at.col <= o->at.col + o->len) {
            return o;
        }
    }
    return NULL;
}

void analysis_hover(const int line, const int character, jbuf *out)
{
    // Descriptions are temporary; jbuf copies their bytes before the rewind.
    const arena_mark temporary = arena_checkpoint();
    const occurrence *o = occurrence_at(from_lsp(line, character));
    if (!o) {
        jb_put(out, "null");
        goto done;
    }
    sb text = {0};
    describe(o, &text);
    if (!text.data) {
        jb_put(out, "null");
        goto done;
    }
    jb_put(out, "{\"contents\":{\"kind\":\"markdown\",\"value\":");
    jb_string(out, text.data);
    jb_put(out, "},\"range\":");
    write_range(out, o->at, o->len);
    jb_put(out, "}");
done:
    arena_rewind(temporary);
}

// Built-ins defined in C, in the engine headers: their definition is there.
// Things the compiler itself generates (Time, Owner, Spawn) have none.
static bool write_c_definition(const occurrence *o, jbuf *out)
{
    switch (o->kind) {
    case OCC_TYPE: // A device record's; Pixel and Instance are the GPU's, with no C struct
        if (o->decl) return o->decl->kind == DECL_RECORD && o->decl->c_name && cdefs_find(o->decl->c_name, out);
        return strncmp(type_c_name(o->type), "tide_", 5) == 0
            && cdefs_find(type_c_name(o->type), out);
    case OCC_FUNCTION:
    case OCC_CONSTANT: {
        if (!o->c_name) return false;
        char name[128];
        snprintf(name, sizeof name, "%s", o->c_name);
        char *call = strchr(name, '('); // tide_identity_q() for quaternion.identity
        if (call) *call = '\0';
        return cdefs_find(name, out);
    }
    case OCC_OWNER:
        if (str_eq_c(o->owner, "Devices")) return cdefs_find("tide_devices", out);
        if (str_eq_c(o->owner, "Frame")) return false; // The game's own local state keeps it: no engine header does
        return cdefs_find_header(builtin_draw_owner(o->owner)                                         ? "draw.h"
                                 : str_eq_c(o->owner, "File") || str_eq_c(o->owner, "Directory")
                                       || str_eq_c(o->owner, "Path") || str_eq_c(o->owner, "Application")
                                       || str_eq_c(o->owner, "Storage") || str_eq_c(o->owner, "Web") ? "io.h"
                                 : str_eq_c(o->owner, "GUI") || str_eq_c(o->owner, "GUILayout")
                                       || str_eq_c(o->owner, "Screen") || str_eq_c(o->owner, "Cursor") ? "gui.h"
                                                                                                    : "math.h",
                                 out);
    case OCC_FIELD:
        return o->decl && o->decl->kind == DECL_RECORD && o->decl->c_name
            && cdefs_find_member(o->decl->c_name, str_to_cstr(o->name), out);
    case OCC_MEMBER: {
        // Real struct members only: x, r, value, c0; not swizzles like xz.
        const type t = o->object_type;
        const bool vector_component = type_dim(t) >= 2 && o->name.len == 1;
        const bool other = (t.kind == TY_COLOR && o->name.len == 1) || t.kind == TY_QUATERNION || t.kind == TY_RECT
                        || matrix_dim(t) > 0;
        return (vector_component || other) && cdefs_find_member(type_c_name(t), str_to_cstr(o->name), out);
    }
    default:
        return false;
    }
}

void analysis_definition(const char *uri, const int line, const int character, jbuf *out)
{
    const occurrence *o = occurrence_at(from_lsp(line, character));
    loc target = {0, 0, 0};
    int len = 0;
    if (o) {
        if (o->kind == OCC_FIELD && o->decl && !o->decl->builtin) {
            target = o->field->at;
            len = o->field->name.len;
        } else if (o->kind == OCC_REPLACE) { // `override`: what it replaces; `virtual`: what replaces it
            const decl *d = o->decl->replaces ? o->decl->replaces : o->decl->replaced_by;
            if (d) {
                target = d->at;
                len = d->name.len;
            }
        } else if ((o->kind == OCC_TYPE || o->kind == OCC_SYSTEM || o->kind == OCC_CONST
                    || (is_routine(o->decl) && o->kind != OCC_THIS))
                   && o->decl && !o->decl->builtin) {
            // An override's own name is the name of what it replaces: from there, to that one
            const decl *d = o->declaration && o->decl->replaces ? o->decl->replaces : o->decl;
            target = d->at;
            len = d->name.len;
        } else if (o->kind == OCC_PARAM) {
            target = o->param->name_at;
            len = o->param->name.len;
        } else if (o->kind == OCC_LOCAL) {
            target = o->local->name_at;
            len = o->local->name.len;
        } else if (o->kind == OCC_ENUM_MEMBER && o->decl && !o->decl->builtin) { // Options in Page.Options
            for (int i = 0; i < o->decl->members.count && target.line == 0; i++) {
                const enum_member *m = &o->decl->members.items[i];
                if (!str_eq(m->name, o->name)) continue;
                target = m->at;
                len = m->name.len;
            }
        } else if (o->kind == OCC_NAMESPACE) {
            // The first file that declares it (or a namespace inside it)
            for (int i = 0; i < A.occs.count && target.line == 0; i++) {
                const occurrence *d = &A.occs.items[i];
                if (d->kind == OCC_NAMESPACE && d->declaration && str_eq(d->name, o->name)) {
                    target = d->at;
                    len = d->len;
                }
            }
        }
    }
    if (target.line == 0) {
        if (!o || !write_c_definition(o, out)) jb_put(out, "null");
        return;
    }
    (void)uri;
    jb_put(out, "{\"uri\":");
    jb_string(out, A.files[target.file].uri); // Maybe another file of the game
    jb_put(out, ",\"range\":");
    write_range(out, target, len);
    jb_put(out, "}");
}

// ---------------------------------------------------------------------------
// Document symbols: the outline

enum { SYMBOL_CLASS = 5, SYMBOL_METHOD = 6, SYMBOL_PROPERTY = 7, SYMBOL_FIELD = 8, SYMBOL_ENUM = 10, SYMBOL_INTERFACE = 11,
       SYMBOL_FUNCTION = 12, SYMBOL_CONSTANT = 14, SYMBOL_OBJECT = 19, SYMBOL_ENUM_MEMBER = 22, SYMBOL_STRUCT = 23,
       SYMBOL_EVENT = 24 };

static int symbol_kind(const decl *d)
{
    return d->kind == DECL_COMPONENT || d->kind == DECL_STRUCT || d->kind == DECL_GENERIC_STRUCT ? SYMBOL_STRUCT
         : d->kind == DECL_SINGLETON || d->kind == DECL_ALIAS    ? SYMBOL_CLASS
         : d->kind == DECL_INPUT                                ? SYMBOL_INTERFACE
         : d->kind == DECL_EVENT                                ? SYMBOL_EVENT
         : d->kind == DECL_ENUM                                 ? SYMBOL_ENUM
         : d->kind == DECL_CONST || d->kind == DECL_ASSET       ? SYMBOL_CONSTANT
                                                                : SYMBOL_FUNCTION;
}

void analysis_symbols(jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (d->builtin || d->at.file != A.doc || d->preparation_owner) continue; // This document's declarations
        if (d->generic_of) continue; // An instantiation: its generic is the declaration
        if (command_code(d) && !d->is_override) continue; // A command is one declaration: its type's, with what it's called with
        const int kind = symbol_kind(d);
        const loc start = {d->at.line, 1, d->at.file};
        const loc end = d->end.line > 0 ? d->end : d->at;
        if (written++) jb_put(out, ",");
        jb_put(out, "{\"name\":");
        jb_string_n(out, d->name.ptr, (size_t)d->name.len);
        jb_printf(out, ",\"detail\":\"%s\",\"kind\":%d,\"range\":{\"start\":", decl_what(d), kind);
        write_position(out, start);
        jb_put(out, ",\"end\":");
        write_position(out, (loc){end.line, end.col + 1, end.file});
        jb_put(out, "},\"selectionRange\":");
        write_range(out, d->at, d->name.len);
        jb_put(out, ",\"children\":[");
        for (int m = 0; m < d->members.count; m++) {
            const enum_member *member = &d->members.items[m];
            if (m) jb_put(out, ",");
            jb_put(out, "{\"name\":");
            jb_string_n(out, member->name.ptr, (size_t)member->name.len);
            jb_printf(out, ",\"detail\":\"%lld\",\"kind\":%d,\"range\":", (long long)member->number, SYMBOL_ENUM_MEMBER);
            write_range(out, member->at, member->name.len);
            jb_put(out, ",\"selectionRange\":");
            write_range(out, member->at, member->name.len);
            jb_put(out, "}");
        }
        bool first_child = d->members.count == 0;
        for (int f = 0; f < d->fields.count + local_field_count(d); f++) {
            const field *fl = field_of(d, f);
            if (fl->hidden) continue;
            if (!first_child) jb_put(out, ",");
            first_child = false;
            jb_put(out, "{\"name\":");
            jb_string_n(out, fl->name.ptr, (size_t)fl->name.len);
            jb_put(out, ",\"detail\":");
            sb detail = {0};
            sb_printf(&detail, "%s" STR_FMT, fl->is_local ? "local " : "", STR_ARG(fl->type_name));
            jb_string(out, detail.data);
            jb_printf(out, ",\"kind\":%d,\"range\":", SYMBOL_FIELD);
            write_range(out, fl->at, fl->name.len);
            jb_put(out, ",\"selectionRange\":");
            write_range(out, fl->at, fl->name.len);
            jb_put(out, "}");
        }
        for (int k = 0; k < d->methods.count + d->generic_methods.count; k++) { // Its methods, then its generic ones
            const decl *m = k < d->methods.count ? method_written(d->methods.items[k]) : d->generic_methods.items[k - d->methods.count];
            if (m->accessor && m->is_mut_method && m->accessor->get) continue;
            sb detail = {0};
            format_routine(m, &detail);
            if (!first_child) jb_put(out, ",");
            first_child = false;
            jb_put(out, "{\"name\":");
            jb_string_n(out, m->name.ptr, (size_t)m->name.len);
            jb_put(out, ",\"detail\":");
            jb_string(out, detail.data);
            jb_printf(out, ",\"kind\":%d,\"range\":{\"start\":", m->accessor ? SYMBOL_PROPERTY : SYMBOL_METHOD);
            write_position(out, m->at);
            jb_put(out, ",\"end\":");
            const loc end = m->accessor ? m->accessor->end : m->end;
            write_position(out, (loc){end.line, end.col + 1, end.file});
            jb_put(out, "},\"selectionRange\":");
            write_range(out, m->at, m->name.len);
            jb_put(out, "}");
        }
        if (d->preparation) {
            if (!first_child) jb_put(out, ",");
            first_child = false;
            sb detail = {0};
            format_header(d->preparation, &detail);
            jb_put(out, "{\"name\":\"prepare\",\"detail\":");
            jb_string(out, detail.data);
            jb_printf(out, ",\"kind\":%d,\"range\":{\"start\":", SYMBOL_METHOD);
            write_position(out, d->preparation->at);
            jb_put(out, ",\"end\":");
            write_position(out, d->preparation->end);
            jb_put(out, "},\"selectionRange\":");
            write_range(out, d->preparation->at, 7);
            jb_put(out, "}");
        }
        for (int k = 0; d->kind == DECL_INPUT && k < 3; k++) {
            const stmt *body = k == 0 ? d->body : k == 1 ? d->sanitize : d->predict;
            if (!body) continue;
            const loc at = k == 0 ? d->body_at : k == 1 ? d->sanitize_at : d->predict_at;
            sb detail = {0};
            sb_put(&detail, k == 0 ? "Sample(" : k == 1 ? "Sanitize(" : "Predict(");
            for (int i = 0; k == 0 && i < d->params.count; i++) {
                if (i) sb_put(&detail, ", ");
                format_param(&d->params.items[i], &detail);
            }
            sb_put(&detail, ")");
            if (!first_child) jb_put(out, ",");
            first_child = false;
            jb_printf(out, "{\"name\":\"%s\",\"detail\":", k == 0 ? "Sample" : k == 1 ? "Sanitize" : "Predict");
            jb_string(out, detail.data);
            jb_printf(out, ",\"kind\":%d,\"range\":{\"start\":", SYMBOL_METHOD);
            write_position(out, at);
            jb_put(out, ",\"end\":");
            write_position(out, (loc){body->end.line, body->end.col + 1, body->end.file});
            jb_put(out, "},\"selectionRange\":");
            write_range(out, at, k == 0 ? 6 : k == 1 ? 8 : 7);
            jb_put(out, "}");
        }
        jb_put(out, "]}");
    }
    for (int b = 0; b < A.prog->settings.count; b++) {
        const decl *block = A.prog->settings.items[b];
        if (block->at.file != A.doc) continue;
        const loc end = block->end.line > 0 ? block->end : block->at;
        if (written++) jb_put(out, ",");
        jb_printf(out, "{\"name\":\"settings\",\"detail\":\"the engine's\",\"kind\":%d,\"range\":{\"start\":", SYMBOL_OBJECT);
        write_position(out, block->at);
        jb_put(out, ",\"end\":");
        write_position(out, (loc){end.line, end.col + 1, end.file});
        jb_put(out, "},\"selectionRange\":");
        write_range(out, block->at, 8);
        jb_put(out, ",\"children\":[");
        for (int f = 0; f < block->fields.count; f++) {
            const field *fl = &block->fields.items[f];
            if (f) jb_put(out, ",");
            jb_put(out, "{\"name\":");
            jb_string_n(out, fl->name.ptr, (size_t)fl->name.len);
            jb_printf(out, ",\"kind\":%d,\"range\":", SYMBOL_PROPERTY);
            write_range(out, fl->at, fl->name.len);
            jb_put(out, ",\"selectionRange\":");
            write_range(out, fl->at, fl->name.len);
            jb_put(out, "}");
        }
        jb_put(out, "]}");
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Type definitions and implementations

void analysis_type_definition(const int line, const int character, jbuf *out)
{
    const occurrence *o = occurrence_at(from_lsp(line, character));
    type t = {TY_ERROR, NULL};
    if (o) {
        switch (o->kind) {
        case OCC_TYPE: t = o->type; break;
        case OCC_PARAM: t = o->param->type; break;
        case OCC_LOCAL: t = o->local->type; break;
        case OCC_FIELD: t = o->field->type; break;
        case OCC_FUNCTION: case OCC_METHOD: t = is_routine(o->decl) ? o->decl->return_type : o->type; break;
        case OCC_CONST: t = o->decl->return_type; break;
        default: t = o->type; break;
        }
    }
    // What a list, grid or T? holds (a field's T? too, as it's kept), and a failable call's value
    while ((t.kind == TY_LIST || t.kind == TY_GRID || t.kind == TY_OPTIONAL || t.kind == TY_FAILABLE || t.kind == TY_MAP
            || t.kind == TY_SET || (t.kind == TY_STRUCT && t.decl && t.decl->optional_of)) && t.decl) {
        t = t.decl->fields.items[t.kind == TY_MAP ? 1 : 0].type; // A map's value
    }
    const decl *d = t.kind == TY_COMPONENT || t.kind == TY_SINGLETON || t.kind == TY_INPUT || t.kind == TY_STRUCT
                         || t.kind == TY_EVENT || t.kind == TY_ENUM || t.kind == TY_RECORD
                     ? t.decl
                     : NULL;
    if (o && o->kind == OCC_TYPE && o->decl) d = o->decl; // A type: its own declaration
    if (d && d->query_row) jb_put(out, "null"); // There is no stored or named row type
    else if (d && !d->builtin) write_location(out, d->at, d->name.len);
    else if (!(d && d->kind == DECL_RECORD && d->c_name && cdefs_find(d->c_name, out))) jb_put(out, "null"); // Devices, in C
}

// An event's handlers, and the input's Sample and Sanitize: the code that
// gives it its behavior. A virtual declaration's is its override.
void analysis_implementation(const int line, const int character, jbuf *out)
{
    const occurrence *o = occurrence_at(from_lsp(line, character));
    const decl *d = NULL;
    if (o && o->decl && (o->kind == OCC_SYSTEM || o->kind == OCC_REPLACE || is_routine(o->decl))
        && (o->decl->is_virtual || o->decl->is_override)) {
        const decl *built = o->decl->replaced_by ? o->decl->replaced_by : o->decl->replaces ? o->decl : NULL;
        jb_put(out, "[");
        if (built) write_location(out, built->at, built->name.len);
        jb_put(out, "]");
        return;
    }
    if (o && o->kind == OCC_TYPE) d = o->decl;
    else if (o && o->kind == OCC_PARAM) d = o->param->type.decl; // A handler's event
    if (!d || (d->kind != DECL_EVENT && d->kind != DECL_INPUT)) {
        jb_put(out, "null");
        return;
    }
    jb_put(out, "[");
    int written = 0;
    // The program's handlers rather than the event's: the checker only lists
    // those once the game has no errors, in the order they run.
    for (int i = 0; d->kind == DECL_EVENT && i < A.prog->handlers.count; i++) {
        const decl *h = A.prog->handlers.items[i];
        if (h->event != d) continue;
        if (written++) jb_put(out, ",");
        write_location(out, h->at, h->name.len);
    }
    if (d->kind == DECL_INPUT && d->body) {
        if (written++) jb_put(out, ",");
        write_location(out, d->body_at, 6);
    }
    if (d->kind == DECL_INPUT && d->sanitize) {
        if (written++) jb_put(out, ",");
        write_location(out, d->sanitize_at, 8);
    }
    if (d->kind == DECL_INPUT && d->predict) {
        if (written++) jb_put(out, ",");
        write_location(out, d->predict_at, 7);
    }
    jb_put(out, "]");
}

// ---------------------------------------------------------------------------
// Call hierarchy: who calls the game's functions and methods, and what they
// call. A view that names a frag or vert at Draw.Mesh calls it, as far as the
// hierarchy goes: the GPU runs it for what the view draws.

static bool block_contains(const stmt *block, loc at);

// Code that calls: a system, view or handler, a function or method, a frag or
// vert, or the input's Sample or Sanitize, whose `body` holds the calls.
typedef struct caller {
    const decl *decl;
    const stmt *body;
    str name;
    loc name_at;
} caller;

// The code whose body holds `at`; its decl is NULL where there's none.
static caller caller_at(const loc at)
{
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (d->builtin) continue;
        for (int k = 0; k < d->methods.count; k++) {
            const decl *m = method_written(d->methods.items[k]);
            if (block_contains(m->body, at)) return (caller){m, m->body, m->name, m->at};
        }
        if (d->kind == DECL_INPUT && block_contains(d->body, at)) return (caller){d, d->body, str_from("Sample"), d->body_at};
        if (d->kind == DECL_INPUT && block_contains(d->sanitize, at)) {
            return (caller){d, d->sanitize, str_from("Sanitize"), d->sanitize_at};
        }
        if (d->kind == DECL_INPUT && block_contains(d->predict, at)) {
            return (caller){d, d->predict, str_from("Predict"), d->predict_at};
        }
        if ((d->kind == DECL_SYSTEM || is_routine(d) || is_shader(d)) && block_contains(d->body, at)) {
            return (caller){d, d->body, d->name, d->at};
        }
    }
    return (caller){NULL, NULL, {"", 0}, {0, 0, 0}};
}

// A CallHierarchyItem: its whole code, and its name, which says which it is.
static void write_call_item(jbuf *out, const caller *c)
{
    const decl *d = c->decl;
    sb detail = {0};
    if (is_routine(d)) format_routine(d, &detail);
    else if (d->kind == DECL_SYSTEM || is_shader(d)) format_header(d, &detail);
    else sb_printf(&detail, "input " STR_FMT, STR_ARG(d->name));
    const int kind = d->kind == DECL_METHOD || d->kind == DECL_INPUT ? SYMBOL_METHOD : SYMBOL_FUNCTION;
    const loc end = c->body ? c->body->end : d->end;
    jb_put(out, "{\"name\":");
    jb_string_n(out, c->name.ptr, (size_t)c->name.len);
    jb_printf(out, ",\"kind\":%d,\"detail\":", kind);
    jb_string(out, detail.data);
    jb_put(out, ",\"uri\":");
    jb_string(out, A.files[c->name_at.file].uri);
    jb_put(out, ",\"range\":");
    write_edit_range(out, (loc){c->name_at.line, 1, c->name_at.file}, (loc){end.line, end.col + 1, end.file});
    jb_put(out, ",\"selectionRange\":");
    write_range(out, c->name_at, c->name.len);
    jb_put(out, "}");
}

// The code named at the cursor, which the call hierarchy is about: a function
// or method where it's declared or called, a system where it's declared, or a
// frag or vert where it's declared or a Draw.Mesh names it.
static caller hierarchy_target(const int line, const int character)
{
    const occurrence *o = occurrence_at(from_lsp(line, character));
    if (o && (o->kind == OCC_FUNCTION || o->kind == OCC_METHOD) && is_routine(o->decl) && !o->decl->is_extern) {
        return (caller){o->decl, o->decl->body, o->decl->name, o->decl->at};
    }
    if (o && o->kind == OCC_METHOD && o->decl && o->decl->kind == DECL_INPUT) { // Sample, Sanitize
        return (caller){o->decl, str_eq_c(o->name, "Sample") ? o->decl->body : str_eq_c(o->name, "Sanitize") ? o->decl->sanitize : o->decl->predict, o->name, o->at};
    }
    if (o && o->kind == OCC_SYSTEM && o->decl) return (caller){o->decl, o->decl->body, o->decl->name, o->decl->at};
    if (o && o->kind == OCC_TYPE && o->decl && o->decl->kind == DECL_EVENT && o->decl->is_command) { // A command: its code
        const decl *declared = o->declaration ? command_code_at(o->at) : NULL;
        const decl *code = declared ? declared : command_code_of(o->decl);
        if (code) return (caller){code, code->body, code->name, code->at};
    }
    if (o && (o->kind == OCC_FUNCTION || o->kind == OCC_METHOD) && is_routine(o->decl)) { // An extern function: no body
        return (caller){o->decl, NULL, o->decl->name, o->decl->at};
    }
    return (caller){NULL, NULL, {"", 0}, {0, 0, 0}};
}

void analysis_prepare_call_hierarchy(const int line, const int character, jbuf *out)
{
    const caller target = hierarchy_target(line, character);
    if (!target.decl) {
        jb_put(out, "null");
        return;
    }
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    write_call_item(out, &target);
    jb_put(out, "]");
    arena_rewind(temporary);
}

// A call of a game's function or method, by name or by operator, or a frag's
// or vert's name at a Draw.Mesh.
static bool is_call(const occurrence *o)
{
    if (o->kind == OCC_SYSTEM) return !o->declaration && is_shader(o->decl);
    return (o->kind == OCC_FUNCTION || o->kind == OCC_METHOD) && !o->declaration && is_routine(o->decl);
}

void analysis_incoming_calls(const int line, const int character, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    const caller target = hierarchy_target(line, character);
    jb_put(out, "[");
    int written = 0;
    VEC(const stmt *) done = {0};
    for (int i = 0; target.decl && i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!is_call(o) || o->decl != target.decl) continue;
        const caller from = caller_at(o->at);
        bool seen = !from.decl;
        for (int k = 0; k < done.count && !seen; k++) seen = done.items[k] == from.body;
        if (seen) continue;
        vec_push(done, from.body);
        if (written++) jb_put(out, ",");
        jb_put(out, "{\"from\":");
        write_call_item(out, &from);
        jb_put(out, ",\"fromRanges\":[");
        for (int k = i, ranges = 0; k < A.occs.count; k++) {
            const occurrence *call = &A.occs.items[k];
            if (!is_call(call) || call->decl != target.decl || caller_at(call->at).body != from.body) continue;
            if (ranges++) jb_put(out, ",");
            write_range(out, call->at, call->len);
        }
        jb_put(out, "]}");
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// What the item at the cursor calls: each function or method once, with
// where it does.
void analysis_outgoing_calls(const int line, const int character, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    const caller source = hierarchy_target(line, character);
    jb_put(out, "[");
    int written = 0;
    VEC(const decl *) done = {0};
    for (int i = 0; source.body && i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!is_call(o) || caller_at(o->at).body != source.body) continue;
        bool seen = false;
        for (int k = 0; k < done.count && !seen; k++) seen = done.items[k] == o->decl;
        if (seen) continue;
        vec_push(done, o->decl);
        const caller to = {o->decl, o->decl->body, o->decl->name, o->decl->at};
        if (written++) jb_put(out, ",");
        jb_put(out, "{\"to\":");
        write_call_item(out, &to);
        jb_put(out, ",\"fromRanges\":[");
        for (int k = i, ranges = 0; k < A.occs.count; k++) {
            const occurrence *call = &A.occs.items[k];
            if (!is_call(call) || call->decl != o->decl || caller_at(call->at).body != source.body) continue;
            if (ranges++) jb_put(out, ",");
            write_range(out, call->at, call->len);
        }
        jb_put(out, "]}");
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// Entry points are engine-invoked bodies, not ordinary functions with no
// callers. Event handlers and commands are boundaries: a Send and a command's
// call queue their code, and are not call edges.
static bool entry_point(const caller *c)
{
    return c->decl->kind == DECL_SYSTEM || c->decl->kind == DECL_INPUT
        || c->decl->is_interpolate || c->decl->is_audio;
}

static const decl *entry_decl(const decl *d)
{
    if (d->placement_of) d = d->placement_of;
    return d->replaced_by ? d->replaced_by : d;
}

typedef struct entry_node {
    caller code;
    VEC(int) from;
    int seen;
} entry_node;

typedef struct entry_key {
    const decl *decl;
    int node;
} entry_key;

static int entry_node_order(const void *left, const void *right)
{
    const entry_node *a = left, *b = right;
    return loc_cmp(a->code.name_at, b->code.name_at);
}

static int entry_key_order(const void *left, const void *right)
{
    const entry_key *a = left, *b = right;
    const uintptr_t x = (uintptr_t)a->decl, y = (uintptr_t)b->decl;
    return x < y ? -1 : x > y;
}

static int entry_index_order(const void *left, const void *right)
{
    const int *a = left, *b = right;
    return (*a > *b) - (*a < *b);
}

static int entry_node_for(const entry_key *keys, const int count, const decl *d)
{
    if (!d) return -1;
    const entry_key key = {entry_decl(d), 0};
    const entry_key *found = count ? bsearch(&key, keys, (size_t)count, sizeof(*keys), entry_key_order) : NULL;
    return found ? found->node : -1;
}

static void write_entry_point_lenses(jbuf *out, int *written)
{
    VEC(entry_node) nodes = {0};
    // Source declarations already include methods, operators and shaders.
    // Ignore replaced bodies; references to their name resolve to the override.
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        const decl *d = o->decl;
        if (!o->declaration || !d || d->builtin || d->replaced_by) continue;
        if ((o->kind == OCC_FUNCTION || o->kind == OCC_METHOD) && is_routine(d)) {
            const decl *body = d->kind == DECL_METHOD ? method_written(d) : d;
            vec_push(nodes, ((entry_node){.code = {d, body->body, d->name, d->at}}));
        } else if (o->kind == OCC_SYSTEM && (d->kind == DECL_SYSTEM || is_shader(d))) {
            vec_push(nodes, ((entry_node){.code = {d, d->body, d->name, d->at}}));
        } else if (o->kind == OCC_TYPE && d->kind == DECL_EVENT && d->is_command) { // A command's code, its own or an override's
            const decl *code = command_code_at(o->at);
            if (code && !code->replaced_by) vec_push(nodes, ((entry_node){.code = {code, code->body, code->name, code->at}}));
        } else if (o->kind == OCC_TYPE && d->kind == DECL_INPUT) {
            if (d->body) vec_push(nodes, ((entry_node){.code = {d, d->body, str_from("Sample"), d->body_at}}));
            if (d->sanitize) vec_push(nodes, ((entry_node){.code = {d, d->sanitize, str_from("Sanitize"), d->sanitize_at}}));
            if (d->predict) vec_push(nodes, ((entry_node){.code = {d, d->predict, str_from("Predict"), d->predict_at}}));
        }
    }
    if (nodes.count == 0) return;
    qsort(nodes.items, (size_t)nodes.count, sizeof(*nodes.items), entry_node_order);
    VEC(entry_key) keys = {0};
    for (int i = 0; i < nodes.count; i++) {
        const decl *d = nodes.items[i].code.decl;
        if (d->kind != DECL_INPUT) vec_push(keys, ((entry_key){entry_decl(d), i}));
    }
    if (keys.count > 1) qsort(keys.items, (size_t)keys.count, sizeof(*keys.items), entry_key_order);
    // Occurrences and bodies are both in source order. Associate calls in one
    // pass rather than scanning every declaration for every occurrence.
    int enclosing = -1;
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        while (enclosing + 1 < nodes.count && loc_cmp(nodes.items[enclosing + 1].code.name_at, o->at) <= 0) enclosing++;
        if (enclosing < 0 || !is_call(o) || !block_contains(nodes.items[enclosing].code.body, o->at)) continue;
        const int to = entry_node_for(keys.items, keys.count, o->decl);
        if (to >= 0) vec_push(nodes.items[to].from, enclosing);
    }
    // A traversal visits each caller once, even for diamonds and recursion.
    // Reuse its stack and generation marks for every visible declaration.
    VEC(int) pending = {0};
    VEC(int) roots = {0};
    int generation = 0;
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!o->declaration || o->at.file != A.doc || !o->decl || !is_routine(o->decl) || o->decl->builtin) continue;
        const int target = entry_node_for(keys.items, keys.count, o->decl);
        if (target < 0 || entry_point(&nodes.items[target].code)) continue;
        generation++;
        roots.count = pending.count = 0;
        vec_push(pending, target);
        nodes.items[target].seen = generation;
        while (pending.count) {
            const int current = pending.items[--pending.count];
            entry_node *n = &nodes.items[current];
            if (entry_point(&n->code)) {
                vec_push(roots, current);
                continue;
            }
            for (int k = 0; k < n->from.count; k++) {
                const int from = n->from.items[k];
                if (nodes.items[from].seen == generation) continue;
                nodes.items[from].seen = generation;
                vec_push(pending, from);
            }
        }
        char title[40];
        snprintf(title, sizeof title, "%d entry point%s", roots.count, roots.count == 1 ? "" : "s");
        open_lens(out, written, o->at, o->len, title);
        if (!roots.count) {
            jb_put(out, ",\"command\":\"\"}}");
            continue;
        }
        open_lens_command(out, "editor.action.goToLocations", o->at);
        // Source order, independent of traversal order, for a stable picker.
        if (roots.count > 1) qsort(roots.items, (size_t)roots.count, sizeof(*roots.items), entry_index_order);
        for (int k = 0; k < roots.count; k++) {
            const entry_node *n = &nodes.items[roots.items[k]];
            if (k) jb_put(out, ",");
            write_location(out, n->code.name_at, n->code.name.len);
        }
        jb_printf(out, "],\"%s\"]}}", roots.count == 1 ? "goto" : "peek");
    }
}

// ---------------------------------------------------------------------------
// Selection ranges: what holds the cursor, from its word out to its declaration

typedef struct span {
    loc start;
    loc end; // Just past it
} span;

typedef VEC(span) span_list;

static loc stmt_start(const stmt *s);
static loc stmt_end(const stmt *s);

static bool around(const loc at, const loc start, const loc end)
{
    return start.file == at.file && loc_cmp(start, at) <= 0 && loc_cmp(at, end) <= 0;
}

// Adds a span around the cursor, inside the last one: once, however many
// things it's the span of.
static void add_span(span_list *spans, const loc at, const loc start, const loc end)
{
    if (!around(at, start, end)) return;
    if (spans->count > 0) {
        const span *outer = &spans->items[spans->count - 1];
        if (loc_cmp(start, outer->start) < 0 || loc_cmp(outer->end, end) < 0) return;
        if (loc_cmp(outer->start, start) == 0 && loc_cmp(outer->end, end) == 0) return;
    }
    const span s = {start, end};
    vec_push(*spans, s);
}

static void select_in_stmt(const stmt *s, loc at, span_list *spans);

static void select_in_expr(const expr *e, const loc at, span_list *spans)
{
    if (!e || !around(at, expr_start(e), expr_end(e))) return;
    add_span(spans, at, expr_start(e), expr_end(e));
    select_in_expr(e->object, at, spans);
    select_in_expr(e->lhs, at, spans);
    select_in_expr(e->rhs, at, spans);
    select_in_expr(e->cond, at, spans);
    for (int i = 0; i < written_count(e); i++) select_in_expr(written_arg(e, i), at, spans);
    for (int i = 0; (e->kind == E_LITERAL || e->kind == E_SWITCH) && i < e->inits.count; i++) select_in_expr(e->inits.items[i].value, at, spans);
    if (e->kind == E_CALL || e->kind == E_METHOD) select_in_stmt(e->block, at, spans);
}

static void select_in_stmt(const stmt *s, const loc at, span_list *spans)
{
    if (!s || !around(at, stmt_start(s), stmt_end(s))) return;
    add_span(spans, at, stmt_start(s), stmt_end(s));
    for (int i = 0; s->kind == S_BLOCK && i < s->stmts.count; i++) select_in_stmt(s->stmts.items[i], at, spans);
    select_in_stmt(s->init, at, spans);
    select_in_expr(s->cond, at, spans);
    select_in_stmt(s->step, at, spans);
    select_in_expr(s->target, at, spans);
    select_in_expr(s->value, at, spans);
    select_in_expr(s->by, at, spans);
    select_in_expr(s->offset, at, spans);
    select_in_stmt(s->then_stmt, at, spans);
    select_in_stmt(s->else_stmt, at, spans);
    for (int i = 0; s->kind == S_SWITCH && i < s->cases.count; i++) {
        const switch_case *section = &s->cases.items[i];
        for (int k = 0; k < section->labels.count; k++) select_in_expr(section->labels.items[k], at, spans);
        for (int k = 0; k < section->body.count; k++) select_in_stmt(section->body.items[k], at, spans);
    }
}

// A declaration's lines, from its attributes to its closing brace or ';'.
static void select_decl(const decl *d, const stmt *body, const loc at, span_list *spans)
{
    int first = d->at.line;
    for (int a = 0; a < d->attributes.count; a++) {
        if (d->attributes.items[a].at.line < first) first = d->attributes.items[a].at.line;
    }
    const loc end = body ? body->end : d->end.line > 0 ? d->end : d->at;
    add_span(spans, at, (loc){first, 1, d->at.file}, (loc){end.line, end.col + 1, end.file});
}

static void selection_spans(const loc at, span_list *spans)
{
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (d->builtin || d->at.file != at.file) continue;
        const int before = spans->count;
        select_decl(d, d->kind == DECL_SYSTEM || is_routine(d) || is_shader(d) ? d->body : NULL, at, spans);
        if (spans->count == before) continue;
        for (int k = 0; k < d->methods.count; k++) {
            const decl *m = method_written(d->methods.items[k]);
            select_decl(m, m->body, at, spans);
            select_in_stmt(m->body, at, spans);
        }
        if (d->kind == DECL_INPUT) { // Sample and Sanitize, from their names
            for (int k = 0; k < 3; k++) {
                const stmt *body = k == 0 ? d->body : k == 1 ? d->sanitize : d->predict;
                if (!body) continue;
                const loc end = {body->end.line, body->end.col + 1, d->at.file};
                add_span(spans, at, k == 0 ? d->body_at : k == 1 ? d->sanitize_at : d->predict_at, end);
                select_in_stmt(body, at, spans);
            }
        } else {
            select_in_stmt(d->body, at, spans);
        }
        select_in_expr(d->value, at, spans); // A constant's
        for (int f = 0; f < d->fields.count + local_field_count(d); f++) select_in_expr(field_of(d, f)->default_value, at, spans);
        break;
    }
    const afile *f = &A.files[at.file];
    for (int i = 0; i < f->tok_count; i++) {
        const token *t = &f->toks[i];
        if (t->at.line == at.line && t->at.col <= at.col && at.col <= t->at.col + token_len(t)) {
            add_span(spans, at, t->at, token_end(t));
            break;
        }
    }
}

void analysis_selection_ranges(const json *positions, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    for (int p = 0; positions && positions->kind == JSON_ARRAY && p < positions->count; p++) {
        if (p) jb_put(out, ",");
        const loc at = from_lsp(json_int(json_get(positions->items[p], "line"), 0),
                                json_int(json_get(positions->items[p], "character"), 0));
        span_list spans = {0};
        selection_spans(at, &spans);
        if (spans.count == 0) add_span(&spans, at, at, at); // Each position gets one
        // Innermost first, each with the one around it as its parent
        for (int i = spans.count - 1; i >= 0; i--) {
            jb_put(out, "{\"range\":");
            write_edit_range(out, spans.items[i].start, spans.items[i].end);
            if (i > 0) jb_put(out, ",\"parent\":");
        }
        for (int i = 0; i < spans.count; i++) jb_put(out, "}");
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Folding: blocks and literals over several lines, and runs of comment lines

static void folding_range(jbuf *out, int *written, const int first, const int last, const char *kind)
{
    if (last <= first) return;
    if ((*written)++) jb_put(out, ",");
    jb_printf(out, "{\"startLine\":%d,\"endLine\":%d%s%s%s}", first - 1, last - 1, kind ? ",\"kind\":\"" : "",
              kind ? kind : "", kind ? "\"" : "");
}

static const char *token_start(const token *t);
static int line_of(const char *p);
static const unit *doc_unit(void);

// At the start of a line no code is read from (see lex_all_spans), the start
// of the first line after it that has code, or `limit`; anywhere else `p`.
static const char *past_inactive(const char *p, const char *limit)
{
    if (p != DOC->src.text && p[-1] != '\n') return p;
    for (int line = line_of(p); line <= DOC->lines.count && DOC->inactive[line]; line++) {
        p = line < DOC->lines.count ? DOC->lines.items[line] : DOC->src.text + DOC->src.len;
    }
    return p < limit ? p : limit;
}

// The '(' that the ')' at token `close` closes, or -1.
static int opening(const int close)
{
    int parens = 0;
    for (int k = close; k >= 0; k--) {
        if (DOC->toks[k].kind == T_RPAREN) parens++;
        else if (DOC->toks[k].kind == T_LPAREN && --parens == 0) return k;
    }
    return -1;
}

// The line a command starts on, for the '{' at token `brace` that opens its code: `command(int slot)`, whose
// name and what its code takes can be on the next line. 0 for another brace.
static int command_line(const int brace)
{
    if (brace < 1 || DOC->toks[brace - 1].kind != T_RPAREN) return 0;
    int name = opening(brace - 1) - 1; // PickCard, or an override's Cards.PickCard
    while (name >= 2 && DOC->toks[name - 1].kind == T_DOT && DOC->toks[name - 2].kind == T_IDENT) name -= 2;
    if (name < 1 || DOC->toks[name].kind != T_IDENT || DOC->toks[name - 1].kind != T_RPAREN) return 0;
    const int values = opening(name - 1);
    if (values < 1 || DOC->toks[values - 1].kind != T_IDENT || !str_eq_c(DOC->toks[values - 1].text, "command")) return 0;
    return DOC->toks[values - 1].at.line;
}

void analysis_folding_ranges(jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    jb_put(out, "[");
    int written = 0;
    // A block folds from the line that introduces it, even when its `{` is on
    // a line of its own below, and keeps its `}` in sight. So do arguments,
    // parameters and a list's elements over several lines, keeping their `)`
    // or `]` in sight when it starts a line.
    int *open = arena_alloc(sizeof(int) * ((size_t)DOC->tok_count + 1));
    int depth = 0;
    for (int i = 0; i < DOC->tok_count; i++) {
        const token *t = &DOC->toks[i];
        if (t->kind == T_LBRACE || t->kind == T_LPAREN || t->kind == T_LBRACKET) {
            open[depth++] = i;
        } else if ((t->kind == T_RBRACE || t->kind == T_RPAREN || t->kind == T_RBRACKET) && depth > 0) {
            const int o = open[--depth];
            int first = DOC->toks[o].at.line;
            if (t->kind != T_RBRACE) {
                const bool starts_line = DOC->toks[i - 1].at.line != t->at.line;
                folding_range(out, &written, first, starts_line ? t->at.line - 1 : t->at.line, NULL);
                continue;
            }
            if (o > 0 && DOC->toks[o - 1].at.line == first - 1 && DOC->toks[o - 1].kind != T_RBRACE
                && DOC->toks[o - 1].kind != T_SEMI) {
                first--; // component Body\n{
            }
            const int command = command_line(o); // command(int slot)\n    PickCard(mut Hand hand)\n{
            if (command > 0 && command < first) first = command;
            folding_range(out, &written, first, t->at.line - 1, NULL);
        }
    }
    // Comment lines one after another, three or more, and comments in /* */
    // over several lines: between tokens, where they are.
    for (int line = 1; line <= DOC->lines.count;) {
        int end = line;
        while (end <= DOC->lines.count && comment_line(end) && !DOC->inactive[end]) end++;
        if (end - line >= 3) folding_range(out, &written, line, end - 1, "comment");
        line = end > line ? end : line + 1;
    }
    // Each branch of an #if, from its directive to the next one of that #if.
    int *branch = arena_alloc(sizeof(int) * ((size_t)DOC->lines.count + 1)); // Open branches' first lines
    int branches = 0;
    for (int line = 1; line <= DOC->lines.count; line++) {
        if (DOC->inactive[line] != LINE_DIRECTIVE) continue;
        str text = doc_line(line);
        while (text.len > 0 && (text.ptr[0] == ' ' || text.ptr[0] == '\t' || text.ptr[0] == '#')) {
            text.ptr++;
            text.len--;
        }
        const bool opens = text.len >= 2 && memcmp(text.ptr, "if", 2) == 0 && (text.len == 2 || !isalnum((unsigned char)text.ptr[2]));
        const bool ends = text.len >= 5 && memcmp(text.ptr, "endif", 5) == 0;
        // #define and #undef are lines of their own, in no branch
        if ((text.len >= 6 && memcmp(text.ptr, "define", 6) == 0) || (text.len >= 5 && memcmp(text.ptr, "undef", 5) == 0)) continue;
        if (!opens && branches > 0) folding_range(out, &written, branch[--branches], line - 1, "region");
        if (!ends) branch[branches++] = line;
    }
    const char *p = DOC->src.text;
    for (int i = 0; i <= DOC->tok_count; i++) {
        const char *next = i < DOC->tok_count ? token_start(&DOC->toks[i]) : DOC->src.text + DOC->src.len;
        for (; p + 1 < next; p++) {
            p = past_inactive(p, next);
            if (p + 1 >= next) break;
            if (p[0] == '/' && p[1] == '/') {
                while (p < next && *p != '\n') p++;
            } else if (p[0] == '/' && p[1] == '*') {
                const char *start = p;
                p += 2;
                while (p + 1 < next && !(p[0] == '*' && p[1] == '/')) p++;
                folding_range(out, &written, line_of(start), line_of(p), "comment");
            }
        }
        if (i < DOC->tok_count) p = next + token_len(&DOC->toks[i]);
    }
    const unit *u = doc_unit();
    for (int k = 0; u && k < u->using_at.count;) {
        const loc *at = u->using_at.items;
        int last = k;
        while (last + 1 < u->using_at.count && at[last + 1].line == at[last].line + 1) last++;
        folding_range(out, &written, at[k].line, at[last].line, "imports");
        k = last + 1;
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Inlay hints: the type a `var` gets, and parameter names at literal arguments

static bool is_literal(const expr *e)
{
    if (e->kind == E_UNARY && e->op == T_MINUS) e = e->lhs;
    return e->kind == E_INT || e->kind == E_FLOAT || e->kind == E_BOOL || e->kind == E_STRING || e->kind == E_DEFAULT;
}

// Where an expression starts: its leftmost token. An argument written with
// `out` starts at the word.
static loc expr_start(const expr *e)
{
    if (e->is_out && e->out_at.line > 0) return e->out_at;
    for (;;) {
        if ((e->kind == E_MEMBER || e->kind == E_METHOD || e->kind == E_INDEX || e->kind == E_SWITCH) && e->object) e = e->object;
        else if (e->kind == E_BINARY || e->kind == E_COALESCE || e->kind == E_IS || e->kind == E_DEFAULTED) e = e->lhs;
        else if (e->kind == E_CONDITIONAL) e = e->cond;
        else break;
    }
    return e->kind == E_LITERAL && e->qual_at.line ? e->qual_at : e->at;
}

// Where a statement starts: an assignment's and a call's `at` is past it.
static loc stmt_start(const stmt *s)
{
    if (s->kind == S_EXPR) return expr_start(s->value);
    if (s->kind == S_ASSIGN && s->target) {
        const loc target = expr_start(s->target);
        return loc_cmp(target, s->at) < 0 ? target : s->at; // i++, or ++i
    }
    return s->at;
}

// The token at or just after `at` in its file.
static int token_from(const loc at)
{
    if (at.file < 0 || at.file >= A.file_count) return -1;
    const afile *f = &A.files[at.file];
    int lo = 0;
    int hi = f->tok_count;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (loc_cmp(f->toks[mid].at, at) < 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

static loc token_end(const token *t);

// The bracket that closes the one at token `open` of the expression's file:
// its index, or the last token's where a syntax error left it open.
static int closing(const loc at, const int open)
{
    const afile *f = &A.files[at.file];
    int depth = 0;
    for (int i = open; i < f->tok_count; i++) {
        const tok_kind k = f->toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if ((k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) && --depth == 0) return i;
    }
    return f->tok_count - 1;
}

static loc stmt_end(const stmt *s);

static loc expr_end(const expr *e)
{
    const afile *f = &A.files[e->at.file];
    const int t = token_at(e->at);
    switch (e->kind) {
    case E_NAME:
        if (e->out_local && e->out_local->discard) break; // `out _`: its name is generated code's, and its token the `_`
        return (loc){e->at.line, e->at.col + e->name.len, e->at.file};
    case E_MEMBER: return (loc){e->at.line, e->at.col + e->member.len, e->at.file};
    case E_BINARY: case E_COALESCE: case E_CONDITIONAL: return expr_end(e->rhs);
    case E_SWITCH: return e->end;
    case E_UNARY: case E_TRY: case E_AWAIT: return expr_end(e->lhs);
    case E_STEP: return e->postfix ? (loc){e->at.line, e->at.col + 2, e->at.file} : expr_end(e->lhs);
    case E_IS: { // x is int score: to the name, or to the type
        const stmt *b = e->binding;
        if (b) return (loc){b->name_at.line, b->name_at.col + b->name.len, e->at.file};
        return (loc){e->pattern_at.line, e->pattern_at.col + last_part(e->pattern).len, e->at.file};
    }
    case E_CALL: case E_METHOD: {
        if (e->block) return stmt_end(e->block); // Its block, after the call
        int open = t + 1;
        if (t >= 0 && e->type_arg.len > 0) { // world.Get<Health>(e): its '(' is past the type in <>
            while (open < f->tok_count && f->toks[open].kind != T_LPAREN) open++;
        }
        if (t < 0 || open >= f->tok_count || f->toks[open].kind != T_LPAREN) {
            return e->args.count > 0 ? expr_end(e->args.items[e->args.count - 1]) : e->at; // cells[x, y]'s position
        }
        return token_end(&f->toks[closing(e->at, open)]);
    }
    case E_LITERAL: // Body { ... }: the '{' after its name
        if (t >= 0 && t + 1 < f->tok_count && f->toks[t + 1].kind == T_LBRACE) {
            return token_end(&f->toks[closing(e->at, t + 1)]);
        }
        break;
    case E_INDEX: case E_LIST: // `at` is the '['
        if (t >= 0) return token_end(&f->toks[closing(e->at, t)]);
        break;
    case E_INTERP: // To the part that ends with the quote, past those of text in its values
        for (int i = t, depth = 0; i >= 0 && i < f->tok_count; i++) {
            const token *part = &f->toks[i];
            if (part->kind != T_INTERP && part->kind != T_INTERP_PART) continue;
            if (part->kind == T_INTERP) depth++;
            if (part->text.ptr[part->text.len - 1] == '"' && --depth == 0) return token_end(part);
        }
        break;
    default:
        break;
    }
    return t >= 0 ? token_end(&f->toks[t]) : e->at; // A literal, this, default, null, or a value's `!`
}

static loc stmt_end(const stmt *s)
{
    switch (s->kind) {
    case S_BLOCK:
    case S_SWITCH:
        return (loc){s->end.line, s->end.col + 1, s->end.file};
    case S_IF:
        return stmt_end(s->else_stmt ? s->else_stmt : s->then_stmt);
    case S_WHILE:
    case S_FOR:
    case S_FOREACH:
    case S_PARALLEL:
        if (s->then_stmt) return stmt_end(s->then_stmt);
        break;
    case S_EXPR:
        if (s->value->block) return stmt_end(s->value->block); // A call with a block after it
        break;
    default:
        break;
    }
    // To its ';', or to the '}' around it where a syntax error cut it short.
    const loc start = stmt_start(s);
    const afile *f = &A.files[start.file];
    int depth = 0;
    int i = token_from(start);
    for (; i < f->tok_count; i++) {
        const tok_kind k = f->toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if ((k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) && --depth < 0) break;
        else if (k == T_SEMI && depth == 0) return token_end(&f->toks[i]);
    }
    return i > 0 ? token_end(&f->toks[i - 1]) : start;
}

static void inlay_hint(jbuf *out, int *written, const loc at, const char *label, const int kind, const bool before)
{
    if ((*written)++) jb_put(out, ",");
    jb_put(out, "{\"position\":");
    write_position(out, at);
    jb_put(out, ",\"label\":");
    jb_string(out, label);
    jb_printf(out, ",\"kind\":%d,\"%s\":true}", kind, before ? "paddingRight" : "paddingLeft");
}

static int call_param_names(const expr *call, str *names, str *types, int max);

void analysis_inlay_hints(const int start_line, const int end_line, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    enum { HINT_TYPE = 1, HINT_PARAMETER = 2 };
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; i < A.occs.count; i++) { // `var speed = ...`: speed's type
        const occurrence *o = &A.occs.items[i];
        if (o->at.file != A.doc || o->kind != OCC_LOCAL || !o->declaration || o->local->type_name.len > 0) continue;
        if (o->at.line - 1 < start_line || o->at.line - 1 > end_line || o->type.kind == TY_ERROR) continue;
        sb label = {0};
        sb_printf(&label, ": %s", type_name(o->type));
        inlay_hint(out, &written, (loc){o->at.line, o->at.col + o->len, o->at.file}, label.data, HINT_TYPE, false);
    }
    for (int i = 0; i < A.calls.count; i++) { // Heal(unit.stats, amount: 2), Draw.Circle(p, radius: 3, color)
        const expr *call = A.calls.items[i];
        if (call->at.file != A.doc || call->at.line - 1 < start_line || call->at.line - 1 > end_line) continue;
        const decl *command = called_command(call);
        const int most = command ? command->fields.count : call->args.count; // A command's values, or the call's arguments
        str *names = arena_alloc(sizeof(str) * (size_t)(most > 0 ? most : 1));
        const int count = call_param_names(call, names, NULL, most);
        for (int n = 0; n < written_count(call); n++) {
            const int k = written_param(call, n);
            const expr *arg = written_arg(call, n);
            if (k >= count || written_name(call, n).len > 0) continue; // One written with its name says it already
            // A one-letter name (float3's x, y, z, Color's r, g, b) says no more than where the argument is.
            if (!is_literal(arg) || names[k].len <= 1) continue;
            sb label = {0};
            sb_printf(&label, STR_FMT ":", STR_ARG(names[k]));
            inlay_hint(out, &written, expr_start(arg), label.data, HINT_PARAMETER, true);
        }
    }
    jb_put(out, "]");
    arena_rewind(temporary);
}

// Whether `name` holds the letters of `query` in order, ignoring case, as
// editors match symbols: "stHp" finds "StatsHelp".
static bool fuzzy_match(const str name, const char *query)
{
    int k = 0;
    for (const char *q = query; *q; q++) {
        while (k < name.len && tolower((unsigned char)name.ptr[k]) != tolower((unsigned char)*q)) k++;
        if (k == name.len) return false;
        k++;
    }
    return true;
}

static void workspace_symbol(const workspace_symbol_fn symbol, void *user, const str name, const int kind, const loc at,
                             const int len, const str container)
{
    jbuf buffer = {0};
    jbuf *out = &buffer;
    jb_put(out, "{\"name\":");
    jb_string_n(out, name.ptr, (size_t)name.len);
    jb_printf(out, ",\"kind\":%d,\"location\":{\"uri\":", kind);
    jb_string(out, A.files[at.file].uri);
    jb_put(out, ",\"range\":");
    write_range(out, at, len);
    jb_put(out, "}");
    if (container.len > 0) {
        jb_put(out, ",\"containerName\":");
        jb_string_n(out, container.ptr, (size_t)container.len);
    }
    jb_put(out, "}");
    symbol(user, out);
    jb_free(out);
}

void analysis_workspace_symbols(const char *query, const workspace_symbol_fn symbol, void *user)
{
    for (int i = 0; A.prog && i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        if (d->builtin || d->preparation_owner) continue;
        if (d->generic_of) continue; // An instantiation: found as its generic
        if (command_code(d) && !d->is_override) continue; // A command is found once, by its type
        const int kind = symbol_kind(d);
        const str ns = decl_home(d) ? decl_home(d)->ns : (str){"", 0};
        if (fuzzy_match(d->name, query)) workspace_symbol(symbol, user, d->name, kind, d->at, d->name.len, ns);
        for (int k = 0; k < d->methods.count; k++) {
            const decl *m = method_written(d->methods.items[k]);
            if (m->is_operator || !fuzzy_match(m->name, query)) continue;
            if (m->accessor && m->is_mut_method && m->accessor->get) continue;
            workspace_symbol(symbol, user, m->name, m->accessor ? SYMBOL_PROPERTY : SYMBOL_METHOD, m->at, m->name.len, d->qualified);
        }
    }
}

// ---------------------------------------------------------------------------
// Semantic tokens: highlighting from what names mean, not how they look

static const char *const token_types[] = {"namespace", "type",     "struct", "class",   "interface", "parameter",
                                          "variable",  "property", "enumMember", "function", "method", "keyword",
                                          "decorator", "enum", "comment", "macro"};
enum { ST_NAMESPACE, ST_TYPE, ST_STRUCT, ST_CLASS, ST_INTERFACE, ST_PARAMETER, ST_VARIABLE, ST_PROPERTY,
       ST_ENUM_MEMBER, ST_FUNCTION, ST_METHOD, ST_KEYWORD, ST_DECORATOR, ST_ENUM, ST_COMMENT, ST_MACRO };

// Lowercase built-in value types (float3, int, bool, ...) read as keywords,
// like C#'s float and int.
static bool is_keyword_type(const type t)
{
    switch (t.kind) {
    case TY_BOOL: case TY_BYTE: case TY_CHAR: case TY_INT: case TY_LONG: case TY_INT2: case TY_INT3: case TY_INT4: case TY_FLOAT: case TY_FLOAT2:
    case TY_FLOAT3: case TY_FLOAT4: case TY_DOUBLE: case TY_DOUBLE2: case TY_DOUBLE3: case TY_DOUBLE4: case TY_QUATERNION: case TY_FLOAT2X2: case TY_FLOAT3X3: case TY_FLOAT4X4:
    case TY_DOUBLE2X2: case TY_DOUBLE3X3: case TY_DOUBLE4X4:
        return true;
    default:
        return false;
    }
}

// `local` is Tide's own: a local field of the match's component or singleton,
// which editors can color apart from the match's fields.
static const char *const token_modifiers[] = {"declaration", "readonly", "static", "defaultLibrary", "local"};
enum { SM_DECLARATION = 1, SM_READONLY = 2, SM_STATIC = 4, SM_DEFAULT_LIBRARY = 8, SM_LOCAL = 16 };

void analysis_semantic_legend(jbuf *out)
{
    jb_put(out, "{\"tokenTypes\":[");
    for (size_t i = 0; i < sizeof token_types / sizeof token_types[0]; i++) {
        if (i) jb_put(out, ",");
        jb_string(out, token_types[i]);
    }
    jb_put(out, "],\"tokenModifiers\":[");
    for (size_t i = 0; i < sizeof token_modifiers / sizeof token_modifiers[0]; i++) {
        if (i) jb_put(out, ",");
        jb_string(out, token_modifiers[i]);
    }
    jb_put(out, "]}");
}

static void classify(const occurrence *o, int *type, int *mods)
{
    *mods = o->declaration ? SM_DECLARATION : 0;
    switch (o->kind) {
    case OCC_TYPE:
        if (o->backing) { // byte, like int
            *type = ST_KEYWORD;
            *mods = 0;
            break;
        }
        if (!o->decl) {
            *type = is_keyword_type(o->type) ? ST_KEYWORD : ST_TYPE; // Color, Entity, PlayerID are types
            *mods = is_keyword_type(o->type) ? 0 : *mods | SM_DEFAULT_LIBRARY;
            break;
        }
        if (o->decl->kind == DECL_EVENT && o->decl->is_command) { // Declared and called as a function is
            *type = ST_FUNCTION;
            break;
        }
        // Components and structs are structs, singletons classes, inputs
        // interfaces, and the device records types: editors can color each kind.
        *type = o->decl->kind == DECL_COMPONENT || o->decl->kind == DECL_STRUCT || o->decl->kind == DECL_EVENT ? ST_STRUCT
              : o->decl->kind == DECL_ENUM      ? ST_ENUM
              : o->decl->kind == DECL_INPUT     ? ST_INTERFACE
              : o->decl->kind == DECL_RECORD || o->decl->kind == DECL_ALIAS ? ST_TYPE
                                                : ST_CLASS;
        if (o->decl->builtin) *mods |= SM_DEFAULT_LIBRARY;
        break;
    case OCC_SYSTEM: *type = ST_FUNCTION; break;
    case OCC_FIELD:
        if (o->decl && o->decl->kind == DECL_EVENT && o->decl->is_command) { // What a command is called with, read-only in its code
            *type = ST_PARAMETER;
            *mods |= SM_READONLY;
            break;
        }
        *type = ST_PROPERTY;
        if (o->decl && o->decl->builtin) *mods |= SM_DEFAULT_LIBRARY;
        if (o->decl == A.prog->pixel || o->decl == A.prog->placed || o->decl == A.prog->invocation) *mods |= SM_READONLY;
        if (o->field && o->field->is_local) *mods |= SM_LOCAL;
        break;
    case OCC_PARAM:
        *type = o->object_type.decl && o->object_type.decl->query_row ? ST_PROPERTY : ST_PARAMETER;
        if (o->param->mode != PARAM_MUT) *mods |= SM_READONLY;
        break;
    case OCC_LOCAL:
        *type = ST_VARIABLE;
        if (!o->local->is_mut) *mods |= SM_READONLY;
        break;
    case OCC_OWNER: *type = ST_NAMESPACE; *mods |= SM_DEFAULT_LIBRARY; break;
    case OCC_FUNCTION:
        *type = ST_FUNCTION;
        if (!is_routine(o->decl)) *mods |= SM_DEFAULT_LIBRARY | SM_STATIC;
        break;
    case OCC_CONSTANT: *type = ST_ENUM_MEMBER; *mods |= SM_DEFAULT_LIBRARY | SM_STATIC | SM_READONLY; break;
    case OCC_CONST:
        *type = o->decl && o->decl->kind == DECL_ASSET ? ST_VARIABLE : ST_ENUM_MEMBER;
        *mods |= SM_READONLY;
        if (!o->decl || o->decl->kind != DECL_ASSET) *mods |= SM_STATIC; // Constants, like Math.PI
        break;
    case OCC_SETTING: *type = ST_PROPERTY; *mods |= SM_DEFAULT_LIBRARY; break;
    case OCC_METHOD:
        if (is_operator_decl(o->decl)) {
            *type = ST_KEYWORD;
            *mods = 0;
        } else if (is_routine(o->decl)) {
            *type = o->decl->accessor ? ST_PROPERTY : ST_METHOD;
            if (o->decl->accessor && !o->decl->accessor->set) *mods |= SM_READONLY;
        } else if (o->decl && o->decl->kind == DECL_INPUT
                   && (str_eq_c(o->name, "Sample") || str_eq_c(o->name, "Sanitize") || str_eq_c(o->name, "Predict"))) { // The input's own members
            *type = ST_KEYWORD;
            *mods = 0;
        } else {
            *type = ST_METHOD;
            *mods |= SM_DEFAULT_LIBRARY;
        }
        break;
    case OCC_ATTRIBUTE: *type = ST_DECORATOR; *mods = 0; break;
    case OCC_MEMBER:
        *type = ST_PROPERTY;
        *mods |= SM_DEFAULT_LIBRARY;
        if (o->object_type.decl && o->object_type.decl->query_row) *mods |= SM_READONLY;
        break;
    case OCC_NAMESPACE: *type = ST_NAMESPACE; break;
    case OCC_ENUM_MEMBER: *type = ST_ENUM_MEMBER; *mods |= SM_READONLY; break;
    case OCC_THIS: *type = ST_KEYWORD; *mods = 0; break;
    case OCC_DEFAULT: *type = ST_KEYWORD; *mods = 0; break;
    case OCC_OWNERSHIP: *type = ST_KEYWORD; *mods = 0; break;
    case OCC_VERIFIED: *type = ST_KEYWORD; *mods = 0; break;
    case OCC_PREVIOUS: *type = ST_KEYWORD; *mods = 0; break;
    case OCC_OUT: *type = ST_KEYWORD; *mods = 0; break; // A word only before a parameter's type and before an argument
    case OCC_REPLACE: *type = ST_KEYWORD; *mods = 0; break; // `virtual` and `override`, words only before a declaration
    }
}

typedef struct semantic_token {
    int line; // From 0
    int col;  // In UTF-16 units
    int len;
    int type;
    int mods;
} semantic_token;

typedef VEC(semantic_token) semantic_tokens;

// `n` bytes of UTF-8 in UTF-16 units, as editors count.
static int utf16_len(const char *p, const int n)
{
    int units = 0;
    for (int i = 0; i < n; i++) {
        const unsigned char c = (unsigned char)p[i];
        if ((c & 0xC0) != 0x80) units += c >= 0xF0 ? 2 : 1;
    }
    return units;
}

// A directive's line: its word (#if) a keyword and the symbols in it macros.
// Lines it leaves out read as comments, as editors gray out such code.
static void inactive_tokens(const int line, semantic_tokens *toks)
{
    const str text = doc_line(line);
    if (DOC->inactive[line] == LINE_LEFT_OUT) {
        int start = 0;
        while (start < text.len && (text.ptr[start] == ' ' || text.ptr[start] == '\t')) start++;
        if (start == text.len) return;
        const semantic_token t = {line - 1, utf16_len(text.ptr, start), utf16_len(text.ptr + start, text.len - start),
                                  ST_COMMENT, 0};
        vec_push(*toks, t);
        return;
    }
    int i = 0;
    while (i < text.len && text.ptr[i] != '#') i++;
    int word = i + 1;
    while (word < text.len && (text.ptr[word] == ' ' || text.ptr[word] == '\t')) word++;
    int end = word;
    while (end < text.len && isalnum((unsigned char)text.ptr[end])) end++;
    const semantic_token directive = {line - 1, utf16_len(text.ptr, i), end - i, ST_KEYWORD, 0};
    vec_push(*toks, directive);
    for (int k = end; k < text.len;) {
        if (text.ptr[k] == '/' && k + 1 < text.len && text.ptr[k + 1] == '/') break; // A comment after it
        if (!isalpha((unsigned char)text.ptr[k]) && text.ptr[k] != '_') {
            k++;
            continue;
        }
        int name = k;
        while (k < text.len && (isalnum((unsigned char)text.ptr[k]) || text.ptr[k] == '_')) k++;
        const bool literal = (k - name == 4 && memcmp(text.ptr + name, "true", 4) == 0)
                          || (k - name == 5 && memcmp(text.ptr + name, "false", 5) == 0);
        const semantic_token symbol = {line - 1, utf16_len(text.ptr, name), k - name, literal ? ST_KEYWORD : ST_MACRO, 0};
        vec_push(*toks, symbol);
    }
}

static int semantic_order(const void *a, const void *b)
{
    const semantic_token *x = a;
    const semantic_token *y = b;
    return x->line != y->line ? (x->line > y->line) - (x->line < y->line) : (x->col > y->col) - (x->col < y->col);
}

void analysis_semantic_tokens(jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    semantic_tokens toks = {0};
    for (int i = 0; i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (o->at.file != A.doc) continue;
        if (is_operator_decl(o->decl) && !o->declaration) continue; // `+` in code: the editor colors it as an operator
        semantic_token t = {o->at.line - 1, utf16_col(o->at), o->len, 0, 0};
        classify(o, &t.type, &t.mods);
        vec_push(toks, t);
    }
    // `frag` and `vert` are words only where a declaration starts, before its name, which an override
    // can write with a namespace
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        int name = is_shader(d) && d->at.file == A.doc ? token_at(d->at) : -1;
        while (name >= 2 && DOC->toks[name - 1].kind == T_DOT && DOC->toks[name - 2].kind == T_IDENT) name -= 2;
        if (name < 1) continue;
        const token *word = &DOC->toks[name - 1];
        const semantic_token t = {word->at.line - 1, utf16_col(word->at), word->text.len, ST_KEYWORD, 0};
        vec_push(toks, t);
    }
    for (int i = 0; i < DOC->tok_count; i++) {
        if (!DOC->query_keywords[i]) continue;
        const token *word = &DOC->toks[i];
        vec_push(toks, ((semantic_token){word->at.line - 1, utf16_col(word->at), 5, ST_KEYWORD, 0}));
    }
    for (int line = 1; line <= DOC->lines.count; line++) {
        if (DOC->inactive[line]) inactive_tokens(line, &toks);
    }
    if (toks.count > 0) qsort(toks.items, (size_t)toks.count, sizeof(semantic_token), semantic_order);
    jb_put(out, "{\"data\":[");
    int prev_line = 0;
    int prev_col = 0;
    for (int i = 0; i < toks.count; i++) {
        const semantic_token *t = &toks.items[i];
        const int delta_col = t->line == prev_line ? t->col - prev_col : t->col;
        jb_printf(out, "%s%d,%d,%d,%d,%d", i ? "," : "", t->line - prev_line, delta_col, t->len, t->type, t->mods);
        prev_line = t->line;
        prev_col = t->col;
    }
    jb_put(out, "]}");
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Completion

enum {
    CK_METHOD = 2, CK_FUNCTION = 3, CK_FIELD = 5, CK_VARIABLE = 6, CK_CLASS = 7, CK_INTERFACE = 8, CK_MODULE = 9,
    CK_PROPERTY = 10, CK_ENUM = 13, CK_KEYWORD = 14, CK_SNIPPET = 15, CK_ENUM_MEMBER = 20, CK_CONSTANT = 21, CK_STRUCT = 22,
    CK_EVENT = 23,
};

typedef struct completion {
    jbuf *out;
    int count;
    VEC(const char *) seen;
} completion;

static void complete_asset_path(completion *c, int tok, loc at);

static void item(completion *c, const char *label, const int kind, const char *detail, const char *doc,
                 const char *snippet)
{
    for (int i = 0; i < c->seen.count; i++) {
        if (strcmp(c->seen.items[i], label) == 0) return;
    }
    vec_push(c->seen, label);
    if (c->count++) jb_put(c->out, ",");
    jb_put(c->out, "{\"label\":");
    jb_string(c->out, label);
    jb_printf(c->out, ",\"kind\":%d", kind);
    if (detail) {
        jb_put(c->out, ",\"detail\":");
        jb_string(c->out, detail);
    }
    if (doc) {
        jb_put(c->out, ",\"documentation\":{\"kind\":\"markdown\",\"value\":");
        jb_string(c->out, doc);
        jb_put(c->out, "}");
    }
    if (snippet) {
        jb_put(c->out, ",\"insertText\":");
        jb_string(c->out, snippet);
        jb_put(c->out, ",\"insertTextFormat\":2");
    }
    jb_put(c->out, "}");
}

typedef struct scope {
    const decl *decl;           // The system, view, method, function or input whose body holds the cursor, or NULL
    const decl *fields_of;      // Whose fields plain names refer to: the input in Sample, a type in its methods
    bool in_input;
    bool in_sanitize; // Sanitize or Predict: input-only scope
    bool in_predict;
    VEC(const stmt *) locals;   // Locals declared before the cursor, still in scope
} scope;

static bool block_contains(const stmt *block, const loc at)
{
    return block && block->kind == S_BLOCK && block->at.file == at.file && loc_cmp(block->at, at) < 0
        && loc_cmp(at, block->end) <= 0;
}

// Whether the cursor is in a statement's body: a block, or a statement of its
// own without braces, as in `foreach (var p in ps) Use(p);`.
static bool body_contains(const stmt *body, const loc at)
{
    if (!body || body->kind == S_BLOCK) return block_contains(body, at);
    return body->at.file == at.file && loc_cmp(stmt_start(body), at) <= 0 && loc_cmp(at, stmt_end(body)) <= 0;
}

static void collect_list(stmt *const *stmts, int count, loc at, scope *sc);

static void collect_body(stmt *const *body, const loc at, scope *sc)
{
    if ((*body)->kind == S_BLOCK) collect_list((*body)->stmts.items, (*body)->stmts.count, at, sc);
    else collect_list(body, 1, at, sc);
}

// The names `is` gives in a condition, joined by &&: in scope where it's true.
static void collect_bindings(const expr *cond, scope *sc)
{
    if (!cond) return;
    if (cond->kind == E_IS && cond->binding) vec_push(sc->locals, cond->binding);
    if (cond->kind != E_BINARY || cond->op != T_AND) return;
    collect_bindings(cond->lhs, sc);
    collect_bindings(cond->rhs, sc);
}

static void collect_locals(const stmt *block, const loc at, scope *sc)
{
    collect_list(block->stmts.items, block->stmts.count, at, sc);
}

typedef VEC(const stmt *) local_list;

// The locals `out` arguments declare in an expression, `out var half`, in the
// order they're written. Not those in a call's block: they're the block's.
static void out_locals(const expr *e, local_list *found)
{
    if (!e) return;
    if (e->is_out && e->out_local && !e->out_local->discard) vec_push(*found, e->out_local);
    out_locals(e->object, found);
    out_locals(e->cond, found);
    out_locals(e->lhs, found);
    out_locals(e->rhs, found);
    for (int i = 0; i < written_count(e); i++) out_locals(written_arg(e, i), found);
    for (int i = 0; e->kind == E_LITERAL && i < e->inits.count; i++) out_locals(e->inits.items[i].value, found);
}

// Those of them declared before the cursor: in scope from there on.
static void collect_outs(const expr *e, const loc at, scope *sc)
{
    local_list found = {0};
    out_locals(e, &found);
    for (int i = 0; i < found.count; i++) {
        if (loc_cmp(found.items[i]->name_at, at) < 0) vec_push(sc->locals, found.items[i]);
    }
}

// What the `out` arguments in a statement's own expressions declared before
// the cursor, as the checker has it: a statement's, an if's condition's, a
// switch's value's and a foreach's list's are the enclosing block's, so the
// list of statements they're in has them; a while's and a for's header's are
// the loop's own, in scope up to its end.
static void collect_stmt_outs(const stmt *s, const loc at, scope *sc)
{
    if (!s) return;
    if (s->kind == S_WHILE || s->kind == S_FOR) {
        if (loc_cmp(at, stmt_end(s)) > 0) return;
        collect_stmt_outs(s->init, at, sc);
        collect_outs(s->cond, at, sc);
        collect_stmt_outs(s->step, at, sc);
        return;
    }
    collect_outs(s->cond, at, sc);
    collect_outs(s->target, at, sc);
    collect_outs(s->value, at, sc);
    collect_outs(s->by, at, sc);
    collect_outs(s->offset, at, sc);
}

// The locals declared before the cursor in a list of statements, and in the
// ones around it.
static void collect_list(stmt *const *stmts, const int count, const loc at, scope *sc)
{
    for (int i = 0; i < count; i++) {
        const stmt *s = stmts[i];
        if (loc_cmp(s->at, at) >= 0) break;
        if (s->kind == S_VAR && loc_cmp(s->name_at, at) < 0) vec_push(sc->locals, s);
        collect_stmt_outs(s, at, sc); // if (TryHalf(8, out var half)): half, from there on
        if (block_contains(s, at)) collect_locals(s, at, sc);
        if (s->kind == S_IF) {
            if (body_contains(s->then_stmt, at)) {
                collect_bindings(s->cond, sc); // if (Parse(t) is int score)
                collect_body(&s->then_stmt, at, sc);
            }
            if (body_contains(s->else_stmt, at)) collect_body(&s->else_stmt, at, sc); // else if (...) too
        }
        if ((s->kind == S_FOREACH || s->kind == S_PARALLEL) && body_contains(s->then_stmt, at)) {
            vec_push(sc->locals, s); // foreach (var item in ...)
            collect_body(&s->then_stmt, at, sc);
        }
        if ((s->kind == S_WHILE || s->kind == S_FOR) && body_contains(s->then_stmt, at)) {
            if (s->init && s->init->kind == S_VAR) vec_push(sc->locals, s->init); // for (var i = 0; ...)
            collect_bindings(s->cond, sc);
            collect_body(&s->then_stmt, at, sc);
        }
        if (s->kind == S_EXPR && block_contains(s->value->block, at)) {
            for (int k = 0; k < 2; k++) { // items.Sort(a, b) { ... }: its two elements
                if (s->value->compare[k]) vec_push(sc->locals, s->value->compare[k]);
            }
            const param *edited = s->value->edit_binding;
            if (edited) { // world.Edit<Party>(id, party) { ... }: its name, the entity's component, as a local of its type is
                stmt *local = arena_alloc(sizeof *local);
                memset(local, 0, sizeof *local);
                local->kind = S_VAR;
                local->name = edited->name;
                local->name_at = edited->name_at;
                local->type = edited->type;
                local->is_mut = true;
                vec_push(sc->locals, local);
            }
            collect_locals(s->value->block, at, sc);
        }
        if (s->kind == S_SWITCH && loc_cmp(at, s->end) <= 0) {
            // The section the cursor is in: from its first label to the next section's.
            for (int k = 0; k < s->cases.count; k++) {
                const switch_case *section = &s->cases.items[k];
                const bool started = section->label_at.count > 0 && loc_cmp(section->label_at.items[0], at) < 0;
                const bool ended = k + 1 < s->cases.count && s->cases.items[k + 1].label_at.count > 0
                                && loc_cmp(s->cases.items[k + 1].label_at.items[0], at) < 0;
                if (started && !ended) collect_list(section->body.items, section->body.count, at, sc);
            }
        }
    }
}

static scope scope_at(const loc at)
{
    scope sc = {0};
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        for (int k = 0; k < d->methods.count; k++) {
            const decl *m = method_written(d->methods.items[k]);
            if (!block_contains(m->body, at)) continue;
            sc.decl = m;
            sc.fields_of = m->is_operator ? NULL : d;
            collect_locals(m->body, at, &sc);
        }
        const bool sanitize = block_contains(d->sanitize, at);
        const bool predict = block_contains(d->predict, at);
        if (d->builtin || (!block_contains(d->body, at) && !sanitize && !predict)) continue;
        sc.decl = d;
        sc.in_input = d->kind == DECL_INPUT;
        sc.fields_of = d->preparation_owner ? d->preparation_owner : sc.in_input ? d : d->kind == DECL_METHOD ? d->owner : NULL; // An override of a method: its type's
        sc.in_sanitize = sanitize || predict;
        sc.in_predict = predict;
        collect_locals(predict ? d->predict : sanitize ? d->sanitize : d->body, at, &sc);
    }
    return sc;
}

// The type of `this` in scope: a frag's pixel, a vert's vertex as it's placed,
// the entity the code runs for, or a component method's. TY_ERROR where
// there's none.
static type this_type(const scope *sc)
{
    const decl *d = sc->decl;
    if (!d || sc->in_input) return (type){TY_ERROR, NULL};
    if (is_shader(d)) return (type){TY_RECORD, d->is_compute ? A.prog->invocation : d->is_frag ? A.prog->pixel : A.prog->placed};
    if (d->kind == DECL_METHOD && !d->is_operator && !d->is_interpolate && d->owner && d->owner->kind == DECL_COMPONENT) {
        return (type){d->owner->is_local ? TY_LOCAL_ENTITY : TY_ENTITY, NULL};
    }
    if (d->kind == DECL_SYSTEM && d->per_entity) return (type){d->entity_local ? TY_LOCAL_ENTITY : TY_ENTITY, NULL};
    return (type){TY_ERROR, NULL};
}

static type name_type(const scope *sc, const str name, const param **param_out)
{
    *param_out = NULL;
    for (int i = sc->locals.count - 1; i >= 0; i--) {
        if (str_eq(sc->locals.items[i]->name, name)) return sc->locals.items[i]->type;
    }
    if (!sc->decl) return (type){TY_ERROR, NULL};
    for (int i = 0; i < sc->decl->params.count && !sc->in_sanitize; i++) {
        const param *p = &sc->decl->params.items[i];
        if (p->name.len > 0 && !p->command_payload && str_eq(p->name, name)) {
            *param_out = p;
            return p->type;
        }
    }
    const decl *command = command_type(sc->decl); // What a command was called with, by name in its code
    for (int i = 0; command && i < command->fields.count; i++) {
        if (str_eq(command->fields.items[i].name, name)) return command->fields.items[i].type;
    }
    if (sc->fields_of) {
        for (int i = 0; i < sc->fields_of->fields.count; i++) {
            if (str_eq(sc->fields_of->fields.items[i].name, name)) return sc->fields_of->fields.items[i].type;
        }
    }
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ASSET && str_eq_c(name, name_for(d))) return d->return_type;
    }
    return (type){TY_ERROR, NULL};
}

static bool is_swizzle(const str member, const int dim)
{
    if (member.len < 1 || member.len > 4) return false;
    for (int i = 0; i < member.len; i++) {
        const char *at = strchr("xyzw", member.ptr[i]);
        if (!at || at - "xyzw" >= dim) return false;
    }
    return true;
}

// The type of `t.member`, or TY_ERROR.
// List<T> of `element`, where the program has one: TY_ERROR otherwise.
static type list_type(const type element)
{
    for (int i = 0; i < A.prog->lists.count; i++) {
        const type held = A.prog->lists.items[i]->fields.items[0].type;
        if (held.kind == element.kind && held.decl == element.decl) return (type){TY_LIST, A.prog->lists.items[i]};
    }
    return (type){TY_ERROR, NULL};
}

// A field's type as code reads it: the T? of a field declared one, which is kept as a struct of its value and
// whether there is one (decl.optional_of), and any other type as it is.
static type read_type(const type t)
{
    return t.kind == TY_STRUCT && t.decl && t.decl->optional_of ? (type){TY_OPTIONAL, t.decl->optional_of} : t;
}

static type member_type(const type t, const str member)
{
    if (t.kind == TY_STRUCT && t.decl && t.decl->task_handle
        && (str_eq_c(member, "isRunning") || str_eq_c(member, "isCompleted") || str_eq_c(member, "isCancelled")))
        return (type){TY_BOOL, NULL};
    if (t.kind == TY_STRUCT && t.decl && t.decl->asset_ref_of && t.decl->asset_ref_of->kind == DECL_MESH) {
        if (str_eq_c(member, "Value")) return t;
        if (str_eq_c(member, "vertices")) return list_type(t.decl->asset_ref_of->fields.items[0].type);
        if (str_eq_c(member, "indices")) return list_type((type){TY_INT, NULL});
    }
    if (t.kind == TY_STRUCT && t.decl && t.decl->asset_ref_of && str_eq_c(member, "Value")) return type_asset_reference_value(t.decl);
    if (t.kind == TY_STRUCT && t.decl && t.decl->skin_kind) {
        const decl *d = t.decl;
        if (d->skin_kind == SKIN_MESH && str_eq_c(member, "animations")) return (type){TY_STRUCT, d->skin_animations};
        if (d->skin_kind == SKIN_MESH && str_eq_c(member, "skeleton")) return (type){TY_STRUCT, d->skin_skeleton};
        if ((d->skin_kind == SKIN_ANIMATION || d->skin_kind == SKIN_POSE) && str_eq_c(member, "skeleton")) return (type){TY_STRUCT, A.prog->skeleton};
        if (d->skin_kind == SKIN_MESH && str_eq_c(member, "defaultPose")) return (type){TY_STRUCT, A.prog->pose};
        if (d->skin_kind == SKIN_MESH && str_eq_c(member, "blendShapes") && A.prog->blend_shapes) return (type){TY_STRUCT, A.prog->blend_shapes};
        if (d->skin_kind == SKIN_BLEND_SHAPES && str_eq_c(member, "count")) return (type){TY_INT, NULL};
        if (d->skin_kind == SKIN_BLEND_SHAPE && str_eq_c(member, "name")) return (type){TY_STRING, NULL};
        if (d->skin_kind == SKIN_BLEND_SHAPE && str_eq_c(member, "weight")) return (type){TY_FLOAT, NULL};
        if (d->skin_kind == SKIN_SKELETON && str_eq_c(member, "bones")) return (type){TY_STRUCT, d->skin_bones};
        if ((d->skin_kind == SKIN_ANIMATIONS || d->skin_kind == SKIN_BONES) && str_eq_c(member, "count")) return (type){TY_INT, NULL};
        if (d->skin_kind == SKIN_ANIMATION && str_eq_c(member, "name")) return (type){TY_STRING, NULL};
        if (d->skin_kind == SKIN_ANIMATION && str_eq_c(member, "duration")) return (type){TY_FLOAT, NULL};
        if (d->skin_kind == SKIN_BONE && str_eq_c(member, "index")) return (type){TY_INT, NULL};
        if (d->skin_kind == SKIN_ANIMATIONS || d->skin_kind == SKIN_BONES) {
            for (int i = 0; i < d->skin_catalog.count; i++) {
                if (str_eq(d->skin_catalog.items[i].name, member)) {
                    return (type){TY_STRUCT, d->skin_kind == SKIN_ANIMATIONS ? A.prog->animation : A.prog->bone};
                }
            }
        }
    }
    if (t.kind == TY_MESH && t.decl && str_eq_c(member, "vertices")) return list_type(t.decl->fields.items[0].type);
    if (t.kind == TY_MESH && str_eq_c(member, "indices")) return list_type((type){TY_INT, NULL});
    if (t.kind == TY_RENDER_TARGET && str_eq_c(member, "color")) return (type){TY_TEXTURE, NULL};
    if (t.kind == TY_RENDER_TARGET && str_eq_c(member, "depth")) return (type){TY_DEPTH_TEXTURE, NULL};
    if (t.kind == TY_RENDER_TARGET && str_eq_c(member, "contentRevision")) return (type){TY_LONG, NULL};
    if (t.kind == TY_GPU_LIST && (str_eq_c(member, "count") || str_eq_c(member, "capacity"))) return (type){TY_INT, NULL};
    if (t.kind == TY_GPU_LIST && str_eq_c(member, "contentRevision")) return (type){TY_LONG, NULL};
    if (t.kind == TY_CUBEMAP && str_eq_c(member, "faces")) return t; // Of which an index is a RenderTarget
    if (t.kind == TY_CUBEMAP && str_eq_c(member, "depth")) return (type){TY_DEPTH_CUBEMAP, NULL};
    if (t.kind == TY_TEXTURE3D && str_eq_c(member, "size")) return (type){TY_INT3, NULL};
    if (t.kind == TY_TEXTURE3D && str_eq_c(member, "contentRevision")) return (type){TY_LONG, NULL};
    if (t.kind == TY_TEXTURE_ARRAY && str_eq_c(member, "layers")) return t; // ...and of an array's layers
    if (t.kind == TY_TEXTURE_ARRAY && str_eq_c(member, "depth")) return (type){TY_DEPTH_TEXTURE_ARRAY, NULL};
    if ((t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY) && str_eq_c(member, "size")) return (type){TY_INT2, NULL};
    if ((t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY) && str_eq_c(member, "count")) return (type){TY_INT, NULL};
    if (t.decl && (t.kind == TY_COMPONENT || t.kind == TY_SINGLETON || t.kind == TY_INPUT || t.kind == TY_RECORD
                   || t.kind == TY_STRUCT || t.kind == TY_EVENT)) {
        for (int i = 0; i < t.decl->fields.count + local_field_count(t.decl); i++) {
            if (!field_of(t.decl, i)->hidden && str_eq(field_of(t.decl, i)->name, member)) return read_type(field_of(t.decl, i)->type);
        }
    }
    const int dim = type_dim(t);
    if (dim >= 2 && is_swizzle(member, dim)) return type_is_double_based(t) ? double_vector_type(member.len) : vector_type(type_is_float_based(t), member.len);
    if (t.kind == TY_COLOR && member.len == 1 && strchr("rgba", member.ptr[0])) return (type){TY_FLOAT, NULL};
    if (t.kind == TY_RECT && (str_eq_c(member, "x") || str_eq_c(member, "y") || str_eq_c(member, "width")
                              || str_eq_c(member, "height"))) {
        return (type){TY_FLOAT, NULL};
    }
    if (t.kind == TY_COLOR && str_eq_c(member, "rgb")) return (type){TY_FLOAT3, NULL};
    if (t.kind == TY_RECT && (str_eq_c(member, "position") || str_eq_c(member, "size") || str_eq_c(member, "center"))) {
        return (type){TY_FLOAT2, NULL};
    }
    if (t.kind == TY_STRING && str_eq_c(member, "length")) return (type){TY_INT, NULL};
    if ((t.kind == TY_TEXTURE || t.kind == TY_DEPTH_TEXTURE) && str_eq_c(member, "size")) return (type){TY_INT2, NULL};
    if ((t.kind == TY_LIST || t.kind == TY_MAP || t.kind == TY_SET) && str_eq_c(member, "count")) return (type){TY_INT, NULL};
    if (t.kind == TY_RECORD && t.decl->array_of && str_eq_c(member, "count")) return (type){TY_INT, NULL};
    if (t.kind == TY_ARRAY && str_eq_c(member, "count")) return (type){TY_INT, NULL};
    if (t.kind == TY_GRID && (str_eq_c(member, "size") || str_eq_c(member, "min") || str_eq_c(member, "max"))) {
        return (type){t.decl->dims == 3 ? TY_INT3 : TY_INT2, NULL};
    }
    if (t.kind == TY_QUATERNION && str_eq_c(member, "value")) return (type){TY_FLOAT4, NULL};
    const int n = matrix_dim(t);
    if (n > 0 && member.len == 2 && member.ptr[0] == 'c' && member.ptr[1] >= '0' && member.ptr[1] < '0' + n) {
        return matrix_column(t);
    }
    return (type){TY_ERROR, NULL};
}

static bool loop_variable_named(int i);

// The type of the variable of a loop the cursor is in, named at token `use`,
// read from its header: for a body without braces that doesn't parse yet,
// like `foreach (var p in parts) Use(p.`, which has no loop to look at.
static type loop_variable_type(const scope *sc, const int use)
{
    const str name = DOC->toks[use].text;
    for (int k = use - 1; k >= 2; k--) {
        const token *t = &DOC->toks[k];
        if (t->kind == T_LBRACE || t->kind == T_RBRACE || t->kind == T_SEMI) break; // Out of the statement
        if (t->kind != T_IDENT || !str_eq(t->text, name) || !loop_variable_named(k)) continue;
        if (DOC->toks[k + 1].kind != T_IDENT || !str_eq_c(DOC->toks[k + 1].text, "in")) continue;
        int open = k - 1;
        while (DOC->toks[open].kind != T_LPAREN) open--;
        if (k - open == 2 && DOC->toks[open + 1].kind == T_IDENT) { // foreach (Stats s in
            type written;
            if (builtin_type_named(DOC->toks[open + 1].text, &written)) return written;
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if ((d->kind != DECL_STRUCT && d->kind != DECL_ENUM) || !str_eq(d->name, DOC->toks[open + 1].text)) continue;
                return (type){d->kind == DECL_STRUCT ? TY_STRUCT : TY_ENUM, (decl *)d};
            }
            return (type){TY_ERROR, NULL};
        }
        // var: an element of what it goes through, written as names: inv.items
        type of = {TY_ERROR, NULL};
        int i = k + 2;
        if (DOC->toks[i].kind == T_IDENT) {
            const param *ignored;
            of = name_type(sc, DOC->toks[i].text, &ignored);
            for (i++; DOC->toks[i].kind == T_DOT && DOC->toks[i + 1].kind == T_IDENT; i += 2) {
                of = member_type(of, DOC->toks[i + 1].text);
            }
        }
        if (of.kind == TY_LIST || of.kind == TY_SET) return of.decl->fields.items[0].type;
        if (of.kind == TY_MAP && of.decl->entry) return (type){TY_STRUCT, of.decl->entry}; // An entry: key and value
        if (of.kind == TY_GRID) return (type){of.decl->dims == 3 ? TY_INT3 : TY_INT2, NULL}; // A cell's position
        if (of.kind == TY_QUERY) return (type){TY_STRUCT, of.decl};
        if (of.kind == TY_RECORD && of.decl->array_of) return (type){TY_RECORD, of.decl->array_of}; // touches
        return (type){TY_ERROR, NULL};
    }
    return (type){TY_ERROR, NULL};
}

static void complete_commands(completion *c, bool entity, bool local);

static void complete_routine(completion *c, const decl *m, const char *name)
{
    if (m->accessor && m->is_mut_method && m->accessor->get) return;
    sb detail = {0};
    format_routine(m, &detail);
    if (m->accessor) {
        item(c, str_to_cstr(m->accessor->name), CK_PROPERTY, detail.data, "Computed by ordinary inlineable accessors.", NULL);
        return;
    }
    sb snippet = {0};
    sb_printf(&snippet, "%s(%s)", name ? name : str_to_cstr(m->name), m->params.count > 0 ? "$1" : "");
    item(c, name ? name : str_to_cstr(m->name), m->owner ? CK_METHOD : CK_FUNCTION, detail.data, NULL, snippet.data);
}

typedef struct builtin_visit {
    completion *c;
    bool values_only; // Not its functions: where the code can only read
} builtin_visit;

static void add_builtin_member(void *user, const builtin_member *m)
{
    const builtin_visit *v = user;
    if (m->is_function && v->values_only) return;
    item(v->c, m->name, m->is_function ? CK_FUNCTION : CK_CONSTANT, m->detail, m->doc, m->snippet);
}

static void add_target_member(void *user, const builtin_member *m)
{
    if (!m->is_function || strcmp(m->name, "Blit") == 0) return;
    completion *c = user;
    if (strcmp(m->name, "Clear") == 0) {
        item(c, m->name, CK_METHOD, "void Clear(value image0[, value image1, value image2, value image3])",
             "Clears one value per target image in format order: Color, float, float2, float4 or int, matching its format. "
             "Float values may exceed one; integers stay integers. A single Color retains the broadcast clear for ordinary color targets. "
             "Also resets depth and stencil within the clip.", m->snippet);
        return;
    }
    item(c, m->name, CK_METHOD, m->detail, m->doc, m->snippet);
}

typedef struct label_span {
    int start;
    int end;
} label_span;

typedef VEC(label_span) label_spans;

static label_spans label_split(const char *label);

// What a built-in method's call starts as: its name and parentheses, with the
// cursor inside when it takes arguments. One with an `out` parameter has its
// arguments laid out, as that one's says `out`: TryGet(key, out var value).
static void method_snippet(const method_form *form, sb *out)
{
    const label_spans spans = strstr(form->form, "out ") ? label_split(form->form) : (label_spans){0};
    const int params = spans.count;
    if (params <= 0) {
        sb_printf(out, "%s(%s)", form->name, strstr(form->form, "()") ? "" : "$1");
        return;
    }
    sb_printf(out, "%s(", form->name);
    for (int i = 0; i < params; i++) {
        const char *text = form->form + spans.items[i].start;
        const char *name = form->form + spans.items[i].end; // Its name: the last word
        while (name > text && name[-1] != ' ') name--;
        const bool makes = strncmp(text, "out ", 4) == 0;
        sb_printf(out, "%s%s${%d:%.*s}", i ? ", " : "", makes ? "out var " : "", i + 1,
                  (int)(form->form + spans.items[i].end - name), name);
    }
    sb_put(out, ")");
}

static void list_members(completion *c, const type t, const bool edges, const scope *sc)
{
    if (t.kind == TY_STRUCT && t.decl && t.decl->task_handle) {
        const bool local = sc->decl && (sc->decl->is_view || sc->decl->is_local || (sc->decl->is_async && sc->decl->task_side == TASK_LOCAL));
        if (t.decl->task_local || !local) item(c, "Cancel", CK_METHOD, task_calls[0].form, task_calls[0].doc, "Cancel()");
        item(c, "isRunning", CK_PROPERTY, "bool", "True while this operation is running or waiting.", NULL);
        item(c, "isCompleted", CK_PROPERTY, "bool", "True after completion or cancellation.", NULL);
        item(c, "isCancelled", CK_PROPERTY, "bool", "True after cancellation, or for a default or stale handle.", NULL);
        return;
    }
    if (t.kind == TY_TEXTURE || t.kind == TY_DEPTH_TEXTURE) item(c, "size", CK_PROPERTY, "int2", TEXTURE_SIZE_DOC, NULL);
    if (t.kind == TY_STRUCT && t.decl && t.decl->asset_ref_of) {
        if (t.decl->asset_ref_of->kind == DECL_MESH) {
            sb vertices = {0};
            sb_printf(&vertices, "List<%s>", type_name(t.decl->asset_ref_of->fields.items[0].type));
            item(c, "vertices", CK_PROPERTY, vertices.data, "The current asset's vertices, read-only; the mesh value stores only its ID.", NULL);
            item(c, "indices", CK_PROPERTY, "List<int>", "The current asset's triangle indices, read-only.", NULL);
        }
        item(c, "Value", CK_PROPERTY, type_name(type_asset_reference_value(t.decl)),
             "The currently loaded mesh. Empty references read an empty mesh; assign a named asset to change the reference.", NULL);
        return;
    }
    if (t.decl && t.decl->query_row) {
        for (int i = 0; i < t.decl->fields.count; i++) {
            const field *f = &t.decl->fields.items[i];
            item(c, str_to_cstr(f->name), CK_FIELD, type_name(f->type),
                 str_eq_c(f->name, "entity") ? "The entity matched by this query row, read-only."
                                            : "Read-only component data from this query row.", NULL);
        }
        return;
    }
    // In a frag or vert: the GPU has no text, reads lists, maps and sets and changes none, and a grid there is a texture
    // Grid helpers used by local workers also have ordinary CPU operations.
    const bool gpu = is_shader(sc->decl) || (sc->decl && sc->decl->gpu_only
        && !(sc->decl->worker_cpu && !sc->decl->gpu_sampling));
    if (t.decl && (t.decl == A.prog->audience || t.decl == A.prog->visibility)) {
        if (gpu) return;
        size_t count;
        const method_form *forms = methods_of(t, &count);
        for (size_t i = 0; i < count; i++) {
            sb detail = {0}, snippet = {0};
            format_method(&forms[i], t, &detail);
            if (t.decl == A.prog->visibility && strcmp(forms[i].name, "Set") == 0 && i + 1 < count) {
                sb_put(&detail, "\n");
                format_method(&forms[i + 1], t, &detail);
            }
            if (t.decl == A.prog->visibility) sb_printf(&snippet, "%s<${1:Component}>(%s)", forms[i].name,
                                                                       strcmp(forms[i].name, "Reset") == 0 ? "" : "$2");
            else method_snippet(&forms[i], &snippet);
            item(c, forms[i].name, CK_METHOD, detail.data, forms[i].doc, snippet.data);
        }
    }
    // A function samples a texture it takes: one that doesn't yet is offered what it would write
    const bool samples = gpu || (sc->decl && (sc->decl->kind == DECL_FUNCTION || sc->decl->kind == DECL_METHOD));
    if (t.kind == TY_STRUCT && t.decl && t.decl->skin_kind) {
        if (gpu && t.decl->skin_kind != SKIN_TRANSFORM) return;
        const decl *d = t.decl;
        if (d->skin_kind == SKIN_MESH) {
            item(c, "animations", CK_PROPERTY, "AnimationCatalog", "The immutable animation catalog: checked names where the asset or contract supplies them, and TryGetByName for exact source names.", NULL);
            item(c, "skeleton", CK_PROPERTY, "Skeleton", "The immutable node hierarchy, rest transforms and bone catalog.", NULL);
            item(c, "defaultPose", CK_PROPERTY, "Pose", "Makes an owned pose with this model's authored rest transforms, including models without animation clips.", NULL);
            item(c, "blendShapes", CK_PROPERTY, "BlendShapes", BLEND_SHAPES_DOC, NULL);
            sb detail = {0}, snippet = {0};
            format_method(&skinned_mesh_calls[1], t, &detail);
            method_snippet(&skinned_mesh_calls[1], &snippet);
            item(c, skinned_mesh_calls[1].name, CK_METHOD, detail.data, skinned_mesh_calls[1].doc, snippet.data);
        }
        if (d->skin_kind == SKIN_BLEND_SHAPES) item(c, "count", CK_PROPERTY, "int", "How many blend shapes the model has: Shaped's weights are in their order.", NULL);
        if (d->skin_kind == SKIN_BLEND_SHAPE) {
            item(c, "name", CK_PROPERTY, "string", "This blend shape's original source name, empty for an unnamed one.", NULL);
            item(c, "weight", CK_PROPERTY, "float", BLEND_SHAPE_WEIGHT_DOC, NULL);
        }
        if (d->skin_kind == SKIN_SKELETON) item(c, "bones", CK_PROPERTY, "Bones", "Named nodes for sockets, hitboxes and procedural pose edits.", NULL);
        if (d->skin_kind == SKIN_BONE) item(c, "index", CK_PROPERTY, "int", BONE_INDEX_DOC, NULL);
        if (d->skin_kind == SKIN_ANIMATION || d->skin_kind == SKIN_POSE)
            item(c, "skeleton", CK_PROPERTY, "Skeleton", "This value's source skeleton, including animation-only exports. Use it when preparing RetargetMap.Create.", NULL);
        if (d->skin_kind == SKIN_ANIMATION) {
            item(c, "name", CK_PROPERTY, "string", "This animation's original source name.", NULL);
            item(c, "duration", CK_PROPERTY, "float", "The animation's duration in seconds.", NULL);
        }
        if (d->skin_kind == SKIN_ANIMATIONS || d->skin_kind == SKIN_BONES) {
            item(c, "count", CK_PROPERTY, "int", "How many entries the immutable catalog has, including entries without checked names.", NULL);
            for (int i = 0; i < d->skin_catalog.count; i++) {
                const skinned_member *m = &d->skin_catalog.items[i];
                sb doc = {0};
                sb_printf(&doc, "Checked %s member for %s `" STR_FMT "`.", d->skin_kind == SKIN_ANIMATIONS ? "animation" : "bone",
                          m->explicit_name ? "original source name" : "required normalized source identifier", STR_ARG(m->source_name));
                if (m->source_file.len) sb_printf(&doc, " Imported from `" STR_FMT "`.", STR_ARG(m->source_file));
                item(c, str_to_cstr(m->name), CK_PROPERTY, d->skin_kind == SKIN_ANIMATIONS ? "Animation" : "Bone", doc.data, NULL);
            }
        }
        size_t count;
        const method_form *forms = methods_of(t, &count);
        for (size_t i = 0; d->skin_kind != SKIN_MESH && i < count; i++) {
            if (i == 0 && (d->skin_kind == SKIN_HUMANOID_RIG || d->skin_kind == SKIN_RETARGET_MAP)) continue;
            sb detail = {0}, snippet = {0};
            format_method(&forms[i], t, &detail);
            method_snippet(&forms[i], &snippet);
            item(c, forms[i].name, CK_METHOD, detail.data, forms[i].doc, snippet.data);
        }
        // Ordinary visible fields still follow, such as geometry and local TRS.
    }
    if (t.kind == TY_RENDER_TARGET) {
        if (!gpu) item(c, "contentRevision", CK_PROPERTY, "long",
            "Read-only content identity shared by aliases. Save it after baking and rebake when it changes after resize, reload or device loss. Drawing and clearing do not change it; invalid targets and the window give zero.", NULL);
        item(c, "color", CK_PROPERTY, "Texture",
             "The target's GPU color image, without CPU readback: its first, where it holds several.", NULL);
        if (!gpu) {
            item(c, "colors", CK_PROPERTY, "Texture, by its number",
                 "The target's color images, in the order of the formats it was made with: `colors[1]` is its second, "
                 "as a Texture, and `colors[0]` is `color`. A frag's `out Color` parameters go to them in that order. "
                 "`colors.count` is how many it holds.",
                 "colors[$1]");
        }
        item(c, "depth", CK_PROPERTY, "DepthTexture",
             "The target's depth, for a frag to read: kept in a field of a component or singleton the frag takes, and "
             "read there with `Sample(uv)` or `Compare(uv, value)`.", NULL);
        if (!gpu) {
            for (size_t i = 0; i < sizeof target_calls / sizeof target_calls[0]; i++)
                item(c, target_calls[i].name, CK_METHOD, target_calls[i].form, target_calls[i].doc,
                     i == 0 ? "Resize($1, $2)" : strcmp(target_calls[i].name, "Read") == 0 ? "Read()"
                     : strcmp(target_calls[i].name, "ReadDepth") == 0 ? "ReadDepth()" : "Dispose()");
        }
        if (!gpu && sc->decl && (sc->decl->is_view || sc->decl->kind == DECL_FUNCTION)) {
            builtin_list_members(str_from("Draw"), add_target_member, c); // The window's, as its own
        }
        return;
    }
    if (t.kind == TY_GPU_LIST) { // Read on the GPU, and written by kernels; sent, read back and remade on the CPU
        item(c, "capacity", CK_PROPERTY, "int", "The most elements it holds: what it was made or last resized with.", NULL);
        if (gpu) {
            item(c, "count", CK_PROPERTY, "int", "How many elements it has, on the GPU: what Add, Set, Clear and SetCount left.", NULL);
            if (sc->decl && sc->decl->is_compute) {
                item(c, "Add", CK_METHOD, "void Add(T value)", "Adds `value` after the elements there are, in invocation "
                     "order: what invocation 3 adds comes before what invocation 7 adds. Once at the most on any path, "
                     "never in a loop. Past the capacity, nothing is added.", "Add($1)");
                static const char *const atomics[] = {"AtomicAdd", "AtomicSub", "AtomicMin", "AtomicMax", "AtomicAnd",
                                                      "AtomicOr", "AtomicXor", "AtomicExchange"};
                for (size_t i = 0; i < sizeof atomics / sizeof atomics[0]; i++) {
                    sb snippet = {0};
                    sb_printf(&snippet, "%s($1, $2)", atomics[i]);
                    item(c, atomics[i], CK_METHOD, "int (int index, int value)", "On a GPUList<int>: changes element "
                         "`index` at once for every invocation, and gives what it was. Results that depend on which "
                         "invocation came first differ between runs.", snippet.data);
                }
                item(c, "AtomicCompareExchange", CK_METHOD, "int AtomicCompareExchange(int index, int compare, int value)",
                     "On a GPUList<int>: puts `value` at `index` where it's `compare`, and gives what it was.",
                     "AtomicCompareExchange($1, $2, $3)");
            }
            return;
        }
        item(c, "contentRevision", CK_PROPERTY, "long", "Its contents' identity: another after a lost device, a Resize or "
             "a hot reload that changed its element, when it's empty again and the game fills it again.", NULL);
        item(c, "Set", CK_METHOD, "void Set(List<T> items)", "Sends a list's elements, and its count, in frame order with "
             "draws and runs.", "Set($1)");
        item(c, "Clear", CK_METHOD, "void Clear()", "Its count, 0, in frame order with draws and runs.", "Clear()");
        item(c, "SetCount", CK_METHOD, "void SetCount(int count)", "Its count, from 0 to its capacity, its elements as they "
             "are: for a list a kernel writes by index.", "SetCount($1)");
        item(c, "Resize", CK_METHOD, "void Resize(int capacity)", "Another capacity, and empty.", "Resize($1)");
        item(c, "Dispose", CK_METHOD, "void Dispose()", "Lets the list go: what holds it is empty after.", "Dispose()");
        item(c, "Read", CK_METHOD, "List<T> fails IOError Read()", "In local async code: `await list.Read()` gives a copy of "
             "its elements once the frame drawn next is done on the GPU.", "Read()");
        item(c, "ReadCount", CK_METHOD, "int fails IOError ReadCount()", "In local async code: `await list.ReadCount()` gives "
             "its count once the frame drawn next is done on the GPU.", "ReadCount()");
        return;
    }
    if (gpu && t.kind == TY_LIST) { // Read by its elements there, and how many: nothing changes it
        item(c, "count", CK_PROPERTY, "int", LIST_COUNT_DOC, NULL);
        return;
    }
    if (gpu && (t.kind == TY_MAP || t.kind == TY_SET)) { // Read by its keys there: nothing changes it, and no value is missing
        item(c, "count", CK_PROPERTY, "int", MAP_COUNT_DOC, NULL);
        size_t count;
        const method_form *forms = methods_of(t, &count);
        for (size_t i = 0; i < count; i++) {
            if (strcmp(forms[i].name, "Has") != 0 && strcmp(forms[i].name, "TryGet") != 0) continue;
            sb detail = {0};
            format_method(&forms[i], t, &detail);
            sb snippet = {0};
            method_snippet(&forms[i], &snippet);
            item(c, forms[i].name, CK_METHOD, detail.data, forms[i].doc, snippet.data);
        }
        return;
    }
    if (gpu && t.kind == TY_STRING) return;
    if (t.kind == TY_MESH) { // Its two lists, which code the CPU runs reads
        if (gpu) return;
        item(c, "vertices", CK_PROPERTY, "The mesh's vertices, a list of its vertex struct",
             "The mesh's vertices as the file has them, each the struct in the Mesh's `<>`: read-only, like any list an asset is. "
             "Copy it to change it: `mut var mine = mesh.vertices;`.", NULL);
        item(c, "indices", CK_PROPERTY, "List<int>",
             "The mesh's triangles: three ints each, places in `vertices`, their corners clockwise seen from the triangle's front.",
             NULL);
        return;
    }
    if (t.kind == TY_CUBEMAP) { // A frag reads it; a view draws into its faces, resizes it and lets it go
        static const char *const snippets[] = {"Sample($1)", "Resize($1)", "Dispose()"};
        for (size_t i = samples ? 0 : 1; i < (gpu ? 1 : sizeof cube_calls / sizeof cube_calls[0] - 1); i++) {
            sb detail = {0};
            format_method(&cube_calls[i], t, &detail);
            item(c, cube_calls[i].name, CK_METHOD, detail.data, cube_calls[i].doc, snippets[i]);
        }
        if (!gpu) {
            item(c, "faces", CK_PROPERTY, "RenderTarget, by its number",
                 "The six faces of a cube made with `Cubemap(size)`, each a target to draw into: `faces[0]` to "
                 "`faces[5]`, in the order +x, -x, +y, -y, +z, -z. A face is what a camera at the cube's middle sees "
                 "along that axis with a field of view of 90: +y is up for the four around, and for the one above "
                 "and the one below, -z and +z.", "faces[$1]");
            item(c, "depth", CK_PROPERTY, "DepthCubemap", CUBEMAP_DEPTH_DOC, NULL);
        }
        if (samples) {
            const method_form *form = &cube_calls[sizeof cube_calls / sizeof cube_calls[0] - 1];
            sb detail = {0}; format_method(form, t, &detail);
            item(c, form->name, CK_METHOD, detail.data, form->doc, "SampleLevel($1, $2)");
        }
        return;
    }
    if (t.kind == TY_TEXTURE3D) {
        for (size_t i = samples ? 0 : 1; i < (gpu ? 1 : sizeof volume_calls / sizeof volume_calls[0]); i++) {
            sb detail = {0};
            format_method(&volume_calls[i], t, &detail);
            item(c, volume_calls[i].name, CK_METHOD, detail.data, volume_calls[i].doc,
                 i == 0 ? "Sample($1)" : i == 1 ? "Resize($1)" : i == 2 ? "Dispose()" : "Read()");
        }
        item(c, "size", CK_PROPERTY, "int3", "The volume's size in texels, or zeros for no volume.", NULL);
        if (!gpu) item(c, "contentRevision", CK_PROPERTY, "long", "Changes when the volume's contents are discarded; refill it after a change.", NULL);
        return;
    }
    if (t.kind == TY_TEXTURE_ARRAY) { // A frag reads it; a view draws into its layers, resizes it and lets it go
        static const char *const snippets[] = {"Sample($1, $2)", "SampleGrad($1, $2, $3, $4)", "Resize($1, $2)", "Dispose()"};
        for (size_t i = samples ? 0 : 2; i < (gpu ? 2 : sizeof array_calls / sizeof array_calls[0] - 1); i++) {
            if (i == 1 && is_shader(sc->decl) && !sc->decl->is_frag) continue; // SampleGrad: a frag's
            sb detail = {0};
            format_method(&array_calls[i], t, &detail);
            item(c, array_calls[i].name, CK_METHOD, detail.data, array_calls[i].doc, snippets[i]);
        }
        if (!gpu) {
            item(c, "layers", CK_PROPERTY, "RenderTarget, by its number", TEXTURE_ARRAY_LAYERS_DOC, "layers[$1]");
            item(c, "depth", CK_PROPERTY, "DepthTextureArray", TEXTURE_ARRAY_DEPTH_DOC, NULL);
        }
        item(c, "size", CK_PROPERTY, "int2", TEXTURE_ARRAY_SIZE_DOC, NULL); // ...in a frag or a vert too
        item(c, "count", CK_PROPERTY, "int", TEXTURE_ARRAY_COUNT_DOC, NULL);
        if (samples) {
            const method_form *form = &array_calls[sizeof array_calls / sizeof array_calls[0] - 1];
            sb detail = {0}; format_method(form, t, &detail);
            item(c, form->name, CK_METHOD, detail.data, form->doc, "SampleLevel($1, $2, $3)");
        }
        return;
    }
    if (t.kind == TY_DEPTH_TEXTURE_ARRAY) { // A frag reads it; the CPU has its size and count
        for (size_t i = 0; samples && i < sizeof depth_array_calls / sizeof depth_array_calls[0]; i++) {
            sb detail = {0};
            format_method(&depth_array_calls[i], t, &detail);
            item(c, depth_array_calls[i].name, CK_METHOD, detail.data, depth_array_calls[i].doc,
                 i == 0 ? "Sample($1, $2)" : "Compare($1, $2, $3)");
        }
        item(c, "size", CK_PROPERTY, "int2", TEXTURE_ARRAY_SIZE_DOC, NULL); // ...in a frag or a vert too
        item(c, "count", CK_PROPERTY, "int", TEXTURE_ARRAY_COUNT_DOC, NULL);
        return;
    }
    if (t.kind == TY_DEPTH_CUBEMAP) { // A frag reads it by a direction
        for (size_t i = 0; samples && i < sizeof depth_cube_calls / sizeof depth_cube_calls[0]; i++) {
            sb detail = {0};
            format_method(&depth_cube_calls[i], t, &detail);
            item(c, depth_cube_calls[i].name, CK_METHOD, detail.data, depth_cube_calls[i].doc,
                 i == 0 ? "Sample($1)" : "Compare($1, $2)");
        }
        return;
    }
    if (samples && t.kind == TY_DEPTH_TEXTURE) {
        for (size_t i = 0; i < sizeof depth_calls / sizeof depth_calls[0]; i++) {
            sb detail = {0};
            format_method(&depth_calls[i], t, &detail);
            item(c, depth_calls[i].name, CK_METHOD, detail.data, depth_calls[i].doc, i == 0 ? "Sample($1)" : "Compare($1, $2)");
        }
        return;
    }
    if ((gpu && t.kind == TY_GRID) || (samples && t.kind == TY_TEXTURE)) {
        // A grid's cells are read by their place there, with its size; a Grid2 of colors or floats is sampled too
        if (t.kind == TY_GRID) item(c, "size", CK_PROPERTY, t.decl->dims == 3 ? "int3" : "int2", GRID_SIZE_FIELD_DOC, NULL);
        if (t.kind == TY_GRID && (t.decl->dims != 2 || (t.decl->fields.items[0].type.kind != TY_COLOR
                                                         && t.decl->fields.items[0].type.kind != TY_FLOAT))) return;
        if (t.kind == TY_TEXTURE) {
            for (size_t i = 0; i < sizeof texture_calls / sizeof texture_calls[0]; i++) {
                const method_form *sample = &texture_calls[i];
                const bool gradients = strcmp(sample->name, "SampleGrad") == 0;
                if (gradients && is_shader(sc->decl) && !sc->decl->is_frag) continue;
                sb detail = {0};
                format_method(sample, t, &detail);
                item(c, sample->name, CK_METHOD, detail.data, sample->doc, gradients ? "SampleGrad($1, $2, $3)" : strcmp(sample->name, "SampleLevel") == 0 ? "SampleLevel($1, $2)" : "Sample($1)");
            }
        } else {
            const method_form *sample = find_form(grid_calls, sizeof grid_calls / sizeof grid_calls[0], str_from("Sample"));
            sb detail = {0};
            format_method(sample, t, &detail);
            item(c, sample->name, CK_METHOD, detail.data, sample->doc, "Sample($1)");
        }
        return;
    }
    if (t.decl && (t.kind == TY_COMPONENT || t.kind == TY_SINGLETON || t.kind == TY_INPUT || t.kind == TY_RECORD
                   || t.kind == TY_STRUCT || t.kind == TY_EVENT)) {
        for (int i = 0; i < t.decl->fields.count; i++) {
            const field *f = &t.decl->fields.items[i];
            if (f->hidden || f == A.prog->seed) continue; // The match's seed is Random.seed
            if (f->typed) { // What's typed is a frame's: views read it, and the functions they call
                if (!sc->decl || !(sc->decl->is_view || sc->decl->kind == DECL_FUNCTION)) continue;
                item(c, str_to_cstr(f->name), CK_FIELD, type_name(f->type), KEYBOARD_TEXT_DOC, NULL);
                continue;
            }
            const char *doc = button_field_doc(t.decl, f->name);
            item(c, str_to_cstr(f->name), CK_FIELD, type_name(f->type), doc ? doc : builtin_field_doc(t.decl, f->name), NULL);
        }
        // A Random's methods: the code needs it mut, as each steps it
        if (t.kind == TY_STRUCT && t.decl == A.prog->random) {
            builtin_visit v = {c, false};
            builtin_list_members(str_from("Random"), add_builtin_member, &v);
        }
        // Its local fields, where code has them: views, local handlers and the
        // functions they call, and the frags and verts a view draws through.
        // The match can't see them.
        const bool local_code = sc->decl && !sc->decl->is_async && !sc->in_input
                             && (sc->decl->kind == DECL_FUNCTION || (sc->decl->kind == DECL_METHOD && sc->decl->borrows_queries) || gpu
                                 || (sc->decl->kind == DECL_SYSTEM && (sc->decl->is_view || sc->decl->is_local)));
        for (int i = 0; local_code && i < local_field_count(t.decl); i++) {
            const field *f = field_of(t.decl, t.decl->fields.count + i);
            sb detail = {0};
            sb_printf(&detail, "local %s", type_name(f->type));
            item(c, str_to_cstr(f->name), CK_FIELD, detail.data,
                 gpu ? "A local field: this machine's, outside the match. A frag or vert reads it like any other field."
                     : "A local field: this machine's, outside the match. Views read and write it in place.",
                 NULL);
        }
        if (t.kind == TY_SINGLETON && t.decl->builtin && str_eq_c(t.decl->name, "Session")) {
            item(c, "room", CK_FIELD, "string",
                 "The code of the room the match is in, like \"K7QF2M\", or \"\" if it's in none. Others join it with "
                 "`Session.Join(code)`. On a network of the game's own, it's what that network says the match is "
                 "joined by.",
                 NULL);
            item(c, "invite", CK_FIELD, "string",
                 "What others open to join the match, or \"\" if it's in no room. On the web, a link: this page's "
                 "address with `?join=` and the room's code, like \"https://example.com/game/?join=K7QF2M\". "
                 "Elsewhere, the room's code itself. For `Clipboard.Copy(session.invite)`.",
                 NULL);
        }
        if (t.kind == TY_EVENT && t.decl->builtin && str_eq_c(t.decl->name, "Disconnected")) {
            item(c, "message", CK_FIELD, "string", "With `Kicked` or `Banned`: why, as the server's `Session.Kick` or `Session.Ban` said. \"\" otherwise.",
                 NULL);
        }
        for (int i = 0; i < t.decl->methods.count; i++) {
            const decl *m = t.decl->methods.items[i];
            if (!m->is_operator && !m->is_interpolate) complete_routine(c, m, NULL);
        }
    }
    const int dim = type_dim(t);
    if (dim >= 2) {
        static const char *const components[] = {"x", "y", "z", "w"};
        static const char *const swizzles[] = {"xy", "xz", "yz", "xyz"};
        const char *scalar = type_name(type_scalar(t));
        for (int i = 0; i < dim; i++) item(c, components[i], CK_PROPERTY, scalar, NULL, NULL);
        for (size_t i = 0; i < sizeof swizzles / sizeof swizzles[0]; i++) {
            const str s = str_from(swizzles[i]);
            if (is_swizzle(s, dim) && s.len < dim) {
                item(c, swizzles[i], CK_PROPERTY, type_name(type_is_double_based(t) ? double_vector_type(s.len) : vector_type(type_is_float_based(t), s.len)), NULL, NULL);
            }
        }
    }
    if (t.kind == TY_COLOR) {
        item(c, "r", CK_PROPERTY, "float", "Red, 0 to 1.", NULL);
        item(c, "g", CK_PROPERTY, "float", "Green, 0 to 1.", NULL);
        item(c, "b", CK_PROPERTY, "float", "Blue, 0 to 1.", NULL);
        item(c, "a", CK_PROPERTY, "float", "Alpha, 0 to 1.", NULL);
        item(c, "rgb", CK_PROPERTY, "float3", "Red, green and blue as a vector, without the alpha. Read only.", NULL);
    }
    if (t.kind == TY_LIST) item(c, "count", CK_PROPERTY, "int", LIST_COUNT_DOC, NULL);
    if (t.kind == TY_MAP || t.kind == TY_SET) item(c, "count", CK_PROPERTY, "int", MAP_COUNT_DOC, NULL);
    if (t.kind == TY_RECORD && t.decl->array_of) item(c, "count", CK_PROPERTY, "int", DEVICE_ARRAY_COUNT_DOC, NULL);
    if (t.kind == TY_ARRAY) item(c, "count", CK_PROPERTY, "int", ARRAY_COUNT_DOC, NULL);
    if (t.kind == TY_GRID) item(c, "size", CK_PROPERTY, t.decl->dims == 3 ? "int3" : "int2", GRID_SIZE_FIELD_DOC, NULL);
    if (t.kind == TY_STRING) {
        item(c, "length", CK_PROPERTY, "int", TEXT_LENGTH_DOC, NULL);
        builtin_visit v = {c, false};
        builtin_list_members(str_from("string"), add_builtin_member, &v);
    }
    if (t.kind == TY_RECT) {
        item(c, "x", CK_PROPERTY, "float", "The left side, from the screen's left.", NULL);
        item(c, "y", CK_PROPERTY, "float", "The top side, from the screen's top.", NULL);
        item(c, "width", CK_PROPERTY, "float", NULL, NULL);
        item(c, "height", CK_PROPERTY, "float", NULL, NULL);
        item(c, "position", CK_PROPERTY, "float2", "Its top left corner: (x, y). Read only.", NULL);
        item(c, "size", CK_PROPERTY, "float2", "Its width and height. Read only.", NULL);
        item(c, "center", CK_PROPERTY, "float2", "Its middle. Read only.", NULL);
    }
    if (t.kind == TY_QUATERNION) item(c, "value", CK_PROPERTY, "float4", "(x, y, z) is the vector part.", NULL);
    const int n = matrix_dim(t);
    for (int i = 0; i < n; i++) {
        static const char *const columns[] = {"c0", "c1", "c2", "c3"};
        item(c, columns[i], CK_PROPERTY, type_name(matrix_column(t)), "A column.", NULL);
    }
    if (t.kind == TY_WORLD) { // world.: its methods, each with the component in <>
        size_t count;
        const method_form *forms = methods_of(t, &count);
        for (size_t i = 0; i < count; i++) {
            sb detail = {0};
            format_method(&forms[i], t, &detail);
            sb snippet = {0};
            if (strcmp(forms[i].name, "TryGet") == 0) sb_put(&snippet, "TryGet<${1:Component}>(${2:entity}, out var ${3:value})");
            else if (strcmp(forms[i].name, "TryGetPrevious") == 0) sb_put(&snippet, "TryGetPrevious<${1:Component}>(${2:entity}, out var ${3:value})");
            else if (strcmp(forms[i].name, "Edit") == 0) sb_put(&snippet, "Edit<${1:Component}>(${2:entity}, ${3:name})\n{\n\t$0\n}");
            else sb_printf(&snippet, "%s<$1>($2)", forms[i].name);
            item(c, forms[i].name, CK_METHOD, detail.data, forms[i].doc, snippet.data);
        }
        return;
    }
    // Built-in methods: a list's and a grid's, an entity's or a singleton's
    // where the code can change it, and a frag's Pixel's.
    const bool local = sc->decl && sc->decl->kind == DECL_SYSTEM && (sc->decl->is_view || sc->decl->is_local);
    const bool match = sc->decl && sc->decl->kind == DECL_SYSTEM && !local;
    // A function or a method changes an entity as the code that calls it could, of either world
    const bool passed = sc->decl && (sc->decl->kind == DECL_FUNCTION || sc->decl->kind == DECL_METHOD) && !sc->decl->is_operator
                     && !sc->decl->is_interpolate && !sc->decl->is_audio && (t.kind == TY_ENTITY || t.kind == TY_LOCAL_ENTITY);
    const bool changes = (t.kind == TY_ENTITY && match) || (t.kind == TY_LOCAL_ENTITY && local)
                      || (t.kind == TY_SINGLETON && match && !t.decl->is_local) || passed;
    if (t.kind == TY_ENTITY && (local || match || passed)) complete_commands(c, true, local || passed);
    const bool pixel = t.kind == TY_RECORD && (t.decl == A.prog->pixel || t.decl == A.prog->instance); // ...and an Instance's
    if (t.kind == TY_LIST || t.kind == TY_MAP || t.kind == TY_SET || t.kind == TY_GRID || changes || pixel) {
        size_t count;
        const method_form *forms = methods_of(t, &count);
        for (size_t i = 0; i < count; i++) {
            if (t.kind == TY_LOCAL_ENTITY && strcmp(forms[i].name, "Snap") == 0) continue; // Local state isn't blended
            if (passed && strcmp(forms[i].name, "Snap") == 0) continue; // A system's or a handler's own to say
            if (t.kind == TY_GRID && strcmp(forms[i].name, "Sample") == 0) continue; // A frag's or vert's, above
            if (t.kind == TY_GRID && strcmp(forms[i].name, "FromBytes") == 0) continue; // The type's: Grid3<Block>.FromBytes
            sb detail = {0};
            format_method(&forms[i], t, &detail);
            sb snippet = {0};
            method_snippet(&forms[i], &snippet);
            item(c, forms[i].name, CK_METHOD, detail.data, forms[i].doc, snippet.data);
        }
    }
    if (edges && t.kind == TY_BOOL) {
        item(c, "down", CK_PROPERTY, "bool", "True on the tick it became true.", NULL);
        item(c, "up", CK_PROPERTY, "bool", "True on the tick it became false.", NULL);
    }
}

// The game's commands, each as the call of it: `Rename(string name, int times = 1)`. With `entity`, those whose
// code runs for an entity, as they're called on one: `fighter.PickCard(0)`. `local` says whose the call is: a
// view's or a local handler's asks the match for this machine's player, and the match's own has no player.
static void complete_commands(completion *c, const bool entity, const bool local)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        // A call names its command alone, so one this file can't name that way isn't offered
        if (d->kind != DECL_EVENT || !d->is_command || d->builtin || !visible_by_name(d)) continue;
        const decl *code = command_code_of(d);
        if (entity && !(code && code->per_entity)) continue;
        const char *name = str_to_cstr(d->name);
        sb detail = {0};
        format_command_call(d, &detail);
        sb snippet = {0};
        sb_printf(&snippet, "%s(%s)", name, d->fields.count > 0 ? "$1" : "");
        item(c, name, entity ? CK_METHOD : CK_FUNCTION, detail.data,
             local ? "Calls the command: the server runs its code in the match for this machine's player, at the end of a tick."
                   : "Calls the command with no player and no network: its code runs at the end of the tick.",
             snippet.data);
    }
}

// Whether code here can call Session.Start and the like: views and local
// handlers, and the functions and methods they call, as the checker allows.
static bool decides_session(const scope *sc)
{
    if (!sc->decl || sc->in_input) return false;
    if (sc->decl->kind == DECL_SYSTEM) return sc->decl->is_view || sc->decl->is_local;
    return (sc->decl->kind == DECL_FUNCTION || sc->decl->kind == DECL_METHOD) && !sc->decl->is_async && !sc->decl->is_operator
        && !sc->decl->is_interpolate && !sc->decl->is_audio;
}

// After `a.b.`: resolves the chain of names before the dot.
typedef enum order_completion {
    ORDER_NONE,   // Ordinary types and values
    ORDER_REFS,   // Before/After: declarations and enum phases
    ORDER_PHASE,  // Stage's first argument: an enum phase
    ORDER_OFFSET, // Stage's optional offset: an integer constant
} order_completion;

static bool complete_in_namespace(completion *c, str ns, order_completion order);
static const char *name_for(const decl *d);
static type out_variable_type(int use, loc at);

// Whether the field `name` of `d` can snap alone: it blends, and isn't [Snap], a [Position] or a [Rotation].
static bool snaps_alone(const decl *d, const str name)
{
    for (int i = 0; i < d->fields.count; i++) {
        const field *f = &d->fields.items[i];
        if (f->hidden || f->is_local || !str_eq(f->name, name)) continue;
        for (int k = 0; k < f->attributes.count; k++) {
            if (str_eq_c(f->attributes.items[k].name, "Snap")) return false;
        }
        return !f->view_correction && type_blends(f->type);
    }
    return false;
}

// Whether code here changes the match: a system or a match handler, or a function or method one calls.
static bool changes_match(const scope *sc)
{
    if (!sc->decl || sc->in_input) return false;
    if (sc->decl->kind == DECL_SYSTEM) return !sc->decl->is_view && !sc->decl->is_local;
    return (sc->decl->kind == DECL_FUNCTION || sc->decl->kind == DECL_METHOD) && !sc->decl->is_operator
        && !sc->decl->is_interpolate && !sc->decl->is_audio;
}

// What a field's image is read as: a grid of numbers' cells (Grid2<float2>...), or its [Raw(T)] role's T.
static type field_image_role(const field *f)
{
    const type numbers = type_number_grid_role(f->type);
    return numbers.kind != TY_ERROR ? numbers : raw_sample_type(f);
}

// A half-written Sample can have no expression tree yet. Recover its declared image role from the
// receiver's field chain, so signature help and member completion do not turn numeric images into colors.
// `*held` is the field it's read through, where it's one (NULL for a helper's parameter).
static type numeric_receiver_of(const int dot, const loc at, const field **held)
{
    const type color = {TY_COLOR, NULL};
    *held = NULL;
    if (dot < 1 || DOC->toks[dot - 1].kind != T_IDENT) return color;
    const occurrence *o = occurrence_at(DOC->toks[dot - 1].at);
    if (o && o->field) {
        *held = o->field;
        return field_image_role(o->field);
    }
    if (o && o->param && o->param->sample_role.len) {
        return numeric_role(o->param->sample_role);
    }
    int first = dot - 1;
    while (first >= 2 && DOC->toks[first - 1].kind == T_DOT && DOC->toks[first - 2].kind == T_IDENT) first -= 2;
    const scope sc = scope_at(at);
    const param *p = NULL;
    type owner = name_type(&sc, DOC->toks[first].text, &p);
    if (first == dot - 1 && p && p->sample_role.len) return numeric_role(p->sample_role);
    const field *image = NULL;
    for (int k = first + 2; k < dot && owner.kind != TY_ERROR; k += 2) {
        image = NULL;
        for (int i = 0; owner.decl && i < owner.decl->fields.count + local_field_count(owner.decl); i++) {
            const field *f = field_of(owner.decl, i);
            if (str_eq(f->name, DOC->toks[k].text)) { image = f; break; }
        }
        owner = member_type(owner, DOC->toks[k].text);
    }
    *held = image;
    return image ? field_image_role(image) : color;
}

static type numeric_receiver(const int dot, const loc at)
{
    const field *held;
    return numeric_receiver_of(dot, at, &held);
}

// Whether a typed field's images have smaller images to read: not where its constructor assignments fix it to R32f or
// Rgba32f (Format 7, 8), which are loaded exactly, never blended between levels. A helper's parameter, or a field whose
// format isn't fixed yet, may be given either, and offers them.
static bool field_has_levels(const field *f)
{
    if (!f) return true;
    const expr image = {.field = (field *)(uintptr_t)f};
    const int format = image_target_format(&image, 0, 0);
    return format != 7 && format != 8;
}

static void complete_members(completion *c, const int dot, const loc at, const order_completion order)
{
    if (dot >= 3 && DOC->toks[dot - 1].kind == T_GT) {
        int open = dot - 2;
        while (open >= 1 && (DOC->toks[open].kind == T_IDENT || DOC->toks[open].kind == T_DOT || DOC->toks[open].kind == T_COMMA)) open--;
        const bool skinned = open >= 1 && DOC->toks[open].kind == T_LT && str_eq_c(DOC->toks[open - 1].text, "SkinnedMesh");
        if (open >= 1 && DOC->toks[open].kind == T_LT
            && (str_eq_c(DOC->toks[open - 1].text, "Grid2") || str_eq_c(DOC->toks[open - 1].text, "Grid3"))) { // Grid3<Block>.
            const scope sc = scope_at(at);
            const method_form *form = find_form(grid_calls, sizeof grid_calls / sizeof grid_calls[0], str_from("FromBytes"));
            if (!is_shader(sc.decl) && form) item(c, form->name, CK_METHOD, form->form, form->doc, "FromBytes($1)");
            return;
        }
        if (skinned || (open >= 1 && DOC->toks[open].kind == T_LT && str_eq_c(DOC->toks[open - 1].text, "Mesh"))) {
            const scope sc = scope_at(at);
            if (!is_shader(sc.decl)) {
                const method_form *form = skinned ? &skinned_mesh_calls[0] : &mesh_calls[0];
                item(c, form->name, CK_METHOD, form->form, form->doc, "Decode($1)");
            }
            return;
        }
    }
    if (dot >= 1 && DOC->toks[dot - 1].kind == T_THIS) { // this.: the entity's methods or frag's pixel
        const scope sc = scope_at(at);
        const type t = this_type(&sc);
        if (t.kind != TY_ERROR) list_members(c, t, false, &sc);
        return;
    }
    int n = 0;
    for (int i = dot - 1; i >= 0 && DOC->toks[i].kind == T_IDENT;) {
        n++;
        if (i >= 2 && DOC->toks[i - 1].kind == T_DOT) i -= 2;
        else break;
    }
    if (n == 0) return;
    int *ids = arena_alloc(sizeof(*ids) * (size_t)n);
    for (int k = 0; k < n; k++) ids[k] = dot - 1 - k * 2;
    if (ids[n - 1] >= 2 && DOC->toks[ids[n - 1] - 1].kind == T_DOT
        && DOC->toks[ids[n - 1] - 2].kind == T_THIS) { // this.position. or this.world.xy.
        const scope sc = scope_at(at);
        type t = this_type(&sc);
        for (int k = n - 1; k >= 0 && t.kind != TY_ERROR; k--) t = member_type(t, DOC->toks[ids[k]].text);
        if (t.kind != TY_ERROR) list_members(c, t, false, &sc);
        return;
    }

    if (order != ORDER_NONE) {
        sb written = {0};
        for (int k = n - 1; k >= 0; k--) {
            sb_printf(&written, "%s" STR_FMT, k == n - 1 ? "" : ".", STR_ARG(DOC->toks[ids[k]].text));
        }
        if (order != ORDER_OFFSET) {
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if (d->kind != DECL_ENUM || (strcmp(name_for(d), written.data) != 0
                                            && !str_eq_c(d->qualified, written.data))) continue;
                for (int m = 0; m < d->members.count; m++) {
                    item(c, str_to_cstr(d->members.items[m].name), CK_ENUM_MEMBER, "scheduling phase", NULL, NULL);
                }
                return;
            }
        }
        complete_in_namespace(c, (str){written.data, (int)written.len}, order);
        return;
    }

    const scope sc = scope_at(at);
    const bool gpu = is_shader(sc.decl); // A frag or vert: it has what it takes, and no devices, scenes or frame
    const str base = DOC->toks[ids[n - 1]].text;
    const param *p;
    type t = name_type(&sc, base, &p);
    if (t.kind == TY_ERROR) t = loop_variable_type(&sc, ids[n - 1]);
    if (t.kind == TY_ERROR) t = out_variable_type(ids[n - 1], at);
    if (t.kind == TY_ERROR && n == 2 && str_eq_c(base, "Draw") && str_eq_c(DOC->toks[ids[0]].text, "window") && !gpu) {
        list_members(c, (type){TY_RENDER_TARGET, NULL}, false, &sc);
        return;
    }
    if (t.kind == TY_ERROR) {
        if (n == 1 && (str_eq_c(base, "HumanoidRig") || str_eq_c(base, "RetargetMap"))) {
            if (gpu) return;
            const method_form *form = str_eq_c(base, "HumanoidRig") ? &humanoid_rig_calls[0] : &retarget_map_calls[0];
            sb detail = {0}, snippet = {0};
            sb_printf(&detail, STR_FMT ".%s", STR_ARG(base), form->form);
            method_snippet(form, &snippet);
            item(c, form->name, CK_METHOD, detail.data, form->doc, snippet.data);
            return;
        }
        if (n == 1 && (str_eq_c(base, "Audience") || str_eq_c(base, "Visibility"))) {
            if (gpu) return;
            const bool audience = str_eq_c(base, "Audience");
            if (audience) {
                item(c, "All", CK_CONSTANT, "Audience", "Every player, within enclosing visibility restrictions.", NULL);
                item(c, "None", CK_CONSTANT, "Audience", "No clients; the server still has the state.", NULL);
            }
            const bool routine = sc.decl && (sc.decl->kind == DECL_FUNCTION || sc.decl->kind == DECL_METHOD)
                              && !sc.decl->is_operator && !sc.decl->is_interpolate;
            const bool match = sc.decl && sc.decl->kind == DECL_SYSTEM && !sc.decl->is_local && !sc.decl->is_view;
            if (!audience && (sc.in_input || !(routine || match))) return;
            const method_form *forms = audience ? audience_static_calls : visibility_static_calls;
            const size_t count = audience ? sizeof audience_static_calls / sizeof audience_static_calls[0]
                                         : sizeof visibility_static_calls / sizeof visibility_static_calls[0];
            for (size_t i = 0; i < count; i++) {
                sb snippet = {0};
                sb_printf(&snippet, "%s($1)", forms[i].name);
                item(c, forms[i].name, CK_FUNCTION, forms[i].form, forms[i].doc, snippet.data);
            }
            return;
        }
        // Session.: its calls, where local code runs
        if (n == 1 && str_eq_c(base, "Session") && decides_session(&sc)) {
            for (size_t i = 0; i < sizeof session_calls / sizeof session_calls[0]; i++) {
                sb snippet = {0};
                sb_printf(&snippet, "%s($1)", session_calls[i].name);
                item(c, session_calls[i].name, CK_FUNCTION, session_calls[i].form, session_calls[i].doc, snippet.data);
            }
            return;
        }
        // Clipboard.: its one call, where local code runs
        if (n == 1 && str_eq_c(base, "Clipboard") && decides_session(&sc)) {
            item(c, "Copy", CK_FUNCTION, CLIPBOARD_COPY_FORM, CLIPBOARD_COPY_DOC, "Copy($1)");
            return;
        }
        // Json.: its two calls, in any code the CPU runs; string.: the type's own call
        if (n == 1 && str_eq_c(base, "Json")) {
            if (gpu) return;
            item(c, "Read", CK_FUNCTION, json_calls[0].form, JSON_READ_DOC, "Read<$1>($2)");
            item(c, "Write", CK_FUNCTION, json_calls[2].form, JSON_WRITE_DOC, "Write($1)");
            return;
        }
        if (n == 1 && str_eq_c(base, "string")) {
            if (!gpu) item(c, "FromBytes", CK_FUNCTION, FROM_BYTES_FORM, FROM_BYTES_DOC, "FromBytes($1)");
            return;
        }
        // Web.: Request, which is Tide's own code and so in no table; Fetch follows from the engine's
        if (n == 1 && str_eq_c(base, "Web")) {
            item(c, "Request", CK_FUNCTION, "WebRequest Web.Request(string url)",
                 "A request to `url`, a GET until `SetMethod` says otherwise: `SetHeader` and `SetBody` add to it, and "
                 "`await request.Send()` sends it, giving a `WebResponse` (its `status` and `body`) whatever the status. "
                 "Fails with IOError when no answer came.", "Request($1)");
        }
        // Wait.: what async code waits for
        if (n == 1 && str_eq_c(base, "Wait") && sc.decl && sc.decl->is_async) {
            for (size_t i = 0; i < sizeof wait_calls / sizeof wait_calls[0]; i++) {
                sb snippet = {0};
                sb_printf(&snippet, "%s($1)", wait_calls[i].name);
                item(c, wait_calls[i].name, CK_FUNCTION, wait_calls[i].form, wait_calls[i].doc, snippet.data);
            }
            return;
        }
        if (n == 1 && str_eq_c(base, "Scene") && sc.decl && !sc.in_input && !gpu) {
            for (size_t i = 0; i < sizeof scene_calls / sizeof scene_calls[0]; i++) {
                sb snippet = {0};
                sb_printf(&snippet, "%s($1)", scene_calls[i].name);
                item(c, scene_calls[i].name, CK_FUNCTION, scene_calls[i].form, scene_calls[i].doc, snippet.data);
            }
            return;
        }
        // Page. or Game.Page.: an enum's members
        sb written = {0};
        for (int k = n - 1; k >= 0; k--) sb_printf(&written, "%s" STR_FMT, k == n - 1 ? "" : ".", STR_ARG(DOC->toks[ids[k]].text));
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *named = A.prog->decls.items[i];
            const decl *d = named->kind == DECL_ALIAS && named->alias_type.kind == TY_ENUM ? named->alias_type.decl : named;
            if (d->kind != DECL_ENUM || strcmp(name_for(named), written.data) != 0) continue;
            for (int m = 0; m < d->members.count; m++) {
                char value[32];
                snprintf(value, sizeof value, "%lld", (long long)d->members.items[m].number);
                item(c, str_to_cstr(d->members.items[m].name), CK_ENUM_MEMBER, value,
                     enum_member_doc(d, d->members.items[m].name), NULL);
            }
            if (ids[n - 1] == 0 || DOC->toks[ids[n - 1] - 1].kind != T_CASE) {
                item(c, "Count()", CK_METHOD, "Count() -> int",
                     "Number of declared members, including members with the same numeric value. A compile-time constant.", "Count()");
                if (d->members.count > 0) {
                    item(c, "Values()", CK_METHOD, "Values() -> array",
                         "Every declared member once, in declaration order: an array of Count() of them, for 'foreach'.", "Values()");
                }
            }
            return;
        }
        // ORIGIN. or Tuning.ORIGIN.: a constant's members; an asset's too
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if ((d->kind != DECL_CONST && d->kind != DECL_ASSET)
                || (strcmp(name_for(d), written.data) != 0 && !str_eq_c(d->qualified, written.data))) {
                continue;
            }
            list_members(c, d->return_type, false, &sc);
            return;
        }
        // Random.: its rolls and the match's seed, where code rolls: systems, views, handlers, tasks, Sample and their
        // functions, and frags and verts, whose pixels and vertices each roll with a generator of their own
        if (n == 1 && str_eq_c(base, "Random") && sc.decl && !sc.in_sanitize
            && (sc.decl->kind == DECL_SYSTEM || sc.decl->kind == DECL_FUNCTION || sc.decl->kind == DECL_METHOD
                || sc.decl->kind == DECL_INPUT || gpu)) {
            builtin_visit v = {c, false};
            builtin_list_members(base, add_builtin_member, &v);
            item(c, "seed", CK_PROPERTY, "int", RANDOM_SEED_DOC, NULL);
            return;
        }
        if (n == 1 && str_eq_c(base, "GPU")) { // Kernels: run in drawing code, and a group's barrier in one
            if (gpu && sc.decl && sc.decl->is_compute) {
                item(c, "Barrier", CK_FUNCTION, "GPU.Barrier()", GPU_BARRIER_DOC, "Barrier();");
            } else if (!gpu && sc.decl && (sc.decl->is_view || sc.decl->kind == DECL_FUNCTION || sc.decl->is_local)) {
                item(c, "Run", CK_FUNCTION, "GPU.Run(kernel, over[, values])", GPU_RUN_DOC, "Run(${1:kernel}, ${2:over});");
            }
            return;
        }
        if (n == 1 && str_eq_c(base, "Storage") && !gpu) {
            // The server's store from match code and the functions it calls; Flush from local async code and functions
            const bool routine = sc.decl && sc.decl->kind == DECL_FUNCTION;
            const bool match = sc.decl && sc.decl->kind == DECL_SYSTEM && !sc.decl->is_local && !sc.decl->is_view;
            // `await Storage.`: in a match task, the load and the listing whose answer is the task's value
            const int before = ids[n - 1] - 1;
            if (before >= 0 && DOC->toks[before].kind == T_AWAIT) {
                if (!sc.in_input && sc.decl && sc.decl->is_async && !sc.decl->is_local && !sc.decl->is_view
                    && sc.decl->task_side != TASK_LOCAL) {
                    for (size_t i = 0; i < sizeof storage_awaited_calls / sizeof storage_awaited_calls[0]; i++) {
                        if (i && strcmp(storage_awaited_calls[i].name, storage_awaited_calls[i - 1].name) == 0) continue;
                        item(c, storage_awaited_calls[i].name, CK_FUNCTION, storage_awaited_calls[i].form,
                             storage_awaited_calls[i].doc,
                             strcmp(storage_awaited_calls[i].name, "Load") == 0 ? "Load(${1:key})" : "List(${1:prefix})");
                    }
                }
                if (sc.decl && sc.decl->is_async && (routine || sc.decl->is_view || sc.decl->is_local)) {
                    builtin_visit v = {c, false};
                    builtin_list_members(base, add_builtin_member, &v); // Flush
                }
                return;
            }
            if (!sc.in_input && (routine || match)) {
                for (size_t i = 0; i < sizeof storage_calls / sizeof storage_calls[0]; i++) {
                    if (i && strcmp(storage_calls[i].name, storage_calls[i - 1].name) == 0) continue; // Load's second form
                    sb snippet = {0};
                    method_snippet(&storage_calls[i], &snippet);
                    item(c, storage_calls[i].name, CK_FUNCTION, storage_calls[i].form, storage_calls[i].doc, snippet.data);
                }
            }
            if (sc.decl && sc.decl->is_async && (routine || sc.decl->is_view || sc.decl->is_local)) {
                builtin_visit v = {c, false};
                builtin_list_members(base, add_builtin_member, &v); // Flush
            }
            return;
        }
        if (n == 1 && builtin_owner(base)) {
            // This machine's files and its frame's length: local code's, and its functions'
            const bool local_owner = str_eq_c(base, "File") || str_eq_c(base, "Directory")
                               || str_eq_c(base, "Application") || str_eq_c(base, "Storage") || str_eq_c(base, "Web")
                               || str_eq_c(base, "Frame");
            if (local_owner && (!sc.decl || (!sc.decl->is_view && !sc.decl->is_local && sc.decl->kind != DECL_FUNCTION))) return;
            if (str_eq_c(base, "Application")) item(c, "Quit", CK_FUNCTION, APPLICATION_QUIT_FORM, APPLICATION_QUIT_DOC, "Quit()");
            const bool frame_owner = builtin_draw_owner(base) || str_eq_c(base, "GUI") || str_eq_c(base, "GUILayout")
                                  || str_eq_c(base, "Screen");
            const bool frame = sc.decl && (sc.decl->is_view || sc.decl->kind == DECL_FUNCTION);
            if (frame_owner && !frame) return;
            // On the GPU: Math, and what the built-in types have, like Color.white
            type owner;
            if (gpu && !str_eq_c(base, "Math") && !builtin_type_named(base, &owner)) return;
            if (gpu && (str_eq_c(base, "int") || str_eq_c(base, "long") || str_eq_c(base, "float"))) return; // TryParse reads text
            // Cursor.: views lock it and read whether it holds; the input's Sample only reads
            const bool cursor = str_eq_c(base, "Cursor");
            if (cursor && !frame && !(sc.in_input && !sc.in_sanitize)) return;
            // Color.'s and Rect.'s: their constants, as their functions are a value's own (glow.WithAlpha)
            builtin_visit v = {c, (cursor && !frame) || str_eq_c(base, "Color") || str_eq_c(base, "Rect")};
            builtin_list_members(base, add_builtin_member, &v);
            if (str_eq_c(base, "Draw")) {
                item(c, "window", CK_PROPERTY, "RenderTarget", "The window as a render target: what Draw's own calls draw into.", NULL);
                item(c, "list", CK_PROPERTY, "DrawList", "The frame's draw list, which an extern function takes to draw into with tide/draw.h.", NULL);
                item(c, "Blit", CK_FUNCTION, BLIT_FORM, BLIT_DOC, "Blit($1, $2, $3)");
            }
            return;
        }
        // Game.Combat.: a namespace containing types and values.
        sb ns = {0};
        for (int k = n - 1; k >= 0; k--) {
            sb_printf(&ns, "%s" STR_FMT, k == n - 1 ? "" : ".", STR_ARG(DOC->toks[ids[k]].text));
        }
        complete_in_namespace(c, (str){ns.data, (int)ns.len}, ORDER_NONE);
        return;
    }
    type owner = {TY_ERROR, NULL};
    for (int k = n - 2; k >= 0 && t.kind != TY_ERROR; k--) {
        owner = t;
        t = member_type(t, DOC->toks[ids[k]].text);
    }
    // input.jump.down or input.aim.fire.down, including borrowed helper input.
    const bool edges = n >= 2 && p && p->type.kind == TY_INPUT;
    const field *image = NULL;
    const type numeric = numeric_receiver_of(dot, at, &image);
    const bool layered = t.kind == TY_TEXTURE_ARRAY || t.kind == TY_CUBEMAP;
    if ((t.kind == TY_TEXTURE || t.kind == TY_TEXTURE3D || layered) && numeric.kind != TY_COLOR) {
        const bool sample = gpu || (sc.decl && (sc.decl->gpu_only || sc.decl->kind == DECL_FUNCTION || sc.decl->kind == DECL_METHOD));
        // The forms and texts are hover's and signature help's (format_numeric_read, numeric_read_doc)
        if (sample) {
            sb label = {0};
            format_numeric_read(t, str_from("Sample"), numeric, &label);
            item(c, "Sample", CK_METHOD, label.data, numeric_read_doc(t, str_from("Sample")),
                 t.kind == TY_TEXTURE_ARRAY ? "Sample($1, $2)" : "Sample($1)");
        }
        // The formats every device blends have mipmaps too; a field its assignments fix to R32f or Rgba32f has none,
        // so it's offered neither
        if (sample && t.kind != TY_TEXTURE3D && numeric.kind != TY_INT && field_has_levels(image)) {
            sb level = {0};
            format_numeric_read(t, str_from("SampleLevel"), numeric, &level);
            item(c, "SampleLevel", CK_METHOD, level.data, numeric_read_doc(t, str_from("SampleLevel")),
                 t.kind == TY_TEXTURE_ARRAY ? "SampleLevel($1, $2, $3)" : "SampleLevel($1, $2)");
            if (t.kind != TY_CUBEMAP && !(is_shader(sc.decl) && !sc.decl->is_frag)) {
                sb grad = {0};
                format_numeric_read(t, str_from("SampleGrad"), numeric, &grad);
                item(c, "SampleGrad", CK_METHOD, grad.data, numeric_read_doc(t, str_from("SampleGrad")),
                     t.kind == TY_TEXTURE_ARRAY ? "SampleGrad($1, $2, $3, $4)" : "SampleGrad($1, $2, $3)");
            }
        }
        if (layered) {
            if (!sample) list_members(c, t, edges, &sc); // Its faces or layers, its depth and the rest, for the view
            else if (t.kind == TY_TEXTURE_ARRAY) { // ...and an array's size and count on the GPU too
                item(c, "size", CK_PROPERTY, "int2", TEXTURE_ARRAY_SIZE_DOC, NULL);
                item(c, "count", CK_PROPERTY, "int", TEXTURE_ARRAY_COUNT_DOC, NULL);
            }
            return;
        }
        item(c, "size", CK_PROPERTY, t.kind == TY_TEXTURE3D ? "int3" : "int2", "The image's size in texels, or zeros for no image.", NULL);
        if (!gpu && t.kind == TY_TEXTURE3D) {
            item(c, "Resize", CK_METHOD, "Texture3D.Resize(int3 size)", volume_calls[1].doc, "Resize($1)");
            item(c, "Dispose", CK_METHOD, "Texture3D.Dispose()", volume_calls[2].doc, "Dispose()");
            item(c, "Read", CK_METHOD, "Texture3D.Read<T>([int3 from, int3 size]) -> Grid3<T> fails IOError", volume_calls[3].doc, "Read()");
            item(c, "contentRevision", CK_PROPERTY, "long", "Changes when the volume's contents are discarded.", NULL);
        }
        return;
    }
    list_members(c, t, edges, &sc);
    // f.since.: a match field that blends snaps alone, where match code changes it
    if (n >= 2 && (owner.kind == TY_COMPONENT || owner.kind == TY_SINGLETON) && owner.decl && !owner.decl->is_local
        && !owner.decl->interpolate && snaps_alone(owner.decl, DOC->toks[ids[0]].text) && changes_match(&sc)) {
        item(c, "Snap", CK_METHOD, FIELD_SNAP_FORM, FIELD_SNAP_DOC, "Snap()");
    }
}

// The current document's file: its namespace and `using`s. Its namespace
// blocks' units come after it.
static const unit *doc_unit(void)
{
    for (int i = 0; i < A.prog->units.count; i++) {
        if (A.prog->units.items[i]->src == &DOC->src) return A.prog->units.items[i];
    }
    return NULL;
}

// What names are read through where the request is (A.from): the namespace
// block it's in, or the current document's file.
static const unit *from_unit(void)
{
    const unit *block = A.from.line && A.from.file == A.doc ? block_at(A.from) : NULL;
    return block ? block : doc_unit();
}

static bool visible_by_name(const decl *d)
{
    const str ns = decl_home(d) ? decl_home(d)->ns : (str){"", 0};
    if (ns.len == 0) return true;
    const unit *u = from_unit();
    if (!u) return false;
    // Its own namespace or one it's inside of
    if (u->ns.len >= ns.len && memcmp(u->ns.ptr, ns.ptr, (size_t)ns.len) == 0
        && (u->ns.len == ns.len || u->ns.ptr[ns.len] == '.')) {
        return true;
    }
    for (int i = 0; i < u->usings.count; i++) {
        if (str_eq(u->usings.items[i], ns)) return true;
    }
    return false;
}

static const char *name_for(const decl *d)
{
    return str_to_cstr(visible_by_name(d) ? d->name : d->qualified);
}

static void complete_alias(completion *c, const decl *d)
{
    sb detail = {0};
    format_data_decl(d, &detail);
    item(c, name_for(d), CK_CLASS, detail.data, "A transparent name for the same underlying type.", NULL);
}

static void complete_types(completion *c, const bool components, const bool singletons, const bool input)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ALIAS) {
            const type t = d->alias_type;
            if ((components && t.kind == TY_COMPONENT) || (singletons && t.kind == TY_SINGLETON)
                || (input && t.kind == TY_INPUT)) complete_alias(c, d);
        }
        if (components && d->kind == DECL_COMPONENT) item(c, name_for(d), CK_STRUCT, decl_what(d), NULL, NULL);
        if (singletons && d->kind == DECL_SINGLETON) item(c, name_for(d), CK_CLASS, decl_what(d), NULL, NULL);
        if (input && d->kind == DECL_INPUT) item(c, name_for(d), CK_INTERFACE, "input", NULL, NULL);
    }
}

// The components code on one side can spawn and change: local code the local
// world's, match code the match's.
static void complete_components_of(completion *c, const bool local)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ALIAS && d->alias_type.kind == TY_COMPONENT
            && (!d->alias_type.decl->is_scene || d->alias_type.decl->is_local == local)) complete_alias(c, d);
        if (d->kind == DECL_COMPONENT && (!d->is_scene || d->is_local == local)) item(c, name_for(d), CK_STRUCT, decl_what(d), NULL, NULL);
    }
}

// Events: what handlers handle and Send sends. `builtin` includes the engine's own.
static void complete_events(completion *c, const bool builtin, const bool local)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_EVENT || d->is_command || (d->builtin && !builtin)) continue;
        if (!local && (d == A.prog->shown || d == A.prog->hidden)) continue;
        item(c, name_for(d), CK_EVENT, decl_what(d), d->builtin ? builtin_event_doc(A.prog, d) : NULL, NULL);
    }
}

// The match's events, the engine's own among them: what a local handler hears
// `verified`, once the server confirmed the tick that sent one.
static void complete_match_events(completion *c)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_EVENT || d->is_command || d->is_local) continue;
        item(c, name_for(d), CK_EVENT, decl_what(d), d->builtin ? builtin_event_doc(A.prog, d) : NULL, NULL);
    }
}

// The match's components and, with `singletons`, its singletons: what a view
// takes `verified`, from the world the server has confirmed.
static void complete_match_types(completion *c, const bool singletons)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->is_local) continue;
        if (d->kind == DECL_COMPONENT) item(c, name_for(d), CK_STRUCT, decl_what(d), NULL, NULL);
        if (singletons && d->kind == DECL_SINGLETON) item(c, name_for(d), CK_CLASS, decl_what(d), NULL, NULL);
    }
}

static void complete_events_of(completion *c, const bool local)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_EVENT && !d->builtin && !d->is_command && d->is_local == local) item(c, name_for(d), CK_EVENT, decl_what(d), NULL, NULL);
    }
}

// Structs: field and local types, and values like Stats { ... }. Enums too.
static void complete_structs(completion *c)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ALIAS && (d->alias_type.kind == TY_STRUCT || d->alias_type.kind == TY_ENUM)) complete_alias(c, d);
        if (d->kind == DECL_STRUCT && has_name(d)) item(c, name_for(d), CK_STRUCT, "struct", d == A.prog->random ? RANDOM_DOC
                                       : d == A.prog->audience ? AUDIENCE_DOC
                                       : d == A.prog->visibility_group ? VISIBILITY_GROUP_DOC : NULL, NULL);
        if (d->kind == DECL_GENERIC_STRUCT) {
            sb detail = {0};
            format_data_decl(d, &detail);
            item(c, name_for(d), CK_STRUCT, detail.data, "A generic struct: its types go in `<>`.", generic_snippet(d, name_for(d)));
        }
        if (d->kind == DECL_ENUM) { // With how a value of it is written: a member, or from its number
            sb doc = {0};
            if (d->members.count > 0) {
                sb_printf(&doc, "A member is written `%s." STR_FMT "`. ", name_for(d), STR_ARG(d->members.items[0].name));
            }
            describe_enum_conversion(d, &doc);
            item(c, name_for(d), CK_ENUM, "enum", doc.data, NULL);
        }
    }
}

// The game's constants, where a value goes: of type `only`, or of any with TY_ERROR.
static void complete_constants(completion *c, const type_kind only)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_CONST || (only != TY_ERROR && d->return_type.kind != only)) continue;
        sb detail = {0};
        sb_printf(&detail, "const " STR_FMT, STR_ARG(d->return_type_name));
        item(c, name_for(d), CK_CONSTANT, detail.data, NULL, NULL);
    }
}

// Assets are values by name too. The GPU reads one image, cube or file's bytes; the CPU
// can also read text, bytes and the lists and maps made from a glob.
static void complete_assets(completion *c, const bool gpu)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_ASSET) continue;
        if (gpu && (d->asset_many || (d->asset_kind != ASSET_GRID && d->asset_kind != ASSET_TEXTURE && d->asset_kind != ASSET_BYTES
                                     && d->asset_kind != ASSET_CUBEMAP && d->asset_kind != ASSET_TEXTURE_ARRAY))) continue;
        sb detail = {0};
        sb_printf(&detail, "asset " STR_FMT, STR_ARG(d->return_type_name));
        item(c, name_for(d), CK_VARIABLE, detail.data, NULL, NULL);
    }
}

// In settings { ... } between tokens `open` and `last`: each setting the game
// doesn't set yet, in this block so far or in another of its blocks, in any
// of its files.
static void complete_settings(completion *c, const int open, const int last)
{
    int count;
    const setting *all = settings_list(&count);
    for (int i = 0; i < count; i++) {
        bool set = false;
        for (int k = open + 1; k <= last && !set; k++) {
            set = DOC->toks[k].kind == T_IDENT && DOC->toks[k + 1].kind == T_ASSIGN && str_eq_c(DOC->toks[k].text, all[i].name);
        }
        for (int b = 0; b < A.prog->settings.count && !set; b++) {
            const decl *block = A.prog->settings.items[b];
            if (block->at.file == A.doc && loc_cmp(block->at, DOC->toks[open - 1].at) == 0) continue; // This one, read above
            for (int f = 0; f < block->fields.count && !set; f++) set = str_eq_c(block->fields.items[f].name, all[i].name);
        }
        if (set) continue;
        sb detail = {0};
        const type t = {all[i].kind, all[i].kind == TY_ENUM ? A.prog->prediction : NULL}; // The one enum setting's
        sb_printf(&detail, "%s %s", type_name(t), all[i].name);
        sb snippet = {0};
        sb_printf(&snippet, "%s = $0;", all[i].name);
        item(c, all[i].name, CK_PROPERTY, detail.data, all[i].doc, snippet.data);
    }
}

static void complete_systems(completion *c, const bool views)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        // A command's code is its one handler: nothing runs before or after it by name
        if (d->kind == DECL_SYSTEM && d->is_view == views && has_name(d) && !command_code(d)) {
            item(c, name_for(d), CK_FUNCTION, views ? "view" : "system", NULL, NULL);
        }
    }
}

static void complete_phases(completion *c)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ENUM) item(c, name_for(d), CK_ENUM, "scheduling phases", NULL, NULL);
    }
}

// Namespaces as written from the current document: every one for `using`, or
// just the outermost names ("Game" for Game.Combat) where code starts.
static void complete_namespaces(completion *c, const bool full)
{
    for (int i = 0; i < A.prog->units.count; i++) {
        str ns = A.prog->units.items[i]->ns;
        if (ns.len == 0) continue;
        if (!full) {
            const char *dot = memchr(ns.ptr, '.', (size_t)ns.len);
            if (dot) ns.len = (int)(dot - ns.ptr);
        }
        item(c, str_to_cstr(ns), CK_MODULE, "namespace", NULL, NULL);
    }
}

// After `Combat.`: types and values, or the relevant scheduling arguments.
static bool complete_in_namespace(completion *c, const str ns, const order_completion order)
{
    bool any = false;
    for (int i = 0; i < A.prog->units.count; i++) {
        const str u = A.prog->units.items[i]->ns;
        // Namespaces inside it: Game. offers Combat for Game.Combat
        if (u.len > ns.len && memcmp(u.ptr, ns.ptr, (size_t)ns.len) == 0 && u.ptr[ns.len] == '.') {
            str next = {u.ptr + ns.len + 1, u.len - ns.len - 1};
            const char *dot = memchr(next.ptr, '.', (size_t)next.len);
            if (dot) next.len = (int)(dot - next.ptr);
            item(c, str_to_cstr(next), CK_MODULE, "namespace", NULL, NULL);
            any = true;
        }
        if (str_eq(u, ns)) any = true;
    }
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (!decl_home(d) || !str_eq(decl_home(d)->ns, ns) || !has_name(d)) continue;
        if (order == ORDER_NONE && d->kind == DECL_SYSTEM) continue;
        if (order == ORDER_REFS && d->kind != DECL_SYSTEM && d->kind != DECL_ENUM) continue;
        if (order == ORDER_PHASE && d->kind != DECL_ENUM) continue;
        if (order == ORDER_OFFSET && (d->kind != DECL_CONST || d->return_type.kind != TY_INT)) continue;
        const int kind = d->kind == DECL_COMPONENT || d->kind == DECL_STRUCT || d->kind == DECL_GENERIC_STRUCT ? CK_STRUCT
                       : d->kind == DECL_INPUT ? CK_INTERFACE
                       : d->kind == DECL_EVENT ? CK_EVENT : d->kind == DECL_ENUM ? CK_ENUM
                       : d->kind == DECL_SYSTEM || is_shader(d) || d->kind == DECL_GENERIC ? CK_FUNCTION : d->kind == DECL_CONST ? CK_CONSTANT
                       : d->kind == DECL_ASSET ? CK_VARIABLE : CK_CLASS;
        sb detail = {0};
        if (d->kind == DECL_ALIAS) format_data_decl(d, &detail);
        else sb_put(&detail, decl_keyword(d));
        if (d->kind == DECL_ASSET) sb_printf(&detail, " " STR_FMT, STR_ARG(d->return_type_name));
        item(c, str_to_cstr(d->name), kind, detail.data, NULL, NULL);
    }
    return any;
}

static const char *const value_types[] = {
    "bool", "byte", "char", "int", "long", "int2", "int3", "int4", "float", "float2", "float3", "float4", "quaternion",
    "double", "double2", "double3", "double4", "double2x2", "double3x3", "double4x4", "float2x2", "float3x3", "float4x4", "Entity", "LocalEntity", "PlayerID", "Color", "Rect",
    "Texture", "DepthTexture", "Cubemap", "TextureArray", "DepthTextureArray", "DepthCubemap", "RenderTarget", "Clip",
};

// Which built-in types to offer: each place takes its own.
enum {
    VT_VALUES = 1,       // Numbers, vectors, matrices, PlayerID, Color and Rect: those with constructors
    VT_BOOL = 2,
    VT_ENTITY = 4,
    VT_LOCAL_ENTITY = 8,
    VT_TEXT = 16,        // string
    VT_LIST = 32,
    VT_GRID = 64,        // Fields of components, singletons and scenes only
    VT_GPU = 128,        // In a frag or vert: of those, only what the GPU has values of
    VT_LOCALS = VT_VALUES | VT_BOOL | VT_ENTITY | VT_TEXT | VT_LIST, // What a local can be, but a LocalEntity
};

static void complete_value_types(completion *c, const unsigned which)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_ALIAS) continue;
        const type t = d->alias_type;
        unsigned kind = t.kind == TY_STRING ? VT_TEXT : t.kind == TY_GRID ? VT_GRID
                      : t.kind == TY_LIST || t.kind == TY_MAP || t.kind == TY_SET || t.kind == TY_ARRAY
                        || t.kind == TY_OPTIONAL || t.kind == TY_MESH ? VT_LIST : 0;
        for (size_t k = 0; k < sizeof value_types / sizeof value_types[0]; k++) {
            type builtin;
            if (!builtin_type_named(str_from(value_types[k]), &builtin) || builtin.kind != t.kind) continue;
            kind = t.kind == TY_BOOL ? VT_BOOL : t.kind == TY_ENTITY ? VT_ENTITY
                 : t.kind == TY_LOCAL_ENTITY ? VT_LOCAL_ENTITY : VT_VALUES;
        }
        if (!(which & kind)) continue;
        if ((which & VT_GPU) && (type_is_double_based(t) || t.kind == TY_LONG || t.kind == TY_PLAYER || t.kind == TY_RECT
            || t.kind == TY_RENDER_TARGET || t.kind == TY_DEPTH_TEXTURE || t.kind == TY_CUBEMAP || t.kind == TY_OPTIONAL
            || t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY || t.kind == TY_DEPTH_CUBEMAP || t.kind == TY_ARRAY || t.kind == TY_MESH)) continue;
        if ((t.kind == TY_TEXTURE || t.kind == TY_DEPTH_TEXTURE || t.kind == TY_CUBEMAP || t.kind == TY_RENDER_TARGET
             || t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY || t.kind == TY_DEPTH_CUBEMAP)
            && !(which & (VT_LOCAL_ENTITY | VT_GPU))) continue;
        complete_alias(c, d);
    }
    for (size_t i = 0; i < sizeof value_types / sizeof value_types[0]; i++) {
        type t;
        builtin_type_named(str_from(value_types[i]), &t);
        const unsigned kind = t.kind == TY_BOOL           ? VT_BOOL
                            : t.kind == TY_ENTITY         ? VT_ENTITY
                            : t.kind == TY_LOCAL_ENTITY   ? VT_LOCAL_ENTITY
                                                          : VT_VALUES;
        // Its ints are 32 bits, and it has no handles into the world, nor rects
        if ((which & VT_GPU) && (type_is_double_based(t) || t.kind == TY_LONG || t.kind == TY_PLAYER || t.kind == TY_RECT || t.kind == TY_RENDER_TARGET
                                 || t.kind == TY_DEPTH_TEXTURE || t.kind == TY_CUBEMAP || t.kind == TY_TEXTURE_ARRAY
                                 || t.kind == TY_DEPTH_TEXTURE_ARRAY || t.kind == TY_DEPTH_CUBEMAP)) continue; // A depth, a cube and an array are read where they're a field, never a parameter
        if ((t.kind == TY_TEXTURE || t.kind == TY_DEPTH_TEXTURE || t.kind == TY_CUBEMAP || t.kind == TY_RENDER_TARGET
             || t.kind == TY_TEXTURE_ARRAY || t.kind == TY_DEPTH_TEXTURE_ARRAY || t.kind == TY_DEPTH_CUBEMAP)
            && !(which & (VT_LOCAL_ENTITY | VT_GPU))) continue;
        if (which & kind) item(c, value_types[i], CK_STRUCT, "built-in type", builtin_type_doc(t.kind), NULL);
    }
    if (which & VT_TEXT) item(c, "string", CK_STRUCT, "built-in type", builtin_type_doc(TY_STRING), NULL);
    if (which & VT_LIST) {
        if (!(which & VT_GPU)) {
            item(c, "Task", CK_STRUCT, "Task<T fails E> or Task",
                 "A started match operation. Await it for its full declared result; Cancel requests cancellation.", "Task<$1>");
            item(c, "LocalTask", CK_STRUCT, "LocalTask<T fails E> or LocalTask",
                 "A started local async operation or worker. Copied handles share the operation and repeated awaits copy its result.", "LocalTask<$1>");
        }
        item(c, "Func", CK_STRUCT, "Func<Arguments..., Result>",
             "A typed local callable with owned captures. GPU calls use generated dispatch over build-known targets.", "Func<${1:float3}, ${2:float}>");
        item(c, "List", CK_STRUCT, "List<T>", builtin_type_doc(TY_LIST), "List<$1>");
        item(c, "Map", CK_STRUCT, "Map<K, V>", builtin_type_doc(TY_MAP), "Map<$1, $2>");
        item(c, "Set", CK_STRUCT, "Set<K>", builtin_type_doc(TY_SET), "Set<$1>");
        if (!(which & VT_GPU)) {
            item(c, "Asset", CK_STRUCT, "Asset<T>: checked persistent static or skinned model reference",
                 "Store a named Mesh<V> or SkinnedMesh<V> asset in a component. Value reads the currently loaded model.", "Asset<Mesh<${1:Vertex3}>>");
            item(c, "SkinnedMesh", CK_STRUCT, "SkinnedMesh<V[, Contract]>",
                 "An immutable glTF or FBX model with geometry, a skeleton and animation catalogs. An optional struct contract promises named Animation and Bone members.", "SkinnedMesh<$1>");
            item(c, "AnimationCatalog", CK_STRUCT, "built-in type",
                 "An immutable catalog of animation clips and their source skeleton, imported with asset AnimationCatalog or read from a skinned model.", NULL);
            static const char *const names[] = {"Animation", "Skeleton", "Bone", "Pose", "BoneTransform", "Playback"};
            static const char *const docs[] = {
                "An immutable animation value, sampled deterministically on the CPU.",
                "An immutable node hierarchy with authored rest transforms and a bone catalog.",
                "A node handle tied to its skeleton, used to index poses and locate sockets.",
                "Owned parent-local bone transforms. A writable pose can sample, blend and edit its bones.",
                "A node's parent-local position, rotation and scale.",
                "Clamp keeps animation endpoints; Loop wraps sample seconds by its duration.",
            };
            for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
                item(c, names[i], i == 5 ? CK_ENUM : CK_STRUCT, "built-in type", docs[i], NULL);
            }
            item(c, "HumanoidRig", CK_STRUCT, "built-in type", HUMANOID_RIG_DOC, NULL);
            item(c, "RetargetMap", CK_STRUCT, "built-in type", RETARGET_MAP_DOC, NULL);
            item(c, "HumanoidBone", CK_ENUM, "built-in type", "An anatomical role used to index a HumanoidRig.", NULL);
            item(c, "HumanoidBoneStatus", CK_ENUM, "built-in type", "Missing, Automatic, Uncertain or Manual bone assignment.", NULL);
            item(c, "RetargetError", CK_ENUM, "built-in type", "A failure preparing a retarget map: check the rigs, calibration and source skeleton.", NULL);
        }
    }
    if (which & VT_GRID) {
        item(c, "Grid2", CK_STRUCT, "Grid2<T>", builtin_type_doc(TY_GRID), "Grid2<$1>");
        item(c, "Grid3", CK_STRUCT, "Grid3<T>", builtin_type_doc(TY_GRID), "Grid3<$1>");
    }
}

static void complete_asset_types(completion *c, const bool collection)
{
    item(c, "string", CK_STRUCT, "UTF-8 text asset", builtin_type_doc(TY_STRING), NULL);
    item(c, "Texture", CK_STRUCT, "Image asset", builtin_type_doc(TY_TEXTURE), NULL);
    item(c, "Clip", CK_STRUCT, "Sound asset", builtin_type_doc(TY_CLIP), NULL);
    item(c, "Font", CK_STRUCT, "Font asset", builtin_type_doc(TY_FONT), NULL);
    item(c, "Grid2", CK_STRUCT, "Grid2<Color>: image pixels", builtin_type_doc(TY_GRID), "Grid2<Color>");
    item(c, "Mesh", CK_STRUCT, "Mesh<V>: static model asset, or a mesh the game made", builtin_type_doc(TY_MESH), "Mesh<${1:Vertex3}>");
    item(c, "SkinnedMesh", CK_STRUCT, "SkinnedMesh<V[, Contract]>: animated model asset",
         "Imports geometry, a skeleton and animation catalogs from glTF or FBX.", "SkinnedMesh<${1:Vertex3}>");
    item(c, "AnimationCatalog", CK_STRUCT, "Animation catalog asset",
         "Imports animation clips from glTF or FBX files, file lists or globs.", NULL);
    item(c, "List", CK_STRUCT, collection ? "List<byte>: any file" : "List<T>: bytes or a collection of assets",
         "List<byte> imports any file as bytes. A List of another asset type imports the files a path or glob matches.",
         collection ? "List<byte>" : "List<${1:byte}>");
    if (!collection) {
        item(c, "HumanoidRig", CK_STRUCT, "Humanoid calibration profile asset", HUMANOID_ASSET_DOC, NULL);
        item(c, "Cubemap", CK_STRUCT, "Six image faces", builtin_type_doc(TY_CUBEMAP), NULL);
        item(c, "Texture3D", CK_STRUCT, "A volume sampled on three axes", builtin_type_doc(TY_TEXTURE3D), NULL);
        item(c, "TextureArray", CK_STRUCT, "Images of one size as layers", builtin_type_doc(TY_TEXTURE_ARRAY), NULL);
        item(c, "Animation", CK_STRUCT, "One animation clip asset",
             "Imports a file's only animation clip, or the exact original clip selected by [Name(\"source name\")].", NULL);
        item(c, "Map", CK_STRUCT, "Map<string, T>: assets keyed by path",
             "Imports the files a path or glob matches, keyed by their written paths.", "Map<string, ${1:Texture}>");
    }
}

// Use tokens: an unfinished asset type need not survive parser recovery.
static bool complete_asset_type(completion *c, const int last)
{
    int asset = last;
    for (; asset >= 0; asset--) {
        const token *t = &DOC->toks[asset];
        if (t->kind == T_SEMI || t->kind == T_LBRACE || t->kind == T_RBRACE || t->kind == T_ASSIGN) return false;
        if (t->kind == T_IDENT && str_eq_c(t->text, "asset")) break;
    }
    if (asset < 0) return false;
    int first = asset + 1;
    if (first > last) {
        complete_asset_types(c, false);
        return true;
    }
    bool collection = false;
    if (first + 1 <= last && DOC->toks[first + 1].kind == T_LT) {
        const str name = DOC->toks[first].text;
        if (str_eq_c(name, "List")) {
            first += 2;
            collection = true;
            if (first > last) {
                item(c, "byte", CK_STRUCT, "List<byte>: any file", builtin_type_doc(TY_BYTE), NULL);
            }
        } else if (str_eq_c(name, "Map")) {
            if (first + 1 == last) {
                item(c, "string", CK_STRUCT, "Asset maps are keyed by path", builtin_type_doc(TY_STRING), NULL);
                return true;
            }
            if (first + 3 > last || !str_eq_c(DOC->toks[first + 2].text, "string")
                || DOC->toks[first + 3].kind != T_COMMA) return false;
            first += 4;
            collection = true;
        }
    }
    if (first > last) {
        complete_asset_types(c, collection);
        return true;
    }
    if (first + 1 <= last && DOC->toks[first + 1].kind == T_LT) {
        const str name = DOC->toks[first].text;
        if (str_eq_c(name, "Grid2") && first + 1 == last) {
            item(c, "Color", CK_STRUCT, "Grid2<Color>: image pixels", builtin_type_doc(TY_COLOR), NULL);
            return true;
        }
        const bool skinned = str_eq_c(name, "SkinnedMesh");
        if ((str_eq_c(name, "Mesh") || skinned) && (first + 1 == last || (skinned && DOC->toks[last].kind == T_COMMA))) {
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if (d->kind == DECL_STRUCT && has_name(d)) item(c, name_for(d), CK_STRUCT, "struct", NULL, NULL);
                if (d->kind == DECL_GENERIC_STRUCT) item(c, name_for(d), CK_STRUCT, "generic struct", NULL, generic_snippet(d, name_for(d)));
            }
            complete_namespaces(c, false);
            return true;
        }
        if (collection && str_eq_c(name, "List") && first + 1 == last) {
            item(c, "byte", CK_STRUCT, "List<byte>: any file", builtin_type_doc(TY_BYTE), NULL);
            return true;
        }
    }
    return false;
}

// What a function's or method's parameter can be, as the checker takes it:
// built-in values, text and lists, structs, enums, components and singletons;
// after `mut`, what can change. A function's last can be its Action.
static void complete_routine_param_types(completion *c, const bool after_mut, const bool function, const bool input)
{
    complete_value_types(c, VT_LOCALS | VT_LOCAL_ENTITY);
    complete_structs(c);
    complete_types(c, true, true, input && !after_mut);
    complete_namespaces(c, false);
    if (after_mut) return;
    if (function) item(c, "Action", CK_STRUCT, "Action", builtin_type_doc(TY_ACTION), NULL);
    for (int i = 0; i < A.prog->records.count; i++) { // Devices, Keyboard, ..., Button: read-only
        item(c, str_to_cstr(A.prog->records.items[i]->name), CK_CLASS, "built-in device record", NULL, NULL);
    }
}

// Whether a function can run on the GPU, as far as its declaration says: C
// can't, nor a task, nor what draws or takes a block.
static bool gpu_callable(const decl *d)
{
    return d->kind == DECL_FUNCTION && !d->is_extern && !d->is_async && !d->takes_action && !d->draws
        && !d->borrows_asset_collections;
}

// Names and keywords in a frag or vert, which the GPU runs: what it takes, its
// locals, the game's functions and constants, Math, and the types the GPU has
// values of. Nothing of the world or the
// frame, like Spawn, Draw or Devices.
static void complete_shader_code(completion *c, const scope *sc, const bool statement)
{
    if (sc->decl->is_compute) item(c, "this", CK_KEYWORD, "Invocation", shader_record_doc(A.prog->invocation), NULL);
    else if (sc->decl->is_frag) item(c, "this", CK_KEYWORD, "Pixel", shader_record_doc(A.prog->pixel), NULL);
    else item(c, "this", CK_KEYWORD, "Its vertex, as it's placed", shader_record_doc(A.prog->placed), NULL);
    if (statement) {
        static const char *const keywords[] = {"if", "else", "return", "var", "mut", "for", "while", "foreach", "switch", "case", "break",
                                               "continue"};
        for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) item(c, keywords[i], CK_KEYWORD, NULL, NULL, NULL);
    }
    item(c, "true", CK_KEYWORD, NULL, NULL, NULL);
    item(c, "false", CK_KEYWORD, NULL, NULL, NULL);
    if (!statement) item(c, "default", CK_KEYWORD, NULL, NULL, NULL);
    for (int i = sc->locals.count - 1; i >= 0; i--) {
        const stmt *s = sc->locals.items[i];
        item(c, str_to_cstr(s->name), CK_VARIABLE, type_name(s->type), NULL, NULL);
    }
    for (int i = 0; i < sc->decl->params.count; i++) {
        const param *p = &sc->decl->params.items[i];
        if (sc->decl->preparation_owner && i < 2) continue;
        if (p->name.len == 0) continue;
        sb detail = {0};
        format_param(p, &detail);
        item(c, str_to_cstr(p->name), CK_VARIABLE, detail.data, NULL, NULL);
    }
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (gpu_callable(d)) complete_routine(c, d, name_for(d));
    }
    complete_constants(c, TY_ERROR);
    complete_assets(c, true);
    complete_value_types(c, VT_VALUES | VT_GPU | (statement ? VT_BOOL : 0));
    complete_structs(c);
    item(c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
    if (sc->decl && sc->decl->is_compute) item(c, "GPU", CK_MODULE, "GPU.Barrier(): the group waits for each other", NULL, NULL);
    complete_namespaces(c, false);
}

// Where an argument starts in a call of one of the game's functions or
// methods: the names its parameters can be passed by, `crit:`, for those the
// call hasn't given yet, by place or by name. `open` is the call's '(' and
// `last` the token before the cursor.
static void complete_argument_names(completion *c, const int open, const int last)
{
    if (DOC->toks[open - 1].kind != T_IDENT) return;
    const str name = DOC->toks[open - 1].text;
    const bool method = open >= 2 && DOC->toks[open - 2].kind == T_DOT;
    // What the call wrote so far: arguments by place, then names
    int unnamed = 0;
    VEC(str) named = {0};
    for (int i = open + 1, depth = 0, start = open + 1; i <= last; i++) {
        const tok_kind k = DOC->toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if (k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) depth--;
        if (k != T_COMMA || depth != 0) continue; // Each ',' ends an argument
        if (DOC->toks[start].kind == T_IDENT && DOC->toks[start + 1].kind == T_COLON) vec_push(named, DOC->toks[start].text);
        else if (named.count == 0) unnamed++;
        start = i + 1;
    }
    // Draw.Mesh(vertices, indices, transform, lod: 1): a 3D mesh draw's one name, after its lists or its Mesh
    if (method && unnamed >= 2 && (str_eq_c(name, "Mesh") || str_eq_c(name, "Instanced") || str_eq_c(name, "SkinnedMesh"))) {
        bool given = false;
        for (int n = 0; n < named.count; n++) given |= str_eq_c(named.items[n], "lod");
        if (!given)
            item(c, "lod:", CK_VARIABLE, "float multiplier",
                 "Levels of detail for a 3D mesh the game makes, made in the background and kept by what's in the mesh: "
                 "the multiplier `[LOD(...)]` takes on an asset. Written last.",
                 "lod: ");
    }
    // Build(input, priority: WorkerPriority.Background): a local worker call's one name of the engine's, last
    bool priority_given = false;
    for (int n = 0; n < named.count; n++) priority_given |= str_eq_c(named.items[n], "priority");
    for (int i = 0; !method && !priority_given && i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (!d->is_worker || !str_eq(d->name, name)) continue;
        item(c, "priority:", CK_VARIABLE, "WorkerPriority",
             "When this call starts among the worker calls that wait for a thread: `WorkerPriority.Urgent` first, "
             "`WorkerPriority.Normal` (what a call that says nothing has), then `WorkerPriority.Background`, each in "
             "the order it came, and none waits for ever. Written last. It never interrupts a call that has started.",
             "priority: WorkerPriority.");
        break;
    }
    // Rename("x", times: 2), fighter.PickCard(slot: 0): the values a command is called with
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_EVENT || !d->is_command || !str_eq(d->name, name)) continue;
        for (int p = unnamed; p < d->fields.count; p++) {
            const field *f = &d->fields.items[p];
            bool given = f->hidden;
            for (int n = 0; n < named.count; n++) given |= str_eq(named.items[n], f->name);
            if (given) continue;
            sb label = {0};
            sb detail = {0};
            sb insert = {0};
            sb_printf(&label, STR_FMT ":", STR_ARG(f->name));
            sb_printf(&detail, "%s " STR_FMT, type_name(f->type), STR_ARG(f->name));
            sb_printf(&insert, STR_FMT ": ", STR_ARG(f->name));
            item(c, label.data, CK_VARIABLE, detail.data, "Passes this value by its name.", insert.data);
        }
    }
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        for (int k = -1; k < d->methods.count; k++) {
            const decl *m = k < 0 ? d : d->methods.items[k];
            if (!is_routine(m) || m->is_operator || !str_eq(m->name, name) || (method && !m->owner)) continue;
            const int count = m->params.count - (m->takes_action ? 1 : 0); // An Action is the block after the call
            for (int p = unnamed; p < count; p++) {
                const param *prm = &m->params.items[p];
                bool given = false;
                for (int n = 0; n < named.count; n++) given |= str_eq(named.items[n], prm->name);
                if (given) continue;
                sb label = {0};
                sb detail = {0};
                sb insert = {0};
                sb_printf(&label, STR_FMT ":", STR_ARG(prm->name));
                format_param(prm, &detail);
                sb_printf(&insert, STR_FMT ": ", STR_ARG(prm->name));
                item(c, label.data, CK_VARIABLE, detail.data, "Passes this argument by its parameter's name.", insert.data);
            }
        }
    }
}

// Names and keywords that can start an expression or statement.
static void complete_expression(completion *c, const loc at, const bool statement)
{
    const scope sc = scope_at(at);
    if (is_shader(sc.decl)) {
        complete_shader_code(c, &sc, statement);
        return;
    }
    const bool view = sc.decl && sc.decl->is_view;

    if (statement) {
        static const char *const keywords[] = {"if", "else", "return", "var", "mut", "switch", "case", "default", "break",
                                               "while", "for", "foreach", "continue"};
        for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) item(c, keywords[i], CK_KEYWORD, NULL, NULL, NULL);
        item(c, "indexed", CK_KEYWORD, "indexed foreach (var row in rows) { ... }",
             "Promises the loop visits only the rows its guard can pass: an error, with the reason, when it can't. "
             "Plain loops are indexed too whenever they can be.",
             NULL);
        // Every cell of a grid or element of a list at once, in a system, view or handler that isn't async
        if (sc.decl && sc.decl->kind == DECL_SYSTEM && !sc.decl->is_async) {
            item(c, "parallel", CK_KEYWORD, "parallel (var at in cells) { ... }",
                 "Goes through a grid's cells, a list's elements (by index) or a query's rows, or with `by`, blocks of "
                 "cells or elements, all at once: each step reads them as the loop found them and changes only its own "
                 "cell, element or block. A query's rows are read-only, and the events their steps send come in the "
                 "rows' order.",
                 NULL);
        }
        // A function that can fail ends with its error
        if (sc.decl && is_routine(sc.decl) && sc.decl->fails.kind != TY_VOID) {
            item(c, "fail", CK_KEYWORD, NULL, "Ends the function with an error.", NULL);
        }
    }
    item(c, "true", CK_KEYWORD, NULL, NULL, NULL);
    item(c, "false", CK_KEYWORD, NULL, NULL, NULL);
    item(c, "null", CK_KEYWORD, NULL, "Nothing, for a T?.", NULL);
    if (sc.decl && is_routine(sc.decl) && sc.decl->fails.kind != TY_VOID) {
        item(c, "try", CK_KEYWORD, NULL, "A call's value, or its error passed on to the caller.", NULL);
    }
    // Async code waits
    if (sc.decl && sc.decl->is_async) {
        item(c, "await", CK_KEYWORD, NULL, "Waits for an async call's value, or for Wait: the task goes on from here.", NULL);
        item(c, "Wait", CK_MODULE, "Ticks, frames and seconds to wait for", NULL, NULL);
    }
    if (!statement) item(c, "default", CK_KEYWORD, NULL, NULL, NULL); // A statement's list has it, for switches
    // this: a frag's pixel, the entity the code runs for, or whose component a method is called on
    const type self = this_type(&sc);
    if (self.kind != TY_ERROR) {
        item(c, "this", CK_KEYWORD, type_name(self),
             is_shader(sc.decl) ? shader_record_doc(sc.decl->is_compute ? A.prog->invocation : sc.decl->is_frag ? A.prog->pixel
                                                                                                  : A.prog->placed)
             : sc.decl->kind == DECL_METHOD ? "The entity whose component this is." : "The entity the code runs for.", NULL);
    }

    for (int i = sc.locals.count - 1; i >= 0; i--) {
        const stmt *s = sc.locals.items[i];
        item(c, str_to_cstr(s->name), CK_VARIABLE, type_name(s->type), NULL, NULL);
    }
    if (sc.decl) {
        for (int i = 0; i < sc.decl->params.count && !sc.in_sanitize; i++) {
            const param *p = &sc.decl->params.items[i];
            if (sc.decl->preparation_owner && i < 2) continue;
            if (p->name.len == 0 || p->command_payload) continue; // A command's payload has no name: its values do
            sb detail = {0};
            format_param(p, &detail);
            item(c, str_to_cstr(p->name), CK_VARIABLE, detail.data, NULL, NULL);
        }
        const decl *called_with = command_type(sc.decl);
        for (int i = 0; called_with && i < called_with->fields.count; i++) {
            const field *f = &called_with->fields.items[i];
            if (f->hidden) continue;
            sb detail = {0};
            sb_printf(&detail, "%s " STR_FMT, type_name(f->type), STR_ARG(f->name));
            item(c, str_to_cstr(f->name), CK_VARIABLE, detail.data, "What the command was called with, read-only.", NULL);
        }
        if (sc.fields_of) {
            if (sc.fields_of->kind == DECL_COMPONENT && sc.decl && !sc.decl->is_interpolate)
                item(c, "world", CK_VARIABLE, "World", "The attached component's owning world, with the caller's capabilities.", NULL);
            for (int i = 0; i < sc.fields_of->fields.count; i++) {
                const field *f = &sc.fields_of->fields.items[i];
                if (!f->hidden) item(c, str_to_cstr(f->name), CK_FIELD, type_name(f->type), NULL, NULL);
            }
            for (int i = 0; i < sc.fields_of->methods.count; i++) {
                const decl *m = sc.fields_of->methods.items[i];
                if (!m->is_operator && !m->is_interpolate) complete_routine(c, m, NULL);
            }
        }
    }
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if ((d->kind == DECL_FUNCTION || d->kind == DECL_GENERIC) && has_name(d)) complete_routine(c, d, name_for(d));
    }
    complete_constants(c, TY_ERROR);
    complete_assets(c, false);

    const bool routine = sc.decl && (sc.decl->kind == DECL_METHOD || sc.decl->kind == DECL_FUNCTION);
    if (sc.decl && !sc.in_input && !routine) {
        const bool local = view || sc.decl->is_local;
        item(c, local ? "local Spawn" : "Spawn", CK_FUNCTION, local ? "local Spawn(components...) -> LocalEntity" : "Spawn(components...) -> Entity",
             local ? "Creates a local entity with these components, at the end of the frame."
                   : "Creates an entity with these components.",
             local ? "local Spawn($1)" : "Spawn($1)");
        item(c, "Send", CK_FUNCTION, "Send(event)",
             local ? "Sends a local event, handled at the end of the frame." : "Sends an event to the whole world, handled at the end of the tick.",
             "Send($1)");
        complete_components_of(c, local);
        complete_events_of(c, local);
        complete_commands(c, false, local);
        item(c, "Scene", CK_MODULE, "Loads and unloads scenes", NULL, NULL);
    }
    // A function or a method sends and spawns as the code that calls it could, in either world
    if (routine && !sc.decl->is_operator && !sc.decl->is_interpolate && !sc.decl->is_audio) {
        item(c, "Spawn", CK_FUNCTION, "Spawn(components...) -> Entity",
             "Creates an entity with these components, for the code that calls this: the match's components make an entity of "
             "the match, and local ones a local entity.", "Spawn($1)");
        item(c, "Send", CK_FUNCTION, "Send(event)", "Sends an event, for the code that calls this: only code that could send it itself can call this.",
             "Send($1)");
        complete_events_of(c, false);
        complete_events_of(c, true);
        complete_commands(c, false, true); // A function's call of one is its callers', and they are local code
    }
    // Session.Start and the like are statements of their own.
    if (statement && decides_session(&sc)) {
        item(c, "Session", CK_MODULE, "Starts, joins and leaves matches", NULL, NULL);
        item(c, "Clipboard", CK_MODULE, "This machine's clipboard", NULL, NULL);
    }
    if (statement) item(c, "Debug", CK_MODULE, "Log prints a line; Assert stops the program when a condition fails", NULL, NULL);
    // Where a statement starts, what a local can be; elsewhere, what makes a value.
    const bool local_code = view || (sc.decl && sc.decl->is_local);
    item(c, "Path", CK_MODULE, "Pure path operations", NULL, NULL);
    item(c, "Json", CK_MODULE, "Reads and writes JSON as the game's own structs", NULL, NULL);
    if (local_code || (routine && sc.decl->kind == DECL_FUNCTION)) {
        item(c, "File", CK_MODULE, "Reads and writes this machine's files", NULL, NULL);
        item(c, "Directory", CK_MODULE, "Lists and manages this machine's directories", NULL, NULL);
        item(c, "Application", CK_MODULE, "Save and cache paths, the title, and Quit", NULL, NULL);
        item(c, "Frame", CK_MODULE, "This machine's frame: how long it is, for what isn't the match's", NULL, NULL);
        if (sc.decl->is_async) item(c, "Storage", CK_MODULE, "Await persistent storage commits", NULL, NULL);
        if (sc.decl->is_async) item(c, "Web", CK_MODULE, "Await a URL's bytes, fetched by this machine", NULL, NULL);
    }
    complete_value_types(c, !statement ? VT_VALUES : local_code ? VT_LOCALS | VT_LOCAL_ENTITY : VT_LOCALS);
    complete_structs(c);
    item(c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
    item(c, "defined", CK_FUNCTION, "defined(NAME) -> bool", DEFINED_DOC, "defined($1)");
    item(c, "define", CK_FUNCTION, "define(NAME, default)", DEFINE_DOC, "define($1, $2)");
    complete_namespaces(c, false);
    // What views draw with, which the functions they call can use too.
    if (view || (routine && sc.decl->kind == DECL_FUNCTION)) {
        item(c, "Draw", CK_MODULE, "Drawing into the window: shapes, text, meshes, cameras and settings", NULL, NULL);
        item(c, "GUI", CK_MODULE, "Widgets at a Rect", NULL, NULL);
        item(c, "GUILayout", CK_MODULE, "Widgets laid out automatically", NULL, NULL);
        item(c, "Screen", CK_MODULE, "The window's logical size, pixel scale and Flip for the devices' positions", NULL, NULL);
        item(c, "GPU", CK_MODULE, "Kernels: GPU.Run(kernel, over[, values]), in order with the draws around it", NULL, NULL);
    }
    // The mouse's cursor: views lock it, and they and the input's Sample read whether it's locked
    if (view || (routine && sc.decl->kind == DECL_FUNCTION) || (sc.in_input && !sc.in_sanitize)) {
        item(c, "Cursor", CK_MODULE, "The mouse's cursor: its lock, for a camera that looks around", NULL, NULL);
    }
    // content(): a function's Action
    for (int i = 0; sc.decl && i < sc.decl->params.count; i++) {
        const param *p = &sc.decl->params.items[i];
        if (p->type.kind == TY_ACTION) item(c, str_to_cstr(p->name), CK_FUNCTION, "Action", "Runs the caller's block.", "$0();");
    }
}

static void complete_declarations(completion *c)
{
    item(c, "component", CK_SNIPPET, "component Name { fields }", NULL, "component ${1:Name}\n{\n    $0\n}");
    item(c, "singleton", CK_SNIPPET, "singleton Name { fields }", NULL, "singleton ${1:Name}\n{\n    $0\n}");
    item(c, "struct", CK_SNIPPET, "struct Name { fields }", "A value type for fields and locals.",
         "struct ${1:Name}\n{\n    $0\n}");
    item(c, "enum", CK_SNIPPET, "enum Name { Members }", "A type with named values, like 'enum Page { Title, Options }'.",
         "enum ${1:Name}\n{\n    $0\n}");
    item(c, "system", CK_SNIPPET, "system Name(parameters) { ... }", NULL, "system ${1:Name}($2)\n{\n    $0\n}");
    item(c, "view", CK_SNIPPET, "view Name(parameters) { ... }", "Runs once per frame and draws.",
         "view ${1:Name}($2)\n{\n    $0\n}");
    item(c, "frag", CK_SNIPPET, "frag Name(Vertex vertex, out Color color, parameters) { ... }",
         "Runs on the GPU for each pixel of a mesh a view draws through it, and writes the pixel's color.",
         "frag ${1:Name}(${2:Vertex} vertex, out Color color$3)\n{\n    $0\n}");
    item(c, "vert", CK_SNIPPET, "vert Name(mut Vertex vertex, parameters) { ... }",
         "Runs on the GPU for each vertex of a mesh a view draws through it, and changes it in place.",
         "vert ${1:Name}(mut ${2:Vertex} vertex$3)\n{\n    $0\n}");
    item(c, "compute", CK_SNIPPET, "compute Name(parameters) { ... }", COMPUTE_DOC,
         "[Group(${1:64})]\ncompute ${2:Name}($3)\n{\n    $0\n}");
    item(c, "input", CK_SNIPPET, "input Name { fields; Sample }", "What a player sends each tick.",
         "input ${1:Name}\n{\n    $0\n\n    Sample(Devices devices)\n    {\n    }\n}");
    item(c, "event", CK_SNIPPET, "event Name { fields }", "Something that happened, sent with Send.",
         "event ${1:Name}\n{\n    $0\n}");
    item(c, "command", CK_SNIPPET, "command(values) Name(parameters, PlayerID sender) { ... }",
         "What local code asks of the match, called as a function is: its code checks the authenticated sender and "
         "the untrusted values it was called with before changing the match.",
         "command(${1:int value}) ${2:Name}(${3:PlayerID sender})\n{\n    $0\n}");
    item(c, "scene", CK_SNIPPET, "scene Name { fields }", "Entities that load and unload together, like a level.",
         "scene ${1:Name}\n{\n    $0\n}");
    item(c, "local scene", CK_SNIPPET, "local scene Name { fields }", "A scene on this machine only, like a menu.",
         "local scene ${1:Name}\n{\n    $0\n}");
    item(c, "local singleton", CK_SNIPPET, "local singleton Name { fields }",
         "This machine's own, like settings or a menu's state.", "local singleton ${1:Name}\n{\n    $0\n}");
    item(c, "local event", CK_SNIPPET, "local event Name { fields }", "Sent from views, handled at the end of the frame.",
         "local event ${1:Name}\n{\n    $0\n}");
    item(c, "event handler", CK_SNIPPET, "event(Event e) Name(parameters) { ... }",
         "Runs when the event is sent, at the end of the tick.", "event(${1:Event} ${2:e}) ${3:Name}($4)\n{\n    $0\n}");
    item(c, "function", CK_SNIPPET, "Type Name(parameters) { ... }", "Code other code calls, like 'float Heal(mut Stats stats)'.",
         "${1:void} ${2:Name}($3)\n{\n    $0\n}");
    item(c, "async function", CK_SNIPPET, "async Type Name(parameters) { ... }",
         "A function that can wait, with 'await': calling it starts a task that goes on by itself.",
         "async ${1:void} ${2:Name}($3)\n{\n    $0\n}");
    item(c, "async event handler", CK_SNIPPET, "async event(Event e) Name(parameters) { ... }",
         "A handler that can wait, with 'await': each event starts a task.",
         "async event(${1:Event} ${2:e}) ${3:Name}($4)\n{\n    $0\n}");
    item(c, "extern", CK_SNIPPET, "extern Type Name(parameters);",
         "A function written in C, which the game's C files or libraries define.", "extern ${1:void} ${2:Name}($3);");
    item(c, "extern system", CK_SNIPPET, "extern system Name(mut Component value);",
         "A system written in C: called once a tick for each run of rows of the entities that match, with their components as "
         "arrays (tide/rows.h) and the singletons it takes.",
         "extern system ${1:Name}(${2:mut Component value});");
    item(c, "const", CK_SNIPPET, "const Type NAME = value;", "A value code reads by name, the same on every machine.",
         "const ${1:int} ${2:NAME} = $0;");
    item(c, "settings", CK_SNIPPET, "settings { name = value; }", "The engine's settings for the game, like its tickRate.",
         "settings\n{\n    $0\n}");
    item(c, "virtual", CK_KEYWORD, "virtual system Name(parameters) { ... }",
         "Before a declaration with code: another package can replace it, with an `override` of the same name and parameters.",
         NULL);
    item(c, "override", CK_KEYWORD, "override system Name(parameters) { ... }",
         "Before a declaration with code: it replaces the `virtual` one of that name and those parameters, in another package.",
         NULL);
    item(c, "namespace", CK_KEYWORD, "namespace Name;", "The namespace of everything in this file. Goes at the top.",
         "namespace ${1:Name};");
    item(c, "namespace block", CK_SNIPPET, "namespace Name { ... }",
         "A namespace for the declarations inside it. A file can have several, and one inside another.",
         "namespace ${1:Name}\n{\n    $0\n}");
    item(c, "using", CK_KEYWORD, "using Name;", "Names from another namespace, without writing it. Goes at the top.",
         "using ${1:Name};");
    item(c, "using alias", CK_SNIPPET, "using Name = Type;", "A namespace-scoped, transparent name for a closed type.",
         "using ${1:Name} = ${2:Type};");
}

static void complete_code_declarations(completion *c)
{
    item(c, "system", CK_SNIPPET, "system Name(parameters) { ... }", NULL, "system ${1:Name}($2)\n{\n    $0\n}");
    item(c, "view", CK_SNIPPET, "view Name(parameters) { ... }", "Runs once per frame and draws.",
         "view ${1:Name}($2)\n{\n    $0\n}");
    item(c, "frag", CK_SNIPPET, "frag Name(Vertex vertex, out Color color, parameters) { ... }", NULL,
         "frag ${1:Name}(${2:Vertex} vertex, out Color color$3)\n{\n    $0\n}");
    item(c, "vert", CK_SNIPPET, "vert Name(mut Vertex vertex, parameters) { ... }", NULL,
         "vert ${1:Name}(mut ${2:Vertex} vertex$3)\n{\n    $0\n}");
    item(c, "compute", CK_SNIPPET, "compute Name(parameters) { ... }", COMPUTE_DOC,
         "[Group(${1:64})]\ncompute ${2:Name}($3)\n{\n    $0\n}");
    item(c, "event handler", CK_SNIPPET, "event(Event e) Name(parameters) { ... }", NULL,
         "event(${1:Event} ${2:e}) ${3:Name}($4)\n{\n    $0\n}");
    item(c, "local event handler", CK_SNIPPET, "local event(Event e) Name(parameters) { ... }", NULL,
         "local event(${1:Event} ${2:e}) ${3:Name}($4)\n{\n    $0\n}");
    item(c, "command", CK_SNIPPET, "command(values) Name(parameters, PlayerID sender) { ... }", NULL,
         "command(${1:int value}) ${2:Name}(${3:PlayerID sender})\n{\n    $0\n}");
    item(c, "function", CK_SNIPPET, "Type Name(parameters) { ... }", NULL, "${1:void} ${2:Name}($3)\n{\n    $0\n}");
    item(c, "async function", CK_SNIPPET, "async Type Name(parameters) { ... }", NULL,
         "async ${1:void} ${2:Name}($3)\n{\n    $0\n}");
}

// A type as the current document writes it, for a declaration it's about to
// write: Health, or Combat.Health where it can't name it alone.
static void put_type_here(sb *out, const type t, const str written)
{
    switch (t.kind) {
    case TY_OPTIONAL:
        put_type_here(out, t.decl->fields.items[0].type, (str){"", 0});
        sb_put(out, "?");
        return;
    case TY_LIST: case TY_SET: case TY_GRID:
        sb_put(out, t.kind == TY_LIST ? "List<" : t.kind == TY_SET ? "Set<" : t.decl->dims == 3 ? "Grid3<" : "Grid2<");
        put_type_here(out, t.decl->fields.items[0].type, (str){"", 0});
        sb_put(out, ">");
        return;
    case TY_MESH:
        sb_put(out, "Mesh<");
        put_type_here(out, t.decl->fields.items[0].type, (str){"", 0});
        sb_put(out, ">");
        return;
    case TY_MAP:
        sb_put(out, "Map<");
        put_type_here(out, t.decl->fields.items[0].type, (str){"", 0});
        sb_put(out, ", ");
        put_type_here(out, t.decl->fields.items[1].type, (str){"", 0});
        sb_put(out, ">");
        return;
    case TY_COMPONENT: case TY_SINGLETON: case TY_INPUT: case TY_STRUCT: case TY_EVENT: case TY_ENUM:
        sb_put(out, t.decl->builtin ? str_to_cstr(t.decl->name) : name_for(t.decl));
        return;
    case TY_ERROR: case TY_RECORD: case TY_WORLD: case TY_ACTION: case TY_DRAW_LIST: case TY_QUERY:
        sb_printf(out, STR_FMT, STR_ARG(written)); // As its declaration writes it: the engine's own, the same everywhere
        return;
    default:
        sb_put(out, type_name(t));
        return;
    }
}

static void put_param_here(sb *out, const param *p)
{
    if (p->sample_role.len) sb_printf(out, "[Raw(" STR_FMT ")] ", STR_ARG(p->sample_role));
    if (p->mode == PARAM_QUERY) {
        sb_put(out, "query (");
        for (int i = 0; i < p->query.count; i++) {
            if (i) sb_put(out, ", ");
            put_param_here(out, &p->query.items[i]);
        }
        sb_printf(out, ") " STR_FMT, STR_ARG(p->name));
        return;
    }
    sb_put(out, p->is_out ? "out " : p->mode == PARAM_MUT ? "mut " : p->mode == PARAM_WITH ? "with "
              : p->mode == PARAM_WITHOUT ? "without " : "");
    if (p->verified) sb_put(out, "verified ");
    if (p->previous) sb_put(out, "previous ");
    if (p->ownership) sb_put(out, "ownership");
    else if (p->scene) sb_printf(out, "scene " STR_FMT, STR_ARG(p->type_name));
    else put_type_here(out, p->type, p->type_name);
    if (p->name.len > 0) sb_printf(out, " " STR_FMT, STR_ARG(p->name));
    if (p->default_value) sb_printf(out, " = " STR_FMT, STR_ARG(p->default_text));
}

// After `override`: the virtual declarations of other packages that nothing
// replaces yet, each as the override this file would write for it, with its
// name as it's written from here and its signature filled in.
static void complete_overrides(completion *c)
{
    const char *package = DOC->src.package;
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        for (int k = -1; k < d->methods.count; k++) {
            const decl *v = k < 0 ? d : d->methods.items[k];
            if (!v->is_virtual || v->builtin || !v->unit) continue;
            const char *theirs = v->unit->src->package;
            if (theirs == package || (theirs && package && strcmp(theirs, package) == 0)) continue; // Its own: it changes it there
            sb header = {0};
            int first = 0;
            if (command_code(v)) { // What the command is called with, as the command says it, then its name
                sb_put(&header, "command(");
                for (int j = 0; v->written_payload && j < v->written_payload->fields.count; j++) {
                    const field *f = &v->written_payload->fields.items[j];
                    if (j) sb_put(&header, ", ");
                    put_type_here(&header, f->type, f->type_name);
                    sb_printf(&header, " " STR_FMT, STR_ARG(f->name));
                }
                sb_put(&header, ") ");
                first = v->params.count; // Its code's parameters go in the order written, below
            } else if (v->kind == DECL_SYSTEM && v->is_handler && v->params.count > 0) {
                sb_printf(&header, "%s%sevent(", v->is_local ? "local " : "", v->is_async ? "async " : "");
                put_param_here(&header, &v->params.items[0]);
                sb_put(&header, ") ");
                first = 1;
            } else if (v->kind == DECL_SYSTEM) {
                sb_put(&header, v->is_view ? "view " : "system ");
            } else if (v->kind == DECL_SHADER) {
                sb_put(&header, v->is_frag ? "frag " : "vert ");
            } else {
                sb_printf(&header, "%s%s%s", v->is_worker ? "local worker " : v->is_async ? "async " : "", v->is_cached ? "cached " : "",
                          v->is_mut_method ? "mut " : "");
                if (v->return_type.kind == TY_VOID) sb_put(&header, "void");
                else put_type_here(&header, v->return_type, v->return_type_name);
                sb_put(&header, " ");
            }
            if (v->owner) sb_printf(&header, "%s.", name_for(v->owner));
            sb_printf(&header, "%s(", v->owner ? str_to_cstr(v->name) : name_for(v));
            for (int j = first; j < v->params.count; j++) {
                if (j > first) sb_put(&header, ", ");
                put_param_here(&header, &v->params.items[j]);
            }
            for (int j = 0; command_code(v) && j < command_param_count(v); j++) {
                if (j) sb_put(&header, ", ");
                put_param_here(&header, command_param(v, j));
            }
            sb_put(&header, ")");
            if (v->fails.kind != TY_VOID && v->fails.kind != TY_ERROR) {
                sb_put(&header, " fails ");
                put_type_here(&header, v->fails, v->fails_name);
            }
            sb snippet = {0};
            sb_printf(&snippet, "%s\n{\n    $0\n}", header.data);
            sb detail = {0};
            const char *of = theirs ? theirs : NULL;
            if (of) sb_printf(&detail, "replaces package %s's", of);
            else sb_put(&detail, "replaces the game's");
            item(c, header.data, CK_SNIPPET, detail.data, NULL, snippet.data);
        }
    }
}

// "PlayerInput" -> "playerInput", the usual name for a parameter of that type.
static void complete_param_name(completion *c, const str type_name_)
{
    if (type_name_.len == 0 || !isupper((unsigned char)type_name_.ptr[0])) return;
    char *name = str_to_cstr(type_name_);
    name[0] = (char)tolower((unsigned char)name[0]);
    item(c, name, CK_VARIABLE, NULL, NULL, NULL);
}

// Whether the game declares a type named `name`: Instance is only offered as
// a built-in parameter where it doesn't.
static bool game_type_named(const char *name)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        const bool type = d->kind != DECL_SYSTEM && d->kind != DECL_FUNCTION && d->kind != DECL_CONST && d->kind != DECL_ASSET
                       && !is_shader(d);
        if (type && !d->builtin && str_eq_c(d->name, name)) return true;
    }
    return false;
}

// Whether a struct's fields are what the GPU reads as they are (floats, ints,
// their vectors and colors), as a vertex's and what a vert hands its frag have
// to be; with `vertex`, also a `position` that's a float2 or a float3, and no
// more than a vertex's 12 fields. The engine's GUIControl and Sound have a
// position too, and aren't one.
static bool gpu_struct(const decl *d, const bool vertex)
{
    if (d->kind != DECL_STRUCT || !has_name(d) || d->fields.count == 0) return false;
    bool placed = false;
    for (int k = 0; k < d->fields.count; k++) {
        const type t = d->fields.items[k].type;
        if (!((type_is_numeric(t) && t.kind != TY_BYTE) || t.kind == TY_COLOR)) return false;
        if (str_eq_c(d->fields.items[k].name, "position")) placed = t.kind == TY_FLOAT2 || t.kind == TY_FLOAT3;
    }
    return !vertex || (placed && d->fields.count <= 12);
}

// A frag's or vert's parameters, in the parentheses opened at token `open`,
// after token `last`. The vertex comes first, a struct with a position, which
// a vert takes mut; what each writes is `out`, a frag's pixel, its `out Color`,
// and the structs a vert hands its frag; the rest is what the engine supplies:
// components, singletons and Instance. A frag's pixel is `this`.
static void complete_shader_header(completion *c, const int open, const int last)
{
    const token *toks = DOC->toks;
    const bool frag = str_eq_c(toks[open - 2].text, "frag");
    const bool after_mut = toks[last].kind == T_MUT;
    // `out`, a word only here: after '(' or ',', with nothing after it yet
    const bool after_out = toks[last].kind == T_IDENT && str_eq_c(toks[last].text, "out")
                        && (toks[last - 1].kind == T_COMMA || toks[last - 1].kind == T_LPAREN);
    const tok_kind before = toks[after_mut || after_out ? last - 1 : last].kind; // What the parameter starts after
    if (before != T_LPAREN && before != T_COMMA) {
        if (toks[last].kind == T_IDENT) complete_param_name(c, toks[last].text);
        return;
    }
    if (before == T_LPAREN) {
        if (frag && after_mut) return; // A frag reads its vertex
        if (!frag && !after_mut) item(c, "mut", CK_KEYWORD, "A vert changes its vertex in place", NULL, NULL);
        for (int i = 0; i < A.prog->decls.count; i++) { // What a mesh's list can hold: a struct with a position
            const decl *d = A.prog->decls.items[i];
            if (gpu_struct(d, true)) item(c, name_for(d), CK_STRUCT, "struct", "A mesh's vertex: it has a `position`.", NULL);
        }
        complete_namespaces(c, false);
        return;
    }
    if (after_mut) return; // Only a vert's vertex is, its first
    if (after_out) {
        if (frag) {
            item(c, "Color", CK_STRUCT,
                 "A color the frag writes: the pixel's, then one for each color image after its target's first", NULL, NULL);
            static const char *const outputs[] = {"float", "float2", "float4", "int"};
            for (size_t i = 0; i < sizeof outputs / sizeof outputs[0]; i++) {
                item(c, outputs[i], CK_STRUCT, "Numbers written into the next target image",
                     "The output's type must fit its image's Format. Numbers replace what's there, with no tint or alpha multiplication.", NULL);
            }
            return;
        }
        bool places = false; // It has its `out float4` already
        for (int k = open + 2; k + 1 < last; k++) {
            places |= toks[k].kind == T_IDENT && str_eq_c(toks[k].text, "out") && str_eq_c(toks[k + 1].text, "float4");
        }
        if (!places) {
            item(c, "float4", CK_STRUCT, "Where the vert puts its vertex, in clip space, in the engine's place",
                 "`out float4 clip`: a vert that takes it places its vertex itself, and `this.clip` is where the engine "
                 "would have.", NULL);
        }
        for (int i = 0; i < A.prog->decls.count; i++) { // What a vert can hand its frag: a struct
            const decl *d = A.prog->decls.items[i];
            if (gpu_struct(d, false)) {
                item(c, name_for(d), CK_STRUCT, "struct", "What the vert writes for its frag, which reads it blended.", NULL);
            }
        }
        complete_namespaces(c, false);
        return;
    }
    bool writes = false; // It has its `out Color` already: another is one more output
    for (int k = open + 2; k <= last; k++) {
        writes |= toks[k].kind == T_IDENT && str_eq_c(toks[k].text, "out") && toks[k - 1].kind == T_COMMA;
    }
    if (frag && !writes) item(c, "out", CK_KEYWORD, "out Color color: the pixel's color, which the frag writes", NULL, NULL);
    if (frag && writes) {
        item(c, "out", CK_KEYWORD, "out Color glow: one more color the frag writes, into the next color image of its target; float, float2, float4 and int write numbers",
             NULL, NULL);
    }
    if (!frag) {
        item(c, "out", CK_KEYWORD, "out FromLamp lamp: a struct the vert writes for its frag, which reads it blended; "
                                   "out float4 clip: where it puts its vertex itself", NULL, NULL);
    }
    complete_types(c, true, true, false);
    item(c, "Texture", CK_STRUCT, "Read-only image supplied by the draw", builtin_type_doc(TY_TEXTURE), NULL);
    if (!game_type_named("Instance")) item(c, "Instance", CK_CLASS, "built-in", shader_record_doc(A.prog->instance), NULL);
    complete_namespaces(c, false);
}

// The frags and verts a Draw.Mesh can name after its other arguments: those
// that run on its mesh's vertex, `vertex`, or all of them where it isn't known.
static void complete_shaders(completion *c, const decl *vertex)
{
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (!is_shader(d) || !has_name(d)) continue;
        const type on = d->params.count > 0 ? d->params.items[0].type : (type){TY_ERROR, NULL};
        if (vertex && on.kind == TY_STRUCT && on.decl != vertex) continue;
        sb detail = {0};
        format_header(d, &detail);
        item(c, name_for(d), CK_FUNCTION, detail.data,
             d->is_frag ? "Runs on the GPU for each pixel of the mesh, and writes its color. It comes last, after a vert."
                        : "Runs on the GPU for each vertex of the mesh, and changes it in place. A frag comes after it.",
             NULL);
    }
}

// The values a draw can give the vert or the frag it names, after their
// names: each struct one of them takes as a read-only parameter that no vert
// writes, as `Swell { }`.
static void complete_draw_values(completion *c, const decl *shader)
{
    for (int k = 1; shader && k < shader->params.count; k++) {
        const param *p = &shader->params.items[k];
        if (p->type.kind != TY_STRUCT || p->is_out || p->mode == PARAM_MUT || handed_param(shader, p)) continue;
        sb detail = {0};
        sb_printf(&detail, "%s { ... }", name_for(p->type.decl));
        sb doc = {0};
        sb_printf(&doc, "The values this draw gives %s `%s`, which reads them through its `" STR_FMT "` parameter: the same "
                        "for the whole draw, and only the fields it reads are sent.", shader->is_frag ? "frag" : "vert",
                  name_for(shader), STR_ARG(p->name));
        sb snippet = {0};
        sb_printf(&snippet, "%s { $1 }", name_for(p->type.decl));
        item(c, name_for(p->type.decl), CK_STRUCT, detail.data, doc.data, snippet.data);
    }
}

// Contexts the cursor can be in, found by scanning tokens.
typedef enum context_kind {
    CTX_TOP, CTX_DATA, CTX_PREFAB, CTX_HEADER, CTX_CODE, CTX_LITERAL, CTX_ATTRIBUTE, CTX_ATTRIBUTE_ARGS,
    CTX_FIELD_ATTRIBUTE, CTX_FIELD_ATTRIBUTE_ARGS, // [Clamp(-1, 1)] before an input field
} context_kind;

// Whose parameters a header's parentheses hold.
typedef enum header_kind {
    HEADER_NONE,
    HEADER_SYSTEM,  // A system's or view's, or a handler's after its trigger: system Move(mut Body body)
    HEADER_TRIGGER, // A handler's trigger: event(Hit hit)
    HEADER_COMMAND, // What a command is called with: command(int slot, string name = "")
    HEADER_ROUTINE, // A function's or method's: void Heal(mut Stats stats)
    HEADER_SAMPLE,  // The input's Sample: devices and local singletons; Sanitize takes nothing
    HEADER_SHADER,  // A frag's or vert's: frag Shade(BoxVertex vertex, out Color color, Sun sun)
    HEADER_QUERY,   // A system's second candidate set: query (Body body, with Fighter)
} header_kind;

typedef struct frame {
    context_kind kind;
    int open; // The token that opened it
    header_kind header; // CTX_HEADER's
} frame;

static bool is_word(const token *t);

static header_kind top_header(const int i)
{
    if (i < 1) return HEADER_NONE;
    const token *name = &DOC->toks[i - 1];
    if (name->kind == T_IDENT && str_eq_c(name->text, "event")) return HEADER_TRIGGER;
    if (name->kind == T_IDENT && str_eq_c(name->text, "command")) return HEADER_COMMAND;
    if (i < 2) return HEADER_ROUTINE;
    int first = i - 1; // An override's name can be qualified: `override system Combat.Move(`
    while (first >= 2 && DOC->toks[first - 1].kind == T_DOT && DOC->toks[first - 2].kind == T_IDENT) first -= 2;
    if (first < 1) return HEADER_ROUTINE;
    const token *keyword = &DOC->toks[first - 1];
    if (keyword->kind == T_RPAREN || keyword->kind == T_SYSTEM) return HEADER_SYSTEM; // event(Hit hit) TakeHit(
    if (keyword->kind == T_IDENT && (str_eq_c(keyword->text, "frag") || str_eq_c(keyword->text, "vert")
                                     || str_eq_c(keyword->text, "compute"))) return HEADER_SHADER;
    return keyword->kind == T_IDENT && str_eq_c(keyword->text, "view") ? HEADER_SYSTEM : HEADER_ROUTINE;
}

// Whether the handler whose trigger opens at token `open` is local: `local
// event(`, with `async` before or after the word.
static bool local_trigger(const int open)
{
    for (int k = open - 2; k >= 0 && k >= open - 3 && DOC->toks[k].kind == T_IDENT; k--) {
        if (str_eq_c(DOC->toks[k].text, "local")) return true;
        if (!str_eq_c(DOC->toks[k].text, "async")) return false;
    }
    return false;
}

// A local handler's parameter header follows its trigger, even while its
// incomplete parameters don't parse yet. Known local events have no owners.
static bool local_match_handler(const int open)
{
    if (open < 3 || DOC->toks[open - 2].kind != T_RPAREN) return false;
    int depth = 1, trigger = open - 3;
    for (; trigger >= 0; trigger--) {
        if (DOC->toks[trigger].kind == T_RPAREN) depth++;
        if (DOC->toks[trigger].kind == T_LPAREN && --depth == 0) break;
    }
    if (trigger < 0 || !local_trigger(trigger)) return false;
    int name = trigger + 1;
    if (str_eq_c(DOC->toks[name].text, "verified")) name++;
    for (int i = 0; i < A.prog->events.count; i++) {
        const decl *event = A.prog->events.items[i];
        if (str_eq(event->name, DOC->toks[name].text) && event->is_local) return false;
    }
    return !str_eq_c(DOC->toks[name].text, "Forgotten");
}

// The header of a command's code, `command(string name) Rename(`, its name maybe qualified in an override: what it
// takes of the match. Its filters are by the sender's ownership, and it names the sender.
static bool command_handler(int open)
{
    while (open >= 3 && DOC->toks[open - 2].kind == T_DOT && DOC->toks[open - 3].kind == T_IDENT) open -= 2;
    if (open < 3 || DOC->toks[open - 2].kind != T_RPAREN) return false;
    int depth = 1, trigger = open - 3;
    for (; trigger >= 0; trigger--) {
        if (DOC->toks[trigger].kind == T_RPAREN) depth++;
        if (DOC->toks[trigger].kind == T_LPAREN && --depth == 0) break;
    }
    return trigger >= 1 && DOC->toks[trigger - 1].kind == T_IDENT && str_eq_c(DOC->toks[trigger - 1].text, "command");
}

// The header a '(' in a type's body opens, at token `i`: the input's Sample or
// Sanitize, or a method's (`bool IsDead(`, `Money operator +(`). None for a
// value, like a field's default.
static header_kind member_header(const int i)
{
    if (i < 2) return HEADER_NONE;
    const token *name = &DOC->toks[i - 1];
    const token *before = &DOC->toks[i - 2];
    if (name->kind == T_IDENT && (str_eq_c(name->text, "Sample") || str_eq_c(name->text, "Sanitize") || str_eq_c(name->text, "Predict"))) return HEADER_SAMPLE;
    if (name->kind == T_IDENT && (before->kind == T_IDENT || before->kind == T_QUESTION || before->kind == T_GT)) {
        return HEADER_ROUTINE;
    }
    return before->kind == T_IDENT && str_eq_c(before->text, "operator") && !is_word(name) ? HEADER_ROUTINE : HEADER_NONE;
}

// Type Name( at column 1, the type maybe qualified: a function, or in a
// type's body, a method.
static bool starts_function(const int i)
{
    const token *t = &DOC->toks[i];
    if (t->kind != T_IDENT || t->at.col != decl_col_at(t->at)) return false;
    int k = i + 1;
    while (DOC->toks[k].kind == T_DOT && DOC->toks[k + 1].kind == T_IDENT) k += 2;
    if (DOC->toks[k].kind == T_QUESTION) k++; // int? Find(
    return DOC->toks[k].kind == T_IDENT && DOC->toks[k + 1].kind == T_LPAREN;
}

static bool after_fails(const int i)
{
    for (int k = i - 1; k > 0; k--) {
        const token *t = &DOC->toks[k];
        if (t->kind == T_IDENT && str_eq_c(t->text, "fails")) return DOC->toks[k - 1].kind == T_RPAREN;
        if (t->kind != T_IDENT && t->kind != T_DOT && t->kind != T_LT && t->kind != T_GT) return false;
    }
    return false;
}

// `virtual` or `override` at column 1, before a declaration's word or a
// function's type: `virtual system`, `override float Combat.Damage(`.
static bool starts_replace_word(const int i)
{
    const token *t = &DOC->toks[i];
    if (t->kind != T_IDENT || t->at.col != decl_col_at(t->at) || (!str_eq_c(t->text, "virtual") && !str_eq_c(t->text, "override"))) return false;
    const tok_kind next = DOC->toks[i + 1].kind;
    return next == T_IDENT || next == T_SYSTEM || next == T_MUT;
}

static bool starts_declaration(const int i)
{
    const token *t = &DOC->toks[i];
    if (t->kind == T_COMPONENT || t->kind == T_SINGLETON || t->kind == T_SYSTEM) return true;
    if (starts_replace_word(i)) return true;
    if (t->kind == T_LBRACKET && t->at.col == decl_col_at(t->at)) return !attributes_before_field(DOC->toks, i); // Attributes
    if (t->kind == T_IDENT && t->at.col == decl_col_at(t->at) && DOC->toks[i + 1].kind == T_IDENT
        && (str_eq_c(t->text, "input") || str_eq_c(t->text, "view") || str_eq_c(t->text, "struct")
            || str_eq_c(t->text, "event") || str_eq_c(t->text, "command") || str_eq_c(t->text, "enum") || str_eq_c(t->text, "scene")
            || str_eq_c(t->text, "local") || str_eq_c(t->text, "namespace")
            || str_eq_c(t->text, "using") || str_eq_c(t->text, "extern") || str_eq_c(t->text, "frag")
            || str_eq_c(t->text, "vert") || str_eq_c(t->text, "compute"))) {
        return true;
    }
    if (t->kind == T_IDENT && t->at.col == decl_col_at(t->at) && str_eq_c(t->text, "local")
        && (DOC->toks[i + 1].kind == T_COMPONENT || DOC->toks[i + 1].kind == T_SINGLETON)) {
        return true;
    }
    if (t->kind == T_IDENT && t->at.col == decl_col_at(t->at) && DOC->toks[i + 1].kind == T_LPAREN
        && (str_eq_c(t->text, "event") || str_eq_c(t->text, "command"))) {
        return true; // event(Hit hit) TakeHit(...)
    }
    if (t->kind == T_IDENT && t->at.col == decl_col_at(t->at) && DOC->toks[i + 1].kind == T_IDENT
        && (str_eq_c(t->text, "async") || str_eq_c(t->text, "cached") || str_eq_c(t->text, "dev") || str_eq_c(t->text, "tweak"))) {
        return true; // async void Countdown(), async event(...), cached float Width(...), dev view Tools(...)
    }
    if (t->kind == T_IDENT && t->at.col == decl_col_at(t->at) && DOC->toks[i + 1].kind == T_LBRACE && str_eq_c(t->text, "settings")) {
        return true;
    }
    return starts_function(i);
}

static bool is_word(const token *t)
{
    return t->text.len > 0 && (isalpha((unsigned char)t->text.ptr[0]) || t->text.ptr[0] == '_') && t->kind != T_STRING;
}

static bool ends_operand(tok_kind k);

// Whether the name at token `i` is the variable a loop declares, before its
// `in`: foreach (var item, foreach (Stats s, parallel (var at.
static bool loop_variable_named(const int i)
{
    int k = i - 1;
    while (k > 0 && (DOC->toks[k].kind == T_VAR || DOC->toks[k].kind == T_IDENT || DOC->toks[k].kind == T_DOT
                     || DOC->toks[k].kind == T_LT || DOC->toks[k].kind == T_GT || DOC->toks[k].kind == T_QUESTION)) {
        if (DOC->toks[k].kind == T_IDENT && str_eq_c(DOC->toks[k].text, "in")) return false; // Past the name already
        k--;
    }
    return k < i - 1 && k >= 1 && DOC->toks[k].kind == T_LPAREN
        && (DOC->toks[k - 1].kind == T_FOREACH || DOC->toks[k - 1].kind == T_PARALLEL);
}

static int parallel_header(const int last)
{
    int parens = 0;
    for (int k = last; k > 0; k--) {
        const tok_kind kind = DOC->toks[k].kind;
        if (kind == T_RPAREN) parens++;
        else if (kind == T_LPAREN && parens-- == 0) return DOC->toks[k - 1].kind == T_PARALLEL ? k : -1;
        else if (kind == T_SEMI || kind == T_LBRACE || kind == T_RBRACE) return -1;
    }
    return -1;
}

// The innermost call still open after token `last`: the token of its '(', or
// -1 where there's none, and how many of its commas come before.
static int open_call(const int last, int *commas)
{
    int parens = 0;
    int braces = 0;
    int brackets = 0;
    *commas = 0;
    for (int i = last; i >= 0; i--) {
        switch (DOC->toks[i].kind) {
        case T_RPAREN: parens++; break;
        case T_RBRACE: braces++; break;
        case T_RBRACKET: brackets++; break;
        case T_LPAREN:
            if (parens == 0) return i;
            parens--;
            break;
        case T_LBRACE:
            if (braces == 0) return -1; // A block: not inside a call
            braces--;
            break;
        case T_LBRACKET: // A list still open, [0, 1: its commas weren't the call's
            if (brackets == 0) *commas = 0;
            else brackets--;
            break;
        case T_SEMI:
            if (parens == 0 && braces == 0) return -1;
            break;
        case T_COMMA:
            if (parens == 0 && braces == 0 && brackets == 0) (*commas)++;
            break;
        default:
            break;
        }
    }
    return -1;
}

// Whether the '(' at token `open` is Draw.Mesh's.
static type receiver_type(int dot, loc at);
static int opens_primitive_draw(const int open)
{
    const token *toks = DOC->toks;
    if (open < 3 || toks[open - 1].kind != T_IDENT || toks[open - 2].kind != T_DOT) return 0;
    const int min = builtin_primitive_min_args(toks[open - 1].text);
    if (min && (str_eq_c(toks[open - 3].text, "Draw")
                || receiver_type(open - 2, toks[open].at).kind == TY_RENDER_TARGET)) return min;
    return 0;
}

static bool opens_mesh_draw(const int open)
{
    const token *toks = DOC->toks;
    if (open >= 2 && toks[open - 1].kind == T_IDENT && (str_eq_c(toks[open - 1].text, "Mesh") || str_eq_c(toks[open - 1].text, "SkinnedMesh"))
        && toks[open - 2].kind == T_DOT
        && receiver_type(open - 2, toks[open].at).kind == TY_RENDER_TARGET) return true;
    return open >= 3 && toks[open - 1].kind == T_IDENT && toks[open - 2].kind == T_DOT && toks[open - 3].kind == T_IDENT
        && is_mesh_draw(toks[open - 3].text, toks[open - 1].text);
}

// The arguments written in the parentheses opened at token `open`: tokens
// `first[i]` to `last[i]` each, an empty one's last before its first. A call
// cut short has those written so far.
typedef struct call_args {
    int first[8];
    int last[8];
    int count;
} call_args;

static void call_arguments(const int open, call_args *args)
{
    args->count = 0;
    int depth = 0;
    int start = open + 1;
    for (int i = open + 1; i <= DOC->tok_count; i++) {
        const tok_kind k = i < DOC->tok_count ? DOC->toks[i].kind : T_EOF;
        const bool closes = k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE;
        const bool ends = k == T_EOF || k == T_SEMI || (closes && depth == 0);
        if (ends || (k == T_COMMA && depth == 0)) {
            if (args->count < 8) {
                args->first[args->count] = start;
                args->last[args->count] = i - 1;
                args->count++;
            }
            if (ends) return;
            start = i + 1;
        } else if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) {
            depth++;
        } else if (closes) {
            depth--;
        }
    }
}

// The type of the names with dots between them at tokens `first` to `last`,
// like models.crate: what the checker found there, or where the code around
// them doesn't parse yet, what the names say. TY_ERROR for anything else.
static type names_type(const scope *sc, const int first, const int last)
{
    const token *toks = DOC->toks;
    if (first > last || (last - first) % 2 != 0) return (type){TY_ERROR, NULL};
    for (int i = first; i <= last; i++) {
        if (toks[i].kind != ((i - first) % 2 ? T_DOT : T_IDENT)) return (type){TY_ERROR, NULL};
    }
    const occurrence *o = occurrence_at(toks[last].at);
    if (o && loc_cmp(o->at, toks[last].at) == 0 && o->type.kind != TY_ERROR && o->type.kind != TY_VOID) return o->type;
    const param *ignored;
    type t = name_type(sc, toks[first].text, &ignored);
    for (int k = first + 2; k <= last && t.kind != TY_ERROR; k += 2) t = member_type(t, toks[k].text);
    return t;
}

// Draw.Mesh's parameters, in the order they're written:
// Draw.Mesh(vertices, indices[, transform][, texture[, filter[, wrap]]...][, vert][, frag]).
// A 3D mesh has its transform, and a 2D one none.
enum { MESH_VERTICES, MESH_INDICES, MESH_TRANSFORM, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_INSTANCES,
       MESH_VALUES, MESH_WHOLE, MESH_SKINNED, MESH_POSE, MESH_LOD, MESH_PARAMS };

// What an argument of Draw.Mesh after its indices is, from what's written at
// tokens `first` to `last`: which of those parameters, or MESH_PARAMS where
// that doesn't say.
// The vert or frag the tokens `first` to `last` name: what the checker bound
// them to, or the game's one of that name. NULL for anything else.
static const decl *shader_written(const int first, const int last)
{
    const token *toks = DOC->toks;
    if (first > last || toks[first].kind != T_IDENT) return NULL;
    const occurrence *o = occurrence_at(toks[last].at);
    if (o && loc_cmp(o->at, toks[last].at) == 0 && o->kind == OCC_SYSTEM && is_shader(o->decl)) return o->decl;
    const str written = {toks[first].text.ptr, (int)(toks[last].text.ptr + toks[last].text.len - toks[first].text.ptr)};
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (is_shader(d) && (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified))) return d;
    }
    return NULL;
}

static int mesh_argument(const scope *sc, const int first, const int last)
{
    const token *toks = DOC->toks;
    if (first > last || toks[first].kind != T_IDENT) return MESH_PARAMS;
    if (first < last && toks[first + 1].kind == T_COLON && str_eq_c(toks[first].text, "lod")) return MESH_LOD; // lod: 2
    // A vert or a frag, by name: what the checker bound it to, or the game's one of that name
    const decl *shader = shader_written(first, last);
    if (shader) return shader->is_frag ? MESH_FRAG : MESH_VERT;
    // Swell { height = 2 }: the draw's values, a struct's
    for (int brace = first + 1; brace <= last; brace++) {
        if (toks[brace].kind != T_LBRACE) continue;
        const str written = {toks[first].text.ptr, (int)(toks[brace - 1].text.ptr + toks[brace - 1].text.len - toks[first].text.ptr)};
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_STRUCT && (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified))) return MESH_VALUES;
        }
        break;
    }
    // float4x4.Translate(...), Filter.Point, Wrap.Repeat
    if (str_eq_c(toks[first].text, "float4x4")) return MESH_TRANSFORM;
    if (str_eq_c(toks[first].text, "Filter") && last == first + 2) return MESH_FILTER;
    if (str_eq_c(toks[first].text, "Wrap") && last == first + 2) return MESH_WRAP;
    const type t = names_type(sc, first, last);
    if (t.kind == TY_ENUM) return t.decl == A.prog->wrap ? MESH_WRAP : t.decl == A.prog->filter ? MESH_FILTER : MESH_PARAMS;
    return t.kind == TY_FLOAT4X4 ? MESH_TRANSFORM : t.kind == TY_GRID || t.kind == TY_TEXTURE ? MESH_TEXTURE
         : t.kind == TY_STRUCT && t.decl && t.decl->skin_kind == SKIN_POSE ? MESH_POSE
         : t.kind == TY_STRUCT ? MESH_VALUES : MESH_PARAMS;
}

// The vertex struct of the mesh a Draw.Mesh draws, from its first argument,
// at tokens `first` to `last`: the element of the list that names say, like
// models.crate, or the struct a list written there starts with, like
// [Vertex3 { ... }]. NULL where that doesn't say.
static const decl *mesh_vertex(const scope *sc, const int first, const int last)
{
    const token *toks = DOC->toks;
    if (first > last) return NULL;
    if (toks[first].kind == T_LBRACKET && first + 1 <= last && toks[first + 1].kind == T_IDENT) {
        int name = first + 1; // Its last part, if it's qualified
        while (name + 2 <= last && toks[name + 1].kind == T_DOT && toks[name + 2].kind == T_IDENT) name += 2;
        const str written = {toks[first + 1].text.ptr, (int)(toks[name].text.ptr + toks[name].text.len - toks[first + 1].text.ptr)};
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_STRUCT && (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified))) return d;
        }
        return NULL;
    }
    const type t = names_type(sc, first, last);
    if (t.kind == TY_MESH && t.decl) return t.decl->fields.items[0].type.decl; // A Mesh asset's
    if (t.kind == TY_STRUCT && t.decl && t.decl->asset_ref_of && t.decl->asset_ref_of->kind == DECL_MESH)
        return t.decl->asset_ref_of->fields.items[0].type.decl;
    if (t.kind == TY_STRUCT && t.decl && t.decl->skin_kind == SKIN_MESH) return t.decl->skin_vertex.decl;
    if (t.kind != TY_LIST || !t.decl || t.decl->fields.items[0].type.kind != TY_STRUCT) return NULL;
    return t.decl->fields.items[0].type.decl;
}

// An argument being typed for an `out` parameter: `TryHalf(8, `, `TryHalf(8, out `.
typedef struct out_argument {
    int stage;             // What's written of it before the cursor: OUT_START and the rest, or OUT_NONE when it's no `out` parameter's
    bool only;             // Every function the call can mean makes its variable there: nothing but an `out` argument fits
    str name;              // The parameter's name: half
    const char *type_text; // ...and its type, as code writes it: "int"
    type type;             // ...as a type, or TY_ERROR where that isn't known
} out_argument;

enum { OUT_NONE = -1, OUT_START, OUT_WORD, OUT_MUT }; // Nothing yet, or its name and ':'; `out`; `out mut`

// One of the engine's own functions, like GUILayout.TextField(label, value,
// out entered): what each of its versions has where an argument is, read from
// its signature as editors show it.
typedef struct builtin_out {
    int place;           // The argument's place among those written
    str named;           // ...or the name it's passed by
    int candidates;      // The versions with a parameter there
    int makes;           // ...and those whose parameter there is `out`
    out_argument *found; // The first of those: its name and type
} builtin_out;

static void visit_builtin_out(void *user, const char *label, const char *doc)
{
    (void)doc;
    builtin_out *v = user;
    const label_spans spans = label_split(label);
    const int params = spans.count;
    for (int p = 0; p < params; p++) {
        const char *text = label + spans.items[p].start;
        const char *end = label + spans.items[p].end;
        const char *word = end; // Its name: the last word
        while (word > text && word[-1] != ' ') word--;
        const str param_name = {word, (int)(end - word)};
        if (v->named.len > 0 ? !str_eq(param_name, v->named) : p != v->place) continue;
        v->candidates++;
        if (end - text < 4 || strncmp(text, "out ", 4) != 0 || word < text + 5) continue;
        if (v->makes++ > 0) continue;
        char *type_text = arena_alloc((size_t)(word - text) - 4);
        memcpy(type_text, text + 4, (size_t)(word - text) - 5);
        type_text[word - text - 5] = '\0';
        v->found->name = param_name;
        v->found->type_text = type_text;
        if (!builtin_type_named(str_from(type_text), &v->found->type)) v->found->type = (type){TY_ERROR, NULL};
    }
}

// What the argument the cursor is in is for, when that's an `out` parameter,
// in the call whose '(' is token `open`: `last` is the token before the cursor.
// The parameter is the one in the argument's place, or the one it's named for
// (`half: `), of the game's functions and methods of the call's name (the one
// it means, once it resolved) or of a built-in method, a map's TryGet.
static out_argument out_argument_at(const int open, const int last, const loc at)
{
    const out_argument none = {OUT_NONE, false, {"", 0}, NULL, {TY_ERROR, NULL}};
    const token *toks = DOC->toks;
    int callee = open - 1;
    str in_brackets = {"", 0}; // world.TryGet<Health>(: the component, which comes between the name and the '('
    if (callee >= 3 && toks[callee].kind == T_GT && toks[callee - 1].kind == T_IDENT) {
        int k = callee - 1;
        while (k >= 2 && toks[k - 1].kind == T_DOT && toks[k - 2].kind == T_IDENT) k -= 2;
        if (k >= 2 && toks[k - 1].kind == T_LT && toks[k - 2].kind == T_IDENT) {
            in_brackets = toks[callee - 1].text;
            callee = k - 2;
        }
    }
    if (callee < 0 || toks[callee].kind != T_IDENT) return none;
    // The argument's place among those written, and where it starts
    int place = 0;
    int first = open + 1;
    bool names = false; // An argument before it has a name: it needs one too
    for (int i = open + 1, depth = 0; i <= last; i++) {
        const tok_kind k = toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if (k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) depth--;
        if (k != T_COMMA || depth != 0) continue;
        names |= toks[first].kind == T_IDENT && toks[first + 1].kind == T_COLON;
        place++;
        first = i + 1;
    }
    str named = {"", 0};
    if (first + 1 <= last && toks[first].kind == T_IDENT && toks[first + 1].kind == T_COLON) {
        named = toks[first].text;
        first += 2;
    }
    if (names && named.len == 0) return none;
    out_argument found = none;
    if (first > last) found.stage = OUT_START;
    else if (toks[first].kind != T_IDENT || !str_eq_c(toks[first].text, "out")) return none;
    else if (first == last) found.stage = OUT_WORD;
    else if (first + 1 == last && toks[last].kind == T_MUT) found.stage = OUT_MUT;
    else return none;

    const str name = toks[callee].text;
    const bool method = callee >= 1 && toks[callee - 1].kind == T_DOT;
    const occurrence *o = occurrence_at(toks[callee].at);
    if (o && loc_cmp(o->at, toks[callee].at) != 0) o = NULL;
    const decl *meant = o && is_routine(o->decl) ? o->decl : NULL;
    int candidates = 0;
    int makes = 0;
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        for (int k = -1; k < d->methods.count; k++) {
            const decl *m = k < 0 ? d : d->methods.items[k];
            if (!is_routine(m) || m->is_operator) continue;
            if (meant ? m != meant : !str_eq(m->name, name) || (method && !m->owner)) continue;
            const int count = m->params.count - (m->takes_action ? 1 : 0); // An Action is the block after the call
            int at_param = named.len > 0 ? -1 : place;
            for (int p = 0; named.len > 0 && p < count; p++) {
                if (str_eq(m->params.items[p].name, named)) at_param = p;
            }
            if (at_param < 0 || at_param >= count) continue;
            candidates++;
            const param *prm = &m->params.items[at_param];
            if (!prm->is_out) continue;
            if (makes++ > 0) continue; // The first one's name and type
            found.name = prm->name;
            found.type_text = str_to_cstr(prm->type_name);
            found.type = prm->type;
        }
    }
    // scores.TryGet(key, out value): what it's called on says whose method it is
    if (candidates == 0 && method) {
        const type t = o && o->call != CALL_NONE && o->object_type.kind != TY_ERROR ? o->object_type : receiver_type(callee - 1, at);
        size_t count;
        const method_form *forms = methods_of(t, &count);
        const method_form *form = find_form(forms, count, name);
        const decl *component = NULL; // The World's: the component its type names
        for (int i = 0; t.kind == TY_WORLD && !component && i < A.prog->components.count; i++) {
            if (str_eq(A.prog->components.items[i]->name, in_brackets)) component = A.prog->components.items[i];
        }
        sb label = {0};
        if (form && t.kind == TY_WORLD) format_world_method(form, component, &label);
        else if (form) format_method(form, t, &label);
        const label_spans spans = form ? label_split(label.data) : (label_spans){0};
        const int params = spans.count;
        for (int p = 0; p < params; p++) {
            const char *text = label.data + spans.items[p].start;
            const char *end = label.data + spans.items[p].end;
            const char *word = end; // Its name: the last word
            while (word > text && word[-1] != ' ') word--;
            const str param_name = {word, (int)(end - word)};
            if (named.len > 0 ? !str_eq(param_name, named) : p != place) continue;
            candidates++;
            if (end - text < 4 || strncmp(text, "out ", 4) != 0 || word < text + 5) continue;
            makes++;
            found.name = param_name;
            char *type_text = arena_alloc((size_t)(word - text) - 4);
            memcpy(type_text, text + 4, (size_t)(word - text) - 5);
            type_text[word - text - 5] = '\0';
            found.type_text = type_text;
            if (t.kind == TY_MAP && t.decl) found.type = t.decl->fields.items[1].type; // TryGet's: the map's value
            if (t.kind == TY_STRUCT && t.decl) {
                if (t.decl->skin_kind == SKIN_ANIMATIONS && A.prog->animation) found.type = type_of_decl(A.prog->animation);
                else if (t.decl->skin_kind == SKIN_BLEND_SHAPES && A.prog->blend_shape) found.type = type_of_decl(A.prog->blend_shape);
                else if ((t.decl->skin_kind == SKIN_BONES || t.decl->skin_kind == SKIN_SKELETON) && A.prog->bone)
                    found.type = type_of_decl(A.prog->bone);
            }
            if (t.kind == TY_WORLD && component) found.type = type_of_decl(component); // ...or the World's: the component
        }
    }
    // GUILayout.TextField("Code", lobby.code, out entered): the versions of one of the engine's own functions
    if (candidates == 0 && method && callee >= 2 && toks[callee - 2].kind == T_IDENT && builtin_owner(toks[callee - 2].text)
        && (callee < 3 || toks[callee - 3].kind != T_DOT)) {
        builtin_out v = {place, named, 0, 0, &found};
        builtin_signatures(toks[callee - 2].text, name, visit_builtin_out, &v);
        candidates = v.candidates;
        makes = v.makes;
    }
    if (makes == 0) return none;
    found.only = makes == candidates;
    return found;
}

// The type of the local an `out` argument declares earlier in the statement
// the cursor is in, named at token `use`, read from the tokens: for a
// statement that doesn't parse yet, like `if (scores.TryGet(key, out var
// stats)) total += stats.`, which has no call to look at. `out var` takes its
// parameter's type, and a type written there is the local's own.
static type out_variable_type(const int use, const loc at)
{
    const token *toks = DOC->toks;
    const str name = toks[use].text;
    for (int k = use - 1; k >= 3; k--) {
        if (toks[k].kind == T_LBRACE || toks[k].kind == T_RBRACE || toks[k].kind == T_SEMI) break; // Out of the statement
        if (toks[k].kind != T_IDENT || !str_eq(toks[k].text, name)) continue;
        int word = k - 2; // `out` before `var stats` or `Stats stats`, maybe with `mut` between
        if (toks[word].kind == T_MUT) word--;
        if (word < 1 || toks[word].kind != T_IDENT || !str_eq_c(toks[word].text, "out")) continue;
        const tok_kind before = toks[word - 1].kind;
        if (before != T_LPAREN && before != T_COMMA && before != T_COLON) continue; // Where an argument starts
        const token *written = &toks[k - 1];
        if (written->kind == T_IDENT) {
            type t;
            if (builtin_type_named(written->text, &t)) return t;
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if (str_eq(d->name, written->text) && type_of_decl(d).kind != TY_ERROR) return type_of_decl(d);
            }
            return (type){TY_ERROR, NULL};
        }
        if (written->kind != T_VAR) continue;
        int commas;
        const int open = open_call(word - 1, &commas);
        return open >= 1 ? out_argument_at(open, word, at).type : (type){TY_ERROR, NULL};
    }
    return (type){TY_ERROR, NULL};
}

// What can follow in an argument for an `out` parameter, as far as it's
// written: `out var half`, which declares the variable there, `out` before one
// the code has, and `out _`; after the word, `var`, `mut`, `_`, the
// parameter's type, and the variables in scope the code can change.
// The `switch` whose cases the '{' at token `open` holds, or -1: `switch (value) {`.
static int switch_of_brace(const int open)
{
    if (open < 3 || DOC->toks[open].kind != T_LBRACE || DOC->toks[open - 1].kind != T_RPAREN) return -1;
    int depth = 0;
    for (int k = open - 1; k >= 1; k--) {
        if (DOC->toks[k].kind == T_RPAREN) depth++;
        else if (DOC->toks[k].kind == T_LPAREN && --depth == 0) return DOC->toks[k - 1].kind == T_SWITCH ? k - 1 : -1;
    }
    return -1;
}

static const stmt *switch_in(const stmt *s, const loc at)
{
    if (!s) return NULL;
    if (s->kind == S_SWITCH && loc_cmp(s->at, at) == 0) return s;
    const stmt *found = NULL;
    for (int i = 0; s->kind == S_BLOCK && !found && i < s->stmts.count; i++) found = switch_in(s->stmts.items[i], at);
    for (int i = 0; s->kind == S_SWITCH && !found && i < s->cases.count; i++) {
        const switch_case *section = &s->cases.items[i];
        for (int k = 0; !found && k < section->body.count; k++) found = switch_in(section->body.items[k], at);
    }
    if (!found && s->kind == S_EXPR && s->value) found = switch_in(s->value->block, at);
    if (!found) found = switch_in(s->then_stmt, at);
    if (!found) found = switch_in(s->else_stmt, at);
    return found;
}

// The enum a switch goes by, where its value is one: `keyword` is its `switch`
// and `open` its '{'. From the names of its value, as a half-written case
// leaves no switch for the checker to look at; from the checker for a value
// that's more than names, where the switch parses; and for a call of one of
// the game's functions, `switch (Next(state))`, from what those return.
static const decl *switch_enum(const scope *sc, const int keyword, const int open)
{
    const token *toks = DOC->toks;
    type t = names_type(sc, keyword + 2, open - 2);
    if (t.kind == TY_ERROR && sc->decl) {
        const stmt *s = switch_in(sc->in_predict ? sc->decl->predict : sc->in_sanitize ? sc->decl->sanitize : sc->decl->body, toks[keyword].at);
        if (s && s->cond) t = s->cond->type;
    }
    int called = keyword + 2;
    while (called + 2 < open && toks[called].kind == T_IDENT && toks[called + 1].kind == T_DOT) called += 2;
    if (t.kind == TY_ERROR && called + 1 < open && toks[called].kind == T_IDENT && toks[called + 1].kind == T_LPAREN) {
        const str written = {toks[keyword + 2].text.ptr, (int)(toks[called].text.ptr + toks[called].text.len - toks[keyword + 2].text.ptr)};
        int depth = 0;
        int close = called + 1;
        for (; close < open - 1; close++) { // The call is the whole value: its ')' is the last before the switch's own
            if (toks[close].kind == T_LPAREN) depth++;
            else if (toks[close].kind == T_RPAREN && --depth == 0) break;
        }
        for (int i = 0; close == open - 2 && t.kind == TY_ERROR && i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind != DECL_FUNCTION || !has_name(d) || d->return_type.kind != TY_ENUM) continue;
            if (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified)) t = d->return_type;
        }
    }
    return t.kind == TY_ENUM ? t.decl : NULL;
}

static bool is_label_colon(int i);

// Whether a case of the switch whose '{' is at token `open` names `member`
// already: `case Phase.Warmup:`, read from the labels as they're written.
static bool case_written(const int open, const str member)
{
    int depth = 0;
    for (int i = open + 1; i < DOC->tok_count; i++) {
        const tok_kind kind = DOC->toks[i].kind;
        if (kind == T_LBRACE) depth++;
        else if (kind == T_RBRACE && depth-- == 0) return false;
        else if (kind == T_COLON && depth == 0 && DOC->toks[i - 1].kind == T_IDENT && str_eq(DOC->toks[i - 1].text, member)
                 && is_label_colon(i)) return true;
    }
    return false;
}

// An enum switch's cases, by its members: after `case`, `Phase.Warmup`, and
// where a case can start (`whole`), `case Phase.Warmup:`. In the enum's
// order, the members no case names yet before the others.
static void complete_cases(completion *c, const decl *of, const int open, const bool whole, const bool unqualified)
{
    bool first = true;
    for (int m = 0; m < of->members.count; m++) {
        const str member = of->members.items[m].name;
        const bool written = case_written(open, member);
        if (whole && written) continue;
        sb label = {0};
        if (unqualified) sb_printf(&label, STR_FMT, STR_ARG(member));
        else sb_printf(&label, whole ? "case %s." STR_FMT ":" : "%s." STR_FMT, name_for(of), STR_ARG(member));
        bool seen = false;
        for (int i = 0; i < c->seen.count && !seen; i++) seen = strcmp(c->seen.items[i], label.data) == 0;
        if (seen) continue;
        vec_push(c->seen, label.data);
        if (c->count++) jb_put(c->out, ",");
        jb_put(c->out, "{\"label\":");
        jb_string(c->out, label.data);
        // After the word `case` itself, where a case is offered whole
        jb_printf(c->out, ",\"kind\":%d,\"sortText\":\"%s%04d\"", CK_ENUM_MEMBER, whole ? "case " : written ? "1" : "0", m);
        if (!whole && !written && first) jb_put(c->out, ",\"preselect\":true");
        if (!written) first = false;
        jb_put(c->out, ",\"detail\":");
        char value[64];
        if (written) snprintf(value, sizeof value, "%lld, which a case has", (long long)of->members.items[m].number);
        else snprintf(value, sizeof value, "%lld", (long long)of->members.items[m].number);
        jb_string(c->out, value);
        jb_put(c->out, "}");
    }
}

static void complete_out_argument(completion *c, const out_argument *arg, const loc at)
{
    sb declares = {0};
    sb declared = {0};
    sb_printf(&declares, "out var " STR_FMT, STR_ARG(arg->name));
    sb_printf(&declared, "A read-only local of the parameter's type, `%s`, which the call makes: in scope from here to the "
                         "end of the block its statement is in.", arg->type_text);
    if (arg->stage == OUT_START) {
        sb snippet = {0};
        sb_printf(&snippet, "out var ${1:" STR_FMT "}", STR_ARG(arg->name));
        item(c, declares.data, CK_SNIPPET, "Declares the variable the call makes", declared.data, snippet.data);
        item(c, "out", CK_KEYWORD, "Before a variable or field the code has: the call assigns it", NULL, NULL);
        item(c, "out _", CK_KEYWORD, "Leaves out what the call makes", NULL, NULL);
        return;
    }
    sb name_snippet = {0};
    sb type_snippet = {0};
    sb_printf(&name_snippet, "var ${1:" STR_FMT "}", STR_ARG(arg->name));
    sb_printf(&type_snippet, "%s ${1:" STR_FMT "}", arg->type_text, STR_ARG(arg->name));
    item(c, "var", CK_KEYWORD, "Declares the variable here, of the parameter's type", declared.data, name_snippet.data);
    item(c, arg->type_text, CK_STRUCT, "The parameter's type: declares the variable here", NULL, type_snippet.data);
    if (arg->stage == OUT_MUT) return;
    item(c, "mut", CK_KEYWORD, "Declares a variable the code can change afterwards: 'out mut var'", NULL, NULL);
    item(c, "_", CK_KEYWORD, "Leaves out what the call makes", NULL, NULL);
    // What the call can assign: the code's `mut` locals of the parameter's type, and what it takes to change, whose
    // fields the call can make too
    const scope sc = scope_at(at);
    for (int i = sc.locals.count - 1; i >= 0; i--) {
        const stmt *s = sc.locals.items[i];
        if (!s->is_mut || s->kind != S_VAR) continue;
        const bool fits = arg->type.kind == TY_ERROR || s->type.kind == TY_STRUCT
                       || (s->type.kind == arg->type.kind && s->type.decl == arg->type.decl);
        if (fits) item(c, str_to_cstr(s->name), CK_VARIABLE, type_name(s->type), NULL, NULL);
    }
    for (int i = 0; sc.decl && !sc.in_input && i < sc.decl->params.count; i++) {
        const param *p = &sc.decl->params.items[i];
        if (sc.decl->preparation_owner && i < 2) continue;
        if (p->name.len == 0 || p->mode != PARAM_MUT || p->type.kind == TY_WORLD) continue;
        sb detail = {0};
        format_param(p, &detail);
        item(c, str_to_cstr(p->name), CK_VARIABLE, detail.data, NULL, NULL);
    }
    for (int i = 0; sc.fields_of && sc.decl && sc.decl->is_mut_method && i < sc.fields_of->fields.count; i++) {
        const field *f = &sc.fields_of->fields.items[i];
        if (!f->hidden) item(c, str_to_cstr(f->name), CK_FIELD, type_name(f->type), NULL, NULL);
    }
}


// Font's two members, as an enum's, for completing `.Bold` where a Font goes.
static const decl *font_choices(void)
{
    static decl font;
    if (!font.members.count) {
        font.kind = DECL_ENUM;
        font.name = str_from("Font");
        font.builtin = true;
        const enum_member regular = {str_from("Regular"), {0, 0, 0}, NULL, 0}, bold = {str_from("Bold"), {0, 0, 0}, NULL, 1};
        vec_push(font.members, regular);
        vec_push(font.members, bold);
    }
    return &font;
}

// The enum whose members `.` completes where a value of `t` goes: its own, or Font's two.
static const decl *choices_of(const type t)
{
    return t.kind == TY_ENUM ? t.decl : t.kind == TY_FONT ? font_choices() : NULL;
}

// Expected enum at an incomplete expression: the recovering parser may have
// discarded its statement, so use the preceding tokens and the surviving scope.
typedef struct enum_argument_completion {
    int place;
    str named;
    const decl *of;
    bool found;
    bool ambiguous;
} enum_argument_completion;

static void enum_argument_type(enum_argument_completion *v, const type t)
{
    const decl *of = choices_of(t);
    if (!of || (v->found && v->of != of)) v->ambiguous = true;
    v->found = true;
    v->of = of;
}

static void visit_enum_argument(void *user, const char *label, const char *doc)
{
    (void)doc;
    enum_argument_completion *v = user;
    const label_spans spans = label_split(label);
    for (int p = 0; p < spans.count; p++) {
        const char *text = label + spans.items[p].start;
        const char *end = label + spans.items[p].end;
        const char *equals = memchr(text, '=', (size_t)(end - text));
        if (equals) { end = equals; while (end > text && end[-1] == ' ') end--; }
        const char *word = end;
        while (word > text && word[-1] != ' ') word--;
        if (v->named.len ? !str_eq(v->named, ((str){word, (int)(end - word)})) : p != v->place) continue;
        type t = {TY_ERROR, NULL};
        const str written = {text, word > text ? (int)(word - text - 1) : 0};
        for (int i = 0; i < A.prog->decls.count; i++) {
            decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_ENUM && str_eq(written, d->name)) { t = (type){TY_ENUM, d}; break; }
        }
        if (str_eq_c(written, "Font")) t = (type){TY_FONT, NULL};
        enum_argument_type(v, t);
    }
}

static const decl *completion_call_enum(const int last, const loc at)
{
    const token *toks = DOC->toks;
    enum_argument_completion v = {0};
    const int open = open_call(last, &v.place);
    if (open < 1 || toks[open - 1].kind != T_IDENT) return NULL;
    if (toks[last].kind == T_COLON && last >= 1 && toks[last - 1].kind == T_IDENT) v.named = toks[last - 1].text;
    else if (toks[last].kind != T_LPAREN && toks[last].kind != T_COMMA) return NULL;
    const int callee = open - 1;
    const bool method = callee >= 1 && toks[callee - 1].kind == T_DOT;
    const type receiver = method ? receiver_type(callee - 1, at) : (type){TY_ERROR, NULL};
    int first = callee;
    while (first >= 2 && toks[first - 1].kind == T_DOT && toks[first - 2].kind == T_IDENT) first -= 2;
    const str written = {toks[first].text.ptr, (int)(toks[callee].text.ptr + toks[callee].text.len - toks[first].text.ptr)};
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        for (int k = -1; k < d->methods.count; k++) {
            const decl *m = k < 0 ? d : d->methods.items[k];
            if (!is_routine(m) || m->is_operator || !str_eq(m->name, toks[callee].text)) continue;
            if (m->owner) {
                if (!method || m->owner != receiver.decl) continue;
            } else if (m->kind != DECL_FUNCTION || (!str_eq_c(written, name_for(m)) && !str_eq(written, m->qualified))) continue;
            int p = v.named.len ? -1 : v.place;
            for (int a = 0; v.named.len && a < m->params.count; a++) if (str_eq(m->params.items[a].name, v.named)) p = a;
            if (p >= 0 && p < m->params.count) enum_argument_type(&v, m->params.items[p].type);
        }
    }
    if (!v.found && method && callee >= 2 && toks[callee - 2].kind == T_IDENT && builtin_owner(toks[callee - 2].text))
        builtin_signatures(toks[callee - 2].text, toks[callee].text, visit_enum_argument, &v);
    if (!v.found && method) {
        size_t count;
        const method_form *forms = methods_of(receiver, &count);
        const method_form *form = find_form(forms, count, toks[callee].text);
        if (form) {
            sb label = {0};
            format_method(form, receiver, &label);
            visit_enum_argument(&v, label.data, form->doc);
        }
        if (!v.found && receiver.kind == TY_RENDER_TARGET)
            builtin_signatures(str_from("Draw"), toks[callee].text, visit_enum_argument, &v);
    }
    return v.found && !v.ambiguous ? v.of : NULL;
}

static const decl *completion_enum(const scope *sc, const int last, const int brace, const loc at)
{
    if (last < 0) return NULL;
    const token *toks = DOC->toks;
    const tok_kind kind = toks[last].kind;
    if (kind == T_LBRACKET && last > 0) {
        int first = last - 1;
        while (first >= 2 && toks[first - 1].kind == T_DOT && toks[first - 2].kind == T_IDENT) first -= 2;
        const type indexed = names_type(sc, first, last - 1);
        if (indexed.decl && indexed.decl->skin_kind == SKIN_HUMANOID_RIG) return A.prog->humanoid_bone;
    }
    if (kind == T_RETURN && sc->decl && choices_of(sc->decl->return_type)) return choices_of(sc->decl->return_type);
    if (kind == T_CASE) {
        const int switched = switch_of_brace(brace);
        return switched >= 0 ? switch_enum(sc, switched, brace) : NULL;
    }
    if (kind != T_ASSIGN && kind != T_EQ && kind != T_NE) return completion_call_enum(last, at);
    if (last < 1) return NULL;
    int first = last - 1;
    while (first >= 2 && toks[first - 1].kind == T_DOT && toks[first - 2].kind == T_IDENT) first -= 2;
    type t = names_type(sc, first, last - 1);
    if (choices_of(t)) return choices_of(t);
    // A typed declaration, including a field default: ZombieState state =
    if (kind != T_ASSIGN || first < 1 || toks[first].kind != T_IDENT || toks[first - 1].kind != T_IDENT) return NULL;
    int type_first = first - 1;
    while (type_first >= 2 && toks[type_first - 1].kind == T_DOT && toks[type_first - 2].kind == T_IDENT) type_first -= 2;
    const str written = {toks[type_first].text.ptr,
                        (int)(toks[first - 1].text.ptr + toks[first - 1].text.len - toks[type_first].text.ptr)};
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind == DECL_ENUM && (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified))) return d;
    }
    return NULL;
}

static void complete_retarget_attribute(completion *c, const int open, const int last)
{
    int argument = 0, first = open + 1, depth = 0;
    for (int i = first; i <= last; i++) {
        const tok_kind kind = DOC->toks[i].kind;
        if (kind == T_LPAREN || kind == T_LBRACKET || kind == T_LBRACE) depth++;
        else if (kind == T_RPAREN || kind == T_RBRACKET || kind == T_RBRACE) depth--;
        else if (kind == T_COMMA && depth == 0) { argument++; first = i + 1; }
    }
    if (argument < 2) {
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_ASSET && d->asset_kind == ASSET_HUMANOID)
                item(c, name_for(d), CK_VARIABLE, "asset HumanoidRig", HUMANOID_ASSET_DOC, NULL);
        }
        complete_namespaces(c, false);
        return;
    }
    if (first + 1 <= last && DOC->toks[first].kind == T_IDENT && DOC->toks[first + 1].kind == T_COLON) {
        const bool offset = str_eq_c(DOC->toks[first].text, "rootOffset");
        complete_constants(c, offset && depth == 0 ? TY_FLOAT3 : TY_FLOAT);
        if (!offset || depth) complete_constants(c, TY_INT);
        if (offset) item(c, "float3", CK_STRUCT, "Constant model-space offset in metres", NULL, "float3($1, $2, $3)");
        item(c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
        complete_namespaces(c, false);
        return;
    }
    static const struct { const char *name, *value, *doc; } settings[] = {
        {"rootScale", "1", "Root travel scale. Omitted: target/source leg-length ratio; zero removes travel."},
        {"rootOffset", "float3(0, 0, 0)", "Target model-space root offset in metres. Omitted: zero."},
        {"headingDegrees", "0", "Turn about the target reference hips and up axis, in degrees. Omitted: zero."},
        {"spineDistribution", "1", "Extra spine and neck interpolation, from zero to one. Omitted: one."},
        {"twistDistribution", "1", "Longitudinal twist in helper bones, from zero to one. Omitted: one."},
        {"sampleRate", "60", "Bake samples per second. Omitted or zero: 60. Authored keys and endpoints are also included."},
    };
    call_args args;
    call_arguments(open, &args);
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; i++) {
        bool used = false;
        for (int a = 2; a < args.count; a++) {
            const int token = args.first[a];
            if (token + 1 <= args.last[a] && DOC->toks[token].kind == T_IDENT
                && DOC->toks[token + 1].kind == T_COLON && str_eq_c(DOC->toks[token].text, settings[i].name)) used = true;
        }
        if (used) continue;
        sb snippet = {0};
        sb_printf(&snippet, "%s: ${1:%s}", settings[i].name, settings[i].value);
        item(c, settings[i].name, CK_PROPERTY, i == 1 ? "float3 build-time option" : "float build-time option",
             settings[i].doc, snippet.data);
    }
}

static void expected_enum_item(completion *c, const char *label, const int kind, const char *detail,
                               const char *sort, const bool preselect)
{
    for (int i = 0; i < c->seen.count; i++) if (strcmp(c->seen.items[i], label) == 0) return;
    vec_push(c->seen, label);
    if (c->count++) jb_put(c->out, ",");
    jb_put(c->out, "{\"label\":");
    jb_string(c->out, label);
    jb_printf(c->out, ",\"kind\":%d,\"detail\":", kind);
    jb_string(c->out, detail);
    jb_put(c->out, ",\"sortText\":");
    jb_string(c->out, sort);
    if (preselect) jb_put(c->out, ",\"preselect\":true");
    jb_put(c->out, "}");
}

static void complete_expected_enum(completion *c, const decl *of, const bool dot)
{
    if (!dot) {
        const char *name = name_for(of);
        expected_enum_item(c, name, CK_ENUM, "enum (expected type)", "000", true);
    }
    for (int i = 0; i < of->members.count; i++) {
        const enum_member *m = &of->members.items[i];
        sb label = {0};
        if (!dot) sb_printf(&label, "%s.", name_for(of));
        sb_printf(&label, STR_FMT, STR_ARG(m->name));
        char sort[32];
        snprintf(sort, sizeof sort, "001%04d", i);
        expected_enum_item(c, label.data, CK_ENUM_MEMBER, name_for(of), sort, dot && i == 0);
    }
}

void analysis_completion(const int line, const int character, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    const loc at = from_lsp(line, character);
    A.from = at;
    completion c = {out, 0, {0}};
    frame *stack = NULL;
    jb_put(out, "{\"isIncomplete\":false,\"items\":[");
    if (at.line >= 1 && at.line <= DOC->lines.count && DOC->inactive[at.line]) goto done; // A directive, or no code

    // The last token before the cursor, skipping the word being typed.
    int last = -1;
    for (int i = 0; i < DOC->tok_count && loc_cmp(DOC->toks[i].at, at) < 0; i++) last = i;
    if (last >= 0) {
        const token *t = &DOC->toks[last];
        const bool inside = t->at.line == at.line && at.col <= t->at.col + token_len(t);
        if (inside && t->kind == T_STRING) { // No completion in text, but for an asset's path
            complete_asset_path(&c, last, at);
            goto done;
        }
        if (t->kind == T_CHAR && t->at.line == at.line && at.col < t->at.col + token_len(t)) goto done; // Nor in a character
        // In text with values: not in its text, but in its values.
        const bool text_end = at.col == t->at.col + token_len(t) && t->text.ptr[t->text.len - 1] == '"';
        if ((t->kind == T_INTERP || t->kind == T_INTERP_PART) && t->at.line == at.line
            && (at.col < t->at.col + token_len(t) || text_end)) {
            goto done;
        }
        if (inside && t->kind == T_INTERP_FORMAT) goto done;
        if (inside && is_word(t)) last--;
    }

    // A .tweaks file: a tweak's name where a line starts, and after its '=', a value as code's are
    const size_t path_len = strlen(DOC->src.path);
    if (path_len >= 7 && strcmp(DOC->src.path + path_len - 7, ".tweaks") == 0) {
        bool value = false;
        for (int i = last; i >= 0 && DOC->toks[i].at.line == at.line && !value; i--) value = DOC->toks[i].kind == T_ASSIGN;
        if (value) {
            complete_expression(&c, at, false);
            goto done;
        }
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (!d->is_tweak) continue;
            sb name = {0}, detail = {0}, snippet = {0};
            tweak_name_text(&name, d, '.');
            sb_printf(&detail, "tweak " STR_FMT, STR_ARG(d->return_type_name));
            sb_printf(&snippet, "%s = $0;", name.data);
            item(&c, name.data, 21, detail.data, d->tweaked_file ? "Set in a .tweaks file already" : NULL, snippet.data);
        }
        goto done;
    }

    // Every consumed token can open at most one frame, plus the top level.
    stack = malloc(((size_t)(last + 1) + 1) * sizeof *stack);
    if (!stack) abort();
    stack[0] = (frame){CTX_TOP, -1, HEADER_NONE};
    int depth = 0;
    for (int i = 0; i <= last; i++) {
        // A namespace block's braces hold declarations, as a file does: inside them is the top still
        if ((DOC->toks[i].kind == T_LBRACE || DOC->toks[i].kind == T_RBRACE) && namespace_brace(DOC->toks[i].at)) {
            depth = 0;
            continue;
        }
        // In a type's body a method starts no declaration, `virtual` before it or not
        if (starts_declaration(i) && !(stack[depth].kind == CTX_DATA && (starts_function(i) || starts_replace_word(i)))) {
            depth = 0;
            if (DOC->toks[i].kind != T_LBRACKET) continue;
        }
        const context_kind top = stack[depth].kind;
        const tok_kind kind = DOC->toks[i].kind;
        const tok_kind before = i > 0 ? DOC->toks[i - 1].kind : T_EOF;
        // In what a command is called with, a value's attributes and the parentheses of its default are a field's
        const bool called_with = top == CTX_HEADER && stack[depth].header == HEADER_COMMAND;
        if (kind == T_LBRACKET && top == CTX_TOP) {
            stack[++depth] = (frame){CTX_ATTRIBUTE, i, HEADER_NONE};
        } else if (kind == T_RBRACKET && top == CTX_ATTRIBUTE) {
            depth--;
        } else if (kind == T_LPAREN && (top == CTX_ATTRIBUTE || top == CTX_ATTRIBUTE_ARGS)) {
            const int open = top == CTX_ATTRIBUTE_ARGS ? stack[depth].open : i;
            stack[++depth] = (frame){CTX_ATTRIBUTE_ARGS, open, HEADER_NONE};
        } else if (kind == T_RPAREN && top == CTX_ATTRIBUTE_ARGS) {
            depth--;
        } else if (kind == T_LBRACKET && (top == CTX_DATA || called_with)) { // command([Clamp(0, 3)] int slot) too
            stack[++depth] = (frame){CTX_FIELD_ATTRIBUTE, i, HEADER_NONE};
        } else if (kind == T_RBRACKET && top == CTX_FIELD_ATTRIBUTE) {
            depth--;
        } else if (kind == T_LPAREN && (top == CTX_FIELD_ATTRIBUTE || top == CTX_FIELD_ATTRIBUTE_ARGS || called_with)) {
            stack[++depth] = (frame){CTX_FIELD_ATTRIBUTE_ARGS, i, HEADER_NONE}; // One frame per parenthesis: float2(0, 1)
        } else if (kind == T_RPAREN && top == CTX_FIELD_ATTRIBUTE_ARGS) {
            depth--;
        } else if (kind == T_LBRACE) {
            context_kind next = CTX_CODE;
            if (top == CTX_TOP && before == T_IDENT && !after_fails(i)) next = CTX_DATA;
            else if ((top == CTX_CODE || top == CTX_LITERAL) && before == T_IDENT) next = CTX_LITERAL;
            if (top == CTX_PREFAB) next = CTX_LITERAL;
            for (int j = i - 1; (top == CTX_TOP || top == CTX_PREFAB) && j >= 0 && DOC->toks[j].kind != T_LBRACE && DOC->toks[j].kind != T_RBRACE && DOC->toks[j].kind != T_SEMI; j--) {
                if (DOC->toks[j].kind == T_IDENT && (str_eq_c(DOC->toks[j].text, "prefab") || (top == CTX_PREFAB && str_eq_c(DOC->toks[j].text, "entity")))) {
                    next = CTX_PREFAB;
                    break;
                }
            }
            stack[++depth] = (frame){next, i, HEADER_NONE};
        } else if (kind == T_RBRACE && depth > 0) {
            depth--;
        } else if (kind == T_LPAREN) {
            const bool query = top == CTX_HEADER && (stack[depth].header == HEADER_SYSTEM || stack[depth].header == HEADER_ROUTINE)
                            && before == T_IDENT
                            && str_eq_c(DOC->toks[i - 1].text, "query");
            const header_kind header = query ? HEADER_QUERY
                : top == CTX_TOP ? top_header(i) : top == CTX_DATA ? member_header(i) : HEADER_NONE;
            if (header != HEADER_NONE) stack[++depth] = (frame){CTX_HEADER, i, header};
        } else if (kind == T_RPAREN && top == CTX_HEADER) {
            depth--;
        }
    }

    const token *prev = last >= 0 ? &DOC->toks[last] : NULL;
    const tok_kind pk = prev ? prev->kind : T_EOF;
    const frame f = stack[depth];
    order_completion order = ORDER_NONE;
    if (f.kind == CTX_ATTRIBUTE_ARGS && f.open >= 1) {
        const str attribute_name = DOC->toks[f.open - 1].text;
        if (str_eq_c(attribute_name, "Before") || str_eq_c(attribute_name, "After")) order = ORDER_REFS;
        if (str_eq_c(attribute_name, "Stage")) {
            order = ORDER_PHASE;
            for (int i = f.open + 1; i <= last; i++) {
                if (DOC->toks[i].kind == T_COMMA) order = ORDER_OFFSET;
            }
        }
    }

    if (pk == T_DOT) {
        const scope sc = scope_at(at);
        const decl *of = completion_enum(&sc, last - 1, f.open, at);
        if (of && last >= 1 && DOC->toks[last - 1].kind == T_CASE) complete_cases(&c, of, f.open, false, true);
        else if (of) complete_expected_enum(&c, of, true);
        else complete_members(&c, last, at, order);
        goto done;
    }
    // world.Get<: a component, of the worlds the code reads
    if (pk == T_LT && last >= 3 && DOC->toks[last - 1].kind == T_IDENT && DOC->toks[last - 2].kind == T_DOT
        && DOC->toks[last - 3].kind == T_IDENT) {
        const scope sc = scope_at(at);
        const param *world;
        if (name_type(&sc, DOC->toks[last - 3].text, &world).kind == TY_WORLD) {
            if (!sc.decl->is_local || sc.decl->is_view) complete_components_of(&c, false);
            if (sc.decl->is_local || sc.decl->is_view) complete_components_of(&c, true);
            complete_namespaces(&c, false);
            goto done;
        }
        const type receiver = name_type(&sc, DOC->toks[last - 3].text, &world);
        if (receiver.decl && receiver.decl == A.prog->visibility) {
            for (int i = 0; i < A.prog->components.count; i++) {
                const decl *component = A.prog->components.items[i];
                if (!component->is_local && !component->is_scene && component != A.prog->visibility)
                    item(&c, name_for(component), CK_STRUCT, "component visibility scope", NULL, NULL);
            }
            complete_namespaces(&c, false);
            goto done;
        }
    }
    // int Parse(string text) fails ParseError: the error's type, one a function can return
    if (pk == T_IDENT && str_eq_c(prev->text, "fails") && last >= 1 && DOC->toks[last - 1].kind == T_RPAREN
        && (f.kind == CTX_TOP || f.kind == CTX_DATA)) {
        complete_structs(&c);
        complete_value_types(&c, VT_LOCALS);
        complete_namespaces(&c, false);
        goto done;
    }

    switch (f.kind) {
    case CTX_TOP:
        if (complete_asset_type(&c, last)) break;
        // An unfinished alias has no declaration AST yet. Its right side is a type,
        // including the arguments of a closed built-in generic.
        for (int first = last; first >= 0; first--) {
            const tok_kind k = DOC->toks[first].kind;
            if (k == T_SEMI || k == T_LBRACE || k == T_RBRACE) break;
            if (first + 2 > last || k != T_IDENT || !str_eq_c(DOC->toks[first].text, "using")
                || DOC->toks[first + 1].kind != T_IDENT || DOC->toks[first + 2].kind != T_ASSIGN) continue;
            complete_value_types(&c, VT_LOCALS | VT_LOCAL_ENTITY | VT_GRID);
            complete_structs(&c);
            complete_types(&c, true, true, true);
            complete_namespaces(&c, false);
            goto done;
        }
        if (pk == T_EOF || pk == T_RBRACE || pk == T_SEMI || pk == T_RBRACKET || (pk == T_LBRACE && namespace_brace(prev->at))) {
            complete_declarations(&c);
        } else if (pk == T_IDENT && str_eq_c(prev->text, "override")) { // What there is to replace, each written out
            complete_overrides(&c);
        } else if (pk == T_IDENT && str_eq_c(prev->text, "virtual")) { // What can be replaced: code
            complete_code_declarations(&c);
        } else if (pk == T_IDENT && str_eq_c(prev->text, "using")) {
            complete_namespaces(&c, true);
        } else if (pk == T_IDENT && str_eq_c(prev->text, "const")) { // What a constant can be
            complete_value_types(&c, VT_VALUES | VT_BOOL | VT_TEXT);
            complete_structs(&c);
            complete_namespaces(&c, false);
        } else if (pk == T_COLON && last >= 2 && DOC->toks[last - 1].kind == T_IDENT && DOC->toks[last - 2].kind == T_IDENT
                   && str_eq_c(DOC->toks[last - 2].text, "enum")) { // What the enum is stored as
            item(&c, "byte", CK_KEYWORD, "One byte: members from 0 to 255", NULL, NULL);
            item(&c, "ushort", CK_KEYWORD, "Two bytes: members from 0 to 65535", NULL, NULL);
            item(&c, "int", CK_KEYWORD, "Four bytes, as an enum is without one", NULL, NULL);
        } else if (pk == T_IDENT && str_eq_c(prev->text, "extern")) { // Its return type, or a system written in C
            item(&c, "system", CK_SNIPPET, "extern system Name(mut Component value);",
                 "A system written in C: called once a tick for each run of rows of the entities that match, with their "
                 "components as arrays (tide/rows.h) and the singletons it takes.",
                 "system ${1:Name}(${2:mut Component value});");
            item(&c, "void", CK_KEYWORD, "Returns nothing", NULL, NULL);
            complete_value_types(&c, VT_LOCALS | VT_LOCAL_ENTITY);
            complete_structs(&c);
            complete_namespaces(&c, false);
        }
        break;

    case CTX_ATTRIBUTE:
        if (pk == T_LBRACKET || pk == T_COMMA) {
            item(&c, "Stage", CK_FUNCTION, "[Stage(Stages.Phase, offset = 0)]",
                 "Places work in an enum phase, with an optional signed integer offset within that phase.", "Stage($1)");
            item(&c, "Before", CK_FUNCTION, "[Before(DeclarationOrPhase)]",
                 "Runs before the named declarations or entire enum phases.", "Before($1)");
            item(&c, "After", CK_FUNCTION, "[After(DeclarationOrPhase)]",
                 "Runs after the named declarations or entire enum phases.", "After($1)");
            item(&c, "NativeName", CK_FUNCTION, "[NativeName(\"c_function\")]",
                 "The C function the extern function after it calls, or the extern system after it is, when its name isn't the declaration's own.",
                 "NativeName(\"$1\")");
            item(&c, "Name", CK_FUNCTION, "[Name(\"source name\")]",
                 "Selects a unique exact original clip from an Animation asset's file.", "Name(\"$1\")");
            item(&c, "Retarget", CK_FUNCTION, "[Retarget(sourceRig, targetRig)]", RETARGET_ATTRIBUTE_DOC,
                 "Retarget(${1:sourceRig}, ${2:targetRig})");
            item(&c, "Channel", CK_FUNCTION, "[Channel(Channels.Uploads)]",
                 "Puts the command in a channel of the game's: in order among that channel's commands, and in no order against the others.",
                 "Channel($1)");
            item(&c, "Unordered", CK_FUNCTION, "[Unordered]",
                 "The command has no order at all: handled in the tick it arrives, before or after commands sent earlier, once.",
                 "Unordered");
            item(&c, "Filter", CK_FUNCTION, "[Filter(Filter.Point)]",
                 "How an asset that's a Texture or a Grid2<Color> is read between its cells, where a draw doesn't say.",
                 "Filter(Filter.${1:Point})");
            item(&c, "Wrap", CK_FUNCTION, "[Wrap(Wrap.Repeat)]",
                 "What a uv past the edges of an asset that's a Texture or a Grid2<Color> reads, where a draw doesn't say.",
                 "Wrap(Wrap.${1:Repeat})");
            item(&c, "Linear", CK_FUNCTION, "[Linear]",
                 "Marks a Texture, TextureArray or Cubemap asset (or a glob's List<Texture> or Map<string, Texture>), field or "
                 "read-only parameter as sRGB storage sampled in linear light. Alpha is unchanged. Keep the mark in fields, "
                 "parameters, locals that aren't mut or GPU source borrowing; float/data formats have no sRGB counterpart.", "Linear");
            item(&c, "Raw", CK_FUNCTION, "[Raw]",
                 "Marks Texture or Grid2<Color> assets (and globs of Textures), fields and read-only parameters as numeric data. [Raw] Texture fields keep their Raw role; "
                 "GPU sampling and metadata helpers borrow the original source. .size works on the CPU and GPU. "
                 "Raw textures cannot be drawn or escape as ordinary Texture values.",
                 "Raw");
            item(&c, "Lossless", CK_FUNCTION, "[Lossless]",
                 "A Texture asset's pixels stay exact in the pack, never block-compressed (BC1/BC3) as the game is built.",
                 "Lossless");
            item(&c, "BlendShapes", CK_FUNCTION, "[BlendShapes(\"name\", \"prefix*\")]",
                 "A SkinnedMesh<V> asset keeps only the blend shapes these names or * patterns match.", "BlendShapes(\"$1\")");
            item(&c, "Parts", CK_FUNCTION, "[Parts(\"name\", \"prefix*\")]",
                 "A SkinnedMesh<V> asset keeps only the parts (nodes holding meshes) these names or * patterns match.", "Parts(\"$1\")");
            item(&c, "LOD", CK_FUNCTION, "[LOD]",
                 "An asset that's a Mesh<V> or a SkinnedMesh<V> has simpler versions made, which its draws pick among by its size on screen.",
                 "LOD");
        }
        break;

    case CTX_FIELD_ATTRIBUTE:
        if (pk == T_LBRACKET || pk == T_COMMA) {
            item(&c, "SceneRequired", CK_FUNCTION, "[SceneRequired]", "Prefab authoring must supply a named entity reference; ordinary code can initialize it later.", "SceneRequired");
            item(&c, "Clamp", CK_FUNCTION, "[Clamp(lo, hi)]", "Keeps the field between lo and hi, before Sanitize runs.",
                 "Clamp($1)");
            item(&c, "Min", CK_FUNCTION, "[Min(x)]", "Keeps the field at least x, before Sanitize runs.", "Min($1)");
            item(&c, "Max", CK_FUNCTION, "[Max(x)]", "Keeps the field at most x, before Sanitize runs.", "Max($1)");
            item(&c, "DontPredict", CK_FUNCTION, "[DontPredict]",
                 "Resets an input field to its declared default on guessed ticks, before Predict runs.", "DontPredict");
            item(&c, "Absolute", CK_FUNCTION, "[Absolute]",
                 "This input field's default isn't rest, so a guess of another player's input keeps it.",
                 "Absolute");
            item(&c, "Snap", CK_FUNCTION, "[Snap]", "Views see the field as it is, not blended between ticks.", "Snap");
            item(&c, "Position", CK_FUNCTION, "[Position]", "Provisional: linear tick interpolation with smooth visual correction error.", "Position");
            item(&c, "Rotation", CK_FUNCTION, "[Rotation]", "Provisional: shortest rotation interpolation and smooth correction error: float radians or quaternion.", "Rotation");
            item(&c, "Filter", CK_FUNCTION, "[Filter(Filter.Point)]",
                 "How this grid, or this RenderTarget's color, is read between its cells as a texture, where a draw doesn't say.",
                 "Filter(Filter.${1:Point})");
            item(&c, "Wrap", CK_FUNCTION, "[Wrap(Wrap.Repeat)]",
                 "What a uv past the edges of this grid, or of this RenderTarget's color, reads, where a draw doesn't say.",
                 "Wrap(Wrap.${1:Repeat})");
            item(&c, "Linear", CK_FUNCTION, "[Linear]",
                 "Marks a Texture, TextureArray or Cubemap asset (or a glob's List<Texture> or Map<string, Texture>), field or "
                 "read-only parameter as sRGB storage sampled in linear light. Alpha is unchanged. Keep the mark in fields, "
                 "parameters, locals that aren't mut or GPU source borrowing; float/data formats have no sRGB counterpart.", "Linear");
            item(&c, "Raw", CK_FUNCTION, "[Raw]",
                 "Marks Texture fields or Grid2<Color> fields (and assets, globs of Textures and read-only parameters) as numeric data. [Raw] Texture fields accept Raw Texture or "
                 "Raw Grid2<Color> assets and fields, or default. GPU sampling and metadata helpers borrow the original "
                 "source. .size works on the CPU and GPU; Raw textures cannot be drawn or escape as ordinary Texture values. "
                 "[Raw(float)], [Raw(float2)], [Raw(float4)] and [Raw(int)] on Texture, Texture3D, TextureArray and Cubemap fields "
                 "or read-only GPU helper parameters declare numeric Sample results. Reads are nearest unless a filter is "
                 "named; 32-bit floats blend with Filter.Bilinear alone, and int images are nearest only. A Grid2<float2>, "
                 "Grid2<float4>, Grid2<int> or Grid2<byte> is a Texture where its role (float2, float4, int) takes it.", "Raw");
            item(&c, "Json", CK_FUNCTION, "[Json(\"key\")]",
                 "This struct field's key in JSON, where it isn't the field's name: what Json.Read and Json.Write call it.",
                 "Json(\"$1\")");
            item(&c, "Name", CK_FUNCTION, "[Name(\"source name\")]",
                 "The exact original animation or node name an Animation or Bone field promises in a SkinnedMesh contract.",
                 "Name(\"$1\")");
        }
        break;

    case CTX_FIELD_ATTRIBUTE_ARGS: // Constant bounds, like a default value
        if (f.open >= 1 && str_eq_c(DOC->toks[f.open - 1].text, "Raw")) {
            static const char *const types[] = {"float", "float2", "float4", "int"};
            for (size_t i = 0; i < sizeof types / sizeof types[0]; i++)
                item(&c, types[i], CK_STRUCT, "The numeric type this image stores and Sample returns",
                     "Typed numeric images read the nearest cell unless a Sample names a filter. Float images in R8, Rg8, R16f, Rg16f or Rgba16f blend and have mipmaps (a Texture3D has none); R32f and Rgba32f blend with Filter.Bilinear, loaded exactly, and have no mipmaps; int images are nearest only.", NULL);
            break;
        }
        complete_value_types(&c, VT_VALUES);
        item(&c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
        break;

    case CTX_ATTRIBUTE_ARGS:
        if (f.open >= 1 && str_eq_c(DOC->toks[f.open - 1].text, "Retarget")) {
            complete_retarget_attribute(&c, f.open, last);
        } else if (order == ORDER_OFFSET) {
            complete_constants(&c, TY_INT);
            complete_namespaces(&c, false);
        } else if (pk == T_LPAREN || pk == T_COMMA) {
            if (order == ORDER_REFS) {
                complete_systems(&c, false);
                complete_systems(&c, true);
            }
            if (order == ORDER_PHASE || order == ORDER_REFS) complete_phases(&c);
            complete_namespaces(&c, false);
        }
        break;

    case CTX_HEADER: {
        if (f.header == HEADER_QUERY) {
            // view Bars(query (Health health, verified Health sure) both): a view's query reads the confirmed world too
            const frame outer = depth >= 1 ? stack[depth - 1] : f;
            const bool in_view = outer.kind == CTX_HEADER && outer.open >= 2 && DOC->toks[outer.open - 2].kind == T_IDENT
                              && str_eq_c(DOC->toks[outer.open - 2].text, "view");
            const bool local_fields = in_view || outer.header == HEADER_ROUTINE || local_match_handler(outer.open);
            const bool confirmed = in_view && pk == T_IDENT && str_eq_c(prev->text, "verified") && last > f.open;
            // system Sense(query (previous Body other) others): a system's query reads the tick's start too
            bool in_system = outer.kind == CTX_HEADER && outer.open >= 2 && DOC->toks[outer.open - 2].kind == T_SYSTEM;
            // ...and so does a match handler's: event(Hit hit) Heard(query (previous Body was) all), not a local one's
            if (!in_system && outer.kind == CTX_HEADER && outer.open >= 2 && DOC->toks[outer.open - 2].kind == T_RPAREN) {
                int at = outer.open - 2, nest = 0;
                for (; at >= 0; at--) {
                    if (DOC->toks[at].kind == T_RPAREN) nest++;
                    if (DOC->toks[at].kind == T_LPAREN && --nest == 0) break;
                }
                bool local = false;
                for (int k = at - 2; k >= 0 && k >= at - 4 && DOC->toks[k].kind == T_IDENT; k--) local |= str_eq_c(DOC->toks[k].text, "local");
                in_system = at >= 1 && !local;
            }
            const bool started = in_system && pk == T_IDENT && str_eq_c(prev->text, "previous") && last > f.open;
            const tok_kind marked = confirmed || started ? DOC->toks[last - 1].kind : T_EOF;
            if (started && (marked == T_LPAREN || marked == T_COMMA)) {
                complete_match_types(&c, false);
                complete_namespaces(&c, false);
            } else if (marked == T_LPAREN || marked == T_COMMA || marked == T_WITH || marked == T_WITHOUT || marked == T_MUT) {
                complete_match_types(&c, false);
                complete_namespaces(&c, false);
            } else if (pk == T_LPAREN || pk == T_COMMA || pk == T_WITH || pk == T_WITHOUT || pk == T_MUT) {
                if (pk == T_LPAREN || pk == T_COMMA) {
                    item(&c, "with", CK_KEYWORD, "Query entities must have this component", NULL, NULL);
                    item(&c, "without", CK_KEYWORD, "Query entities must not have this component", NULL, NULL);
                    if (local_fields) item(&c, "mut", CK_KEYWORD, "Write the query binding's attached local fields", NULL, NULL);
                }
                if (in_system && (pk == T_LPAREN || pk == T_COMMA)) {
                    item(&c, "previous", CK_KEYWORD, "As it was when this tick started: waits for no system", NULL, NULL);
                }
                if (in_view) {
                    item(&c, "verified", CK_KEYWORD,
                         pk == T_WITH ? "Entities that have it in the world the server has confirmed"
                         : pk == T_WITHOUT ? "Entities that don't have it in the world the server has confirmed"
                                           : "As the server confirmed it, not as this machine predicts it", NULL, NULL);
                }
                complete_types(&c, true, false, false);
                complete_namespaces(&c, false);
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
            break;
        }
        if (f.header == HEADER_SHADER) { // frag Shade(BoxVertex vertex, out Color color, Sun sun)
            complete_shader_header(&c, f.open, last);
            break;
        }
        if (f.header == HEADER_COMMAND) { // command(int slot, string name = ""): what a call passes, each a value
            bool value = false; // After a value's '=': its default, a constant
            for (int k = last; k > f.open && DOC->toks[k].kind != T_COMMA && !value; k--) value = DOC->toks[k].kind == T_ASSIGN;
            if (value) {
                complete_value_types(&c, VT_VALUES);
                complete_structs(&c);
                complete_constants(&c, TY_ERROR);
                item(&c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
            } else if (pk == T_LPAREN || pk == T_COMMA || pk == T_RBRACKET) {
                complete_value_types(&c, VT_LOCALS);
                complete_structs(&c);
                complete_namespaces(&c, false);
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
            break;
        }
        // event(Hit hit): the trigger; event(Hit hit) TakeHit(...): a handler's parameters.
        const bool trigger = f.header == HEADER_TRIGGER;
        const bool sample = f.header == HEADER_SAMPLE;
        // extern float Noise(...): what C takes; async handlers also get self
        bool is_extern = false;
        bool is_async = false;
        bool is_audio = false;
        for (int k = f.open - 1; k >= 0 && DOC->toks[k].at.line == DOC->toks[f.open].at.line; k--) {
            if (DOC->toks[k].kind != T_IDENT || DOC->toks[k].at.col != decl_col_at(DOC->toks[k].at)) continue;
            is_extern = str_eq_c(DOC->toks[k].text, "extern");
            is_async = str_eq_c(DOC->toks[k].text, "async");
            is_audio = str_eq_c(DOC->toks[k].text, "audio");
        }
        // extern system Move(...): a system's parameters, less what C can't be handed
        const bool extern_system = is_extern && f.header == HEADER_SYSTEM;
        if (extern_system) is_extern = false;
        if (f.header == HEADER_ROUTINE && !is_extern) {
            // void Heal(mut Stats stats): values, and for a function its Action
            const bool method = depth >= 1 && stack[depth - 1].kind == CTX_DATA;
            const bool operator_ = f.open >= 2 && DOC->toks[f.open - 2].kind == T_IDENT
                                && str_eq_c(DOC->toks[f.open - 2].text, "operator");
            // `out` where a parameter starts is the word, and what's typed after it is the parameter's type: what
            // the call can make, as after `mut`
            const bool after_out = pk == T_IDENT && str_eq_c(prev->text, "out") && last > f.open
                                && (DOC->toks[last - 1].kind == T_LPAREN || DOC->toks[last - 1].kind == T_COMMA);
            if (pk == T_LPAREN || pk == T_COMMA || pk == T_MUT || after_out) {
                if (pk != T_MUT && !after_out && !operator_) {
                    item(&c, "mut", CK_KEYWORD, "The caller's variable itself, which it can change", NULL, NULL);
                    if (!is_async) {
                        item(&c, "World", CK_CLASS, "Its caller's World, passed on: world.Get<Health>(e)", builtin_type_doc(TY_WORLD), NULL);
                        item(&c, "query", CK_SNIPPET, "Borrow a read-only query from the caller",
                             "The caller supplies the selection and data timing; this helper declares the row data it needs.",
                             "query (${1:Component} ${2:value}) ${3:entities}");
                    }
                    // An operator gives one value, and an async function goes on after its call returned
                    if (!is_async) {
                        item(&c, "out", CK_KEYWORD, "The caller's variable, which the call makes: assigned here on every path that returns",
                             NULL, NULL);
                    }
                }
                complete_routine_param_types(&c, pk == T_MUT || after_out, !method, !is_async && !is_audio && !operator_);
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
            break;
        }
        if (is_extern) {
            if (pk == T_LPAREN || pk == T_COMMA) {
                item(&c, "in", CK_KEYWORD, "C gets a read-only pointer to the value", NULL, NULL);
                item(&c, "mut", CK_KEYWORD, "C gets a pointer to the caller's variable, which it can change", NULL, NULL);
                item(&c, "out", CK_KEYWORD, "C makes the caller's variable: it gets a pointer to write through, or for a list, a tide_list_out to fill",
                     NULL, NULL);
            }
            // `out` where a parameter starts is the word, and what's typed after it is what C can make: not text
            const bool after_out = pk == T_IDENT && str_eq_c(prev->text, "out") && last > f.open
                                && (DOC->toks[last - 1].kind == T_LPAREN || DOC->toks[last - 1].kind == T_COMMA);
            if (after_out) {
                complete_value_types(&c, VT_VALUES | VT_BOOL | VT_ENTITY | VT_LOCAL_ENTITY | VT_LIST);
                complete_structs(&c);
                complete_namespaces(&c, false);
            } else if (pk == T_LPAREN || pk == T_COMMA || pk == T_MUT || (pk == T_IDENT && str_eq_c(prev->text, "in"))) {
                complete_value_types(&c, VT_LOCALS | VT_LOCAL_ENTITY);
                complete_structs(&c);
                complete_namespaces(&c, false);
                if (pk != T_MUT && pk != T_IDENT) item(&c, "DrawList", CK_STRUCT, "DrawList", builtin_type_doc(TY_DRAW_LIST), NULL);
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
            break;
        }
        if (sample && !str_eq_c(DOC->toks[f.open - 1].text, "Sample")) break; // It takes nothing
        // `verified` is a word before a parameter's type, and what was typed after it is that type
        const bool after_verified = pk == T_IDENT && str_eq_c(prev->text, "verified") && last > f.open;
        const tok_kind before_verified = after_verified ? DOC->toks[last - 1].kind : T_EOF;
        const bool view = f.header == HEADER_SYSTEM && f.open >= 2 && DOC->toks[f.open - 2].kind == T_IDENT
                       && str_eq_c(DOC->toks[f.open - 2].text, "view");
        if (trigger) {
            // local event(verified Died died): a local handler hears the match's events, confirmed ones too
            const bool hears = local_trigger(f.open);
            if (pk == T_LPAREN) {
                if (hears) {
                    item(&c, "verified", CK_KEYWORD, "Once the server confirmed the tick that sent the event", NULL, NULL);
                }
                complete_events(&c, true, hears);
                complete_namespaces(&c, false);
            } else if (hears && before_verified == T_LPAREN) {
                complete_match_events(&c);
                complete_namespaces(&c, false);
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
        } else if (sample) { // Sample(Devices devices, Settings settings)
            if (pk == T_LPAREN || pk == T_COMMA) {
                item(&c, "Devices", CK_CLASS, "This machine's sampled devices", NULL, NULL);
                for (int i = 0; i < A.prog->decls.count; i++) {
                    const decl *d = A.prog->decls.items[i];
                    if (d->kind == DECL_SINGLETON && d->is_local) item(&c, name_for(d), CK_CLASS, decl_what(d), NULL, NULL);
                }
            } else if (pk == T_IDENT) {
                complete_param_name(&c, prev->text);
            }
        } else if (pk == T_WITH || pk == T_WITHOUT) {
            // Views and local match-event handlers can filter by this machine's player, and a command's code by the sender.
            if (view || (f.header == HEADER_SYSTEM && local_match_handler(f.open))) {
                item(&c, "ownership", CK_KEYWORD,
                     pk == T_WITH ? "Entities this machine's player owns" : "Entities this machine's player doesn't own", NULL, NULL);
            } else if (f.header == HEADER_SYSTEM && command_handler(f.open)) {
                item(&c, "ownership", CK_KEYWORD,
                     pk == T_WITH ? "Entities the command's sender owns" : "Entities the command's sender doesn't own", NULL, NULL);
            }
            if (view) {
                // ...and with verified Dead: by the world the server has confirmed, which only they see
                item(&c, "verified", CK_KEYWORD,
                     pk == T_WITH ? "Entities that have it in the world the server has confirmed"
                                  : "Entities that don't have it in the world the server has confirmed", NULL, NULL);
            }
            complete_types(&c, true, false, false);
        } else if (view && (before_verified == T_WITH || before_verified == T_WITHOUT)) {
            complete_match_types(&c, false);
            complete_namespaces(&c, false);
        } else if (view && (before_verified == T_LPAREN || before_verified == T_COMMA || before_verified == T_MUT)) {
            complete_match_types(&c, true);
            complete_namespaces(&c, false);
        } else if (pk == T_LPAREN || pk == T_COMMA || pk == T_MUT) {
            if (pk != T_MUT) {
                // command(string name) Rename(mut Name mine, PlayerID sender): the player who sent it, once
                bool sender = f.header != HEADER_SYSTEM || !command_handler(f.open);
                for (int k = f.open + 1; k <= last && !sender; k++) sender = str_eq_c(DOC->toks[k].text, "PlayerID");
                if (!sender) {
                    item(&c, "PlayerID sender", CK_VARIABLE, "The player who sent the command",
                         "Authenticated by the connection: check what that player may do before changing the match. "
                         "It's `default` for a call the match's own code made.", NULL);
                }
                item(&c, "mut", CK_KEYWORD, "Write access", NULL, NULL);
                // view HealthBar(Health health, verified Health confirmed): where a view's parameter starts, like mut
                if (view) item(&c, "verified", CK_KEYWORD, "As the server confirmed it, not as this machine predicts it", NULL, NULL);
                item(&c, "with", CK_KEYWORD, "Entities must have this component", NULL, NULL);
                item(&c, "without", CK_KEYWORD, "Entities must not have this component", NULL, NULL);
                if (!extern_system) {
                    item(&c, "Devices", CK_CLASS, "This machine's frame in views; the entity owner's sample in match code", NULL, NULL);
                }
                // Systems, views and synchronous handlers take a second entity set.
                if (f.header == HEADER_SYSTEM && !is_async && !extern_system) {
                    item(&c, "query", CK_SNIPPET, "query (Component value, with Tag) entities",
                         "A read-only second entity set, traversed with foreach independently of the outer entity.",
                         "query (${1:Component} ${2:value}) ${3:entities}");
                }
            }
            if (!extern_system) {
                item(&c, "World", CK_CLASS, "Any entity's components, by its handle: world.Get<Health>(e)", builtin_type_doc(TY_WORLD), NULL);
            }
            complete_types(&c, true, true, pk != T_MUT);
            complete_namespaces(&c, false);
        } else if (pk == T_IDENT) {
            complete_param_name(&c, prev->text);
        }
        break;
    }

    case CTX_DATA: {
        // settings { ... }: the settings it doesn't set yet, and after '=', a constant
        if (f.open >= 1 && DOC->toks[f.open - 1].kind == T_IDENT && str_eq_c(DOC->toks[f.open - 1].text, "settings")) {
            if (pk == T_LBRACE || pk == T_SEMI) {
                complete_settings(&c, f.open, last);
            } else if (pk != T_IDENT || (last >= 1 && DOC->toks[last - 1].kind != T_LBRACE && DOC->toks[last - 1].kind != T_SEMI)) {
                complete_value_types(&c, VT_VALUES);
                complete_constants(&c, TY_ERROR);
                item(&c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
            }
            break;
        }
        // What the body belongs to: `struct Name {`, `component Name {`, `enum Name : byte {`, ...
        const token *keyword = f.open >= 2 ? &DOC->toks[f.open - 2] : NULL;
        const bool backed = keyword && keyword->kind == T_COLON && f.open >= 4;
        if (backed) keyword = &DOC->toks[f.open - 4];
        const bool is_struct = keyword && keyword->kind == T_IDENT && str_eq_c(keyword->text, "struct");
        const bool has_methods = is_struct || (keyword && (keyword->kind == T_COMPONENT || keyword->kind == T_SINGLETON));
        if (keyword && keyword->kind == T_IDENT && str_eq_c(keyword->text, "enum")) {
            // Members are names; after '=', an int, which a constant can give.
            bool value = false;
            for (int k = last; k > f.open && DOC->toks[k].kind != T_COMMA && !value; k--) {
                value = DOC->toks[k].kind == T_ASSIGN;
            }
            if (value) complete_constants(&c, TY_INT);
            break;
        }
        const bool member_start = last >= 1 && (DOC->toks[last - 1].kind == T_LBRACE || DOC->toks[last - 1].kind == T_SEMI
                                                || DOC->toks[last - 1].kind == T_RBRACE);
        if (pk == T_LBRACE || pk == T_SEMI || pk == T_RBRACE) {
            // A field's type: inputs send numbers, and only ECS data keeps grids.
            const bool input = keyword && keyword->kind == T_IDENT && str_eq_c(keyword->text, "input");
            if (keyword && keyword->kind == T_IDENT && str_eq_c(keyword->text, "scene")
                && !(keyword > DOC->toks && str_eq_c(keyword[-1].text, "local")))
                item(&c, "prepare", CK_SNIPPET, "prepare(parameters) { ... }", "Deterministic preparation before the scene activates.",
                     "prepare($1)\n{\n    $0\n}");
            const bool grids = keyword && (keyword->kind == T_COMPONENT || keyword->kind == T_SINGLETON
                                           || (keyword->kind == T_IDENT && str_eq_c(keyword->text, "scene")));
            complete_value_types(&c, (input ? VT_VALUES | VT_BOOL | VT_ENTITY | VT_LOCAL_ENTITY : VT_LOCALS | VT_LOCAL_ENTITY)
                                         | (grids ? VT_GRID : 0));
            complete_structs(&c);
            complete_namespaces(&c, false);
            if (has_methods) {
                item(&c, "void", CK_KEYWORD, "Returns nothing", NULL, NULL);
                item(&c, "mut", CK_KEYWORD, "A method that changes the fields", NULL, NULL);
                item(&c, "method", CK_SNIPPET, "Type Name(parameters) { ... }", "Reads the fields, which are in scope by name.",
                     "${1:void} ${2:Name}($3)\n{\n    $0\n}");
                item(&c, "mut method", CK_SNIPPET, "mut void Name(parameters) { ... }", "Changes the fields.",
                     "mut void ${1:Name}($2)\n{\n    $0\n}");
                item(&c, "virtual", CK_KEYWORD, "virtual Type Name(parameters) { ... }",
                     "A method another package can replace, with an `override` written outside the type.", NULL);
            }
            if (is_struct) {
                sb snippet = {0};
                const str name = DOC->toks[f.open - 1].text;
                sb_printf(&snippet, STR_FMT " operator ${1:+}(" STR_FMT " a, " STR_FMT " b)\n{\n    return $0;\n}",
                          STR_ARG(name), STR_ARG(name), STR_ARG(name));
                item(&c, "operator", CK_SNIPPET, "Type operator +(Type a, Type b) { ... }", "Lets '+' and the others work on the struct.",
                     snippet.data);
            }
        } else if (pk == T_IDENT && member_start && has_methods && str_eq_c(prev->text, "virtual")) { // Its method's type
            item(&c, "void", CK_KEYWORD, "Returns nothing", NULL, NULL);
            item(&c, "mut", CK_KEYWORD, "A method that changes the fields", NULL, NULL);
            complete_value_types(&c, VT_LOCALS | VT_LOCAL_ENTITY);
            complete_structs(&c);
            complete_namespaces(&c, false);
        } else if (pk == T_IDENT && member_start && is_struct) {
            item(&c, "operator", CK_KEYWORD, "Type operator +(Type a, Type b)", NULL, NULL); // After the return type
        } else if (pk != T_IDENT || (last >= 1 && DOC->toks[last - 1].kind != T_LBRACE && DOC->toks[last - 1].kind != T_SEMI
                                   && DOC->toks[last - 1].kind != T_RBRACE)) {
            // A default value: constants and assets only, and a grid field's size.
            complete_value_types(&c, VT_VALUES);
            complete_structs(&c);
            complete_constants(&c, TY_ERROR);
            complete_assets(&c, false);
            item(&c, "Math", CK_MODULE, "Math functions and constants", NULL, NULL);
            int first = last; // The field's first token: its type
            while (first > f.open + 1 && DOC->toks[first - 1].kind != T_SEMI && DOC->toks[first - 1].kind != T_LBRACE
                   && DOC->toks[first - 1].kind != T_RBRACE && DOC->toks[first - 1].kind != T_RBRACKET) {
                first--;
            }
            const str type_text = DOC->toks[first].text;
            if (DOC->toks[first].kind == T_IDENT && (str_eq_c(type_text, "Grid2") || str_eq_c(type_text, "Grid3"))) {
                const bool flat = str_eq_c(type_text, "Grid2");
                item(&c, flat ? "Grid2" : "Grid3", CK_FUNCTION,
                     flat ? "Grid2(int width = 0, int height = 0)" : "Grid3(int width = 0, int height = 0, int depth = 0)", GRID_SIZE_DOC,
                     flat ? "Grid2($1)" : "Grid3($1)");
            }
        }
        break;
    }

    case CTX_LITERAL:
        if ((pk == T_LBRACE || pk == T_COMMA) && f.open >= 1) {
            const str name = DOC->toks[f.open - 1].text;
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if ((d->kind != DECL_COMPONENT && d->kind != DECL_STRUCT && d->kind != DECL_EVENT) || d->is_command || !str_eq(d->name, name)) continue;
                for (int k = 0; k < d->fields.count; k++) {
                    const field *fl = &d->fields.items[k];
                    if (fl->hidden) continue;
                    sb snippet = {0};
                    sb_printf(&snippet, STR_FMT " = $0", STR_ARG(fl->name));
                    item(&c, str_to_cstr(fl->name), CK_FIELD, type_name(fl->type), NULL, snippet.data);
                }
            }
        } else {
            complete_expression(&c, at, false);
        }
        break;

    case CTX_PREFAB:
        if (pk == T_COLON) {
            for (int i = 0; i < A.written.count; i++) {
                const decl *d = A.written.items[i];
                if (d->kind == DECL_PREFAB) item(&c, name_for(d), CK_CLASS, "prefab", "Reusable rooted entity tree.", NULL);
            }
        } else {
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if (d->kind == DECL_COMPONENT && !d->is_scene) item(&c, name_for(d), CK_STRUCT, "component", NULL, NULL);
            }
            item(&c, "entity", CK_KEYWORD, "named child entity", "Nested entities follow their parent's transform and lifetime.", "entity ${1:Child}\n{\n    $0\n}");
        }
        break;

    case CTX_CODE: {
        if (pk == T_VAR) break; // Naming a local
        // TryHalf(8, out : what the argument for an `out` parameter goes on with
        int commas;
        const int call = open_call(last, &commas);
        const out_argument made = call >= 1 ? out_argument_at(call, last, at) : (out_argument){.stage = OUT_NONE};
        if (made.stage == OUT_WORD || made.stage == OUT_MUT) {
            complete_out_argument(&c, &made, at);
            break;
        }
        if (pk == T_MUT) { // mut var count = 0;, or mut int count = 0;
            const scope sc = scope_at(at);
            const bool local = sc.decl && (sc.decl->is_view || sc.decl->is_local);
            item(&c, "var", CK_KEYWORD, NULL, NULL, NULL);
            complete_value_types(&c, is_shader(sc.decl) ? VT_VALUES | VT_BOOL | VT_GPU
                                     : local            ? VT_LOCALS | VT_LOCAL_ENTITY
                                                        : VT_LOCALS);
            complete_structs(&c);
            complete_namespaces(&c, false);
            break;
        }
        // foreach (var item in ...): `in` after the name
        if (pk == T_IDENT && loop_variable_named(last)) {
            item(&c, "in", CK_KEYWORD, NULL, NULL, NULL);
            break;
        }
        // parallel (var at in cells by 2 offset 1): its blocks and where they start
        const int header = parallel_header(last);
        const bool keyword = pk == T_IDENT && (str_eq_c(prev->text, "in") || str_eq_c(prev->text, "by")
                                               || str_eq_c(prev->text, "offset"));
        bool after_in = false;
        for (int k = header + 1; header >= 0 && k < last && !after_in; k++) {
            after_in = DOC->toks[k].kind == T_IDENT && str_eq_c(DOC->toks[k].text, "in");
        }
        if (after_in && !keyword && ends_operand(pk)) {
            bool by = false;
            bool offset = false;
            for (int k = header + 1; k <= last; k++) {
                if (DOC->toks[k].kind != T_IDENT) continue;
                by |= str_eq_c(DOC->toks[k].text, "by");
                offset |= str_eq_c(DOC->toks[k].text, "offset");
            }
            if (!by && !offset) {
                item(&c, "by", CK_KEYWORD, "by 2", "Each step gets a block of cells this size, rather than one cell.", NULL);
            }
            if (!offset) item(&c, "offset", CK_KEYWORD, "offset 1", "Where the blocks start, like 'time.tick % 2'.", NULL);
            break;
        }
        // `Type name` declares a local: no suggestions for the name.
        const tok_kind before = last >= 1 ? DOC->toks[last - 1].kind : T_EOF;
        type ignored;
        const bool statement_start = before == T_LBRACE || before == T_RBRACE || before == T_SEMI || before == T_MUT;
        const bool type_written = pk == T_IDENT && (builtin_type_named(prev->text, &ignored) || str_eq_c(prev->text, "string"));
        if (statement_start && type_written) break;
        // Draw.Mesh(vertices, indices, ...: the vert and the frag a view draws through, by name
        const int primitive = opens_primitive_draw(call);
        const bool mesh = call >= 0 && opens_mesh_draw(call);
        const int first_shader = primitive ? primitive : mesh && str_eq_c(DOC->toks[call - 1].text, "Instanced") ? 3 : 2;
        if ((primitive || mesh) && commas >= first_shader) {
            const scope sc = scope_at(at);
            const bool draws = sc.decl && (sc.decl->is_view || (sc.decl->kind == DECL_FUNCTION && !sc.decl->is_async));
            call_args args;
            call_arguments(call, &args);
            const decl *vertex = primitive ? A.prog->vertex3 : mesh_vertex(&sc, args.first[0], args.last[0]);
            // ...and after them, the values they take
            for (int a = primitive ? primitive : 2; draws && a < args.count && a < commas; a++) {
                complete_draw_values(&c, shader_written(args.first[a], args.last[a]));
            }
            if (draws) complete_shaders(&c, vertex);
        } else if (call >= 3 && commas >= 3 && DOC->toks[call - 1].kind == T_IDENT && str_eq_c(DOC->toks[call - 1].text, "Blit")
                   && DOC->toks[call - 2].kind == T_DOT && str_eq_c(DOC->toks[call - 3].text, "Draw")) {
            // Draw.Blit(source, destination, Blur, ...: the values its frag takes
            call_args args;
            call_arguments(call, &args);
            for (int a = 2; a < args.count && a < commas; a++) complete_draw_values(&c, shader_written(args.first[a], args.last[a]));
        }
        // Damage(10, : the names its other parameters can be passed by
        if (call >= 1 && (pk == T_LPAREN || pk == T_COMMA)) complete_argument_names(&c, call, last);
        // TryHalf(8, : an `out` parameter's argument says `out`, and where every function of that name has one
        // there, nothing else fits
        if (made.stage == OUT_START) {
            complete_out_argument(&c, &made, at);
            if (made.only) break;
        }
        // case Phase.Warmup: a statement starts after a label, as after ';'
        const bool at_statement = pk == T_LBRACE || pk == T_RBRACE || pk == T_SEMI || pk == T_RPAREN || pk == T_ELSE
                               || (pk == T_COLON && is_label_colon(last));
        // A switch on an enum: its members after `case`, which nothing else can follow, and its missing cases
        // where one can start
        const int switched = switch_of_brace(f.open);
        if (switched >= 0 && (pk == T_CASE || (at_statement && pk != T_RPAREN && pk != T_ELSE))) {
            const scope sc = scope_at(at);
            const decl *of = switch_enum(&sc, switched, f.open);
            if (of) complete_cases(&c, of, f.open, pk != T_CASE, false);
            if (of && pk == T_CASE) break;
        }
        const scope sc = scope_at(at);
        const decl *expected = completion_enum(&sc, last, f.open, at);
        if (expected) complete_expected_enum(&c, expected, false);
        complete_expression(&c, at, at_statement);
        break;
    }
    }

done:
    free(stack);
    jb_put(out, "]}");
    A.from = (loc){0};
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// References, highlights and rename: every occurrence of one symbol

static bool same_symbol(const occurrence *a, const occurrence *b)
{
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case OCC_TYPE:
        if (a->backing || b->backing) return a->backing == b->backing && str_eq(a->name, b->name);
        return a->decl ? written_generic(a->decl) == written_generic(b->decl) : !b->decl && a->type.kind == b->type.kind;
    case OCC_SYSTEM: return replaced_or_self(a->decl) == replaced_or_self(b->decl); // An override is what it replaced, by name
    case OCC_FIELD: // A generic struct's field is each instantiation's, declared where the generic declares it
        return a->field == b->field || (a->field && b->field && declared_together(a->field->at, b->field->at));
    case OCC_PARAM: return a->param == b->param || (a->param && b->param && declared_together(a->param->name_at, b->param->name_at));
    case OCC_LOCAL: return a->local == b->local || (a->local && b->local && declared_together(a->local->name_at, b->local->name_at));
    case OCC_OWNER: return str_eq(a->owner, b->owner);
    case OCC_FUNCTION:
    case OCC_CONSTANT:
        if (is_routine(a->decl) || is_routine(b->decl)) {
            return replaced_or_self(written_generic(a->decl)) == replaced_or_self(written_generic(b->decl));
        }
        return str_eq(a->owner, b->owner) && str_eq(a->name, b->name);
    case OCC_METHOD: // A built-in one is what it's called on's: a list's Add isn't an entity's
        if (is_routine(a->decl) || is_routine(b->decl)) {
            return replaced_or_self(written_generic(a->decl)) == replaced_or_self(written_generic(b->decl));
        }
        return str_eq(a->name, b->name) && a->call == b->call && a->object_type.kind == b->object_type.kind;
    case OCC_MEMBER:
    case OCC_NAMESPACE:
    case OCC_ATTRIBUTE:
    case OCC_SETTING: return str_eq(a->name, b->name);
    case OCC_ENUM_MEMBER: return a->decl == b->decl && str_eq(a->name, b->name);
    case OCC_THIS:
    case OCC_CONST: return a->decl == b->decl;
    case OCC_DEFAULT:
    case OCC_OWNERSHIP:
    case OCC_VERIFIED:
    case OCC_PREVIOUS:
    case OCC_OUT:
    case OCC_REPLACE: return false; // A keyword, not a symbol
    }
    return false;
}

void analysis_references(const char *uri, const int line, const int character, const bool declaration, jbuf *out)
{
    (void)uri;
    const occurrence *target = occurrence_at(from_lsp(line, character));
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; target && i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!same_symbol(target, o) || (o->declaration && !declaration)) continue;
        if (written++) jb_put(out, ",");
        jb_put(out, "{\"uri\":");
        jb_string(out, A.files[o->at.file].uri); // Any file of the game
        jb_put(out, ",\"range\":");
        write_range(out, o->at, o->len);
        jb_put(out, "}");
    }
    jb_put(out, "]");
}

enum { HIGHLIGHT_READ = 2, HIGHLIGHT_WRITE = 3 };

void analysis_highlights(const int line, const int character, jbuf *out)
{
    const occurrence *target = occurrence_at(from_lsp(line, character));
    jb_put(out, "[");
    int written = 0;
    for (int i = 0; target && i < A.occs.count; i++) {
        const occurrence *o = &A.occs.items[i];
        if (!same_symbol(target, o) || o->at.file != A.doc) continue; // Highlights are per document
        if (written++) jb_put(out, ",");
        jb_put(out, "{\"range\":");
        write_range(out, o->at, o->len);
        jb_printf(out, ",\"kind\":%d}", o->declaration || o->write ? HIGHLIGHT_WRITE : HIGHLIGHT_READ);
    }
    jb_put(out, "]");
}

static const char *rename_target(const int line, const int character, const occurrence **out)
{
    if (A.syntax_errors > 0) return "Fix the syntax errors first: uses in code that doesn't parse would be missed.";
    const occurrence *o = occurrence_at(from_lsp(line, character));
    *out = o;
    if (!o) return "Nothing to rename here.";
    switch (o->kind) {
    case OCC_TYPE:
        if (!o->decl) return "Built-in types can't be renamed.";
        if (o->decl->builtin) return "Types built into the engine can't be renamed.";
        return NULL;
    case OCC_FIELD:
        if (!o->decl || o->decl->builtin) return "Fields of built-in types can't be renamed.";
        return NULL;
    case OCC_ENUM_MEMBER:
        if (!o->decl || o->decl->builtin) return "Members of the engine's enums can't be renamed.";
        return NULL;
    case OCC_PARAM:
        if (o->param_of && o->param_of->accessor && o->param_of->is_mut_method)
            return "A setter's 'value' parameter is implicit and can't be renamed.";
        if (o->param_of && o->param == o->param_of->owner_world)
            return "A component's contextual 'world' can't be renamed.";
        return NULL;
    case OCC_SYSTEM:
    case OCC_LOCAL:
    case OCC_NAMESPACE:
    case OCC_CONST:
        return NULL;
    case OCC_METHOD:
    case OCC_FUNCTION:
        if (o->decl && o->decl->builtin) return "Built-in names can't be renamed.";
        if (is_operator_decl(o->decl)) return "Operators are named by their symbol, so they can't be renamed.";
        if (is_routine(o->decl)) return NULL;
        return "Built-in names can't be renamed.";
    case OCC_THIS:
        return "'this' is a keyword, so it can't be renamed.";
    case OCC_OWNERSHIP:
        return "'ownership' is a keyword after 'with' and 'without', so it can't be renamed.";
    case OCC_VERIFIED:
        return "'verified' is a keyword before a parameter's type or a handler's event, so it can't be renamed.";
    case OCC_PREVIOUS:
        return "'previous' is a keyword before a query binding's type, so it can't be renamed.";
    case OCC_OUT:
        return "'out' is a keyword before a parameter's type or an argument, so it can't be renamed.";
    case OCC_REPLACE:
        return "'virtual' and 'override' are keywords before a declaration, so they can't be renamed.";
    case OCC_SETTING:
        return "Settings are the engine's, so they can't be renamed.";
    default:
        return "Built-in names can't be renamed.";
    }
}

const char *analysis_prepare_rename(const int line, const int character, jbuf *out)
{
    const occurrence *o;
    const char *error = rename_target(line, character, &o);
    if (error) return error;
    write_range(out, o->at, o->len);
    return NULL;
}

// Whether an `out` argument in one of a statement's own expressions declares
// a local named `name`: F(out var name).
static bool out_local_named(const stmt *s, const str name)
{
    local_list made = {0};
    out_locals(s->cond, &made);
    out_locals(s->target, &made);
    out_locals(s->value, &made);
    out_locals(s->by, &made);
    out_locals(s->offset, &made);
    for (int i = 0; i < made.count; i++) {
        if (str_eq(made.items[i]->name, name)) return true;
    }
    return false;
}

static bool local_named(const stmt *s, const str name)
{
    if (!s) return false;
    if (s->kind == S_VAR && str_eq(s->name, name)) return true;
    if (out_local_named(s, name)) return true;
    if (s->kind == S_BLOCK) {
        for (int i = 0; i < s->stmts.count; i++) {
            if (local_named(s->stmts.items[i], name)) return true;
        }
    }
    if (s->kind == S_SWITCH) {
        for (int i = 0; i < s->cases.count; i++) {
            for (int k = 0; k < s->cases.items[i].body.count; k++) {
                if (local_named(s->cases.items[i].body.items[k], name)) return true;
            }
        }
    }
    if (s->kind == S_EXPR) {
        for (int k = 0; k < 2; k++) {
            if (s->value->compare[k] && str_eq(s->value->compare[k]->name, name)) return true;
        }
        return local_named(s->value->block, name);
    }
    if (s->kind == S_FOREACH || s->kind == S_PARALLEL) return str_eq(s->name, name) || local_named(s->then_stmt, name);
    if (s->kind == S_WHILE || s->kind == S_FOR) {
        return local_named(s->init, name) || local_named(s->step, name) || local_named(s->then_stmt, name);
    }
    return s->kind == S_IF && (local_named(s->then_stmt, name) || local_named(s->else_stmt, name));
}

static const decl *decl_of_local(const stmt *local)
{
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        for (int k = 0; k < d->methods.count; k++) {
            const decl *m = method_written(d->methods.items[k]);
            const stmt *body = m->body;
            if (body && loc_cmp(body->at, local->at) < 0 && loc_cmp(local->at, body->end) < 0) return m;
        }
        if (d->body && loc_cmp(d->body->at, local->at) < 0 && loc_cmp(local->at, d->body->end) < 0) return d;
        if (d->predict && loc_cmp(d->predict->at, local->at) < 0 && loc_cmp(local->at, d->predict->end) < 0) return d;
        if (d->sanitize && loc_cmp(d->sanitize->at, local->at) < 0 && loc_cmp(local->at, d->sanitize->end) < 0) {
            return d;
        }
    }
    return NULL;
}

static const decl *decl_of_param(const param *p)
{
    for (int i = 0; i < A.written.count; i++) {
        const decl *d = A.written.items[i];
        for (int k = 0; k < d->params.count; k++) {
            if (&d->params.items[k] == p) return d;
            const param *query = &d->params.items[k];
            for (int q = 0; query->mode == PARAM_QUERY && q < query->query.count; q++) {
                if (&query->query.items[q] == p) return d;
            }
        }
        for (int m = 0; m < d->methods.count; m++) {
            const decl *method = method_written(d->methods.items[m]);
            for (int k = 0; k < method->params.count; k++) {
                if (&method->params.items[k] == p) return method;
            }
        }
    }
    return NULL;
}

static bool param_named(const decl *d, const str name)
{
    for (int i = 0; d && i < d->params.count; i++) {
        if (d->params.items[i].name.len > 0 && str_eq(d->params.items[i].name, name)) return true;
    }
    return false;
}

// Whether `code` is a command's and the command is called with a value named `name`, which its code reads by
// that name.
static bool command_value_named(const decl *code, const str name)
{
    const decl *command = command_type(code);
    for (int i = 0; command && i < command->fields.count; i++) {
        if (str_eq(command->fields.items[i].name, name)) return true;
    }
    return false;
}

static const char *check_new_name(const occurrence *target, const str name)
{
    // Words the parser reads as keywords where a declaration or a part of one
    // goes, though the lexer reads them as names. The first ones only start
    // declarations, so parameters and locals can still take them.
    static const char *const contextual[] = {"input", "view", "struct", "event", "command", "enum", "scene", "local", "namespace",
                                             "using", "extern", "const", "frag", "vert", "compute", "async", "cached", "dev", "tweak", "settings",
                                             "operator", "virtual", "override",
                                             "fails", "in", "by", "offset", "void"};
    enum { DECL_WORDS = 16 };
    static const char *const reserved[] = {"Math", "Draw", "Draw2D", "Draw3D", "Devices", "Time", "Owner", "Visibility", "VisibilityGroup", "Audience", "Spawn", "Send", "Spawned",
                                           "Destroyed", "Shown", "Hidden", "PlayerJoined", "PlayerLeft", "Scene", "Prediction", "Debug",
                                           "GUI", "GUILayout", "Screen", "Cursor", "Frame", "Anchor", "Action", "Session", "SessionState", "Clipboard",
                                           "Vertex", "Vertex3", "Shape", "GUITheme", "GUIControl", "Filter", "Wrap", "Font", "Blend", "Depth", "Cull", "Format", "StencilTest", "StencilOp", "WorkerPriority", "Draw", "DrawList", "Random",
                                           "DisconnectReason", "Connected", "Disconnected", "Wait", "File", "Directory", "Path", "Application", "Storage", "IOError", "Json", "List", "Map", "Set", "Grid2", "Grid3",
                                           "string", "Sample", "Sanitize", "Predict", "define", "defined"};
    static char message[160];

    if (name.len == 0 || !(isalpha((unsigned char)name.ptr[0]) || name.ptr[0] == '_')) return "Names start with a letter.";
    for (int i = 0; i < name.len; i++) {
        if (!isalnum((unsigned char)name.ptr[i]) && name.ptr[i] != '_') return "Names use letters, digits and '_' only.";
    }
    // The lexer's own keywords: it reads them as something other than a name.
    const source text = {.path = "", .text = name.ptr, .len = (size_t)name.len};
    const token *word = lex_all(&text);
    if (!word || word[0].kind != T_IDENT) return "That's a keyword.";
    const bool variable = target->kind == OCC_PARAM || target->kind == OCC_LOCAL;
    for (size_t i = variable ? DECL_WORDS : 0; i < sizeof contextual / sizeof contextual[0]; i++) {
        if (str_eq_c(name, contextual[i])) return "That's a keyword.";
    }
    type ignored;
    for (size_t i = 0; i < sizeof reserved / sizeof reserved[0]; i++) {
        if (str_eq_c(name, reserved[i])) return "That name is built into the language.";
    }
    if (builtin_type_named(name, &ignored)) return "That name is built into the language.";
    if (str_starts_with_c(name, "tide_")) return "Names starting with 'tide_' are reserved for generated code.";

    if (target->kind == OCC_TYPE && str_eq_c(name, "World") && target->decl && target->decl->unit
        && target->decl->unit->ns.len == 0) {
        return "'World' is built into the engine: a type of that name goes in a namespace.";
    }

    bool clash = false;
    // A command, or a value it's called with: its name is its type's and its code's, and its values are names
    // in its code, among that code's parameters and locals
    const decl *command = (target->kind == OCC_TYPE || target->kind == OCC_FIELD) && target->decl
                           && target->decl->kind == DECL_EVENT && target->decl->is_command ? target->decl : NULL;
    switch (target->kind) {
    case OCC_TYPE:
    case OCC_SYSTEM:
        // Types share one namespace, and systems and views another; a
        // function, a frag or a vert shares its name with nothing, and a
        // command is a type and code.
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            const bool same_namespace = command || d->kind == DECL_FUNCTION || is_shader(d) || is_shader(target->decl)
                                     || (d->kind == DECL_SYSTEM) == (target->kind == OCC_SYSTEM);
            if (command && command_type(d) == command) continue; // Its own code, renamed with it
            if (d != target->decl && same_namespace && str_eq(d->name, name)) clash = true;
        }
        break;
    case OCC_METHOD:
    case OCC_FUNCTION:
    case OCC_CONST:
        if (target->decl->owner) { // A method: its type's other methods and fields
            const decl *owner = target->decl->owner;
            for (int i = 0; i < owner->methods.count; i++) {
                if (owner->methods.items[i] != target->decl && str_eq(owner->methods.items[i]->name, name)) clash = true;
            }
            for (int i = 0; i < owner->fields.count + local_field_count(owner); i++) {
                if (str_eq(field_of(owner, i)->name, name)) clash = true;
            }
        } else {
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *d = A.prog->decls.items[i];
                if (d != target->decl && str_eq(d->name, name)) clash = true;
            }
        }
        break;
    case OCC_FIELD:
        for (int i = 0; i < target->decl->fields.count + local_field_count(target->decl); i++) {
            const field *f = field_of(target->decl, i);
            if (f != target->field && str_eq(f->name, name)) clash = true;
        }
        for (int i = 0; command && i < A.written.count; i++) {
            const decl *code = A.written.items[i];
            if (command_type(code) == command) clash |= param_named(code, name) || local_named(code->body, name);
        }
        break;
    case OCC_ENUM_MEMBER:
        for (int i = 0; i < target->decl->members.count; i++) {
            if (str_eq(target->decl->members.items[i].name, name)) clash = true;
        }
        break;
    case OCC_PARAM: {
        const decl *d = decl_of_param(target->param);
        const param *query = target->param->query_source;
        clash = query ? str_eq_c(name, "entity") || query_binding(query, name) != NULL
                      : param_named(d, name) || (d && local_named(d->body, name)) || command_value_named(d, name);
        break;
    }
    case OCC_LOCAL: {
        const decl *d = decl_of_local(target->local);
        clash = param_named(d, name) || (d && local_named(d->body, name)) || command_value_named(d, name);
        break;
    }
    case OCC_NAMESPACE: {
        // Another namespace, or a declaration, with the new path: Game.Fight for Game.Combat
        const str old_path = target->name;
        const int parent = old_path.len - last_part(old_path).len;
        sb renamed = {0};
        sb_printf(&renamed, "%.*s" STR_FMT, parent, old_path.ptr, STR_ARG(name));
        const str path = {renamed.data, (int)renamed.len};
        for (int i = 0; i < A.prog->units.count; i++) {
            const str ns = A.prog->units.items[i]->ns;
            if (str_eq(ns, path) || (ns.len > path.len && ns.ptr[path.len] == '.' && memcmp(ns.ptr, path.ptr, (size_t)path.len) == 0)) {
                clash = true;
            }
        }
        for (int i = 0; i < A.prog->decls.count; i++) {
            if (str_eq(A.prog->decls.items[i]->qualified, path)) clash = true;
        }
        break;
    }
    default:
        break;
    }
    if (clash) {
        snprintf(message, sizeof message, "'" STR_FMT "' is already declared there.", STR_ARG(name));
        return message;
    }
    return NULL;
}

static void unity_renames(const occurrence *target, const char *new_name, jbuf *out, int *files_written);

const char *analysis_rename(const char *uri, const int line, const int character, const char *new_name, jbuf *out)
{
    const occurrence *target;
    const char *error = rename_target(line, character, &target);
    if (error) return error;
    const arena_mark temporary = arena_checkpoint();
    error = check_new_name(target, str_from(new_name));
    if (error) goto done; // Name checks return only literals or their static message buffer.

    (void)uri;
    jb_put(out, "{\"changes\":{");
    int files_written = 0;
    for (int file = 0; file < A.file_count; file++) {
        int written = 0;
        for (int i = 0; i < A.occs.count; i++) {
            const occurrence *o = &A.occs.items[i];
            if (o->at.file != file || !same_symbol(target, o)) continue;
            if (written++ == 0) {
                if (files_written++) jb_put(out, ",");
                jb_string(out, A.files[file].uri);
                jb_put(out, ":[");
            } else {
                jb_put(out, ",");
            }
            jb_put(out, "{\"range\":");
            write_range(out, o->at, o->len);
            jb_put(out, ",\"newText\":");
            jb_string(out, new_name);
            jb_put(out, "}");
        }
        if (written) jb_put(out, "]");
    }
    unity_renames(target, new_name, out, &files_written);
    jb_put(out, "}}");
done:
    arena_rewind(temporary);
    return error;
}

// ---------------------------------------------------------------------------
// Renames reaching a Unity project (tide unity --assets): the game's folder in
// its Assets, its prefabs and scenes. A component is in them two ways:
// - As the game's own Unity component (com.tide.game's, which tide writes):
//   its script's GUID is its name's (unity_code_guid in compiler/cli), so a
//   rename gives each of its objects the new name's GUID (`m_Script`), and a
//   field's rename changes its key there and in each prefab instance's change
//   of it (`propertyPath: speed.x`), found through the prefabs instanced. A
//   struct's field is renamed wherever a component holds the struct, through
//   structs, lists and arrays (`trail: length:`, `holds.Array.data[0].mass`).
//   Keys are the C# fields' names, as unity_code.c makes them (unity_key).
// - Listed on a TideEntity (com.tide.unity): where it lists it
//   (`- type: Combat.Health`) and where a prefab instance changes one's type;
//   a field's, where the TideEntity's values for that component set it
//   (`values: hp = 10, armor = 1`). Not a prefab instance's change of a listed
//   component's values, whose YAML doesn't say which component's they are.

#define UNITY_ENTITY_GUID "4f7d2c1e9a8b4b6c8d3e2f1a0b9c8d7e" // TideEntity.cs.meta's

// A prefab or scene of the project, by the GUID its .meta gives it, and the IDs its objects of the renamed
// components have in it, its instances' included, once they're known: each with which of the components it is.
typedef struct unity_id {
    int64_t id;
    int which; // In unity_rename.guids
} unity_id;

typedef struct unity_asset {
    char guid[33];
    char *path;
    unity_id *ids;
    int id_count, id_capacity;
    int known; // 0 not yet, 1 being worked out, 2 known
} unity_asset;

// Where a renamed field is in a component's YAML: the component (`which`), and the keys down to the field, its old
// key last, "[]" for a list's or array's element.
#define UNITY_PATH_MOST 16
typedef struct unity_path {
    int which;
    char *segments[UNITY_PATH_MOST];
    int count;
} unity_path;

// A component a rename moves (its own, or its namespace's): its qualified Tide names, its script's GUIDs and its C#
// class's whole name (`Tide.Authoring.Combat.Health`), which Unity's m_EditorClassIdentifier ends with
typedef struct unity_moved {
    char type[256], new_type[256];
    char guid[33], new_guid[33];
    char cs[300], new_cs[300];
    int which; // In unity_rename.guids, or -1 for a component that's none of the game's own in Unity
} unity_moved;

typedef struct unity_rename {
    jbuf *out;
    int *files_written;
    unity_moved *moved; // A type's or a namespace's rename: the components it moves
    int moved_count;
    const char *type;              // A field's rename: its component's name in the files, for TideEntity lists' values
    const char *field, *new_field; // ...and the field's
    char (*guids)[33];             // The components whose objects the rename reaches
    int guid_count;
    unity_path *paths; // A field's rename: where it is in them
    int path_count;
    char new_key[256]; // ...and its new key
    unity_asset *assets;
    int asset_count, asset_capacity;
    jbuf edits; // One file's
    int edit_count;
} unity_rename;

// A component's script GUID, from its qualified Tide name: SHA-256's first 16 bytes, as tide unity makes it.
static void unity_component_guid(const char *name, char out[33])
{
    char text[300], hex[65];
    snprintf(text, sizeof text, "tide component %s", name);
    sha256_hex(text, strlen(text), hex);
    memcpy(out, hex, 32);
    out[32] = '\0';
}

static char *unity_read(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    jbuf text = {0};
    char chunk[16384];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) jb_putn(&text, chunk, n);
    fclose(f);
    if (!text.data) jb_put(&text, "");
    return text.data;
}

static void unity_index_meta(void *user, const char *path)
{
    unity_rename *u = user;
    const size_t n = strlen(path);
    if (n < 5) return;
    const char *base_end = path + n - 5; // Without ".meta"
    const bool prefab = base_end - path > 7 && strncmp(base_end - 7, ".prefab", 7) == 0;
    const bool scene = base_end - path > 6 && strncmp(base_end - 6, ".unity", 6) == 0;
    if (!prefab && !scene) return;
    char *meta = unity_read(path);
    const char *g = meta ? strstr(meta, "\nguid: ") : NULL;
    if (g) {
        if (u->asset_count == u->asset_capacity) {
            u->asset_capacity = u->asset_capacity ? u->asset_capacity * 2 : 32;
            u->assets = realloc(u->assets, sizeof *u->assets * (size_t)u->asset_capacity);
            if (!u->assets) abort();
        }
        unity_asset *a = &u->assets[u->asset_count++];
        memset(a, 0, sizeof *a);
        for (int i = 0; i < 32 && isxdigit((unsigned char)g[7 + i]); i++) a->guid[i] = g[7 + i];
        a->path = malloc((size_t)(base_end - path) + 1);
        if (!a->path) abort();
        memcpy(a->path, path, (size_t)(base_end - path));
        a->path[base_end - path] = '\0';
    }
    free(meta);
}

static unity_asset *unity_asset_of(unity_rename *u, const char *guid)
{
    for (int i = 0; i < u->asset_count; i++) {
        if (strcmp(u->assets[i].guid, guid) == 0) return &u->assets[i];
    }
    return NULL;
}

static void unity_add_id(unity_asset *a, const int64_t id, const int which)
{
    if (a->id_count == a->id_capacity) {
        a->id_capacity = a->id_capacity ? a->id_capacity * 2 : 8;
        a->ids = realloc(a->ids, sizeof *a->ids * (size_t)a->id_capacity);
        if (!a->ids) abort();
    }
    a->ids[a->id_count++] = (unity_id){id, which};
}

// Which of the renamed components a script line names, or -1.
static int unity_which(const unity_rename *u, const char *line)
{
    for (int i = 0; i < u->guid_count; i++) {
        if (strstr(line, u->guids[i])) return i;
    }
    return -1;
}

// The GUID after "guid: " in a line, into `out` ("" for none).
static void unity_line_guid(const char *line, char out[33])
{
    out[0] = '\0';
    const char *g = strstr(line, "guid: ");
    if (!g) return;
    int i = 0;
    for (; i < 32 && isxdigit((unsigned char)g[6 + i]); i++) out[i] = g[6 + i];
    out[i] = '\0';
}

// The IDs the renamed components' objects have in an asset: its own, and its prefab instances' (Unity numbers an
// instance's objects (instance ^ their ID in the prefab)).
static const unity_asset *unity_ids(unity_rename *u, unity_asset *a)
{
    if (!a || a->known) return a;
    a->known = 1; // A prefab that includes itself adds nothing while it's worked out
    char *text = unity_read(a->path);
    int cls = 0;
    int64_t doc = 0;
    bool stripped = false;
    for (char *line = text; line && *line;) {
        char *next = strchr(line, '\n');
        if (next) *next = '\0';
        if (strncmp(line, "--- !u!", 7) == 0) {
            cls = atoi(line + 7);
            const char *amp = strchr(line, '&');
            doc = amp ? strtoll(amp + 1, NULL, 10) : 0;
            stripped = strstr(line, " stripped") != NULL;
        } else if (cls == 114 && !stripped && strncmp(line, "  m_Script: ", 12) == 0) {
            const int which = unity_which(u, line);
            if (which >= 0) unity_add_id(a, doc, which);
        } else if (cls == 1001 && strncmp(line, "  m_SourcePrefab: ", 18) == 0) {
            char g[33];
            unity_line_guid(line, g);
            const unity_asset *source = unity_ids(u, unity_asset_of(u, g));
            for (int i = 0; source && source->known == 2 && i < source->id_count; i++) {
                unity_add_id(a, (int64_t)(((uint64_t)doc ^ (uint64_t)source->ids[i].id) & 0x7FFFFFFFFFFFFFFFull), source->ids[i].which);
            }
        }
        line = next ? next + 1 : NULL;
    }
    free(text);
    a->known = 2;
    return a;
}

// Which renamed component (guid, id) is an object of, or -1.
static int unity_component_of(unity_rename *u, const char *guid, const int64_t id)
{
    const unity_asset *a = unity_ids(u, unity_asset_of(u, guid));
    for (int i = 0; a && i < a->id_count; i++) {
        if (a->ids[i].id == id) return a->ids[i].which;
    }
    return -1;
}

// A byte offset in a line as LSP counts columns: UTF-16 code units.
static int utf16_column(const char *line, const int bytes)
{
    int column = 0;
    for (int i = 0; i < bytes && line[i]; i++) {
        const unsigned char c = (unsigned char)line[i];
        if ((c & 0xC0) == 0x80) continue; // A continuation byte
        column += c >= 0xF0 ? 2 : 1;      // Past the BMP, a surrogate pair
    }
    return column;
}

static void unity_edit(unity_rename *u, const int line, const char *text, const int from, const int to, const char *replacement)
{
    if (u->edit_count++) jb_put(&u->edits, ",");
    jb_printf(&u->edits, "{\"range\":{\"start\":{\"line\":%d,\"character\":%d},\"end\":{\"line\":%d,\"character\":%d}},\"newText\":",
              line, utf16_column(text, from), line, utf16_column(text, to));
    jb_string(&u->edits, replacement);
    jb_put(&u->edits, "}");
}

// `prefix` then exactly `name` and the line's end: where the name starts, or -1.
static int unity_names(const char *line, const char *prefix, const char *name)
{
    const char *p = line;
    while (*p == ' ') p++;
    const size_t n = strlen(prefix);
    if (strncmp(p, prefix, n) != 0) return -1;
    p += n;
    const size_t m = strlen(name);
    if (strncmp(p, name, m) != 0) return -1;
    const char *end = p + m;
    while (*end == ' ' || *end == '\r') end++;
    return *end ? -1 : (int)(p - line);
}

// The field keys in a values line (`values: a = 1, b = float3(1, 2, 3)`, plain or single-quoted) that are `field`.
static void unity_rename_keys(unity_rename *u, const int number, const char *line, const char *start)
{
    const char *p = start;
    const bool quoted = *p == '\'';
    if (quoted) p++;
    int depth = 0;
    char quote = 0;
    const char *segment = p;
    for (;; p++) {
        const char c = *p;
        if (quote && c) {
            if (c == '\\' && p[1]) p++;
            else if (c == quote) quote = 0;
            continue;
        }
        if (c == '"') quote = c;
        else if (c == '(' || c == '[' || c == '{') depth++;
        else if (c == ')' || c == ']' || c == '}') depth--;
        const bool end = !c || c == '\r' || (quoted && c == '\'' && p[1] != '\'');
        if (end || ((c == ',' || c == ';') && depth == 0)) {
            const char *key = segment;
            while (*key == ' ') key++;
            const char *eq = strchr(key, '=');
            if (eq && eq < p) {
                const char *key_end = eq;
                while (key_end > key && key_end[-1] == ' ') key_end--;
                if ((size_t)(key_end - key) == strlen(u->field) && strncmp(key, u->field, (size_t)(key_end - key)) == 0) {
                    unity_edit(u, number, line, (int)(key - line), (int)(key_end - line), u->new_field);
                }
            }
            if (end) break;
            segment = p + 1;
        }
    }
}

static void unity_rename_file(void *user, const char *path)
{
    unity_rename *u = user;
    char *data = unity_read(path);
    bool wanted = data && (strstr(data, UNITY_ENTITY_GUID) || strstr(data, "propertyPath: "));
    for (int i = 0; data && !wanted && i < u->guid_count; i++) wanted = strstr(data, u->guids[i]) != NULL;
    if (!wanted) {
        free(data);
        return;
    }
    jbuf text = {data, strlen(data), strlen(data) + 1};
    u->edits = (jbuf){0};
    u->edit_count = 0;
    char current[256] = ""; // The type of the TideEntity component whose entry the lines are in
    bool type_change = false; // The line before changed a component's type in a prefab instance
    int ours = -1;            // The document is an object of this renamed component
    int cls = 0;
    // The keys the lines are in, in one of its objects: each with its key's indent ("[]" a list's element)
    const char *stack[UNITY_PATH_MOST * 2];
    size_t stack_len[UNITY_PATH_MOST * 2];
    int indents[UNITY_PATH_MOST * 2];
    int depth = 0;
    char target_guid[33] = ""; // What the prefab instance's change the lines are in changes
    int64_t target = -1;
    int number = 0;
    for (char *line = text.data; line && *line; number++) {
        char *next = strchr(line, '\n');
        if (next) *next = '\0';
        int at;
        const char *p = line;
        while (*p == ' ') p++;
        if (strncmp(line, "--- !u!", 7) == 0) {
            cls = atoi(line + 7);
            ours = -1;
            depth = 0;
        } else if (cls == 114 && strncmp(line, "  m_Script: ", 12) == 0) {
            ours = unity_which(u, line);
            for (int k = 0; k < u->moved_count; k++) {
                const char *g = u->moved[k].which >= 0 ? strstr(line, u->moved[k].guid) : NULL;
                if (g) unity_edit(u, number, line, (int)(g - line), (int)(g - line) + 32, u->moved[k].new_guid);
            }
        } else if (ours >= 0 && u->moved_count && strncmp(line, "  m_EditorClassIdentifier: ", 27) == 0) {
            // `Tide.Game::Tide.Authoring.Combat.Health`: from where the old and new class names part
            const size_t len = strlen(line) - (line[strlen(line) - 1] == '\r' ? 1 : 0);
            for (int k = 0; k < u->moved_count; k++) {
                const unity_moved *m = &u->moved[k];
                const size_t n = strlen(m->cs);
                if (m->which != ours || len <= n || line[len - n - 1] != ':' || strncmp(line + len - n, m->cs, n) != 0) continue;
                size_t common = 0;
                while (m->cs[common] && m->cs[common] == m->new_cs[common]) common++;
                while (common > 0 && m->cs[common - 1] != '.') common--;
                unity_edit(u, number, line, (int)(len - n + common), (int)len, m->new_cs + common);
            }
        } else if (ours >= 0 && !u->moved_count && line[0] == ' ' && line[1] == ' ') {
            // One of its serialized fields, or a field of one: the keys it's in, by their indents
            const int indent = (int)(p - line);
            const bool item = p[0] == '-' && p[1] == ' ';
            const char *key = item ? p + 2 : p;
            while (*key == ' ') key++;
            const int key_indent = (int)(key - line);
            if (item) {
                while (depth > 0 && indents[depth - 1] > indent) depth--;
                if (depth < UNITY_PATH_MOST * 2) {
                    stack[depth] = "[]";
                    stack_len[depth] = 2;
                    indents[depth++] = indent + 1;
                }
            } else {
                while (depth > 0 && indents[depth - 1] >= key_indent) depth--;
            }
            size_t n = 0;
            while (isalnum((unsigned char)key[n]) || key[n] == '_' || (unsigned char)key[n] >= 0x80) n++;
            if (n && key[n] == ':' && depth < UNITY_PATH_MOST * 2) {
                stack[depth] = key;
                stack_len[depth] = n;
                indents[depth++] = key_indent;
                for (int i = 0; i < u->path_count; i++) {
                    const unity_path *up = &u->paths[i];
                    bool same = up->which == ours && up->count == depth;
                    for (int k = 0; same && k < depth; k++) {
                        same = strlen(up->segments[k]) == stack_len[k] && strncmp(up->segments[k], stack[k], stack_len[k]) == 0;
                    }
                    if (same) unity_edit(u, number, line, key_indent, key_indent + (int)n, u->new_key);
                }
            }
        }
        if (strncmp(p, "- target: ", 10) == 0) {
            unity_line_guid(p, target_guid);
            const char *id = strstr(p, "fileID: ");
            target = id ? strtoll(id + 8, NULL, 10) : -1;
        } else if (!u->moved_count && strncmp(p, "propertyPath: ", 14) == 0 && target >= 0 && u->path_count) {
            // A prefab instance's change of the field, or of what's in it (speed, speed.x, marks.Array.data[2],
            // holds.Array.data[0].mass): its segments, "Array.data[i]" one ("[]"), against each path
            const char *seg_at[UNITY_PATH_MOST * 2];
            size_t seg_len[UNITY_PATH_MOST * 2];
            int segs = 0;
            for (const char *at = p + 14; *at && *at != '\r' && segs < UNITY_PATH_MOST * 2;) {
                const char *end = at;
                while (*end && *end != '.' && *end != '\r') end++;
                if (strncmp(at, "Array.data[", 11) == 0 || (end - at == 5 && strncmp(at, "Array", 5) == 0 && strncmp(end, ".data[", 6) == 0)) {
                    const char *close = strchr(at, ']');
                    if (!close) break;
                    seg_at[segs] = "[]";
                    seg_len[segs++] = 2;
                    at = close + 1;
                    if (*at == '.') at++;
                    continue;
                }
                seg_at[segs] = at;
                seg_len[segs++] = (size_t)(end - at);
                at = *end == '.' ? end + 1 : end;
            }
            const int which = unity_component_of(u, target_guid[0] ? target_guid : "", target);
            for (int i = 0; which >= 0 && i < u->path_count; i++) {
                const unity_path *up = &u->paths[i];
                if (up->which != which || up->count > segs) continue;
                bool same = true;
                for (int k = 0; same && k < up->count; k++) {
                    same = strlen(up->segments[k]) == seg_len[k] && strncmp(up->segments[k], seg_at[k], seg_len[k]) == 0;
                }
                const char *key = seg_at[up->count - 1];
                if (same) unity_edit(u, number, line, (int)(key - line), (int)(key - line) + (int)seg_len[up->count - 1], u->new_key);
            }
        }
        if (strncmp(p, "- type: ", 8) == 0) {
            snprintf(current, sizeof current, "%s", p + 8);
            const size_t len = strlen(current);
            if (len && current[len - 1] == '\r') current[len - 1] = '\0';
            for (int k = 0; k < u->moved_count; k++) {
                if ((at = unity_names(line, "- type: ", u->moved[k].type)) >= 0) {
                    unity_edit(u, number, line, at, at + (int)strlen(u->moved[k].type), u->moved[k].new_type);
                }
            }
        } else if (!u->moved_count && u->type && strncmp(p, "values: ", 8) == 0 && strcmp(current, u->type) == 0) {
            unity_rename_keys(u, number, line, p + 8);
        } else if (u->moved_count && type_change) {
            for (int k = 0; k < u->moved_count; k++) {
                if ((at = unity_names(line, "value: ", u->moved[k].type)) >= 0) {
                    unity_edit(u, number, line, at, at + (int)strlen(u->moved[k].type), u->moved[k].new_type);
                }
            }
        }
        // A component's entry is its type's line and its values' after it
        if (strncmp(p, "- type: ", 8) != 0 && strncmp(p, "values: ", 8) != 0) current[0] = '\0';
        type_change = strncmp(p, "propertyPath: components.Array.data[", 36) == 0 && strstr(p, "].type") != NULL;
        line = next ? next + 1 : NULL;
    }
    if (u->edit_count) {
        jbuf uri = {0};
        jb_put(&uri, path[0] == '/' ? "file://" : "file:///");
        for (const char *c = path; *c; c++) {
            if (*c == ' ' || *c == '%' || *c == '#' || *c == '?') jb_printf(&uri, "%%%02X", (unsigned char)*c);
            else jb_putn(&uri, c, 1);
        }
        if ((*u->files_written)++) jb_put(u->out, ",");
        jb_string(u->out, uri.data);
        jb_put(u->out, ":[");
        jb_put(u->out, u->edits.data);
        jb_put(u->out, "]");
        jb_free(&uri);
    }
    jb_free(&u->edits);
    jb_free(&text);
}

// A field's key in Unity's YAML: its C# name as unity_code.c makes it (an identifier, a keyword's without its @),
// with _ after where it's a member of its class or struct, or its type's own name (`owner`'s C# name).
static void unity_key(const str name, const char *owner, char *out, const size_t size)
{
    jbuf k = {0};
    for (int i = 0; i < name.len; i++) {
        const char c = name.ptr[i];
        if (c == '?') jb_put(&k, "Optional");
        else if (isalnum((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) jb_putn(&k, &c, 1);
        else jb_put(&k, "_");
    }
    if (!k.data) jb_put(&k, "");
    if (!k.data[0] || isdigit((unsigned char)k.data[0])) {
        jbuf p = {0};
        jb_put(&p, "_");
        jb_put(&p, k.data);
        jb_free(&k);
        k = p;
    }
    static const char *const members[] = {"Value", "TideName", "ReadLive", "Pack", "From", "Tick", "Verified", "Target", "TargetEntity",
                                          "WriteAssets"};
    bool reserved = strcmp(k.data, owner) == 0;
    for (size_t i = 0; i < sizeof members / sizeof members[0]; i++) reserved |= strcmp(k.data, members[i]) == 0;
    snprintf(out, size, "%s%s", k.data, reserved ? "_" : "");
    jb_free(&k);
}

// A type's C# name, as its key's owner: its name without its namespace.
static void unity_owner(const decl *d, char *out, const size_t size)
{
    jbuf k = {0};
    for (int i = 0; i < d->name.len; i++) {
        const char c = d->name.ptr[i];
        if (isalnum((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80) jb_putn(&k, &c, 1);
        else jb_put(&k, "_");
    }
    snprintf(out, size, "%s", k.data ? k.data : "");
    jb_free(&k);
}

// Whether a component is one of the game's own in Unity (unity_code.c's `authored`).
static bool unity_authored(const decl *d)
{
    return d->kind == DECL_COMPONENT && !d->builtin && !d->is_local && !d->is_scene && d->unit
        && !(d->qualified.len > 12 && strncmp(d->qualified.ptr, "UnityEngine.", 12) == 0)
        && !(d->qualified.len == 9 && strncmp(d->qualified.ptr, "Transform", 9) == 0);
}

static int unity_guid_index(unity_rename *u, const decl *component)
{
    char name[256], guid[33];
    snprintf(name, sizeof name, STR_FMT, STR_ARG(component->qualified));
    unity_component_guid(name, guid);
    for (int i = 0; i < u->guid_count; i++) {
        if (strcmp(u->guids[i], guid) == 0) return i;
    }
    u->guids = realloc(u->guids, sizeof *u->guids * (size_t)(u->guid_count + 1));
    if (!u->guids) abort();
    memcpy(u->guids[u->guid_count], guid, 33);
    return u->guid_count++;
}

static void unity_add_path(unity_rename *u, const int which, char **segments, const int count)
{
    u->paths = realloc(u->paths, sizeof *u->paths * (size_t)(u->path_count + 1));
    if (!u->paths) abort();
    unity_path *up = &u->paths[u->path_count++];
    up->which = which;
    up->count = count;
    for (int i = 0; i < count; i++) {
        up->segments[i] = malloc(strlen(segments[i]) + 1);
        if (!up->segments[i]) abort();
        strcpy(up->segments[i], segments[i]);
    }
}

// Every place in `d`'s fields (a component's, or a struct's in one, at `segments`) where `owner`'s field `old_key`
// is: through structs, lists and arrays of them, as Unity serializes them.
static void unity_struct_paths(unity_rename *u, const int which, const decl *d, const decl *owner, const char *old_key,
                               char **segments, const int count)
{
    if (count + 3 > UNITY_PATH_MOST) return;
    char cls[256];
    unity_owner(d, cls, sizeof cls);
    for (int i = 0; i < d->fields.count; i++) {
        const field *f = &d->fields.items[i];
        if (f->is_local) continue;
        type t = f->type;
        char key[256];
        unity_key(f->name, cls, key, sizeof key);
        segments[count] = key;
        int n = count + 1;
        if ((t.kind == TY_LIST || t.kind == TY_ARRAY) && t.decl && t.decl->fields.count) {
            segments[n++] = "[]";
            t = t.decl->fields.items[0].type;
        }
        if (t.kind != TY_STRUCT || !t.decl) continue;
        if (t.decl == owner) {
            segments[n] = (char *)old_key;
            unity_add_path(u, which, segments, n + 1);
        } else {
            unity_struct_paths(u, which, t.decl, owner, old_key, segments, n);
        }
    }
}

// A C# class's whole name, as unity_code.c names it (unity_names.h): `Tide.Authoring.Combat.Health` of `Combat.Health`
static void unity_class_name(const char *qualified, char *out, const size_t size)
{
    const char *dot = strrchr(qualified, '.');
    char *space = dot ? unity_cs_namespace(qualified, (size_t)(dot - qualified)) : NULL;
    const char *last = dot ? dot + 1 : qualified;
    char *name = unity_cs_identifier(last, strlen(last));
    snprintf(out, size, "Tide.Authoring.%s%s%s", space ? space : "", space ? "." : "", name[0] == '@' ? name + 1 : name);
    free(space);
    free(name);
}

// A component the rename moves from `type` to `new_type`
static void unity_move(unity_rename *u, const decl *component, const char *type, const char *new_type)
{
    u->moved = realloc(u->moved, sizeof *u->moved * (size_t)(u->moved_count + 1));
    if (!u->moved) abort();
    unity_moved *m = &u->moved[u->moved_count++];
    memset(m, 0, sizeof *m);
    snprintf(m->type, sizeof m->type, "%s", type);
    snprintf(m->new_type, sizeof m->new_type, "%s", new_type);
    unity_component_guid(type, m->guid);
    unity_component_guid(new_type, m->new_guid);
    unity_class_name(type, m->cs, sizeof m->cs);
    unity_class_name(new_type, m->new_cs, sizeof m->new_cs);
    m->which = unity_authored(component) ? unity_guid_index(u, component) : -1;
}

static void unity_renames(const occurrence *target, const char *new_name, jbuf *out, int *files_written)
{
    const decl *component = NULL, *structure = NULL;
    const field *renamed = NULL;
    if (target->kind == OCC_TYPE && target->decl && target->decl->kind == DECL_COMPONENT) component = target->decl;
    if (target->kind == OCC_FIELD && target->field && target->decl && target->decl->kind == DECL_COMPONENT) {
        component = target->decl;
        renamed = target->field;
    }
    if (target->kind == OCC_FIELD && target->field && target->decl && target->decl->kind == DECL_STRUCT) {
        structure = target->decl;
        renamed = target->field;
    }
    if (!asset_roots.game_folder) return;
    // The Unity project the game's folder is in: the folder above it with ProjectSettings and Assets
    char project[1024];
    snprintf(project, sizeof project, "%s", asset_roots.game_folder);
    for (size_t len = strlen(project); len > 0;) {
        while (len > 0 && (project[len - 1] == '/' || project[len - 1] == '\\')) project[--len] = '\0';
        char probe[1100];
        snprintf(probe, sizeof probe, "%s/ProjectSettings/ProjectVersion.txt", project);
        if (folder_file_info(probe, NULL, NULL)) break;
        while (len > 0 && project[len - 1] != '/' && project[len - 1] != '\\') project[--len] = '\0';
        if (len == 0) return;
    }
    // The project's C#, which uses the game's types' C# twins (csharp.h)
    const decl *d = target->decl;
    const bool typed = d && (d->kind == DECL_COMPONENT || d->kind == DECL_SINGLETON || d->kind == DECL_STRUCT
                             || d->kind == DECL_EVENT || d->kind == DECL_INPUT || d->kind == DECL_ENUM);
    if (typed && (target->kind == OCC_TYPE || (target->kind == OCC_FIELD && target->field) || target->kind == OCC_ENUM_MEMBER)) {
        char qualified[512], old_name[256];
        snprintf(qualified, sizeof qualified, STR_FMT, STR_ARG(d->qualified));
        const str named = target->kind == OCC_FIELD ? target->field->name : target->name;
        snprintf(old_name, sizeof old_name, STR_FMT, STR_ARG(named));
        const csharp_what what = target->kind == OCC_TYPE ? CSHARP_TYPE : target->kind == OCC_FIELD ? CSHARP_FIELD : CSHARP_MEMBER;
        csharp_renames(project, what, qualified, what == CSHARP_TYPE ? NULL : old_name, new_name, out, files_written);
    }
    // A namespace's: every component in it moves, in the project's assets as in its C#
    char space[512] = "";
    if (target->kind == OCC_NAMESPACE && target->name.len) {
        snprintf(space, sizeof space, STR_FMT, STR_ARG(target->name));
        csharp_renames(project, CSHARP_NAMESPACE, space, NULL, new_name, out, files_written);
    }
    if (!component && !structure && !space[0]) return;
    unity_rename u = {0};
    u.out = out;
    u.files_written = files_written;
    u.new_field = new_name;
    char type[256] = "", field_name[256] = "";
    if (component && !renamed) {
        // A namespaced component keeps its namespace: only its own name changes
        char qualified[256], moved_to[256];
        snprintf(qualified, sizeof qualified, STR_FMT, STR_ARG(component->qualified));
        const char *dot = strrchr(qualified, '.');
        snprintf(moved_to, sizeof moved_to, "%.*s%s", dot ? (int)(dot - qualified + 1) : 0, qualified, new_name);
        unity_move(&u, component, qualified, moved_to);
    } else if (component) {
        snprintf(type, sizeof type, STR_FMT, STR_ARG(component->qualified));
        u.type = type;
        unity_guid_index(&u, component);
    }
    if (space[0]) {
        // Its parent's path and the new name
        const char *last = strrchr(space, '.');
        char to[512];
        snprintf(to, sizeof to, "%.*s%s", last ? (int)(last - space + 1) : 0, space, new_name);
        const size_t n = strlen(space);
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *c = A.prog->decls.items[i];
            if (c->kind != DECL_COMPONENT || c->builtin || c->is_scene || !c->unit) continue;
            char qualified[256], moved_to[256];
            snprintf(qualified, sizeof qualified, STR_FMT, STR_ARG(c->qualified));
            if (strncmp(qualified, space, n) != 0 || qualified[n] != '.') continue;
            snprintf(moved_to, sizeof moved_to, "%s%s", to, qualified + n);
            unity_move(&u, c, qualified, moved_to);
        }
        if (!u.moved_count) return;
    }
    if (renamed) snprintf(field_name, sizeof field_name, STR_FMT, STR_ARG(renamed->name));
    u.field = field_name;
    if (renamed) {
        const decl *owner = component ? component : structure;
        char cls[256], old_key[256];
        unity_owner(owner, cls, sizeof cls);
        unity_key(renamed->name, cls, old_key, sizeof old_key);
        unity_key(str_from(new_name), cls, u.new_key, sizeof u.new_key);
        char *segments[UNITY_PATH_MOST];
        if (component) {
            segments[0] = old_key;
            unity_add_path(&u, 0, segments, 1);
        } else {
            for (int i = 0; i < A.prog->decls.count; i++) {
                const decl *c = A.prog->decls.items[i];
                if (!unity_authored(c)) continue;
                const int before = u.path_count;
                unity_struct_paths(&u, u.guid_count, c, structure, old_key, segments, 0);
                if (u.path_count > before) {
                    const int which = unity_guid_index(&u, c);
                    for (int k = before; k < u.path_count; k++) u.paths[k].which = which;
                }
            }
            if (!u.path_count) return;
        }
    }
    char assets[1100];
    snprintf(assets, sizeof assets, "%s/Assets/", project);
    folder_find(assets, ".meta", unity_index_meta, &u);
    folder_find(assets, ".prefab", unity_rename_file, &u);
    folder_find(assets, ".unity", unity_rename_file, &u);
    for (int i = 0; i < u.asset_count; i++) {
        free(u.assets[i].path);
        free(u.assets[i].ids);
    }
    free(u.assets);
    for (int i = 0; i < u.path_count; i++) {
        for (int k = 0; k < u.paths[i].count; k++) free(u.paths[i].segments[k]);
    }
    free(u.paths);
    free(u.guids);
    free(u.moved);
}

// ---------------------------------------------------------------------------
// Signature help: the parameters of the call being typed

typedef struct signature_list {
    jbuf *out;
    int arg;          // The argument the cursor is in
    int active;       // The first signature with enough parameters, or -1
    int active_param; // Its parameter under the cursor
    int shown;
    str named;        // The name that argument is written with, `crit` in `crit: true`, or empty: its parameter is the one named so
    bool picked;      // The next signature is the one the call means, whichever came before
} signature_list;

// The parameters in a signature's label, "Name(float2 center, float radius = 1)":
// where each starts and ends, apart from the commas and parentheses of a
// default's own, a generic type's, and text's. The spans grow with the label;
// a count of -1 says it has no complete parameter list.
static label_spans label_split(const char *label)
{
    label_spans spans = {0};
    const char *open = strchr(label, '(');
    if (!open) return (label_spans){.count = -1};
    int depth = 0;
    int angle = 0;
    bool in_default = false;
    const char *start = open + 1;
    for (const char *p = open + 1; *p; p++) {
        const char ch = *p;
        if (ch == '"') { // Text, as a default
            for (p++; *p && *p != '"'; p++) {
                if (*p == '\\' && p[1]) p++;
            }
            if (!*p) return (label_spans){.count = -1};
        } else if (ch == '(' || ch == '[' || ch == '{') {
            depth++;
        } else if ((ch == ')' || ch == ']' || ch == '}') && depth > 0) {
            depth--;
        } else if (ch == '<' && !in_default) {
            angle++;
        } else if (ch == '>' && !in_default && angle > 0) {
            angle--;
        } else if (ch == '=' && depth == 0) {
            in_default = true;
        } else if ((ch == ',' || ch == ')') && depth == 0 && angle == 0) {
            if (p > start) {
                const label_span span = {(int)(start - label), (int)(p - label)};
                vec_push(spans, span);
            }
            if (ch == ')') return spans;
            start = p + 1;
            while (*start == ' ') start++;
            in_default = false;
        }
    }
    return (label_spans){.count = -1};
}

static void add_signature(signature_list *s, const char *label, const char *doc)
{
    const label_spans spans = label_split(label);
    const int params = spans.count;
    if (params < 0) return;
    const bool variadic = strstr(label, "...") != NULL;
    // The parameter the cursor's argument goes to: by its place, or by the name it's written with
    int at = variadic && s->arg >= params ? params - 1 : s->arg;
    bool takes = variadic || params > s->arg;
    if (s->named.len > 0) {
        takes = false;
        for (int i = 0; i < params && !takes; i++) {
            const char *end = label + spans.items[i].end;
            const char *value = strstr(label + spans.items[i].start, " = ");
            if (value && value < end) end = value;
            const char *name = end;
            while (name > label + spans.items[i].start && name[-1] != ' ') name--;
            if (end - name == s->named.len && memcmp(name, s->named.ptr, (size_t)s->named.len) == 0) {
                takes = true;
                at = i;
            }
        }
    }
    if ((s->active < 0 || s->picked) && takes) {
        s->active = s->shown;
        s->active_param = at;
    }
    s->picked = false;

    if (s->shown++) jb_put(s->out, ",");
    jb_put(s->out, "{\"label\":");
    jb_string(s->out, label);
    if (doc) {
        jb_put(s->out, ",\"documentation\":{\"kind\":\"markdown\",\"value\":");
        jb_string(s->out, doc);
        jb_put(s->out, "}");
    }
    jb_put(s->out, ",\"parameters\":[");
    for (int i = 0; i < params; i++) {
        jb_printf(s->out, "%s{\"label\":[%d,%d]}", i ? "," : "", spans.items[i].start, spans.items[i].end);
    }
    jb_put(s->out, "]}");
}

static void visit_signature(void *user, const char *label, const char *doc)
{
    add_signature(user, label, doc);
}

// Constructors and other calls that aren't in the built-in function table.
static const struct {
    const char *name;
    const char *forms[4];
    const char *doc;
} call_forms[] = {
    {"byte", {"byte(int value)", "byte(long value)", "byte(float value)"}, "Keeps an integer's low 8 bits. "
                                                                       "A float first converts with int(x), then keeps its low 8 bits."},
    {"char", {"char(int code)"}, "The character with that code point, or `'\\0'`, which is no character, for a number none has: "
                                 "under 0, past 0x10FFFF, or half of a UTF-16 pair."},
    {"int", {"int(float value)", "int(long value)", "int(char character)"},
     "From a float: truncates toward zero and saturates at the int range; NaN gives 0. From a long: its low 32 bits. From a char: "
     "its code point."},
    {"long", {"long(float value)", "long(int value)"}, "From a float: truncates toward zero and saturates at the long range; NaN gives 0. "
                                                     "An int converts by itself."},
    {"float", {"float(int value)", "float(long value)", "float(double value)"}, "A long rounds to the nearest float."},
    {"int2", {"int2(int x, int y)", "int2(int value)", "int2(float2 value)"}, NULL},
    {"int3", {"int3(int x, int y, int z)", "int3(int2 xy, int z)", "int3(int value)"}, NULL},
    {"int4", {"int4(int x, int y, int z, int w)", "int4(int3 xyz, int w)", "int4(int value)"}, NULL},
    {"float2", {"float2(float x, float y)", "float2(float value)", "float2(int2 value)"}, NULL},
    {"float3", {"float3(float x, float y, float z)", "float3(float2 xy, float z)", "float3(float value)"}, NULL},
    {"float4", {"float4(float x, float y, float z, float w)", "float4(float3 xyz, float w)", "float4(float value)"}, NULL},
    {"double", {"double(float value)", "double(int value)", "double(long value)"}, "Widens a number to binary64. Use a d-suffixed literal to retain decimal precision before conversion."},
    {"double2", {"double2(double x, double y)", "double2(double value)", "double2(float2 value)", "double2(int2 value)"}, NULL},
    {"double3", {"double3(double x, double y, double z)", "double3(double2 xy, double z)", "double3(double value)", "double3(float3 value)"}, NULL},
    {"double4", {"double4(double x, double y, double z, double w)", "double4(double3 xyz, double w)", "double4(double value)", "double4(float4 value)"}, NULL},
    {"double2x2", {"double2x2(double2 c0, double2 c1)", "double2x2(float2x2 matrix)"}, "Columns, or numbers row by row. A float matrix widens implicitly."},
    {"double3x3", {"double3x3(double3 c0, double3 c1, double3 c2)", "double3x3(float3x3 matrix)"}, "Columns, or numbers row by row. A float matrix widens implicitly."},
    {"double4x4", {"double4x4(double4 c0, double4 c1, double4 c2, double4 c3)", "double4x4(float4x4 matrix)"}, "Columns, or numbers row by row. A float matrix widens implicitly."},
    {"quaternion", {"quaternion(float x, float y, float z, float w)", "quaternion(float4 value)", "quaternion(float3x3 rotation)"}, NULL},
    {"float2x2", {"float2x2(float2 c0, float2 c1)", "float2x2(float m00, float m01, float m10, float m11)"}, "Columns, or numbers row by row."},
    {"float3x3", {"float3x3(float3 c0, float3 c1, float3 c2)", "float3x3(quaternion rotation)"}, NULL},
    {"float4x4", {"float4x4(float4 c0, float4 c1, float4 c2, float4 c3)", "float4x4(float3x3 rotation, float3 translation)"}, NULL},
    {"Color", {"Color(float r, float g, float b)", "Color(float r, float g, float b, float a)",
               "Color(float2 rg, float b)", "Color(float3 rgb, float a = 1)"},
     "Channels from 0 to 1. Any mix of numbers and vectors totaling 3 or 4 channels, in order. "
     "Three channels have alpha 1; four supply it. Ints and int vectors widen to floats."},
    {"Rect", {"Rect(float x, float y, float width, float height)"}, "From the top left of the screen, y down, in GUI units."},
    {"RenderTarget", {"RenderTarget(float width, float height)", "RenderTarget(float width, float height, float pixelsPerUnit)",
                      "RenderTarget(float width, float height, Format formats...)",
                      "RenderTarget(float width, float height, float pixelsPerUnit, Format formats...)"},
     "Creates a local image of a positive size in logical pixels, like the window's. Its image has the display's pixels in each, so it's as sharp as the window, or `pixelsPerUnit` of them: with 1, exactly `width` by `height` pixels on any display. It holds one color image beside its depth, or what its formats say, one for each color image, four at the most: `Format.Rgba8` is 4 bytes a pixel and `Format.Rgba16f` four floats, which keep any number. A frag's outputs go to them in order, with Color, float, float2, float4 and int matched to the image's format, and `target.colors[1]` reads the second. `Format.Depth`, by itself, is depth alone, for a pass whose depth a frag reads afterwards (`target.depth`). Last, by name, its samples: `RenderTarget(width, height, samples: 4)` draws each pixel with 4 samples (1, 2, 4 or 8; a device with fewer draws it with what it has), which smooths the edges of the triangles drawn into it, for that many times the memory; its color is read as any target's, and its depth can be read afterwards. Color and depth persist until cleared; copies share it. Dispose it when finished. `RenderTarget.Window()` is one that's always the window's size."},
    {"Cubemap", {"Cubemap(float size)", "Cubemap(float size, Format format)"},
     "A Cubemap that's drawn into: six square images of `size` pixels a side, each a destination, `cube.faces[0]` "
     "to `cube.faces[5]` in the order +x, -x, +y, -y, +z, -z, with depth of its own, and all six what a frag "
     "reads by a direction, `cube.Sample(direction)`. A face is what a camera at the cube's middle sees along "
     "its axis with a field of view of 90. Its faces hold `Format.Rgba8`, or another format: `Format.Rgba16f`, floats "
     "that keep any number, a number format, or `Format.Depth`, six faces of depth alone that a frag reads through "
     "`cube.depth` (a lamp's shadows every way). It starts black, its depth far; copies share it, and `Dispose()` lets it go."},
    {"Texture3D", {"Texture3D(int3 size)", "Texture3D(int3 size, Format format)"},
     "Creates a machine-local volume of the given size in texels. Rgba8 by default; Rgba16f, R32f, Rgba32f and R32i are portable writable formats. Typed Raw fields read their numbers at the nearest cell, or blended across all three axes with Filter.Bilinear (an int volume nearest only); a volume has no mipmaps. Fill it with a compute kernel."},
    {"TextureArray", {"TextureArray(float width, float height, int layers)",
                      "TextureArray(float width, float height, int layers, float pixelsPerUnit)",
                      "TextureArray(float width, float height, int layers, Format format)",
                      "TextureArray(float width, float height, int layers, float pixelsPerUnit, Format format)"},
     "A TextureArray that's drawn into: `layers` images of one size, 1 to 256, in logical pixels like a "
     "RenderTarget's, or `pixelsPerUnit` of them a unit. Each layer is a destination, `array.layers[0]` the first, "
     "with depth of its own, `array.depth`, and all of them what a frag reads by a uv and a layer, "
     "`array.Sample(uv, layer)`. Its layers hold `Format.Rgba8`, `Format.Rgba16f`, floats that keep any number, a "
     "number format (R8 to R32i, read through a `[Raw(T)]` field), or "
     "`Format.Depth`, depth alone, as shadow cascades want: `TextureArray(2048, 2048, 3, 1, Format.Depth)`. It "
     "starts empty; copies share it, and `Dispose()` lets it go."},
    {"PlayerID", {"PlayerID(int index)"}, "A player by index, for local play and tests."},
    {"Random", {"Random(long seed)"}, RANDOM_SEEDED_DOC},
    {"Spawn", {"Spawn(components...)"}, "Creates an entity with these components. It's added at the end of the tick."},
    {"Send", {"Send(event)"}, "Sends an event to the whole world, handled at the end of the tick."},
    {"defined", {"defined(NAME) -> bool"}, DEFINED_DOC},
    {"define", {"define(NAME, default)"}, DEFINE_DOC},
    {"Grid2", {"Grid2(int width = 0, int height = 0)"}, GRID_SIZE_DOC},
    {"Grid3", {"Grid3(int width = 0, int height = 0, int depth = 0)"}, GRID_SIZE_DOC},
};

// The type of what's before the dot at token `dot`, from what's written
// there: `this`, text, or names like unit.stats. TY_ERROR for anything else.
static type receiver_type(const int dot, const loc at)
{
    if (dot < 1) return (type){TY_ERROR, NULL};
    const token *before = &DOC->toks[dot - 1];
    if (before->kind == T_STRING) return (type){TY_STRING, NULL};
    if ((before->kind == T_INTERP || before->kind == T_INTERP_PART) && before->text.ptr[before->text.len - 1] == '"') {
        return (type){TY_STRING, NULL};
    }
    const scope sc = scope_at(at);
    if (before->kind == T_THIS) return this_type(&sc);
    int first = dot - 1;
    while (first >= 2 && DOC->toks[first - 1].kind == T_DOT && DOC->toks[first - 2].kind == T_IDENT) first -= 2;
    if (DOC->toks[first].kind != T_IDENT) return (type){TY_ERROR, NULL};
    const param *ignored;
    type t = name_type(&sc, DOC->toks[first].text, &ignored);
    if (t.kind == TY_ERROR) t = loop_variable_type(&sc, first);
    if (t.kind == TY_ERROR) t = out_variable_type(first, at);
    for (int k = first + 2; k < dot && t.kind != TY_ERROR; k += 2) t = member_type(t, DOC->toks[k].text);
    if (t.kind == TY_ERROR) {
        const token *last = &DOC->toks[dot - 1];
        const str written = {DOC->toks[first].text.ptr, (int)(last->text.ptr + last->text.len - DOC->toks[first].text.ptr)};
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind == DECL_ASSET && (str_eq_c(written, name_for(d)) || str_eq(written, d->qualified))) return d->return_type;
        }
    }
    return t;
}

// The token that closes the type the '<' at token `i` opens after a method's
// name, as in world.Get<Health>(e): a name, maybe qualified, then '>' and the
// call's '('. -1 where the '<' compares.
static int type_argument_close(const int i)
{
    if (i < 2 || DOC->toks[i].kind != T_LT || DOC->toks[i - 1].kind != T_IDENT || DOC->toks[i - 2].kind != T_DOT) return -1;
    int k = i + 1;
    if (k >= DOC->tok_count || DOC->toks[k].kind != T_IDENT) return -1;
    k++;
    while (k + 1 < DOC->tok_count && DOC->toks[k].kind == T_DOT && DOC->toks[k + 1].kind == T_IDENT) k += 2;
    if (k + 1 >= DOC->tok_count || DOC->toks[k].kind != T_GT || DOC->toks[k + 1].kind != T_LPAREN) return -1;
    return k;
}

// The '<' that the '>' at token `i` closes, if they hold a method's type, or -1.
// The type can take types of its own, as in Json.Read<List<Score>>(text),
// whose last '>' is half of a '>>': then the '<' is the one after a method's name.
static int type_argument_open(const int i)
{
    if (i < 0 || (DOC->toks[i].kind != T_GT && DOC->toks[i].kind != T_SHR)) return -1;
    int k = i - 1;
    while (k > 0 && (DOC->toks[k].kind == T_IDENT || DOC->toks[k].kind == T_DOT)) k--;
    if (DOC->toks[i].kind == T_GT && k > 0 && type_argument_close(k) == i) return k;
    int depth = DOC->toks[i].kind == T_SHR ? 2 : 1;
    for (k = i - 1; k > 2; k--) {
        const tok_kind kind = DOC->toks[k].kind;
        if (kind == T_GT) depth++;
        else if (kind == T_SHR) depth += 2;
        else if (kind == T_LT && --depth == 0) break;
        else if (kind != T_LT && kind != T_IDENT && kind != T_DOT && kind != T_COMMA) return -1;
    }
    return k > 2 && depth == 0 && DOC->toks[k - 1].kind == T_IDENT && DOC->toks[k - 2].kind == T_DOT ? k : -1;
}

// The component written between the '<' at token `open` and the '>' at
// `close`, as the document names it, or NULL.
static const decl *component_written(const int open, const int close)
{
    sb written = {0};
    for (int k = open + 1; k < close; k++) sb_printf(&written, STR_FMT, STR_ARG(DOC->toks[k].text));
    for (int i = 0; written.len > 0 && i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_COMPONENT) continue;
        if (strcmp(name_for(d), written.data) == 0 || str_eq_c(d->qualified, written.data)) return d;
    }
    return NULL;
}

// A signature's parameters, from its label as add_signature reads them: each
// a type and a name ("float2 center"), or only a name ("x" in Math.Clamp).
typedef struct label_params {
    str *types;
    str *names;
    int count; // -1 for a label that takes any number, like "Spawn(components...)"
} label_params;

static void parse_label(const char *label, label_params *out)
{
    out->count = 0;
    const label_spans spans = label_split(label);
    const int count = spans.count;
    if (count < 0) return;
    if (strstr(label, "...")) {
        out->count = -1;
        return;
    }
    out->types = arena_alloc(sizeof(str) * (size_t)count);
    out->names = arena_alloc(sizeof(str) * (size_t)count);
    for (int i = 0; i < count; i++) {
        const char *p = label + spans.items[i].start;
        const char *end = label + spans.items[i].end;
        const char *value = strstr(p, " = "); // "bool overwrite = false": the default isn't the name
        if (value && value < end) end = value;
        const char *name = end; // The last word, and the one before it: "mut float value"
        while (name > p && name[-1] != ' ') name--;
        const char *type_end = name > p ? name - 1 : p;
        const char *type_start = type_end;
        while (type_start > p && type_start[-1] != ' ') type_start--;
        out->names[out->count] = (str){name, (int)(end - name)};
        out->types[out->count] = (str){type_start, (int)(type_end - type_start)};
        out->count++;
    }
    // A GUI container's block isn't an argument
    if (out->count > 0 && str_eq_c(out->types[out->count - 1], "Block")) out->count--;
}

// Whether a checked call's argument `k` goes to a parameter of type `type_text`:
// the type the call converted it to, if it says, or else one it can take.
static bool param_fits(const str type_text, const expr *call, const int k)
{
    type want;
    if (type_text.len == 0) return true;
    if (str_eq_c(type_text, "string")) want = (type){TY_STRING, NULL};
    else if (!builtin_type_named(type_text, &want)) return true; // Anchor, or a list's element: nothing to tell apart
    if (call->arg_want.count > k) return call->arg_want.items[k].kind == want.kind;
    return type_assignable(want, call->args.items[k]->type);
}

typedef struct label_list {
    VEC(const char *) labels;
} label_list;

static void collect_label(void *user, const char *label, const char *doc)
{
    (void)doc;
    vec_push(((label_list *)user)->labels, label);
}

// Draw.Mesh's two forms, a 2D mesh's and a 3D one's, with what may follow
// their lists in brackets. The built-in signatures (builtins.c) are those of
// a List<Vertex> and a List<Vertex3> with no vert and no frag; the checker
// takes the rest itself (check_mesh_draw).
static const char *const mesh_labels[2] = {
    "Draw.Mesh(vertices, indices[, texture[, filter[, wrap]]...][, vert][, frag][, values])",
    "Draw.Mesh(vertices, indices, transform[, texture[, filter[, wrap]]...][, vert][, frag][, values][, lod: multiplier])",
};

static const char *const instanced_labels[2] = {
    "Draw.Instanced(vertices, indices, instances[, texture[, filter[, wrap]]...][, vert][, frag][, values])",
    "Draw.Instanced(vertices, indices, instances[, texture[, filter[, wrap]]...][, vert][, frag][, values][, lod: multiplier])",
};

// ...and the forms a Mesh asset is drawn by: the Mesh where its vertices and its indices go.
static const char *const whole_mesh_label = "Draw.Mesh(mesh, transform[, texture[, filter[, wrap]]...][, vert][, frag][, values][, lod: multiplier])";
static const char *const whole_instanced_label = "Draw.Instanced(mesh, instances[, texture[, filter[, wrap]]...][, vert][, frag][, values][, lod: multiplier])";
static const char *const skinned_mesh_label = "Draw.SkinnedMesh(mesh, transform[, pose][, texture[, filter[, wrap]]...][, vert][, frag][, values][, lod: multiplier])";

// Each of its parameters: what it's called in those, and what it takes, in a
// 2D mesh and, where that differs, in a 3D one.
static const struct {
    const char *name;
    const char *doc[2];
} mesh_params[MESH_PARAMS] = {
    [MESH_VERTICES] = {"vertices",
                       {"The mesh's corners: a `List<Vertex>`, or a list of a struct of the game's with a `float2 position`.",
                        "The mesh's corners: a `List<Vertex3>`, or a list of a struct of the game's with a `float3 position`."}},
    [MESH_INDICES] = {"indices", {"A `List<int>`: three for each triangle, places in `vertices`."}},
    [MESH_TRANSFORM] = {"transform", {"A `float4x4`: where the mesh is in the world."}},
    [MESH_TEXTURE] = {"texture",
                      {"A `Texture`, read at each corner's `uv`: an asset's, a render target's color, or a `Grid2<Color>` or "
                       "`Grid2<float>`, which is one here. A frag's and a vert's Texture parameters receive the textures a draw "
                       "gives, in order: the frag's first, then the vert's own; a filter and a wrap after one are its alone."}},
    [MESH_FILTER] = {"filter", {"How the texture is read between cells, `Filter.Bilinear`, `Filter.Point`, `Filter.Trilinear` or `Filter.Anisotropic`: the texture's own "
                                "where the draw leaves it out."}},
    [MESH_WRAP] = {"wrap",
                   {"What a `uv` past 0 or 1 reads, written after the filter: the cells at the texture's edge (`Wrap.Clamp`), "
                    "the texture again (`Wrap.Repeat`), or again the other way round each time (`Wrap.Mirror`). The "
                    "texture's own where the draw leaves it out."}},
    [MESH_VERT] = {"vert", {"A vert, by name: it runs on the GPU for each vertex, and changes it in place."}},
    [MESH_FRAG] = {"frag", {"A frag, by name: it runs on the GPU for each pixel, and writes its color."}},
    [MESH_INSTANCES] = {"instances",
                        {"A List<T> of instance structs, one for each mesh. A vert or frag reads each through a read-only T parameter.",
                         "A List<float4x4> of transforms, or a List<T> of instance structs. A struct's float4x4 transform places "
                         "the mesh; without one, it uses the identity. With a SkinnedMesh<V>, an optional Pose pose field "
                         "animates each instance; without it the model uses authored rest. Invalid poses skip their item."}},
    [MESH_VALUES] = {"values",
                     {"A struct's value, after the vert and the frag: they read it through a read-only parameter of its type. "
                      "It's sent once for the draw, and only the fields they read."}},
    [MESH_WHOLE] = {"mesh", {"A `Mesh<V>`: its vertices and its indices as one, an asset's like `asset Mesh<Corner> tree = "
                             "\"art/tree.glb\";` or one the game made, `Mesh(vertices, indices)`. Instanced also accepts a "
                             "`SkinnedMesh<V>`. A vert and a frag take its vertex struct, V."}},
    [MESH_SKINNED] = {"mesh", {"An immutable `SkinnedMesh<V>` model. A vert and a frag take its ordinary vertex struct, V."}},
    [MESH_POSE] = {"pose", {"An optional Pose: skinning applies its transforms before the user vertex stage. Omit it to draw the model's authored rest pose."}},
    [MESH_LOD] = {"lod", {"Written last, by name: `lod: 1` gives a mesh the game makes levels of detail, made in the background "
                          "and kept by what's in the mesh; until they're there it draws whole. The number multiplies the "
                          "pixels a level may be off by, as `[LOD(2)]` does on an asset. 3D meshes and models with bones, whose bones are weighed."}},
};

// The engine's forms of a call, by its owner's name and its own (Scene.Load, Json.Read, Draw.Circle), or by its
// name alone (float3, Spawn): each one it could mean, for a call the checker couldn't take
static void forms_by_name(const str owner, const str name, label_list *list)
{
    if (!owner.len) {
        for (size_t i = 0; i < sizeof call_forms / sizeof call_forms[0]; i++) {
            if (!str_eq_c(name, call_forms[i].name)) continue;
            for (int f = 0; f < 4 && call_forms[i].forms[f]; f++) vec_push(list->labels, call_forms[i].forms[f]);
        }
        return;
    }
    builtin_signatures(owner, name, collect_label, list);
    static const struct {
        const char *owner;
        const method_form *forms;
        size_t count;
    } tables[] = {
#define TABLE(owner, forms) {owner, forms, sizeof forms / sizeof forms[0]}
        TABLE("Scene", scene_calls),
        TABLE("Session", session_calls),
        TABLE("Json", json_calls),
        TABLE("HumanoidRig", humanoid_rig_calls),
        TABLE("RetargetMap", retarget_map_calls),
        TABLE("Audience", audience_static_calls),
        TABLE("Visibility", visibility_static_calls),
        TABLE("Storage", storage_calls),
        TABLE("Storage", storage_awaited_calls),
        TABLE("Wait", wait_calls),
        TABLE("Entity", entity_calls),
        TABLE("LocalEntity", entity_calls),
#undef TABLE
    };
    for (size_t t = 0; t < sizeof tables / sizeof tables[0]; t++) {
        if (!str_eq_c(owner, tables[t].owner)) continue;
        for (size_t i = 0; i < tables[t].count; i++) {
            if (str_eq_c(name, tables[t].forms[i].name)) vec_push(list->labels, tables[t].forms[i].form);
        }
    }
    if (str_eq_c(owner, "string") && str_eq_c(name, "FromBytes")) vec_push(list->labels, FROM_BYTES_FORM);
    if (str_eq_c(owner, "Clipboard") && str_eq_c(name, "Copy")) vec_push(list->labels, CLIPBOARD_COPY_FORM);
    if (str_eq_c(owner, "GPU") && str_eq_c(name, "Run")) vec_push(list->labels, "GPU.Run(kernel, over[, values])");
    if (str_eq_c(owner, "Draw") && str_eq_c(name, "Blit")) vec_push(list->labels, BLIT_FORM);
}

// A form as a call writes it: leaving out every part in brackets, or (`all`) with every one of them
// ("Scene.IsPrepared(scene[, player])" is "Scene.IsPrepared(scene)", or "Scene.IsPrepared(scene, player)"), and a
// parameter of any number ("components...") as a parameter of that name. Returns that one's place, or -1.
static int label_without_brackets(const char *label, const bool all, sb *out)
{
    int skipping = 0, depth = 0, commas = 0, variadic = -1;
    bool inside = false;
    for (const char *p = label; *p; p++) {
        if (*p == '[') {
            if (!all) skipping++;
            continue;
        }
        if (*p == ']') {
            if (!all && skipping) skipping--;
            continue;
        }
        if (skipping) continue;
        if (p[0] == '.' && p[1] == '.' && p[2] == '.') {
            if (variadic < 0) variadic = commas;
            p += 2;
            continue;
        }
        if (*p == '(' && !inside) inside = true;
        else if (inside && (*p == '<' || *p == '(')) depth++;
        else if (inside && (*p == '>' || *p == ')') && depth) depth--;
        else if (inside && *p == ',' && !depth) commas++;
        sb_putn(out, p, 1);
    }
    return variadic;
}

enum { MOST_FORM_PARAMS = 32 };

// How many of a form's parameters every call writes: not one with a default, nor a GUI container's block
static int required_params(const char *plain)
{
    const label_spans spans = label_split(plain);
    int required = 0;
    for (int i = 0; i < spans.count; i++) {
        const char *start = plain + spans.items[i].start, *end = plain + spans.items[i].end;
        const char *value = strstr(start, " = ");
        if ((value && value < end) || strncmp(start, "Block ", 6) == 0) continue;
        required++;
    }
    return required;
}

// Of a call the checker couldn't take, as an editor's call with an input not
// wired yet is (quaternion.Euler(_graphHole)): the engine's form with as many
// parameters as it has arguments, of the types its checked arguments have, else
// one whose last ones it leaves out. Its parameters' names, and each one's type
// (`types`, when not NULL): the one every form that fits takes there, or those
// they take between bars ("float2|float3|float4"), or none when one takes anything;
// "component", "event" or "scene" for one that takes the game's declaration of that kind.
// The parameters a call can leave out (`seed = 0`, `[, player]`) are among them, and
// `rest`, when not NULL, is the name of one that takes any number, or empty.
static int unresolved_param_names(const expr *call, str *names, str *types, str *rest, const int max)
{
    if (rest) *rest = (str){"", 0};
    label_list forms = {0};
    const bool owned = call->kind == E_METHOD && call->object && call->object->kind == E_NAME; // quaternion.Euler(...)
    if (owned) forms_by_name(call->object->name, call->name, &forms);
    // A method of a value, by its type: this.Send(...), an entity's (`this` is the entity code runs for)
    if (!forms.labels.count && call->kind == E_METHOD && call->object) {
        const type t = call->object->type;
        const char *of = call->object->kind == E_THIS && (t.kind == TY_ERROR || t.kind == TY_VOID) ? "Entity"
                       : t.kind == TY_ENTITY ? "Entity" : t.kind == TY_LOCAL_ENTITY ? "LocalEntity" : NULL;
        if (of) forms_by_name((str){of, (int)strlen(of)}, call->name, &forms);
    }
    else if (call->kind == E_CALL && !call->object) forms_by_name((str){"", 0}, call->name, &forms); // float3(...)
    // Each form as calls write it: without the parts in brackets, and with them
    label_list list = {0};
    VEC(int) variadics = {0};
    VEC(int) required = {0}; // What a call of each writes: the parameters outside its brackets with no default
    for (int i = 0; i < forms.labels.count; i++) {
        const char *label = forms.labels.items[i];
        int written = 0;
        for (int all = 0; all < (strchr(label, '[') ? 2 : 1); all++) {
            sb plain = {0};
            const int variadic = label_without_brackets(label, all, &plain);
            if (!all) written = required_params(plain.data);
            vec_push(list.labels, plain.data);
            vec_push(variadics, variadic);
            vec_push(required, written);
        }
    }
    // Math's functions of any number, vector or colour (Abs, Lerp) say no type: it's any of those
    static const char *const numbers = "float|float2|float3|float4|int2|int3|int4|double|double2|double3|double4|Color";
    const bool math = owned && str_eq_c(call->object->name, "Math");
    const int argc = call->args.count;
    const int most = max < MOST_FORM_PARAMS ? max : MOST_FORM_PARAMS;
    for (int exact = 1; exact >= 0; exact--) {
        int count = 0;
        bool any = false;
        sb alternatives[MOST_FORM_PARAMS] = {{0}};
        bool anything[MOST_FORM_PARAMS] = {0}; // A form that fits takes anything there
        for (int i = 0; i < list.labels.count; i++) {
            label_params params;
            parse_label(list.labels.items[i], &params);
            if (params.count < 0) continue;
            const int variadic = variadics.items[i];
            const int least = required.items[i] < params.count ? required.items[i] : params.count;
            // A parameter of any number takes the arguments past the others', or none of them; a form fits as many
            // arguments as it has parameters, down to those every call writes
            const bool counted = variadic >= 0 ? (exact ? argc >= params.count - 1 : argc < params.count - 1)
                               : exact ? least <= argc && argc <= params.count : params.count > argc;
            bool fits = counted;
            for (int k = 0; fits && k < argc; k++) {
                const int param = variadic >= 0 && k >= variadic ? variadic : k;
                if (param >= params.count) break;
                fits = call->args.items[k]->type.kind == TY_ERROR || param_fits(params.types[param], call, k);
            }
            if (!fits) continue;
            const int shown = variadic >= 0 && argc > params.count ? argc : params.count;
            for (int k = 0; k < shown && k < most; k++) {
                const int param = variadic >= 0 && k >= variadic ? variadic : k;
                str type_text = params.types[param];
                if (!type_text.len && math) type_text = str_from(numbers);
                // Spawn's, Send's and Scene's say what they take by their names: what kind of the game's declarations
                if (!type_text.len) {
                    const str n = params.names[param];
                    type_text = str_eq_c(n, "components") ? str_from("component") : str_eq_c(n, "event") ? str_from("event")
                              : str_eq_c(n, "scene") ? str_from("scene") : type_text;
                }
                if (k >= count) { // The first form that has this parameter names it
                    names[k] = params.names[param];
                    if (type_text.len) sb_putn(&alternatives[k], type_text.ptr, (size_t)type_text.len);
                    else anything[k] = true;
                    continue;
                }
                if (!type_text.len) {
                    anything[k] = true;
                    continue;
                }
                // Another form's type there, each once
                bool known = false;
                for (const char *at = alternatives[k].data; at && *at && !known;) {
                    const char *bar = strchr(at, '|');
                    const size_t n = bar ? (size_t)(bar - at) : strlen(at);
                    known = n == (size_t)type_text.len && memcmp(at, type_text.ptr, n) == 0;
                    at = bar ? bar + 1 : NULL;
                }
                if (known) continue;
                if (alternatives[k].len) sb_put(&alternatives[k], "|");
                sb_putn(&alternatives[k], type_text.ptr, (size_t)type_text.len);
            }
            if (shown > count) count = shown < most ? shown : most;
            if (rest && variadic >= 0 && variadic < params.count) *rest = params.names[variadic];
            any = true;
        }
        if (!any) continue;
        for (int k = 0; types && k < count; k++) {
            types[k] = !anything[k] && alternatives[k].len ? (str){alternatives[k].data, (int)alternatives[k].len} : (str){"", 0};
        }
        return count;
    }
    return 0;
}

// The names of the parameters a checked call's arguments go to, in order:
// the game's function's, or the built-in signature the call took. Returns
// how many; 0 for calls with none to show, like Spawn(...). `types`, when not
// NULL, gets the types a built-in call converted its arguments to, else none.
static int call_param_names(const expr *call, str *names, str *types, const int max)
{
    int count = 0;
    if (types) {
        for (int k = 0; k < max; k++) {
            types[k] = k < call->arg_want.count && call->arg_want.items[k].kind != TY_ERROR && !called_command(call)
                     ? str_from(type_name(call->arg_want.items[k])) : (str){"", 0};
        }
    }
    const decl *command = called_command(call);
    if (command) { // Rename("x", 2): what the command is called with
        for (; count < command->fields.count && count < max; count++) names[count] = command->fields.items[count].name;
        return count;
    }
    if (call->skinned) {
        for (; count < written_count(call) && count < max; count++) {
            const expr *arg = written_arg(call, count);
            const type t = arg->type;
            const int param = count == 0 ? MESH_SKINNED : count == 1 ? MESH_TRANSFORM
                : t.kind == TY_STRUCT && t.decl && t.decl->skin_kind == SKIN_POSE ? MESH_POSE
                : arg == call->values ? MESH_VALUES
                : arg->bind == BIND_SHADER && arg->type_decl ? (arg->type_decl->is_frag ? MESH_FRAG : MESH_VERT)
                : t.kind == TY_GRID || t.kind == TY_TEXTURE ? MESH_TEXTURE
                : t.kind == TY_ENUM && t.decl == A.prog->wrap ? MESH_WRAP
                : t.kind == TY_ENUM ? MESH_FILTER : MESH_PARAMS;
            names[count] = param == MESH_PARAMS ? (str){"", 0} : str_from(mesh_params[param].name);
        }
        return count;
    }
    if (call->call == CALL_METHOD || call->call == CALL_FUNCTION || call->call == CALL_EFFECT) {
        const decl *m = call->method;
        for (; count < m->params.count && count < max; count++) names[count] = m->params.items[count].name;
        return count;
    }
    if (call->call == CALL_DRAW && call->object
        && (is_mesh_draw(call->object->name, call->name) || (call->targeted && str_eq_c(call->name, "Mesh")))) {
        // Each argument's, by what it is: what follows the lists can be left out
        for (; count < call->args.count && count < max; count++) {
            const expr *arg = call->args.items[count];
            const type t = call->arg_want.count > count ? call->arg_want.items[count] : arg->type;
            const int param = arg->mesh_part == 1                         ? MESH_WHOLE // Draw.Mesh(tree, ...): the Mesh it wrote
                            : count < 2                                  ? count
                            : arg == call->values                         ? MESH_VALUES
                            : count == 2 && call->instanced               ? MESH_INSTANCES
                            : arg->bind == BIND_SHADER && arg->type_decl ? (arg->type_decl->is_frag ? MESH_FRAG : MESH_VERT)
                            : t.kind == TY_FLOAT4X4                      ? MESH_TRANSFORM
                            : t.kind == TY_GRID || t.kind == TY_TEXTURE   ? MESH_TEXTURE
                            : t.kind == TY_ENUM && t.decl == A.prog->wrap ? MESH_WRAP
                            : t.kind == TY_ENUM                          ? MESH_FILTER
                                                                         : MESH_PARAMS;
            names[count] = param == MESH_PARAMS ? (str){"", 0} : str_from(mesh_params[param].name);
        }
        return count;
    }
    if (call->call == CALL_CONSTRUCT && call->ctor == CTOR_ENUM) { // Card(number)
        if (max > 0) names[count++] = str_from("number");
        return count;
    }
    label_list list = {0};
    switch (call->call) {
    case CALL_VISIBILITY: {
        if (call->visibility_operation & VISIBILITY_STORAGE) { // Storage.Save(key, bytes), Load(key, entity), List(prefix, after, entity)
            const bool list = str_eq_c(call->name, "List");
            // A listing's second argument is `after` unless it's the entity, as the checker read it
            const bool after = list && (call->args.count == 3 || (call->args.count == 2 && call->arg_want.count == 2
                                                                  && call->arg_want.items[1].kind == TY_STRING));
            for (; count < call->args.count && count < max; count++) {
                names[count] = str_from(count == 0 ? (list ? "prefix" : "key") : str_eq_c(call->name, "Save") ? "bytes"
                                        : list && count == 1 && after ? "after" : "entity");
            }
            return count;
        }
        const bool receiver = (call->visibility_operation & VISIBILITY_RECEIVER) != 0u;
        for (; count < call->args.count && count < max; count++) {
            const char *name = receiver && call->object->type.decl == A.prog->audience ? "player"
                : str_eq_c(call->name, "Only") ? "player" : str_eq_c(call->name, "From") ? "players"
                : receiver ? (call->args.items[count]->type.decl == A.prog->visibility_group ? "group" : "audience")
                : str_eq_c(call->name, "CreateGroup") ? "audience" : count == 0 ? "group" : "audience";
            names[count] = str_from(name);
        }
        return count;
    }
    case CALL_BUILTIN: case CALL_DRAW: case CALL_AUDIO: case CALL_GUI: case CALL_TEXT: case CALL_RANDOM: case CALL_ROLL: {
        if (call->resource_operation) {
            if (call->object && call->object->type.kind == TY_TEXTURE3D) {
                const method_form *form = find_form(volume_calls, sizeof volume_calls / sizeof volume_calls[0], call->name);
                if (form) vec_push(list.labels, form->form);
            } else if (!call->object && call->type.kind == TY_TEXTURE3D) {
                vec_push(list.labels, call->args.count > 1 ? "Texture3D(int3 size, Format format)" : "Texture3D(int3 size)");
            } else if (call->object && call->object->type.kind == TY_RENDER_TARGET) {
                const method_form *form = find_form(target_calls, sizeof target_calls / sizeof target_calls[0], call->name);
                if (form) vec_push(list.labels, form->form);
            } else if (call->object && call->object->type.kind == TY_CUBEMAP) { // cube.Resize(size)
                const method_form *form = find_form(cube_calls, sizeof cube_calls / sizeof cube_calls[0], call->name);
                if (form) vec_push(list.labels, form->form);
            } else if (!call->object && call->type.kind == TY_CUBEMAP) { // Cubemap(size[, format])
                vec_push(list.labels, call->args.count > 1 ? "Cubemap(float size, Format format)" : "Cubemap(float size)");
            } else if (call->object && call->object->type.kind == TY_TEXTURE_ARRAY) { // array.Resize(width, height)
                const method_form *form = find_form(array_calls, sizeof array_calls / sizeof array_calls[0], call->name);
                if (form) vec_push(list.labels, form->form);
            } else if (!call->object && call->type.kind == TY_TEXTURE_ARRAY) { // TextureArray(width, height, layers[, ppu][, format])
                const bool formatted = call->arg_want.count > 0 && call->arg_want.items[call->arg_want.count - 1].kind == TY_ENUM;
                const bool scaled = call->args.count - (formatted ? 1 : 0) > 3;
                vec_push(list.labels, scaled ? formatted ? "TextureArray(float width, float height, int layers, float pixelsPerUnit, Format format)"
                                                         : "TextureArray(float width, float height, int layers, float pixelsPerUnit)"
                                             : formatted ? "TextureArray(float width, float height, int layers, Format format)"
                                                         : "TextureArray(float width, float height, int layers)");
            } else if (call->object && !call->target_samples) { // RenderTarget.Window(factor)
                builtin_signatures(call->object->name, call->name, collect_label, &list);
            } else {
                // As the call has them: its size, then what it holds, a format for each color image, where it
                // says, then its samples, where it says those
                const int own = call->args.count - (call->target_samples ? 1 : 0);
                sb label = {0};
                sb_put(&label, call->object ? "RenderTarget.Window(" : "RenderTarget(float width, float height");
                bool first = call->object != NULL;
                for (int at = call->object ? 0 : 2; at < own; at++) {
                    const bool format = call->arg_want.count > at && call->arg_want.items[at].kind == TY_ENUM;
                    sb_printf(&label, "%s%s", first ? "" : ", ",
                              format ? "Format format" : call->object ? "float factor" : "float pixelsPerUnit");
                    first = false;
                }
                if (call->target_samples) sb_printf(&label, "%sint samples", first ? "" : ", ");
                sb_put(&label, ")");
                vec_push(list.labels, label.data);
            }
            break;
        }
        if (call->kind == E_CALL && call->type.kind == TY_STRUCT && call->type.decl == A.prog->random) { // Random(seed)
            vec_push(list.labels, "Random(long seed)");
            break;
        }
        const str owner = call->call == CALL_TEXT ? str_from("string") : call->call == CALL_RANDOM || call->call == CALL_ROLL ? str_from("Random")
                          : call->targeted ? target_owner(call)
                          : call->object ? call->object->name : (str){"", 0};
        builtin_signatures(owner, call->name, collect_label, &list);
        break;
    }
    case CALL_CONSTRUCT: case CALL_NEW_GRID:
        for (size_t i = 0; i < sizeof call_forms / sizeof call_forms[0]; i++) {
            if (!str_eq_c(call->name, call_forms[i].name)) continue;
            for (int f = 0; f < 4 && call_forms[i].forms[f]; f++) vec_push(list.labels, call_forms[i].forms[f]);
        }
        break;
    case CALL_SESSION:
        for (size_t i = 0; i < sizeof session_calls / sizeof session_calls[0]; i++) {
            if (str_eq_c(call->name, session_calls[i].name)) vec_push(list.labels, session_calls[i].form);
        }
        break;
    case CALL_LOAD: case CALL_UNLOAD:
        for (size_t i = 0; i < sizeof scene_calls / sizeof scene_calls[0]; i++) {
            if (str_eq_c(call->name, scene_calls[i].name)) vec_push(list.labels, scene_calls[i].form);
        }
        break;
    case CALL_WAIT:
        for (size_t i = 0; i < sizeof wait_calls / sizeof wait_calls[0]; i++) {
            if (str_eq_c(call->name, wait_calls[i].name)) vec_push(list.labels, wait_calls[i].form);
        }
        break;
    case CALL_TASK:
        vec_push(list.labels, task_calls[0].form);
        break;
    case CALL_CLIPBOARD:
        vec_push(list.labels, CLIPBOARD_COPY_FORM);
        break;
    case CALL_QUIT:
        vec_push(list.labels, APPLICATION_QUIT_FORM);
        break;
    case CALL_JSON: // Json's and string's own, then int.TryParse and the like, which the engine's table has
        if (call->object && str_eq_c(call->object->name, "Json")) {
            for (size_t i = 0; i < sizeof json_calls / sizeof json_calls[0]; i++) {
                if (str_eq_c(call->name, json_calls[i].name)) vec_push(list.labels, json_calls[i].form);
            }
        } else if (call->object && str_eq_c(call->object->name, "string")) {
            vec_push(list.labels, FROM_BYTES_FORM);
        } else if (call->object) {
            builtin_signatures(call->object->name, call->name, collect_label, &list);
        }
        break;
    case CALL_SKINNED:
    case CALL_MESH_DECODE:
    case CALL_GRID_BYTES: {
        size_t forms_count;
        const method_form *forms = methods_of(call->object->type, &forms_count);
        for (size_t i = 0; i < forms_count; i++) {
            if (!str_eq_c(call->name, forms[i].name)) continue;
            sb label = {0};
            format_method(&forms[i], call->object->type, &label);
            vec_push(list.labels, label.data);
        }
        break;
    }
    case CALL_LIST: {
        const method_form *form = find_form(list_calls, sizeof list_calls / sizeof list_calls[0], call->name);
        sb label = {0};
        if (form) format_method(form, call->object->type, &label);
        if (form) vec_push(list.labels, label.data);
        break;
    }
    case CALL_WORLD: {
        const str written = !call->world_previous ? call->name
                          : str_from(str_eq_c(call->name, "Get") ? "GetPrevious" : str_eq_c(call->name, "Has") ? "HasPrevious" : "TryGetPrevious");
        const method_form *form = find_form(world_calls, sizeof world_calls / sizeof world_calls[0], written);
        sb label = {0};
        if (form) format_world_method(form, call->type_decl, &label);
        if (form) vec_push(list.labels, label.data);
        break;
    }
    default:
        break;
    }
    // The signature with as many parameters as the call has arguments, of
    // their types; or one whose last ones it leaves out, like Session.Open().
    for (int exact = 1; exact >= 0; exact--) {
        for (int i = 0; i < list.labels.count; i++) {
            label_params params;
            parse_label(list.labels.items[i], &params);
            bool fits = exact ? params.count == call->args.count : params.count > call->args.count;
            for (int k = 0; fits && k < call->args.count; k++) fits = param_fits(params.types[k], call, k);
            if (!fits) continue;
            for (; count < params.count && count < max; count++) {
                names[count] = params.names[count];
                if (types && !types[count].len) types[count] = params.types[count]; // float3(1, 2, 3): its form's
            }
            return count;
        }
    }
    return 0;
}

// Where the word `name` is in a signature's label: "vert" isn't in "vertices".
static int label_word(const char *label, const char *name)
{
    const size_t n = strlen(name);
    for (const char *p = strstr(label, name); p; p = strstr(p + 1, name)) {
        if (p > label && !isalnum((unsigned char)p[-1]) && !isalnum((unsigned char)p[n])) return (int)(p - label);
    }
    return 0;
}

// The built-in signatures' docs for Draw.Mesh: a 2D mesh's, and a 3D one's.
typedef struct mesh_docs {
    const char *doc[2];
} mesh_docs;

static void collect_mesh_doc(void *user, const char *label, const char *doc)
{
    mesh_docs *docs = user;
    const int form = strstr(label, "transform") ? 1 : 0;
    if (!docs->doc[form]) docs->doc[form] = doc;
}

// Signature help in Draw.Mesh's parentheses, opened at token `open`, with
// `commas` before the cursor: its two forms, the one the mesh's vertices say
// (a 3D mesh's take a transform), and the parameter the argument at the cursor
// is. What follows the lists can be left out, so that goes by what each
// argument is.
static void mesh_signature_help(const int open, const int commas, const loc at, jbuf *out)
{
    static const int forms[6][MESH_PARAMS] = {
        {MESH_VERTICES, MESH_INDICES, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES},
        {MESH_VERTICES, MESH_INDICES, MESH_TRANSFORM, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES, MESH_LOD},
        {MESH_VERTICES, MESH_INDICES, MESH_INSTANCES, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES, MESH_LOD},
        {MESH_WHOLE, MESH_TRANSFORM, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES, MESH_LOD},
        {MESH_WHOLE, MESH_INSTANCES, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES, MESH_LOD},
        {MESH_SKINNED, MESH_TRANSFORM, MESH_POSE, MESH_TEXTURE, MESH_FILTER, MESH_WRAP, MESH_VERT, MESH_FRAG, MESH_VALUES, MESH_LOD},
    };
    const scope sc = scope_at(at);
    call_args args;
    call_arguments(open, &args);
    const str owner = str_from("Draw"); // A target's are Draw's too
    const decl *const drawn = mesh_vertex(&sc, args.first[0], args.last[0]);
    const bool skinned = str_eq_c(DOC->toks[open - 1].text, "SkinnedMesh");
    const bool instanced = str_eq_c(DOC->toks[open - 1].text, "Instanced");
    const type model = args.count > 0 ? names_type(&sc, args.first[0], args.last[0]) : (type){0};
    // A Mesh asset where the vertices go: it's its indices too, and always 3D
    const bool whole = args.count > 0 && args.first[0] <= args.last[0] && DOC->toks[args.first[0]].kind == T_IDENT
                    && (model.kind == TY_MESH || (model.kind == TY_STRUCT && model.decl && model.decl->asset_ref_of
                                                 && model.decl->asset_ref_of->kind == DECL_MESH)
                        || (instanced && model.kind == TY_STRUCT && model.decl
                                                 && model.decl->skin_kind == SKIN_MESH));
    const bool three_d = skinned || whole || (drawn ? vertex_is_3d(drawn)
                                         : args.count > 2 && mesh_argument(&sc, args.first[2], args.last[2]) == MESH_TRANSFORM);
    const int *order = forms[skinned ? 5 : whole ? (instanced ? 4 : 3) : instanced ? 2 : three_d ? 1 : 0];
    const int count = (whole ? 8 : instanced || three_d ? 9 : 8) + (three_d ? 1 : 0); // A 3D mesh's lod: last
    const int fixed = skinned || whole ? 2 : instanced || three_d ? 3 : 2; // The lists or the Mesh, and a 3D mesh's transform or the instances

    // Where the texture is, and the vert after its filter and its wrap: a draw gives several textures, each with its
    // own filter and wrap, so another texture before the vert is the texture again
    int texture = 0, vert = 0;
    for (int k = 0; k < count; k++) {
        if (order[k] == MESH_TEXTURE) texture = k;
        if (order[k] == MESH_VERT) vert = k;
    }
    int active = 0;
    int next = 0; // The first parameter the next argument can be
    for (int a = 0; a <= commas && a < args.count; a++) {
        active = next < count ? next : count - 1;
        const int kind = a < fixed ? order[active] : mesh_argument(&sc, args.first[a], args.last[a]);
        if (kind == MESH_TEXTURE && next > texture && next <= vert) {
            active = texture;
            next = texture + 1;
            continue;
        }
        for (int k = next; k < count; k++) {
            if (order[k] != kind) continue;
            active = k;
            break;
        }
        next = active + 1;
    }

    mesh_docs docs = {{NULL, NULL}};
    builtin_signatures(owner, DOC->toks[open - 1].text, collect_mesh_doc, &docs);
    jb_put(out, "{\"signatures\":[");
    const int form = three_d ? 1 : 0;
    {
        const char *label = skinned ? skinned_mesh_label : whole ? (instanced ? whole_instanced_label : whole_mesh_label) : instanced ? instanced_labels[form] : mesh_labels[form];
        sb doc = {0};
        const char *description = docs.doc[instanced ? 0 : form];
        sb_printf(&doc, "%s%s%s", description ? description : "", description ? "\n\n" : "", MESH_SHADER_DOC);
        jb_put(out, "{\"label\":");
        jb_string(out, label);
        jb_put(out, ",\"documentation\":{\"kind\":\"markdown\",\"value\":");
        jb_string(out, doc.data);
        jb_put(out, "},\"parameters\":[");
        for (int i = 0; i < count; i++) {
            const int param = order[i];
            const int start = label_word(label, mesh_params[param].name);
            const char *what = mesh_params[param].doc[form] ? mesh_params[param].doc[form] : mesh_params[param].doc[0];
            jb_printf(out, "%s{\"label\":[%d,%d],\"documentation\":{\"kind\":\"markdown\",\"value\":", i ? "," : "", start,
                      start + (int)strlen(mesh_params[param].name));
            jb_string(out, what);
            jb_put(out, "}}");
        }
        jb_put(out, "]}");
    }
    jb_printf(out, "],\"activeSignature\":0,\"activeParameter\":%d}", active);
}

// Draw.Blit's parameters, as BLIT_FORM names them, and what each takes.
enum { BLIT_SOURCE, BLIT_TEXTURES, BLIT_DESTINATION, BLIT_BLEND, BLIT_FRAG, BLIT_VALUES, BLIT_PARAMS };
static const struct {
    const char *name;
    const char *doc;
} blit_params[BLIT_PARAMS] = {
    [BLIT_SOURCE] = {"Texture source", "The frag's first `Texture` parameter: a render target's color, an asset, or a "
                                       "`Grid2<Color>` or `Grid2<float>`, which is one here. Never the destination's own color."},
    [BLIT_TEXTURES] = {"Texture textures...", "The frag's other `Texture` parameters, in its order, before the destination: "
                                              "`Draw.Blit(source, lut, destination, Grade)`."},
    [BLIT_DESTINATION] = {"RenderTarget destination", "Where the frag's pixels go: a render target, or `Draw.window`."},
    [BLIT_BLEND] = {"Blend blend", "How the pixels go over the destination, `Blend.Add`: they replace it where the blit "
                                   "leaves this out."},
    [BLIT_FRAG] = {"frag shader", "A frag on `Vertex`, the destination's full quad, by name."},
    [BLIT_VALUES] = {"values", "A struct's value, after the frag, which reads it through a read-only parameter of its type: "
                               "this blit's own."},
};

// Whether the parentheses opened at token `open` are Draw.Blit's.
static bool opens_blit(const int open)
{
    const token *toks = DOC->toks;
    return open >= 3 && toks[open - 1].kind == T_IDENT && str_eq_c(toks[open - 1].text, "Blit") && toks[open - 2].kind == T_DOT
        && toks[open - 3].kind == T_IDENT && str_eq_c(toks[open - 3].text, "Draw");
}

// Signature help in Draw.Blit's parentheses, opened at token `open`, with `commas` before the cursor: its source, the
// textures after it, its destination, how it goes over it, its frag and its values, by what each argument is, as
// several textures and a blend can be there or not. An argument that isn't written yet is the first it can be after
// what's before it: the destination after a texture.
static void blit_signature_help(const int open, const int commas, const loc at, jbuf *out)
{
    const scope sc = scope_at(at);
    call_args args;
    call_arguments(open, &args);
    int active = BLIT_SOURCE;
    int next = BLIT_SOURCE; // The first parameter the next argument can be
    for (int a = 0; a <= commas && a < args.count; a++) {
        const int first = args.first[a], last = args.last[a];
        const int kind = mesh_argument(&sc, first, last);
        const type t = first <= last && DOC->toks[first].kind == T_IDENT ? names_type(&sc, first, last) : (type){0};
        if (next == BLIT_SOURCE) active = BLIT_SOURCE;
        else if (kind == MESH_TEXTURE && next <= BLIT_TEXTURES) active = BLIT_TEXTURES;
        else if (kind == MESH_FRAG) active = BLIT_FRAG;
        else if (kind == MESH_VALUES) active = BLIT_VALUES;
        else if (t.kind == TY_ENUM && t.decl == A.prog->blend) active = BLIT_BLEND;
        else active = next < BLIT_DESTINATION ? BLIT_DESTINATION : next < BLIT_PARAMS ? next : BLIT_PARAMS - 1;
        next = active == BLIT_TEXTURES ? BLIT_TEXTURES : active + 1;
    }
    jb_put(out, "{\"signatures\":[{\"label\":");
    jb_string(out, BLIT_FORM);
    jb_put(out, ",\"documentation\":{\"kind\":\"markdown\",\"value\":");
    jb_string(out, BLIT_DOC);
    jb_put(out, "},\"parameters\":[");
    for (int i = 0; i < BLIT_PARAMS; i++) {
        const char *found = strstr(BLIT_FORM, blit_params[i].name);
        const int start = found ? (int)(found - BLIT_FORM) : 0;
        jb_printf(out, "%s{\"label\":[%d,%d],\"documentation\":{\"kind\":\"markdown\",\"value\":", i ? "," : "", start,
                  start + (int)strlen(blit_params[i].name));
        jb_string(out, blit_params[i].doc);
        jb_put(out, "}}");
    }
    jb_printf(out, "]}],\"activeSignature\":0,\"activeParameter\":%d}", active);
}

void analysis_signature_help(const int line, const int character, jbuf *out)
{
    const arena_mark temporary = arena_checkpoint();
    const loc at = from_lsp(line, character);
    int last = -1;
    for (int i = 0; i < DOC->tok_count && loc_cmp(DOC->toks[i].at, at) < 0; i++) last = i;

    // The innermost '(' still open at the cursor, counting the commas after it.
    int commas;
    const int open = open_call(last, &commas);
    // world.Get<Health>(: the method's name is before its type in <>
    const int type_open = type_argument_open(open - 1);
    const int callee = type_open >= 0 ? type_open - 1 : open - 1;
    if (callee < 0 || DOC->toks[callee].kind != T_IDENT) {
        jb_put(out, "null");
        goto done;
    }
    if (opens_mesh_draw(open)) {
        mesh_signature_help(open, commas, at, out);
        goto done;
    }
    if (opens_blit(open)) {
        blit_signature_help(open, commas, at, out);
        goto done;
    }
    const str name = DOC->toks[callee].text;
    const bool method = callee >= 1 && DOC->toks[callee - 1].kind == T_DOT;
    const str owner = method && callee >= 2 && DOC->toks[callee - 2].kind == T_IDENT ? DOC->toks[callee - 2].text : (str){"", 0};

    jbuf list = {0};
    signature_list s = {&list, commas, -1, commas, 0, {"", 0}, false};
    // The argument the cursor is in may be written with its parameter's name: `crit: `
    int first_of_arg = open + 1;
    for (int i = open + 1, depth = 0; i <= last; i++) {
        const tok_kind k = DOC->toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET || k == T_LBRACE) depth++;
        else if (k == T_RPAREN || k == T_RBRACKET || k == T_RBRACE) depth--;
        else if (k == T_COMMA && depth == 0) first_of_arg = i + 1;
    }
    if (first_of_arg + 1 < DOC->tok_count && DOC->toks[first_of_arg].kind == T_IDENT && DOC->toks[first_of_arg + 1].kind == T_COLON) {
        s.named = DOC->toks[first_of_arg].text;
    }
    const occurrence *attribute = occurrence_at(DOC->toks[callee].at);
    if ((attribute && attribute->kind == OCC_ATTRIBUTE)
        || (str_eq_c(name, "Retarget") && callee > 0 && DOC->toks[callee - 1].kind == T_LBRACKET)) {
        if (str_eq_c(name, "Stage")) {
            add_signature(&s, "Stage(Stages.Phase, int offset = 0)",
                          "Phases follow enum declaration order. The signed constant offset orders work within the phase.");
        } else if (str_eq_c(name, "Before") || str_eq_c(name, "After")) {
            sb label = {0};
            sb_printf(&label, STR_FMT "(DeclarationOrPhase, ...)", STR_ARG(name));
            add_signature(&s, label.data, "An enum member names the entire phase, including all its offsets.");
        } else if (str_eq_c(name, "Retarget")) {
            add_signature(&s, RETARGET_ATTRIBUTE_FORM, RETARGET_ATTRIBUTE_DOC);
        } else if (str_eq_c(name, "Raw")) {
            add_signature(&s, "Raw(type)", "On Texture, Texture3D, TextureArray and Cubemap fields or read-only GPU helper parameters, float, float2, float4 or int declares the numeric Sample type. Reads use the nearest cell unless a filter is named; R8, Rg8, R16f, Rg16f and Rgba16f blend and read mipmaps (a Texture3D has none); R32f and Rgba32f blend with Filter.Bilinear (four exact loads, a volume's eight) and have no mipmaps, and a cube's R32f and Rgba32f faces are nearest only; int images are nearest only. Bare Raw retains its existing numeric-channel role.");
        }
    } else if (str_eq_c(owner, "HumanoidRig") || str_eq_c(owner, "RetargetMap")) {
        const method_form *form = str_eq_c(owner, "HumanoidRig") ? &humanoid_rig_calls[0] : &retarget_map_calls[0];
        if (str_eq_c(name, form->name)) {
            sb label = {0};
            sb_printf(&label, STR_FMT ".%s", STR_ARG(owner), form->form);
            add_signature(&s, label.data, form->doc);
        }
    } else if (str_eq_c(owner, "Storage") && !str_eq_c(name, "Flush")) { // Flush is a builtin, below
        for (size_t i = 0; i < sizeof storage_calls / sizeof storage_calls[0]; i++) {
            if (str_eq_c(name, storage_calls[i].name)) add_signature(&s, storage_calls[i].form, storage_calls[i].doc);
        }
        for (size_t i = 0; i < sizeof storage_awaited_calls / sizeof storage_awaited_calls[0]; i++) { // ...and awaited
            if (str_eq_c(name, storage_awaited_calls[i].name)) add_signature(&s, storage_awaited_calls[i].form, storage_awaited_calls[i].doc);
        }
    } else if (str_eq_c(owner, "Audience") || str_eq_c(owner, "Visibility")) {
        const bool audience = str_eq_c(owner, "Audience");
        const method_form *forms = audience ? audience_static_calls : visibility_static_calls;
        const size_t count = audience ? sizeof audience_static_calls / sizeof audience_static_calls[0]
                                     : sizeof visibility_static_calls / sizeof visibility_static_calls[0];
        for (size_t i = 0; i < count; i++) {
            if (str_eq_c(name, forms[i].name)) add_signature(&s, forms[i].form, forms[i].doc);
        }
    } else if (str_eq_c(owner, "Json")) { // Json.Read<LobbyInfo>(, Json.Write(
        for (size_t i = 0; i < sizeof json_calls / sizeof json_calls[0]; i++) {
            if (str_eq_c(name, json_calls[i].name)) add_signature(&s, json_calls[i].form, json_calls[i].doc);
        }
    } else if (str_eq_c(owner, "string") && str_eq_c(name, "FromBytes")) {
        add_signature(&s, FROM_BYTES_FORM, FROM_BYTES_DOC);
    } else if (owner.len > 0 && (builtin_owner(owner) || str_eq_c(owner, "Random"))) { // Math.Clamp(, Draw.Circle(, Random.NextInt(
        if (str_eq_c(owner, "Draw") && str_eq_c(name, "Blit")) add_signature(&s, BLIT_FORM, BLIT_DOC);
        else builtin_signatures(owner, name, visit_signature, &s);
    } else if (str_eq_c(owner, "Scene")) {
        for (size_t i = 0; i < sizeof scene_calls / sizeof scene_calls[0]; i++) {
            if (str_eq_c(name, scene_calls[i].name)) add_signature(&s, scene_calls[i].form, scene_calls[i].doc);
        }
    } else if (str_eq_c(owner, "Session")) {
        for (size_t i = 0; i < sizeof session_calls / sizeof session_calls[0]; i++) {
            if (str_eq_c(name, session_calls[i].name)) add_signature(&s, session_calls[i].form, session_calls[i].doc);
        }
    } else if (str_eq_c(owner, "Wait")) {
        for (size_t i = 0; i < sizeof wait_calls / sizeof wait_calls[0]; i++) {
            if (str_eq_c(name, wait_calls[i].name)) add_signature(&s, wait_calls[i].form, wait_calls[i].doc);
        }
    } else if (str_eq_c(owner, "Clipboard")) {
        if (str_eq_c(name, "Copy")) add_signature(&s, CLIPBOARD_COPY_FORM, CLIPBOARD_COPY_DOC);
    } else if (str_eq_c(owner, "Application")) {
        if (str_eq_c(name, "Quit")) add_signature(&s, APPLICATION_QUIT_FORM, APPLICATION_QUIT_DOC);
    } else if (method) {
        // What it's called on decides: text's, a list's, a grid's, an entity's or a singleton's.
        // The call's own, once it parses; until then, what the names before the dot are.
        const occurrence *called = occurrence_at(DOC->toks[callee].at);
        const type t = called && called->call != CALL_NONE && called->object_type.kind != TY_ERROR
                         ? called->object_type
                         : receiver_type(callee - 1, at);
        size_t count;
        const method_form *forms = methods_of(t, &count);
        const method_form *form = find_form(forms, count, name);
        if (called && called->call == CALL_ENUM_COUNT) {
            sb label = {0};
            sb_printf(&label, "%s.Count() -> int", name_for(t.decl));
            add_signature(&s, label.data,
                          "Number of declared members, including members with the same numeric value. A compile-time constant.");
        } else if (called && called->call == CALL_ENUM_VALUES) {
            sb label = {0};
            sb_printf(&label, "%s.Values() -> %s[%d]", name_for(t.decl), name_for(t.decl), t.decl->members.count);
            add_signature(&s, label.data, "Every declared member once, in declaration order: an array of Count() of them.");
        } else if (t.kind == TY_STRING) {
            builtin_signatures(str_from("string"), name, visit_signature, &s);
        } else if (t.kind == TY_STRUCT && t.decl == A.prog->random) {
            builtin_signatures(str_from("Random"), name, visit_signature, &s);
        } else if (t.kind == TY_RENDER_TARGET && str_eq_c(name, "Clear")) {
            for (int count = 1; count <= 4; count++) {
                sb label = {0};
                sb_put(&label, "RenderTarget.Clear(");
                for (int i = 0; i < count; i++) sb_printf(&label, "%svalue image%d", i ? ", " : "", i);
                sb_put(&label, ") -> void");
                s.picked = count == commas + 1;
                add_signature(&s, label.data,
                              "One value per image in format order: Color, float, float2, float4 or int, matching the format. "
                              "Float clears may exceed one. A single Color preserves the broadcast clear for ordinary color targets. "
                              "Depth and stencil also reset within the clip.");
            }
        } else if (t.kind == TY_RENDER_TARGET && !form) {
            builtin_signatures(str_from("Draw"), name, visit_signature, &s); // A target has the window's methods
        } else if (form && t.kind == TY_WORLD) {
            sb label = {0};
            format_world_method(form, type_open >= 0 ? component_written(type_open, open - 1) : NULL, &label);
            add_signature(&s, label.data, form->doc);
        } else if (form && t.decl && (t.decl == A.prog->visibility || t.decl == A.prog->audience
                                     || (t.decl == A.prog->retarget_map && str_eq_c(name, "Bake")))) {
            for (size_t i = 0; i < count; i++) {
                if (!str_eq_c(name, forms[i].name)) continue;
                sb label = {0};
                format_method(&forms[i], t, &label);
                if (t.decl == A.prog->retarget_map && called)
                    s.picked = i == (retarget_bake_catalog_result(called->type) ? 2u : 1u);
                add_signature(&s, label.data, forms[i].doc);
            }
        } else if (form && numeric_image_kind(t) && numeric_receiver(callee - 1, at).kind != TY_COLOR
                   && numeric_read_named(t, name)) {
            sb label = {0};
            format_numeric_read(t, name, numeric_receiver(callee - 1, at), &label);
            add_signature(&s, label.data, numeric_read_doc(t, name));
        } else if (form) {
            sb label = {0};
            format_method(form, t, &label);
            add_signature(&s, label.data, form->doc);
        }
    } else {
        for (size_t i = 0; i < sizeof call_forms / sizeof call_forms[0]; i++) {
            if (!str_eq_c(name, call_forms[i].name)) continue;
            for (int f = 0; f < 4 && call_forms[i].forms[f]; f++) add_signature(&s, call_forms[i].forms[f], call_forms[i].doc);
        }
    }
    if (s.shown == 0) {
        // An enum's name converts an int: the enum the call resolved to, or
        // while it's half written, the one the names before the parenthesis say.
        const occurrence *o = occurrence_at(DOC->toks[callee].at);
        const decl *converted = o && o->kind == OCC_TYPE && o->decl && o->decl->kind == DECL_ENUM ? o->decl : NULL;
        int first = callee;
        while (first >= 2 && DOC->toks[first - 1].kind == T_DOT && DOC->toks[first - 2].kind == T_IDENT) first -= 2;
        const str written = {DOC->toks[first].text.ptr,
                             (int)(DOC->toks[callee].text.ptr + DOC->toks[callee].text.len - DOC->toks[first].text.ptr)};
        for (int i = 0; !converted && i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind != DECL_ENUM || d->builtin) continue;
            if (first == callee ? str_eq(d->name, name) && visible_by_name(d) : str_eq(d->qualified, written)) converted = d;
        }
        if (converted) {
            sb label = {0};
            sb doc = {0};
            sb_printf(&label, "%s(int number)", name_for(converted));
            describe_enum_conversion(converted, &doc);
            add_signature(&s, label.data, doc.data);
        }
    }
    if (s.shown == 0) {
        // A command's call, Rename( or fighter.PickCard(: the one the call resolved to, or while it's half
        // written, the one of that name
        const occurrence *o = occurrence_at(DOC->toks[callee].at);
        const decl *meant = o && o->kind == OCC_TYPE && o->decl && o->decl->kind == DECL_EVENT && o->decl->is_command ? o->decl : NULL;
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->kind != DECL_EVENT || !d->is_command || (meant ? d != meant : !str_eq(d->name, name))) continue;
            sb label = {0};
            format_command_call(d, &label);
            add_signature(&s, label.data, "Calls the command: the match runs its code at the end of a tick, with these values.");
        }
    }
    if (s.shown == 0) {
        // The game's methods and functions: the one the call resolved to, or
        // while it's half written, every one with that name.
        // Where others share its name, as overloads do, every one of them,
        // with the one the call means as the active one.
        const occurrence *o = occurrence_at(DOC->toks[callee].at);
        const decl *meant = o && is_routine(o->decl) ? o->decl : NULL;
        for (int i = 0; i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            for (int k = -1; k < d->methods.count; k++) {
                const decl *m = k < 0 ? d : d->methods.items[k];
                if (!is_routine(m) || m->is_operator || !str_eq(m->name, name)) continue;
                const bool match = meant ? m->owner == meant->owner && str_eq(m->qualified, meant->qualified)
                                         : (m->owner != NULL) == method;
                if (!match) continue;
                sb label = {0};
                format_routine(m, &label);
                s.picked = m == meant;
                add_signature(&s, label.data, NULL);
            }
        }
    }
    if (s.shown == 0) {
        jb_put(out, "null");
    } else {
        jb_put(out, "{\"signatures\":[");
        jb_putn(out, list.data, list.len);
        jb_printf(out, "],\"activeSignature\":%d,\"activeParameter\":%d}", s.active < 0 ? 0 : s.active, s.active_param);
    }
    jb_free(&list);
done:
    arena_rewind(temporary);
}

// ---------------------------------------------------------------------------
// Formatting: indentation, spacing, and C#-style braces: those of a block that
// spans lines go on lines of their own. Otherwise tokens and comments stay on
// their lines, in their order, so formatting can't change what the code means.

typedef struct fmt_item {
    const char *text; // Verbatim: a token (strings with their quotes) or a comment
    int len;
    int tok;          // Token index, or -1 for a comment
    bool unary;       // A '-' that negates
} fmt_item;

typedef VEC(fmt_item) fmt_line;

static int line_of(const char *p)
{
    int lo = 0;
    int hi = DOC->lines.count - 1;
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (DOC->lines.items[mid] <= p) lo = mid;
        else hi = mid - 1;
    }
    return lo + 1;
}

static str line_text(const int line)
{
    const char *start = DOC->lines.items[line - 1];
    const char *end = line < DOC->lines.count ? DOC->lines.items[line] : DOC->src.text + DOC->src.len;
    if (end > start && end[-1] == '\n') end--;
    if (end > start && end[-1] == '\r') end--;
    return (str){start, (int)(end - start)};
}

static const char *token_start(const token *t)
{
    return t->kind == T_STRING ? t->text.ptr - 1 : t->text.ptr;
}

static bool ends_operand(const tok_kind k)
{
    return k == T_IDENT || k == T_INT || k == T_FLOAT || k == T_STRING || k == T_CHAR || k == T_RPAREN || k == T_RBRACKET
        || k == T_TRUE || k == T_FALSE || k == T_THIS || k == T_DEFAULT || k == T_NULL || k == T_INTERP
        || k == T_INTERP_PART;
}

// Whether the token at `i` ends an operand: `Parse(t)!`'s `!` does too.
static bool ends_operand_at(const int i)
{
    const tok_kind k = DOC->toks[i].kind;
    return ends_operand(k) || (k == T_NOT && i > 0 && ends_operand_at(i - 1));
}

// Whether the `!` at token `i` comes after a value, `Parse(t)!`, rather than
// before one.
static bool is_postfix_bang(const int i)
{
    return DOC->toks[i].kind == T_NOT && i > 0 && ends_operand_at(i - 1);
}

// Whether the `?` at token `i` makes a type a T?, as in `int? best = null;`
// or `int? Find(...)`, rather than starting `?:`.
static bool is_type_question(const int i)
{
    if (DOC->toks[i].kind != T_QUESTION || i == 0 || i + 2 >= DOC->tok_count) return false;
    const tok_kind before = DOC->toks[i - 1].kind;
    if ((before != T_IDENT && before != T_GT) || DOC->toks[i + 1].kind != T_IDENT) return false;
    const tok_kind after = DOC->toks[i + 2].kind;
    if (after == T_ASSIGN || after == T_SEMI || after == T_COMMA || after == T_RPAREN) return true;
    if (after != T_LPAREN) return false;
    // A function's declaration: its type starts the line, maybe after `mut`.
    int k = i - 1;
    while (k >= 2 && DOC->toks[k - 1].kind == T_DOT && DOC->toks[k - 2].kind == T_IDENT) k -= 2;
    return k == 0 || DOC->toks[k - 1].at.line != DOC->toks[k].at.line || DOC->toks[k - 1].kind == T_MUT;
}

// Whether the `{` at token `i` opens an enum's members: `enum Name {` or
// `enum Name : byte {`, whose members go one to a line, none continuing another.
static bool opens_enum(const int i)
{
    int k = i - 1;
    if (k >= 2 && DOC->toks[k].kind == T_IDENT && DOC->toks[k - 1].kind == T_COLON) k -= 2;
    return k >= 1 && DOC->toks[k].kind == T_IDENT && DOC->toks[k - 1].kind == T_IDENT && str_eq_c(DOC->toks[k - 1].text, "enum");
}

// Whether the `default` at token `i` is a switch's label rather than a value:
// `default:`, but not `c ? default : x`.
static bool is_default_label(const int i)
{
    return i + 1 < DOC->tok_count && DOC->toks[i + 1].kind == T_COLON && (i == 0 || DOC->toks[i - 1].kind != T_QUESTION);
}

// Whether the ':' at token `i` ends a switch's label, like `case Page.Title:`,
// rather than being part of `?:`.
static bool is_label_colon(const int i)
{
    for (int k = i - 1; k >= 0; k--) {
        const tok_kind kind = DOC->toks[k].kind;
        if (kind == T_CASE || (kind == T_DEFAULT && is_default_label(k))) return true;
        if (kind == T_QUESTION || kind == T_SEMI || kind == T_LBRACE || kind == T_RBRACE || kind == T_COLON) return false;
    }
    return false;
}

// Whether the ':' at token `i` follows an argument's name, `crit: true`: a
// name that starts an argument, which no value of `?:` does.
static bool is_argument_colon(const int i)
{
    return DOC->toks[i].kind == T_COLON && i >= 2 && DOC->toks[i - 1].kind == T_IDENT
        && (DOC->toks[i - 2].kind == T_LPAREN || DOC->toks[i - 2].kind == T_COMMA);
}

// Whether `name` is a generic of the game's: a struct, function or method with type parameters, whose <> the
// formatter keeps tight where it's declared and where it's written, Pair<int>.
static bool game_generic(const str name)
{
    if (!A.prog) return false;
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if ((d->kind == DECL_GENERIC || d->kind == DECL_GENERIC_STRUCT) && str_eq(d->name, name)) return true;
        for (int k = 0; k < d->generic_methods.count; k++) {
            if (str_eq(d->generic_methods.items[k]->name, name)) return true;
        }
    }
    return false;
}

// A type written with others in <>, which the formatter keeps tight: List<int>, Map<int, float>, a handler's
// Changed<Health.value>, and the game's own generics.
static bool generic_type(const str name)
{
    return str_eq_c(name, "Changed") || str_eq_c(name, "Task") || str_eq_c(name, "LocalTask") || str_eq_c(name, "Func") || str_eq_c(name, "List") || str_eq_c(name, "Map") || str_eq_c(name, "Set") || str_eq_c(name, "Grid2")
        || str_eq_c(name, "Grid3") || str_eq_c(name, "Mesh") || str_eq_c(name, "SkinnedMesh") || str_eq_c(name, "Asset") || game_generic(name);
}

// A nested type can end in one lexer token, `>>`, as in an alias of Map<int, List<float>>.
static bool closes_generic_type(const int i)
{
    int depth = DOC->toks[i].kind == T_SHR ? 2 : 1;
    for (int k = i - 1; k > 0; k--) {
        const tok_kind kind = DOC->toks[k].kind;
        if (kind == T_GT) depth++;
        else if (kind == T_SHR) depth += 2;
        else if (kind == T_LT && --depth == 0) return generic_type(DOC->toks[k - 1].text);
        else if (kind != T_LT && kind != T_IDENT && kind != T_MUT && kind != T_DOT && kind != T_COMMA && kind != T_QUESTION) return false;
    }
    return false;
}

static bool space_between(const fmt_item *a, const fmt_item *b)
{
    if (a->tok < 0 || b->tok < 0) return true; // Comments
    const tok_kind x = DOC->toks[a->tok].kind;
    const tok_kind y = DOC->toks[b->tok].kind;
    if (y == T_COLON && is_label_colon(b->tok)) return false;
    if (y == T_COLON && is_argument_colon(b->tok)) return false; // Damage(10, crit: true)
    // $"a {x:F2} b": the values in text sit against its braces
    if (y == T_INTERP_PART || y == T_INTERP_FORMAT) return false;
    if ((x == T_INTERP || x == T_INTERP_PART) && DOC->toks[a->tok].text.ptr[DOC->toks[a->tok].text.len - 1] == '{') return false;
    if (y == T_DOT) return !ends_operand(x) && x != T_LPAREN && x != T_LBRACKET;
    if (y == T_RPAREN || y == T_RBRACKET || y == T_COMMA || y == T_SEMI || y == T_DOT) return false;
    if (x == T_LPAREN || x == T_LBRACKET || x == T_DOT) return false;
    // Parse(t)! and int?: against what they follow
    if (y == T_NOT && is_postfix_bang(b->tok)) return false;
    if (y == T_QUESTION && is_type_question(b->tok)) return false;
    if (a->unary || (x == T_NOT && !is_postfix_bang(a->tok)) || x == T_TILDE) return false;
    // world.Get<Health>(e): a method's type, not a comparison
    if (y == T_LT && type_argument_close(b->tok) >= 0) return false;
    if (x == T_LT && type_argument_close(a->tok) >= 0) return false;
    if (y == T_GT && type_argument_open(b->tok) >= 0) return false;
    if (x == T_GT && y == T_LPAREN && type_argument_open(a->tok) >= 0) return false;
    // List<Item>: a type, not a comparison
    if (x == T_IDENT && y == T_LT && generic_type(DOC->toks[a->tok].text)) return false;
    if (x == T_LT && a->tok > 0 && generic_type(DOC->toks[a->tok - 1].text)) return false;
    if ((y == T_GT || y == T_SHR) && closes_generic_type(b->tok)) return false;
    if ((x == T_GT || x == T_SHR) && y == T_LPAREN && closes_generic_type(a->tok)) return false; // Max<T>(, Max<int>(
    // i++ and ++i: against what they change
    if ((y == T_PLUS_PLUS || y == T_MINUS_MINUS) && ends_operand(x)) return false;
    if ((x == T_PLUS_PLUS || x == T_MINUS_MINUS) && !(a->tok > 0 && ends_operand(DOC->toks[a->tok - 1].kind))) return false;
    // `operator +(`: the symbol names the operator, like a method's name.
    const bool operator_name = a->tok > 0 && DOC->toks[a->tok - 1].kind == T_IDENT
                            && str_eq_c(DOC->toks[a->tok - 1].text, "operator");
    if (y == T_LPAREN && operator_name) return false;
    if (y == T_LPAREN && DOC->query_keywords[a->tok]) return true;
    if (y == T_LPAREN || y == T_LBRACKET) return x != T_IDENT; // Calls, but `if (` and `* (`
    return true;
}

// Whether the `{` at token `i` starts a literal, like Body { position = p } or
// Combat.Health { amount = 1 }: it follows a name where an expression goes.
// Declarations have a word before their name (component Body {, input Keys {).
static bool opens_literal(const int i)
{
    if (i > 0 && DOC->toks[i - 1].kind == T_SWITCH) return true;
    int k = i - 1;
    if (k < 0 || DOC->toks[k].kind != T_IDENT || opens_enum(i)) return false; // `enum Voxel : byte {` isn't one
    while (k >= 2 && DOC->toks[k - 1].kind == T_DOT && DOC->toks[k - 2].kind == T_IDENT) k -= 2;
    if (k == 0) return false;
    const tok_kind before = DOC->toks[k - 1].kind;
    return before != T_IDENT && before != T_COMPONENT && before != T_SINGLETON && before != T_SEMI
        && before != T_LBRACE && before != T_RBRACE && before != T_RBRACKET;
}

// Whether the ')' at token `i` ends the header of an if or a loop, whose
// body can be a statement without braces on the next line.
static bool closes_header(const int i)
{
    if (DOC->toks[i].kind != T_RPAREN) return false;
    int parens = 0;
    for (int k = i; k > 0; k--) {
        if (DOC->toks[k].kind == T_RPAREN) {
            parens++;
        } else if (DOC->toks[k].kind == T_LPAREN && --parens == 0) {
            const tok_kind keyword = DOC->toks[k - 1].kind;
            return keyword == T_IF || keyword == T_WHILE || keyword == T_FOR || keyword == T_FOREACH || keyword == T_PARALLEL;
        }
    }
    return false;
}

// Whether the ')' at token `i` ends what a command is called with, `command(int slot)`: its name and what its
// code takes can go on the next line, which continues the header.
static bool closes_command_values(const int i)
{
    if (DOC->toks[i].kind != T_RPAREN) return false;
    int parens = 0;
    for (int k = i; k > 0; k--) {
        if (DOC->toks[k].kind == T_RPAREN) {
            parens++;
        } else if (DOC->toks[k].kind == T_LPAREN && --parens == 0) {
            return DOC->toks[k - 1].kind == T_IDENT && str_eq_c(DOC->toks[k - 1].text, "command");
        }
    }
    return false;
}

// How many levels deeper than its braces each token goes for the switch
// sections around it: statements under `case X:` go one level in, the labels
// stay at the switch's level.
static int *case_levels(void)
{
    int *levels = arena_alloc(sizeof(int) * ((size_t)DOC->tok_count + 1));
    // Per open brace: is it a switch's, and has a label started a section in it?
    bool *is_switch = arena_alloc(sizeof(bool) * ((size_t)DOC->tok_count + 1));
    bool *in_section = arena_alloc(sizeof(bool) * ((size_t)DOC->tok_count + 1));
    int depth = 0;
    int sections = 0; // Open braces whose section is running
    for (int i = 0; i < DOC->tok_count; i++) {
        const tok_kind k = DOC->toks[i].kind;
        const bool label = (k == T_CASE || (k == T_DEFAULT && is_default_label(i))) && depth > 0 && is_switch[depth - 1];
        const bool closing = k == T_RBRACE && depth > 0;
        levels[i] = sections - ((label || closing) && depth > 0 && in_section[depth - 1] ? 1 : 0);
        if (label && !in_section[depth - 1]) {
            in_section[depth - 1] = true;
            sections++;
        }
        if (k == T_LBRACE) {
            // switch (...) {: the ')' before it closes the '(' after `switch`.
            bool after_switch = false;
            if (i > 0 && DOC->toks[i - 1].kind == T_RPAREN) {
                int parens = 0;
                for (int j = i - 1; j >= 0; j--) {
                    if (DOC->toks[j].kind == T_RPAREN) parens++;
                    else if (DOC->toks[j].kind == T_LPAREN && --parens == 0) {
                        after_switch = j > 0 && DOC->toks[j - 1].kind == T_SWITCH;
                        break;
                    }
                }
            }
            is_switch[depth] = after_switch;
            in_section[depth] = false;
            depth++;
        } else if (closing) {
            depth--;
            if (in_section[depth]) sections--;
        }
    }
    return levels;
}

// The case_levels of what's at `text`: the first token that starts there or after.
static int case_level_at(const int *levels, const char *text)
{
    for (int i = 0; i < DOC->tok_count; i++) {
        if (token_start(&DOC->toks[i]) >= text) return levels[i];
    }
    return 0;
}

// BREAK_STACKED: the comma after a call in a list of calls before one block, whose next call starts a line
// as the first did.
enum { BREAK_BEFORE = 1, BREAK_AFTER = 2, BREAK_STACKED = 4 };

// Whether the ',' at token `i` is between calls listed before the block they
// share, `Draw.Blend(Blend.Add), Draw.Clip(panel) { ... }`: it follows a
// call's ')' with nothing open since `brace`, the brace it's in, which is a
// block's, and what it starts ends at a '{' rather than a ';'.
static bool stacks_calls(const int i, const int brace)
{
    if (i == 0 || DOC->toks[i - 1].kind != T_RPAREN || i + 1 >= DOC->tok_count || DOC->toks[i + 1].kind != T_IDENT) return false;
    if (brace < 0 || opens_literal(brace) || opens_enum(brace)) return false;
    int nested = 0;
    for (int k = i + 1; k < DOC->tok_count; k++) {
        const tok_kind kind = DOC->toks[k].kind;
        if (kind == T_LPAREN || kind == T_LBRACKET) nested++;
        else if (kind == T_RPAREN || kind == T_RBRACKET) nested--;
        else if (nested == 0 && kind == T_LBRACE) return DOC->toks[k - 1].kind == T_RPAREN;
        else if (nested == 0 && (kind == T_SEMI || kind == T_RBRACE)) return false;
        if (nested < 0) return false;
    }
    return false;
}

// Where lines break for C#-style braces, per token: around both braces of a
// block that spans lines (or isn't closed yet), and before an `else` that
// follows a block when its own block spans lines. Literals, and blocks on one
// line, stay as they are. Calls listed with commas before one block go one to
// a line.
static unsigned char *brace_breaks(void)
{
    unsigned char *breaks = arena_alloc((size_t)DOC->tok_count + 1);
    int *open = arena_alloc(sizeof(int) * ((size_t)DOC->tok_count + 1));
    int *nested_at = arena_alloc(sizeof(int) * ((size_t)DOC->tok_count + 1)); // What was open when each brace opened
    int depth = 0;
    int nested = 0; // Parentheses and brackets open
    for (int i = 0; i < DOC->tok_count; i++) {
        const tok_kind k = DOC->toks[i].kind;
        if (k == T_LPAREN || k == T_LBRACKET) nested++;
        if ((k == T_RPAREN || k == T_RBRACKET) && nested > 0) nested--;
        if (k == T_COMMA && depth > 0 && nested == nested_at[depth - 1] && stacks_calls(i, open[depth - 1])) {
            breaks[i] |= BREAK_AFTER | BREAK_STACKED;
        }
        if (k == T_LBRACE) {
            nested_at[depth] = nested;
            open[depth++] = i;
        } else if (k == T_RBRACE && depth > 0) {
            const int o = open[--depth];
            if (opens_literal(o) || DOC->toks[o].at.line == DOC->toks[i].at.line) continue;
            breaks[o] = BREAK_BEFORE | BREAK_AFTER;
            breaks[i] = BREAK_BEFORE | BREAK_AFTER;
        }
    }
    while (depth > 0) {
        const int o = open[--depth];
        if (!opens_literal(o)) breaks[o] = BREAK_BEFORE | BREAK_AFTER;
    }
    for (int i = 1; i + 1 < DOC->tok_count; i++) {
        if (DOC->toks[i].kind == T_ELSE && DOC->toks[i - 1].kind == T_RBRACE && (breaks[i + 1] & BREAK_BEFORE)) {
            breaks[i] |= BREAK_BEFORE;
        }
    }
    return breaks;
}

// The formatter's edits, each a line's (or the final line break): those that
// start on lines `first` to `last` (0-based) are written.
typedef struct line_edits {
    jbuf *out;
    int count;
    int first;
    int last;
} line_edits;

static void write_edit(line_edits *edits, const loc start, const loc end, const char *text, const size_t len)
{
    if (start.line - 1 < edits->first || start.line - 1 > edits->last) return;
    if (edits->count++) jb_put(edits->out, ",");
    jb_put(edits->out, "{\"range\":{\"start\":");
    write_position(edits->out, start);
    jb_put(edits->out, ",\"end\":");
    write_position(edits->out, end);
    jb_put(edits->out, "},\"newText\":");
    jb_string_n(edits->out, text, len);
    jb_put(edits->out, "}");
}

const char *analysis_format(int tab_size, const bool insert_spaces, const int first_line, const int last_line, jbuf *out)
{
    if (DOC->lex_errors > 0) return "The file has text Tide can't read. Fix that first.";
    const arena_mark temporary = arena_checkpoint();
    if (tab_size <= 0) tab_size = 4;
    // Each line's indentation depends on the lines before it, so the whole
    // document is formatted, and only the range's lines are changed.
    line_edits edits = {out, 0, first_line, last_line};

    const bool final_newline = DOC->src.len > 0 && DOC->src.text[DOC->src.len - 1] == '\n';
    const int line_count = DOC->lines.count - (final_newline ? 1 : 0); // The empty "line" after a final \n isn't one
    fmt_line *lines = arena_alloc(sizeof(fmt_line) * (size_t)(DOC->lines.count + 1));
    bool *verbatim = arena_alloc(sizeof(bool) * (size_t)(DOC->lines.count + 2));

    // Tokens and comments, line by line, in text order. Directives and the
    // lines they leave out stay as they are.
    for (int l = 1; l <= DOC->lines.count; l++) verbatim[l] = DOC->inactive[l] != 0;
    const char *p = DOC->lines.items[0];
    for (int i = 0; i <= DOC->tok_count; i++) {
        const token *t = &DOC->toks[i];
        const char *next = i < DOC->tok_count ? token_start(t) : DOC->src.text + DOC->src.len;
        while (p < next) {
            const char *code = past_inactive(p, next);
            if (code != p) {
                p = code;
                continue;
            }
            if (p + 1 < next && p[0] == '/' && (p[1] == '/' || p[1] == '*')) {
                const char *start = p;
                const int first_line = line_of(start);
                if (p[1] == '/') {
                    while (p < next && *p != '\n') p++;
                } else {
                    p += 2;
                    while (p + 1 < next && !(p[0] == '*' && p[1] == '/')) p++;
                    p += 2;
                }
                const int last_line = line_of(p - 1);
                // A comment over several lines keeps its first line's part here;
                // its other lines stay exactly as they are.
                const str first = line_text(first_line);
                const char *end = last_line == first_line ? p : first.ptr + first.len;
                while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
                const fmt_item item = {start, (int)(end - start), -1, false};
                vec_push(lines[first_line], item);
                for (int l = first_line + 1; l <= last_line; l++) verbatim[l] = true;
            } else {
                p++;
            }
        }
        if (i == DOC->tok_count) break;
        const bool unary = t->kind == T_MINUS && (i == 0 || !ends_operand_at(i - 1));
        const fmt_item item = {token_start(t), token_len(t), i, unary};
        vec_push(lines[t->at.line], item);
        p = next + token_len(t);
    }

    int last_content = 0;
    for (int l = 1; l <= line_count; l++) {
        if (lines[l].count > 0 || verbatim[l]) last_content = l;
    }
    const unsigned char *breaks = brace_breaks();
    const int *case_level = case_levels();
    const char *first_break = memchr(DOC->src.text, '\n', DOC->src.len);
    const char *newline = first_break && first_break > DOC->src.text && first_break[-1] == '\r' ? "\r\n" : "\n";

    jb_put(out, "[");
    int depth = 0;
    int top = 0; // The namespace blocks open: at that depth a line starts a declaration, as at a file's top
    int parens = 0;
    // `parens` at each brace depth: inside a literal in a call, like
    // Spawn(Body {, only parentheses opened since the brace continue a line.
    int *parens_at = arena_alloc(sizeof(int) * ((size_t)DOC->tok_count + 1));
    bool *enum_at = arena_alloc(sizeof(bool) * ((size_t)DOC->tok_count + 1)); // Each brace depth: an enum's members
    enum_at[0] = false;
    int pending = 0; // Extra indents for the statement after `if (...)` or `else` without braces
    bool blank_before = true; // Drops blank lines at the start of the file
    // The last line with code: did it end a statement or block, or open a braceless if?
    bool statement_open = false;
    bool opened_pending = false;
    bool ended_comma = false; // ...or ended with a comma, which in an enum ends a member
    bool command_open = false; // ...or ended with what a command is called with, whose name the next line has
    for (int l = 1; l <= line_count; l++) {
        const str original = line_text(l);
        const fmt_line *items = &lines[l];
        const loc start = {l, 1, A.doc};
        const loc end = {l, original.len + 1, A.doc};

        if (items->count == 0 && !verbatim[l]) {
            // Blank: at most one in a row, none at the start or the end.
            const bool drop = blank_before || l > last_content;
            if (drop && l < DOC->lines.count) {
                write_edit(&edits, start, (loc){l + 1, 1, A.doc}, "", 0);
            } else if (original.len > 0) {
                write_edit(&edits, start, end, "", 0);
            }
            blank_before = true;
            continue;
        }
        blank_before = false;

        // The line's pieces: it breaks before a token that must start a line,
        // and after one that must end it (comments stay behind it).
        int *starts = arena_alloc(sizeof(int) * ((size_t)items->count + 1));
        int pieces = 1;
        if (!verbatim[l]) {
            int prev_tok = items->items[0].tok;
            for (int k = 1; k < items->count; k++) {
                const int tok = items->items[k].tok;
                if (tok < 0) continue;
                if ((breaks[tok] & BREAK_BEFORE) || (prev_tok >= 0 && (breaks[prev_tok] & BREAK_AFTER))) starts[pieces++] = k;
                prev_tok = tok;
            }
        }
        starts[pieces] = items->count;

        sb text = {0};
        for (int piece = 0; piece < pieces; piece++) {
            // A line with no items has no array of them to point into
            const fmt_item *from = items->items ? &items->items[starts[piece]] : NULL;
            const fmt_item *to = items->items ? &items->items[starts[piece + 1]] : NULL;

            int last_tok = -1;
            for (const fmt_item *item = from; item < to; item++) {
                if (item->tok >= 0) last_tok = item->tok;
            }

            if (!verbatim[l]) {
                if (piece > 0) sb_put(&text, newline);
                const tok_kind first = from->tok >= 0 ? DOC->toks[from->tok].kind : T_EOF;
                int level = depth;
                if (first == T_RBRACE) level--;
                if (first != T_LBRACE) level += pending;
                level += from->tok >= 0 ? case_level[from->tok] : case_level_at(case_level, from->text);
                if (level < 0) level = 0;

                // A line that continues an expression or an argument list goes one
                // level deeper, or keeps its own indentation if that's deeper
                // still: code aligned under an opening parenthesis stays aligned.
                // ...and so does a command's name under what it's called with, where a declaration starts
                const bool continuation = (first != T_LBRACE && first != T_RBRACE && (depth > top || parens > 0)
                                           && ((parens > parens_at[depth] && first != T_RPAREN)
                                               || (statement_open && !opened_pending && !(enum_at[depth] && ended_comma))))
                                       || (command_open && first == T_IDENT);
                int own_width = 0;
                if (piece == 0) {
                    for (const char *c = original.ptr; c < from->text; c++) own_width += *c == '\t' ? tab_size : 1;
                }
                if (continuation && own_width > (level + 1) * tab_size) {
                    sb_putn(&text, original.ptr, (size_t)(from->text - original.ptr));
                } else {
                    if (continuation) level++;
                    for (int k = 0; k < level; k++) {
                        if (insert_spaces) sb_printf(&text, "%*s", tab_size, "");
                        else sb_put(&text, "\t");
                    }
                }
                for (const fmt_item *item = from; item < to; item++) {
                    if (item > from && item->tok < 0) {
                        // Before a trailing comment, keep the author's spacing (often alignment).
                        const char *gap = item[-1].text + item[-1].len;
                        if (item->text > gap) sb_putn(&text, gap, (size_t)(item->text - gap));
                        else sb_put(&text, " ");
                    } else if (item > from && space_between(item - 1, item)) {
                        sb_put(&text, " ");
                    }
                    sb_putn(&text, item->text, (size_t)item->len);
                }
            }

            for (const fmt_item *item = from; item < to; item++) {
                if (item->tok < 0) continue;
                switch (DOC->toks[item->tok].kind) {
                case T_LBRACE:
                    if (depth == top && namespace_brace(DOC->toks[item->tok].at)) top++;
                    parens_at[++depth] = parens;
                    enum_at[depth] = opens_enum(item->tok) || (item->tok > 0 && DOC->toks[item->tok - 1].kind == T_SWITCH);
                    break;
                case T_RBRACE:
                    if (depth > 0 && depth == top && namespace_brace(DOC->toks[item->tok].at)) top--;
                    if (depth > 0) depth--;
                    break;
                case T_LPAREN: parens++; break;
                case T_RPAREN: if (parens > 0) parens--; break;
                default: break;
                }
            }
            if (last_tok >= 0) {
                const tok_kind k = DOC->toks[last_tok].kind;
                opened_pending = false;
                const bool label = k == T_COLON && is_label_colon(last_tok);
                if (k == T_SEMI || k == T_LBRACE || k == T_RBRACE || label) {
                    pending = 0;
                } else if ((k == T_RPAREN && parens == 0 && closes_header(last_tok)) || k == T_ELSE) {
                    pending++;
                    opened_pending = true;
                }
                // The next call in a list before a block starts a line as the first did
                const bool stacked = k == T_COMMA && (breaks[last_tok] & BREAK_STACKED);
                statement_open = k != T_SEMI && k != T_LBRACE && k != T_RBRACE && !label && !stacked;
                ended_comma = k == T_COMMA;
                command_open = k == T_RPAREN && parens == 0 && depth == top && closes_command_values(last_tok);
            }
        }
        if (!verbatim[l] && (text.len != (size_t)original.len || memcmp(text.data, original.ptr, text.len) != 0)) {
            write_edit(&edits, start, end, text.data, text.len);
        }
    }

    if (!final_newline && last_content > 0 && last_content == line_count) {
        const loc end = {line_count, line_text(line_count).len + 1, A.doc};
        write_edit(&edits, end, end, newline, strlen(newline));
    }
    jb_put(out, "]");
    arena_rewind(temporary);
    return NULL;
}

// ---------------------------------------------------------------------------
// Assets: the files `asset` declarations name (docs/spec.md, Assets)
//
// A site is an `asset` declaration whose path is written as text there: where
// it's written, resolved from its file. The checker reads the files and says
// what's wrong at the path (asset_files.h); this adds what an editor does with
// that: the fixes, the completion, and the rewriting when a file is renamed.

void analysis_set_game_folders(const char *game_folder, const char *const *roots, const int root_count)
{
    free(asset_roots.game_folder);
    for (int i = 0; i < asset_roots.root_count; i++) free(asset_roots.roots[i]);
    free(asset_roots.roots);
    memset(&asset_roots, 0, sizeof asset_roots);
    if (game_folder) {
        asset_roots.game_folder = malloc(strlen(game_folder) + 1);
        if (!asset_roots.game_folder) abort();
        strcpy(asset_roots.game_folder, game_folder);
        const size_t n = strlen(asset_roots.game_folder); // Without its '/', as tide names it
        if (n > 1 && asset_roots.game_folder[n - 1] == '/') asset_roots.game_folder[n - 1] = '\0';
    }
    if (root_count > 0) {
        asset_roots.roots = calloc((size_t)root_count, sizeof(char *));
        if (!asset_roots.roots) abort();
        for (int i = 0; i < root_count; i++) {
            asset_roots.roots[i] = malloc(strlen(roots[i]) + 1);
            if (!asset_roots.roots[i]) abort();
            strcpy(asset_roots.roots[i], roots[i]);
        }
        asset_roots.root_count = root_count;
    }
}

// The hash of each file hashed so far, by its size and when it was written,
// so an analysis reads no file again that hasn't changed (malloc'd, kept
// across analyses).
typedef struct hashed_file {
    char *path;
    unsigned long long size;
    unsigned long long modified;
    bool changed;
    char hex[65];
} hashed_file;

static struct {
    hashed_file *items;
    int count;
    int cap;
} hashed;

void analysis_file_changed(const char *path)
{
    asset_files_changed(path);
    for (int i = 0; i < hashed.count; i++) {
        if (asset_path_same(hashed.items[i].path, path) || asset_path_under(hashed.items[i].path, path)) hashed.items[i].changed = true;
    }
}

static char *arena_copy(const char *text)
{
    return str_to_cstr(str_from(text));
}

static bool read_hash(const char *path, const unsigned long long size, char hex[65])
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char *data = malloc(size > 0 ? (size_t)size : 1);
    if (!data) abort();
    const size_t n = fread(data, 1, (size_t)size, f);
    fclose(f);
    asset_hash_of(data, n, hex);
    free(data);
    return true;
}

// The SHA-256 of the file at `path`, as hex: the one hashed before, unless
// its size or time changed. False when it can't be read.
static bool file_hash(const char *path, const unsigned long long size, const unsigned long long modified, char hex[65])
{
    hashed_file *known = NULL;
    for (int i = 0; i < hashed.count && !known; i++) {
        if (asset_path_same(hashed.items[i].path, path)) known = &hashed.items[i];
    }
    if (known && !known->changed && known->size == size && known->modified == modified) {
        memcpy(hex, known->hex, 65);
        return true;
    }
    if (!read_hash(path, size, hex)) return false;
    if (!known) {
        if (hashed.count == hashed.cap) {
            hashed.cap = hashed.cap ? hashed.cap * 2 : 16;
            hashed.items = realloc(hashed.items, sizeof(hashed_file) * (size_t)hashed.cap);
            if (!hashed.items) abort();
        }
        known = &hashed.items[hashed.count++];
        known->path = malloc(strlen(path) + 1);
        if (!known->path) abort();
        strcpy(known->path, path);
    }
    known->size = size;
    known->modified = modified;
    known->changed = false;
    memcpy(known->hex, hex, 65);
    return true;
}

static void collect_assets(void)
{
    static const char *const images[] = {".png", ".psd", ".jpg", ".jpeg", ".tga", ".bmp", ".dds"};
    static const char *const clips[] = {".wav", ".ogg", ".mp3", ".flac"};
    static const char *const models[] = {".glb", ".gltf", ".fbx", ".obj"};
    static const char *const profiles[] = {".humanoid.json"};
    for (int i = 0; i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->kind != DECL_ASSET || !d->value || !d->unit) continue;
        const int paths = d->value->kind == E_LIST ? d->value->args.count : 1;
        for (int n = 0; n < paths; n++) {
            const expr *value = d->value->kind == E_LIST ? d->value->args.items[n] : d->value;
            if (value->kind != E_STRING) continue; // A `const string` path has no site.
            int f = -1;
            for (int k = 0; k < A.file_count && f < 0; k++) {
                if (&A.files[k].src == d->unit->src) f = k;
            }
            const int tok = f >= 0 ? token_at((loc){value->at.line, value->at.col, f}) : -1;
            if (tok < 0 || A.files[f].toks[tok].kind != T_STRING) continue;
            asset_site site = {0};
            site.file = f;
            site.string = tok;
            site.path = A.files[f].toks[tok].text;
            site.many = d->asset_many || d->asset_kind == ASSET_CUBEMAP || d->asset_kind == ASSET_ANIMATIONS
                     || d->asset_kind == ASSET_TEXTURE_ARRAY;
            if (d->asset_kind == ASSET_GRID || d->asset_kind == ASSET_TEXTURE || d->asset_kind == ASSET_CUBEMAP
                || d->asset_kind == ASSET_TEXTURE_ARRAY) {
                site.formats = images;
                site.format_count = (int)(sizeof images / sizeof images[0]);
            } else if (d->asset_kind == ASSET_CLIP) {
                site.formats = clips;
                site.format_count = (int)(sizeof clips / sizeof clips[0]);
            } else if (d->asset_kind == ASSET_HUMANOID) {
                site.formats = profiles;
                site.format_count = 1;
            } else if (d->asset_kind == ASSET_MESH || d->asset_kind == ASSET_SKINNED || d->asset_kind == ASSET_ANIMATIONS
                       || d->asset_kind == ASSET_ANIMATION) {
                site.formats = models;
                site.format_count = (int)(sizeof models / sizeof models[0]) - (d->asset_kind == ASSET_MESH ? 0 : 1);
            }
            site.glob = asset_path_is_glob(site.path.ptr, (size_t)site.path.len);
            site.url = asset_path_is_url(site.path.ptr, (size_t)site.path.len);
            char *folder = asset_path_folder(A.files[f].src.path);
            site.folder = arena_copy(folder);
            if (!site.url) {
                char *abs = asset_path_join(folder, site.path.ptr, (size_t)site.path.len);
                site.abs = arena_copy(abs);
                free(abs);
            }
            free(folder);
            vec_push(A.assets, site);
        }
    }
}

static const asset_site *asset_site_at(const int tok)
{
    for (int i = 0; i < A.assets.count; i++) {
        if (A.assets.items[i].file == A.doc && A.assets.items[i].string == tok) return &A.assets.items[i];
    }
    return NULL;
}

static void add_asset_file(void *user, const char *path, const unsigned long long size)
{
    (void)user;
    const asset_file file = {arena_copy(path), size};
    vec_push(A.asset_files, file);
}

static int asset_file_order(const void *a, const void *b)
{
    return path_compare(((const asset_file *)a)->path, ((const asset_file *)b)->path);
}

// Every file of the game's folder and its packages', once per analysis, for
// finding a missing one: by the roots the server gave, or else the folders of
// the analysed files.
static void list_asset_files(void)
{
    if (A.asset_files_listed) return;
    A.asset_files_listed = true;
    if (asset_roots.root_count > 0) {
        for (int i = 0; i < asset_roots.root_count; i++) folder_find_files(asset_roots.roots[i], add_asset_file, NULL);
    } else {
        VEC(const char *) folders = {0};
        for (int f = 0; f < A.file_count; f++) {
            char *folder = asset_path_folder(A.files[f].src.path);
            bool seen = false;
            for (int k = 0; k < folders.count && !seen; k++) seen = asset_path_same(folders.items[k], folder);
            if (!seen) {
                vec_push(folders, arena_copy(folder));
                folder_find_files(folder, add_asset_file, NULL);
            }
            free(folder);
        }
    }
    if (A.asset_files.count > 0) {
        qsort(A.asset_files.items, (size_t)A.asset_files.count, sizeof(asset_file), asset_file_order);
    }
}

typedef VEC(const char *) asset_paths;

// A diagnostic at a site's path.
// The checker reports what's wrong with a site's path (asset_files.c), at
// the path's token: the editor's fixes attach to that diagnostic. Where the
// checker said nothing (its own check didn't get that far), one is made.
static int asset_diagnostic(const asset_site *site, const char *message)
{
    const loc at = A.files[site->file].toks[site->string].at;
    for (int i = 0; i < A.diags.count; i++) {
        const diagnostic *d = &A.diags.items[i];
        if (d->at.line == at.line && d->at.col == at.col && d->at.file == at.file && d->severity == DIAG_ERROR) return i;
    }
    diagnostic d = {DIAG_ERROR, at, {0}, {0}, {0, 0, 0}, 0, {NULL, 0}, NULL, -1};
    sb_put(&d.message, message);
    vec_push(A.diags, d);
    return A.diags.count - 1;
}

// Nothing at a site's path: where a file with the same bytes is now, with a
// fix that writes its path, or else the files of the same name, a fix each.
static void asset_missing(const asset_site *site, const asset_hashes *known)
{
    sb message = {0};
    sb_printf(&message, "there's no file at '" STR_FMT "' (%s)", STR_ARG(site->path), site->abs);
    const int diag = asset_diagnostic(site, message.data);
    char *from_game = asset_roots.game_folder ? asset_path_relative(asset_roots.game_folder, site->abs) : NULL;
    const asset_hash *hash = from_game ? asset_hashes_find(known, from_game) : NULL;
    free(from_game);
    list_asset_files();
    asset_paths found = {0};
    bool by_bytes = false;
    if (hash) {
        for (int i = 0; i < A.asset_files.count; i++) {
            const asset_file *file = &A.asset_files.items[i];
            unsigned long long modified = 0;
            char hex[65];
            if (file->size != hash->size || !folder_file_info(file->path, NULL, &modified)) continue;
            if (file_hash(file->path, file->size, modified, hex) && strcmp(hex, hash->hex) == 0) vec_push(found, file->path);
        }
        by_bytes = found.count > 0;
    }
    if (found.count == 0) {
        const char *name = asset_path_name(site->abs);
        for (int i = 0; i < A.asset_files.count; i++) {
            if (asset_path_same(asset_path_name(A.asset_files.items[i].path), name)) vec_push(found, A.asset_files.items[i].path);
        }
    }
    if (found.count == 0) return;
    diagnostic *d = &A.diags.items[diag];
    const bool said = strstr(d->message.data, "note:") != NULL; // The checker's note names the files already
    if (!said) sb_put(&d->message, by_bytes ? "\nnote: a file with the same bytes is at " : "\nnote: files of that name: ");
    for (int i = 0; i < found.count; i++) {
        char *relative = asset_path_relative(site->folder, found.items[i]);
        if (!said) sb_printf(&d->message, "%s'%s'", i > 0 ? ", " : "", relative);
        const asset_fix fix = {(int)(site - A.assets.items), diag, arena_copy(relative), by_bytes && i == 0};
        vec_push(A.asset_fixes, fix);
        free(relative);
        if (by_bytes) break; // One place: the first
    }
}

// What there is to offer at each site whose file is missing. The checker
// said so already, and wrote the hashes of the files that are there into the
// game's .tide/ (asset_files_save_hashes), keeping what it knew of the
// missing ones: that's what finds them by their bytes.
static void check_assets(void)
{
    asset_hashes known = {0};
    if (asset_roots.game_folder) asset_hashes_load(&known, asset_roots.game_folder);
    for (int i = 0; i < A.assets.count; i++) {
        const asset_site *site = &A.assets.items[i];
        if (site->url || site->glob) continue;
        if (!folder_file_info(site->abs, NULL, NULL)) asset_missing(site, &known);
    }
    asset_hashes_free(&known);
}

static loc asset_path_start(const asset_site *site)
{
    const loc at = A.files[site->file].toks[site->string].at;
    return (loc){at.line, at.col + 1, at.file};
}

static void asset_fix_actions(const int start_line, const int end_line, jbuf *out, int *written)
{
    for (int i = 0; i < A.asset_fixes.count; i++) {
        const asset_fix *f = &A.asset_fixes.items[i];
        const asset_site *site = &A.assets.items[f->site];
        if (site->file != A.doc) continue;
        const loc start = asset_path_start(site);
        if (start.line - 1 < start_line || start.line - 1 > end_line) continue;
        const loc end = {start.line, start.col + site->path.len, start.file};
        sb title = {0};
        sb_printf(&title, "Change to '%s'", f->path);
        quick_fix(out, written, title.data, f->preferred, &A.diags.items[f->diag], start, end, f->path);
    }
}

int analysis_asset_count(void)
{
    return A.assets.count;
}

const char *analysis_asset_path(const int i)
{
    return A.assets.items[i].abs;
}

bool analysis_asset_is_glob(const int i)
{
    return A.assets.items[i].glob;
}

const char *analysis_asset_folder(const int i)
{
    return A.assets.items[i].folder;
}

// Where `path` is once the renames happen: malloc'd, or NULL where it stays.
static char *moved_to(const char *path, const asset_rename *renames, const int count)
{
    for (int i = 0; i < count; i++) {
        const asset_rename *r = &renames[i];
        if (asset_path_same(path, r->old_path)) {
            char *out = malloc(strlen(r->new_path) + 1);
            if (!out) abort();
            strcpy(out, r->new_path);
            return out;
        }
        if (asset_path_under(path, r->old_path)) {
            const char *rest = path + strlen(r->old_path);
            char *out = malloc(strlen(r->new_path) + strlen(rest) + 1);
            if (!out) abort();
            sprintf(out, "%s%s", r->new_path, rest);
            return out;
        }
    }
    return NULL;
}

void analysis_rename_files(const asset_rename *renames, const int count, const asset_rename_edit_fn edit, void *user)
{
    for (int i = 0; i < A.assets.count; i++) {
        const asset_site *site = &A.assets.items[i];
        if (site->glob || site->url) continue;
        const int file = site->file;
        char *target = moved_to(site->abs, renames, count);
        char *declaring = moved_to(A.files[file].src.path, renames, count);
        if (!target && !declaring) continue;
        char *folder = declaring ? asset_path_folder(declaring) : NULL;
        char *relative = asset_path_relative(folder ? folder : site->folder, target ? target : site->abs);
        const char *was = str_to_cstr(site->path);
        if (!asset_path_same(relative, was)) {
            jbuf out = {0};
            const loc start = asset_path_start(site);
            jb_put(&out, "{\"range\":");
            write_edit_range(&out, start, (loc){start.line, start.col + site->path.len, start.file});
            jb_put(&out, ",\"newText\":");
            jb_string(&out, relative);
            jb_put(&out, "}");
            edit(user, A.files[file].uri, A.files[file].src.path, &out);
            jb_free(&out);
        }
        free(relative);
        free(folder);
        free(declaring);
        free(target);
    }
}

// Completion inside a site's path: the folders and files where the path so
// far leads, relative to the declaring file, the files of the type's format,
// and for a list or map, globs.
typedef struct asset_entries {
    VEC(const char *) folders;
    VEC(const char *) files;
} asset_entries;

static void add_asset_entry(void *user, const char *name, const bool is_folder)
{
    asset_entries *entries = user;
    if (is_folder) vec_push(entries->folders, arena_copy(name));
    else vec_push(entries->files, arena_copy(name));
}

static int name_order(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void asset_item(completion *c, const char *label, const int kind, const loc start, const loc end, const char *text,
                       const char *detail, const char sort)
{
    if (c->count++) jb_put(c->out, ",");
    jb_put(c->out, "{\"label\":");
    jb_string(c->out, label);
    jb_printf(c->out, ",\"kind\":%d,\"filterText\":", kind);
    jb_string(c->out, text);
    jb_printf(c->out, ",\"sortText\":\"%c", sort);
    jb_put(c->out, label);
    jb_put(c->out, "\",\"textEdit\":{\"range\":");
    write_edit_range(c->out, start, end);
    jb_put(c->out, ",\"newText\":");
    jb_string(c->out, text);
    jb_put(c->out, "}");
    if (detail) {
        jb_put(c->out, ",\"detail\":");
        jb_string(c->out, detail);
    }
    jb_put(c->out, "}");
}

static bool ends_with_fold(const char *name, const char *suffix)
{
    const size_t n = strlen(name);
    const size_t s = strlen(suffix);
    if (n < s) return false;
    for (size_t i = 0; i < s; i++) {
        if (tolower((unsigned char)name[n - s + i]) != tolower((unsigned char)suffix[i])) return false;
    }
    return true;
}

static void complete_asset_path(completion *c, const int tok, const loc at)
{
    enum { KIND_FILE = 17, KIND_FOLDER = 19 };
    const asset_site *site = asset_site_at(tok);
    if (!site || site->url) return;
    const token *t = &DOC->toks[tok];
    int offset = at.col - (t->at.col + 1);
    if (offset < 0) offset = 0;
    if (offset > site->path.len) offset = site->path.len;
    int segment = 0; // Where the part being typed starts
    for (int i = 0; i < offset; i++) {
        if (site->path.ptr[i] == '/' || site->path.ptr[i] == '\\') segment = i + 1;
    }
    char *base = asset_path_join(site->folder, site->path.ptr, (size_t)segment);
    const size_t n = strlen(base);
    if (n == 0 || base[n - 1] != '/') {
        base = realloc(base, n + 2);
        if (!base) abort();
        base[n] = '/';
        base[n + 1] = '\0';
    }
    const loc start = {at.line, t->at.col + 1 + segment, A.doc};
    asset_entries entries = {{0}, {0}};
    folder_list(base, add_asset_entry, &entries);
    if (entries.folders.count > 0) qsort(entries.folders.items, (size_t)entries.folders.count, sizeof(char *), name_order);
    if (entries.files.count > 0) qsort(entries.files.items, (size_t)entries.files.count, sizeof(char *), name_order);
    size_t top = 0;
    while (top < strlen(base) && !(base[top] == '/' && (top == 0 || base[top - 1] == ':'))) top++;
    if (strlen(base) > top + 1) asset_item(c, "../", KIND_FOLDER, start, at, "../", "The folder above", '0');
    for (int i = 0; i < entries.folders.count; i++) {
        sb label = {0};
        sb_printf(&label, "%s/", entries.folders.items[i]);
        asset_item(c, label.data, KIND_FOLDER, start, at, label.data, "A folder", '1');
    }
    if (site->many) {
        for (int i = 0; i < (site->format_count ? site->format_count : 1); i++) {
            const char *format = site->format_count ? site->formats[i] : "";
            sb any = {0};
            sb all = {0};
            sb_printf(&any, "*%s", format);
            sb_printf(&all, "**/*%s", format);
            asset_item(c, any.data, KIND_FILE, start, at, any.data, "Every matching file in this folder", '2');
            asset_item(c, all.data, KIND_FILE, start, at, all.data, "Every matching file in this folder and its subfolders", '2');
        }
    }
    for (int i = 0; i < entries.files.count; i++) {
        const char *name = entries.files.items[i];
        if (ends_with_fold(name, ".tide")) continue;
        bool accepted = site->format_count == 0;
        for (int k = 0; k < site->format_count && !accepted; k++) accepted = ends_with_fold(name, site->formats[k]);
        if (!accepted) continue;
        asset_item(c, name, KIND_FILE, start, at, name, NULL, '3');
    }
    free(base);
}

// ---------------------------------------------------------------------------
// Graphs (notes/visual-scripting.md): what an editor of a .tidegraph asks about the Tide it stands for

bool analysis_is_graph(void)
{
    return A.doc >= 0 && A.doc < A.file_count && DOC->graph && DOC->src.graph && DOC->src.graph->lowered;
}

void analysis_graph_text(jbuf *out)
{
    jb_put(out, "{\"text\":");
    jb_string_n(out, DOC->src.text, DOC->src.len);
    jb_put(out, ",\"spans\":[");
    const graph_map *map = DOC->src.graph;
    for (int i = 0; map && i < map->spans.count; i++) {
        const graph_span *s = &map->spans.items[i];
        jb_printf(out, "%s[%d,%d,%d]", i ? "," : "", s->start, s->end, s->id);
    }
    jb_put(out, "]}");
}

bool analysis_graph_position(const int offset, int *line, int *character)
{
    if (offset < 0 || (size_t)offset > DOC->src.len) return false;
    const char *at = DOC->src.text + offset;
    int l = 0;
    while (l + 1 < DOC->lines.count && DOC->lines.items[l + 1] <= at) l++;
    int units = 0;
    for (const char *p = DOC->lines.items[l]; p < at; p++) {
        const unsigned char c = (unsigned char)*p;
        if ((c & 0xC0) == 0x80) continue;
        units += c >= 0xF0 ? 2 : 1;
    }
    *line = l;
    *character = units;
    return true;
}

// Each node's type, the outermost expression of each first: what an editor colours its wires and ports by
typedef struct graph_types {
    const graph_map *map;
    int file;
    VEC(int) seen;
    jbuf *out;
    int written;
    void (*visit)(struct graph_types *t, const expr *e); // What's done with each expression of the file, outermost first
} graph_types;

static void types_stmt(graph_types *t, const stmt *s);

static void type_of_node(graph_types *t, const expr *e)
{
    if (e->at.file == t->file && e->at.line > 0 && e->type.kind != TY_ERROR) {
        const int id = graph_id_at(t->map, e->at);
        bool seen = false;
        for (int i = 0; i < t->seen.count && !seen; i++) seen = t->seen.items[i] == id;
        if (id && !seen) {
            vec_push(t->seen, id);
            jb_printf(t->out, "%s\"%d\":", t->written++ ? "," : "", id);
            jb_string(t->out, type_name(e->type));
        }
    }
}

static void types_expr(graph_types *t, const expr *e)
{
    if (!e) return;
    t->visit(t, e);
    types_expr(t, e->object);
    types_expr(t, e->lhs);
    types_expr(t, e->rhs);
    types_expr(t, e->cond);
    types_expr(t, e->lambda_body);
    for (int i = 0; i < e->args.count; i++) types_expr(t, e->args.items[i]);
    for (int i = 0; i < e->inits.count; i++) types_expr(t, e->inits.items[i].value);
    types_stmt(t, e->block);
}

static void types_stmt(graph_types *t, const stmt *s)
{
    if (!s) return;
    types_expr(t, s->value);
    types_expr(t, s->target);
    types_expr(t, s->cond);
    types_expr(t, s->by);
    types_expr(t, s->offset);
    for (int i = 0; i < s->stmts.count; i++) types_stmt(t, s->stmts.items[i]);
    for (int i = 0; i < s->cases.count; i++) {
        for (int k = 0; k < s->cases.items[i].labels.count; k++) types_expr(t, s->cases.items[i].labels.items[k]);
        for (int k = 0; k < s->cases.items[i].body.count; k++) types_stmt(t, s->cases.items[i].body.items[k]);
    }
    types_stmt(t, s->init);
    types_stmt(t, s->step);
    types_stmt(t, s->then_stmt);
    types_stmt(t, s->else_stmt);
}

static void types_decl(graph_types *t, const decl *d)
{
    if (!d || d->kind == DECL_GENERIC || d->kind == DECL_GENERIC_STRUCT) return; // Their types are their instances'
    types_stmt(t, d->body);
    types_stmt(t, d->sanitize);
    types_stmt(t, d->predict);
    types_expr(t, d->value);
    for (int i = 0; i < d->fields.count; i++) types_expr(t, d->fields.items[i].default_value);
    for (int i = 0; i < d->params.count; i++) types_expr(t, d->params.items[i].default_value);
    for (int i = 0; i < d->members.count; i++) types_expr(t, d->members.items[i].value);
    for (int i = 0; i < d->methods.count; i++) types_decl(t, d->methods.items[i]);
    if (d->written_payload) {
        for (int i = 0; i < d->written_payload->fields.count; i++) types_expr(t, d->written_payload->fields.items[i].default_value);
    }
}

void analysis_graph_types(jbuf *out)
{
    graph_types t = {DOC->src.graph, A.doc, {0}, out, 0, type_of_node};
    jb_put(out, "{");
    for (int i = 0; A.prog && i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->at.file == A.doc) types_decl(&t, d);
    }
    for (int i = 0; A.prog && i < A.prog->settings.count; i++) {
        const decl *d = A.prog->settings.items[i];
        if (d->at.file == A.doc) types_decl(&t, d);
    }
    jb_put(out, "}");
}

static int unresolved_param_names(const expr *call, str *names, str *types, str *rest, int max);

// A call the checker couldn't take (one with an input not wired yet), or took with no names to show of its own
// (Spawn, Scene.Load), written as analysis_graph_calls writes the others, unless its node already has been
static void unresolved_call(graph_types *t, const expr *e)
{
    enum { MOST = 32 };
    if ((e->kind != E_CALL && e->kind != E_METHOD) || e->at.file != t->file || e->at.line <= 0) return;
    const int id = graph_id_at(t->map, e->at);
    bool seen = !id;
    for (int i = 0; i < t->seen.count && !seen; i++) seen = t->seen.items[i] == id;
    if (seen) return;
    str names[MOST], types[MOST];
    str rest;
    const int count = unresolved_param_names(e, names, types, &rest, MOST);
    if (count <= 0) return;
    vec_push(t->seen, id);
    jb_printf(t->out, "%s\"%d\":{\"params\":[", t->written++ ? "," : "", id);
    for (int k = 0; k < count; k++) {
        if (k) jb_put(t->out, ",");
        jb_string(t->out, str_to_cstr(names[k]));
    }
    jb_put(t->out, "],\"types\":[");
    for (int k = 0; k < count; k++) {
        if (k) jb_put(t->out, ",");
        jb_string(t->out, str_to_cstr(types[k]));
    }
    jb_put(t->out, "],\"args\":[");
    for (int k = 0; k < e->args.count && k < count; k++) jb_printf(t->out, "%s%d", k ? "," : "", k);
    jb_put(t->out, "]");
    if (rest.len) {
        jb_put(t->out, ",\"rest\":");
        jb_string(t->out, str_to_cstr(rest));
    }
    jb_put(t->out, "}");
}

// What each call's node calls with: {"<id>": {"params": ["value", "min", "max"], "types": ["float", "", ""],
// "args": [0, 1, 2]}}: the callee's parameters' names (the game's function's, or the built-in form the call
// took), their types where the game declares them, and the parameter each written argument goes to; and "rest",
// the name of one that takes any number (Spawn's "components"), where there is one. Of a call the checker couldn't
// take, or took with no names of its own, the engine's forms' (unresolved_call).
void analysis_graph_calls(jbuf *out)
{
    enum { MOST = 32 };
    const graph_map *map = DOC->src.graph;
    VEC(int) seen = {0};
    int written = 0;
    jb_put(out, "{");
    for (int i = 0; i < A.calls.count; i++) {
        const expr *call = A.calls.items[i];
        if (call->at.file != A.doc || call->at.line <= 0) continue;
        const int id = graph_id_at(map, call->at);
        bool again = !id;
        for (int k = 0; k < seen.count && !again; k++) again = seen.items[k] == id;
        if (again) continue;
        str names[MOST], builtin[MOST];
        const int count = call_param_names(call, names, builtin, MOST);
        if (count <= 0) continue;
        vec_push(seen, id);
        const decl *command = called_command(call);
        const decl *callee = !command && (call->call == CALL_METHOD || call->call == CALL_FUNCTION || call->call == CALL_EFFECT)
                           ? call->method : NULL;
        jb_printf(out, "%s\"%d\":{\"params\":[", written++ ? "," : "", id);
        for (int k = 0; k < count; k++) {
            if (k) jb_put(out, ",");
            jb_string(out, str_to_cstr(names[k]));
        }
        jb_put(out, "],\"types\":[");
        for (int k = 0; k < count; k++) {
            if (k) jb_put(out, ",");
            const type t = command && k < command->fields.count ? command->fields.items[k].type
                         : callee && k < callee->params.count ? callee->params.items[k].type : (type){TY_ERROR, NULL};
            if (t.kind != TY_ERROR) jb_string(out, type_name(t));
            else if (!command && !callee) jb_string(out, str_to_cstr(builtin[k]));
            else jb_put(out, "\"\"");
        }
        jb_put(out, "],\"args\":[");
        for (int n = 0; n < written_count(call); n++) jb_printf(out, "%s%d", n ? "," : "", written_param(call, n));
        jb_put(out, "]");
        // A mesh draw takes more after what it has (a transform, a texture, a vert, a frag, values), as it says
        if (call->call == CALL_DRAW && call->object && is_mesh_draw(call->object->name, call->name)) jb_put(out, ",\"rest\":\"more\"");
        jb_put(out, "}");
    }
    // Calls the checker couldn't take, as one with an input not wired yet: what the engine's signatures say
    graph_types t = {map, A.doc, {0}, out, written, unresolved_call};
    t.seen.items = seen.items; t.seen.count = seen.count; t.seen.cap = seen.cap;
    for (int i = 0; A.prog && i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (d->at.file == A.doc) types_decl(&t, d);
    }
    jb_put(out, "}");
}

// What the game itself declares, by name as the document writes it, for an editor to tell the game's own from
// the engine's among what's offered: {"game": {"Ball": "component", "Heal": "function"}, "packages": {...}}.
// Systems, views and handlers aren't named by code, and aren't in it.
void analysis_graph_names(jbuf *out)
{
    jb_put(out, "{");
    for (int pass = 0; pass < 2; pass++) {
        jb_put(out, pass ? ",\"packages\":{" : "\"game\":{");
        int written = 0;
        for (int i = 0; A.prog && i < A.prog->decls.count; i++) {
            const decl *d = A.prog->decls.items[i];
            if (d->at.file < 0 || d->at.file >= A.file_count || d->at.line <= 0) continue; // The engine's own
            if ((A.files[d->at.file].src.package != NULL) != (pass == 1)) continue;
            if (d->kind == DECL_SYSTEM || d->kind == DECL_SHADER || d->kind == DECL_SETTINGS || d->kind == DECL_METHOD
                || d->generic_of || d->type_param || !d->name.len) continue;
            jb_put(out, written++ ? "," : "");
            jb_string(out, name_for(d));
            jb_put(out, ":");
            jb_string(out, decl_keyword(d));
        }
        jb_put(out, "}");
    }
    // ...and of the engine's own, its components and singletons (Transform, Time, Session): what code that takes them
    // runs for, for an editor's words ("Every tick, for each entity with", or once a tick)
    jb_put(out, ",\"engine\":{");
    int written = 0;
    for (int i = 0; A.prog && i < A.prog->decls.count; i++) {
        const decl *d = A.prog->decls.items[i];
        if (!(d->at.file < 0 || d->at.file >= A.file_count || d->at.line <= 0)) continue;
        if ((d->kind != DECL_COMPONENT && d->kind != DECL_SINGLETON) || !d->name.len || d->generic_of) continue;
        jb_put(out, written++ ? "," : "");
        jb_string(out, name_for(d));
        jb_put(out, ":");
        jb_string(out, decl_keyword(d));
    }
    jb_put(out, "}");
    // ...and the engine's settings, each with its type, what it is when it isn't set and what it does: what a
    // settings card offers to add, and the control for each one's value
    jb_put(out, ",\"settings\":{");
    int count;
    const setting *all = settings_list(&count);
    for (int i = 0; i < count; i++) {
        const type t = {all[i].kind, all[i].kind == TY_ENUM && A.prog ? A.prog->prediction : NULL};
        jb_put(out, i ? "," : "");
        jb_string(out, all[i].name);
        jb_put(out, ":{\"type\":");
        // (startScene names a scene or a prefab: "scene")
        jb_string(out, t.kind == TY_VOID ? "scene" : t.kind == TY_ENUM && !t.decl ? "int" : type_name(t));
        jb_put(out, ",\"otherwise\":");
        jb_string(out, all[i].otherwise ? all[i].otherwise : "");
        jb_put(out, ",\"doc\":");
        jb_string(out, all[i].doc ? all[i].doc : "");
        jb_put(out, "}");
    }
    jb_put(out, "}");
    jb_put(out, "}");
}

void analysis_graph_node_type(const int node, jbuf *out)
{
    jbuf types = {0};
    analysis_graph_types(&types);
    const json *all = json_parse(types.data ? types.data : "{}", types.len);
    char key[16];
    snprintf(key, sizeof key, "%d", node);
    const char *type = json_str(json_get(all, key));
    if (type) jb_string(out, type);
    else jb_put(out, "null");
    jb_free(&types);
}
