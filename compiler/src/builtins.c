#include "builtins.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "types.h"

// Every built-in math function maps to a tide/math.h function named
// tide_<lowercase name>_<type suffix>, for example Math.Dot on float3 is
// tide_dot_f3. Formulas and semantics follow Unity.Mathematics. Draw functions
// map to tide/draw.h, and GUI and GUILayout to tide/gui.h.

static const type T_F = {TY_FLOAT, NULL};
static const type T_D = {TY_DOUBLE, NULL};
static const type T_WHOLE = {TY_INT, NULL};
static const type T_F2 = {TY_FLOAT2, NULL};
static const type T_F3 = {TY_FLOAT3, NULL};
static const type T_F4 = {TY_FLOAT4, NULL};
static const type T_COLOR = {TY_COLOR, NULL};
static const type T_STR = {TY_STRING, NULL};
static const type T_CHR = {TY_CHAR, NULL};
static const type T_Q = {TY_QUATERNION, NULL};
static const type T_F4X4 = {TY_FLOAT4X4, NULL};
static const type T_F3X3 = {TY_FLOAT3X3, NULL};
static const type T_NONE = {TY_VOID, NULL};
static const type T_BOOL = {TY_BOOL, NULL};

// The Anchor enum in signatures. The table outlives programs, so it can't
// hold the enum's declaration: calls match it against the program's own.
static const type T_ANCHOR = {TY_ENUM, NULL};
static const decl *anchor_decl;

// The Shape struct, which Draw.Shape takes, the same way.
static decl shape_struct;
static const type T_SHAPE = {TY_STRUCT, &shape_struct};
static const decl *shape_decl;

// ...and the Blend enum, which Draw.Blend does.
static decl blend_enum;
static const type T_BLEND = {TY_ENUM, &blend_enum};
static const decl *blend_decl;
// ...and the Depth enum, which Draw.Depth does.
static decl depth_enum;
static const type T_DEPTH = {TY_ENUM, &depth_enum};
static const decl *depth_decl;
// ...and the Cull enum, which Draw.Cull does.
static decl cull_enum;
static const type T_CULL = {TY_ENUM, &cull_enum};
static const decl *cull_decl;
// And Font, which Draw.Text and Draw.MeasureText take.
static const type T_FONT = {TY_FONT, NULL};
// ...and Unity's own objects, in a game made in Unity: what Draw.UnityMesh and Audio.Play take.
static const type T_UNITY_MESH = {TY_UNITY_MESH, NULL};
static const type T_UNITY_MATERIAL = {TY_UNITY_MATERIAL, NULL};
static const type T_UNITY_CLIP = {TY_UNITY_CLIP, NULL};
// ...and the Format enum, what a render target is made to hold.
static decl format_enum;
static const type T_FORMAT = {TY_ENUM, &format_enum};
static const decl *format_decl;

void builtins_use_format(const decl *format)
{
    format_decl = format;
}

// ...and the StencilTest and StencilOp enums, which Draw.Stencil takes.
static decl stencil_test_enum, stencil_op_enum;
static const type T_STENCIL_TEST = {TY_ENUM, &stencil_test_enum};
static const type T_STENCIL_OP = {TY_ENUM, &stencil_op_enum};
static const decl *stencil_test_decl, *stencil_op_decl;

void builtins_use_stencil(const decl *test, const decl *op)
{
    stencil_test_decl = test;
    stencil_op_decl = op;
}

// The GUITheme and GUIControl structs, which the GUI takes and gives, the same way.
static decl theme_struct, control_struct;
static const type T_THEME = {TY_STRUCT, &theme_struct};
static const type T_CONTROL = {TY_STRUCT, &control_struct};
static const decl *theme_decl, *control_decl;

void builtins_use_gui(const decl *theme, const decl *control)
{
    theme_decl = theme;
    control_decl = control;
}

static const decl *vertices_decl, *vertices3_decl, *indices_decl, *pixels_decl, *filter_decl, *wrap_decl, *transforms_decl;
static const decl *bytes_decl, *paths_decl;
static decl io_bytes, io_paths;
static const type T_BYTES = {TY_LIST, &io_bytes};
static const type T_PATHS = {TY_LIST, &io_paths};

void builtins_use_io(const decl *bytes, const decl *paths)
{
    bytes_decl = bytes;
    paths_decl = paths;
}

void builtins_use(const decl *anchor, const decl *shape, const decl *blend, const decl *depth, const decl *cull)
{
    anchor_decl = anchor;
    shape_decl = shape;
    blend_decl = blend;
    depth_decl = depth;
    cull_decl = cull;
    // Another program's: this one's come with its first mesh draw
    vertices_decl = vertices3_decl = indices_decl = pixels_decl = filter_decl = wrap_decl = transforms_decl = NULL;
    bytes_decl = paths_decl = NULL;
}

// What Draw.Mesh takes, the same way: these stand for the program's own
// List<Vertex>, List<Vertex3>, List<int>, Grid2<Color>, Filter and Wrap.
static decl mesh_vertices, mesh_vertices3, mesh_indices, mesh_pixels, mesh_filter, mesh_wrap, mesh_transforms, mesh_instances;
static const type T_VERTICES = {TY_LIST, &mesh_vertices};
static const type T_VERTICES3 = {TY_LIST, &mesh_vertices3};
static const type T_INDICES = {TY_LIST, &mesh_indices};
static const type T_FILTER = {TY_ENUM, &mesh_filter};
static const type T_WRAP = {TY_ENUM, &mesh_wrap};
static const type T_TRANSFORMS = {TY_LIST, &mesh_transforms};
// Editor signatures for ordinary instance structs: the checker resolves these itself.
static const type T_INSTANCES = {TY_LIST, &mesh_instances};
static const type T_RECT = {TY_RECT, NULL};
static const type T_TEXTURE = {TY_TEXTURE, NULL};
static const type T_CLIP = {TY_CLIP, NULL};
static const type T_TARGET = {TY_RENDER_TARGET, NULL};

void builtins_use_mesh(const decl *vertices, const decl *vertices3, const decl *indices, const decl *pixels,
                       const decl *filter, const decl *wrap, const decl *transforms)
{
    vertices_decl = vertices;
    vertices3_decl = vertices3;
    indices_decl = indices;
    pixels_decl = pixels;
    filter_decl = filter;
    wrap_decl = wrap;
    transforms_decl = transforms;
}

void builtins_use_sampling(const decl *filter, const decl *wrap)
{
    filter_decl = filter;
    wrap_decl = wrap;
}

// Whether `t` stands for one of the program's types Draw.Mesh takes.
static bool mesh_type(const type t)
{
    return t.decl == &mesh_vertices || t.decl == &mesh_vertices3 || t.decl == &mesh_indices || t.decl == &mesh_pixels
        || t.decl == &mesh_filter || t.decl == &mesh_wrap || t.decl == &mesh_transforms || t.decl == &mesh_instances;
}

// A signature's type as a program sees it.
static type real_type(const type t)
{
    if (t.decl == &io_bytes && bytes_decl) return (type){TY_LIST, (decl *)bytes_decl};
    if (t.decl == &io_paths && paths_decl) return (type){TY_LIST, (decl *)paths_decl};
    if (t.kind == TY_ENUM && !t.decl) return (type){TY_ENUM, (decl *)anchor_decl};
    if (t.decl == &shape_struct && shape_decl) return (type){TY_STRUCT, (decl *)shape_decl};
    if (t.decl == &blend_enum && blend_decl) return (type){TY_ENUM, (decl *)blend_decl};
    if (t.decl == &depth_enum && depth_decl) return (type){TY_ENUM, (decl *)depth_decl};
    if (t.decl == &cull_enum && cull_decl) return (type){TY_ENUM, (decl *)cull_decl};
    if (t.decl == &format_enum && format_decl) return (type){TY_ENUM, (decl *)format_decl};
    if (t.decl == &stencil_test_enum && stencil_test_decl) return (type){TY_ENUM, (decl *)stencil_test_decl};
    if (t.decl == &stencil_op_enum && stencil_op_decl) return (type){TY_ENUM, (decl *)stencil_op_decl};
    if (t.decl == &theme_struct && theme_decl) return (type){TY_STRUCT, (decl *)theme_decl};
    if (t.decl == &control_struct && control_decl) return (type){TY_STRUCT, (decl *)control_decl};
    if (t.decl == &mesh_vertices && vertices_decl) return (type){TY_LIST, (decl *)vertices_decl};
    if (t.decl == &mesh_vertices3 && vertices3_decl) return (type){TY_LIST, (decl *)vertices3_decl};
    if (t.decl == &mesh_indices && indices_decl) return (type){TY_LIST, (decl *)indices_decl};
    if (t.decl == &mesh_pixels && pixels_decl) return (type){TY_GRID, (decl *)pixels_decl};
    if (t.decl == &mesh_filter && filter_decl) return (type){TY_ENUM, (decl *)filter_decl};
    if (t.decl == &mesh_wrap && wrap_decl) return (type){TY_ENUM, (decl *)wrap_decl};
    if (t.decl == &mesh_transforms && transforms_decl) return (type){TY_LIST, (decl *)transforms_decl};
    return t;
}

static const char *signature_type_name(const type t)
{
    if (t.decl == &io_bytes) return "List<byte>";
    if (t.decl == &io_paths) return "List<string>";
    if (t.decl == &mesh_vertices) return "List<Vertex>";
    if (t.decl == &mesh_vertices3) return "List<Vertex3>";
    if (t.decl == &mesh_indices) return "List<int>";
    if (t.decl == &mesh_pixels) return "Grid2<Color>";
    if (t.decl == &mesh_filter) return "Filter";
    if (t.decl == &mesh_wrap) return "Wrap";
    if (t.decl == &mesh_transforms) return "List<float4x4>";
    if (t.decl == &mesh_instances) return "List<T>";
    if (t.decl == &shape_struct) return "Shape";
    if (t.decl == &blend_enum) return "Blend";
    if (t.decl == &depth_enum) return "Depth";
    if (t.decl == &cull_enum) return "Cull";
    if (t.decl == &format_enum) return "Format";
    if (t.decl == &stencil_test_enum) return "StencilTest";
    if (t.decl == &stencil_op_enum) return "StencilOp";
    if (t.decl == &theme_struct) return "GUITheme";
    if (t.decl == &control_struct) return "GUIControl";
    return t.kind == TY_ENUM && !t.decl ? "Anchor" : type_name(t);
}

// ---------------------------------------------------------------------------
// Component-wise functions: take float or int scalars and vectors, mixed
// freely as long as the vectors have one size; scalars widen to that size.

static const struct {
    const char *name;
    int argc;
    bool ints; // Works on ints too; otherwise ints convert to float.
} componentwise[] = {
    {"Abs", 1, true}, {"Sign", 1, true}, {"Min", 2, true}, {"Max", 2, true}, {"Clamp", 3, true},
    {"Floor", 1, false}, {"Ceil", 1, false}, {"Round", 1, false}, {"Trunc", 1, false}, {"Frac", 1, false},
    {"Sqrt", 1, false}, {"Rsqrt", 1, false}, {"Saturate", 1, false}, {"Radians", 1, false}, {"Degrees", 1, false},
    {"Sin", 1, false}, {"Cos", 1, false}, {"Tan", 1, false}, {"Asin", 1, false}, {"Acos", 1, false},
    {"Atan", 1, false}, {"Atan2", 2, false}, {"Exp", 1, false}, {"Exp2", 1, false}, {"Log", 1, false},
    {"Log2", 1, false}, {"Log10", 1, false}, {"Pow", 2, false}, {"Step", 2, false},
    {"Lerp", 3, false}, {"Unlerp", 3, false}, {"SmoothStep", 3, false},
};

#define COMPONENTWISE_COUNT (sizeof componentwise / sizeof componentwise[0])

// ---------------------------------------------------------------------------
// Fixed signatures, tried in order; the first whose parameters accept the
// arguments (with implicit int -> float widening) wins.
//
// The table is built once and kept for the whole process, so its strings are
// malloc'd rather than taken from the arena, which the language server resets.

#define MAX_PARAMS 8

typedef struct signature {
    const char *owner;
    const char *name;
    type result;
    int argc;
    type params[MAX_PARAMS];
    const char *c_name;
    const char *param_names; // "center, radius, color", or NULL
    const char *doc;         // One line for editors, or NULL
    unsigned mut;            // A bit per parameter the call changes: the argument's variable itself
    int gui;                 // GUI_ID and GUI_CONTAINER, or which form of a draw setting it is: DRAW_BLOCK, DRAW_SET
    const char *pack;        // The function that makes the one value c_name takes of the arguments, or NULL
    // The parameters a call can leave out, its last `optional`: each one's
    // default as Tide writes it ("false"), which its C function is passed then
    int optional;
    const char *defaults[MAX_PARAMS];
    unsigned out;            // A bit per `out` parameter, which the call makes: its bit in `mut` is set too
} signature;

#define MAX_SIGNATURES 512

static signature signatures[MAX_SIGNATURES];
static int signature_count;

static const char *permanent(const char *s)
{
    const size_t n = strlen(s) + 1;
    char *out = malloc(n);
    if (!out) {
        fprintf(stderr, "tidec: out of memory\n");
        exit(1);
    }
    memcpy(out, s, n);
    return out;
}

// tide_<lowercase name>_<suffix>, from the arena.
static const char *c_function(const char *name, const type t)
{
    char buf[128];
    int n = snprintf(buf, sizeof buf, "tide_");
    for (const char *p = name; *p && n < (int)sizeof buf - 1; p++) buf[n++] = (char)tolower((unsigned char)*p);
    snprintf(buf + n, sizeof buf - (size_t)n, "_%s", type_suffix(t));
    char *out = arena_alloc(strlen(buf) + 1);
    memcpy(out, buf, strlen(buf));
    return out;
}

static signature *add(const char *owner, const char *name, const type result, const char *c_name,
                      const int argc, const type p0, const type p1, const type p2)
{
    if (signature_count == MAX_SIGNATURES) {
        fprintf(stderr, "tidec: too many built-in signatures (raise MAX_SIGNATURES)\n");
        exit(1);
    }
    signature *s = &signatures[signature_count++];
    *s = (signature){owner, name, result, argc, {p0, p1, p2, T_NONE, T_NONE, T_NONE}, permanent(c_name), NULL, NULL, 0, 0, NULL, 0, {NULL}, 0};
    return s;
}

// The last parameter of `s` is one a call can leave out, for the value
// `text`, as Tide writes it: `bool overwrite = false`.
static signature *defaulted(signature *s, const char *text)
{
    s->optional = 1;
    s->defaults[s->argc - 1] = text;
    return s;
}

// A mesh draw's last two parameters are ones a call can leave out, the wrap
// alone or both: how its texture is read between cells, and past its edges.
// `argc` is how many parameters it has before them.
static signature *sampled(signature *s, const int argc)
{
    s->argc = argc + 2;
    s->params[argc] = T_FILTER;
    s->params[argc + 1] = T_WRAP;
    s->optional = 2;
    s->defaults[argc] = "the texture's";
    s->defaults[argc + 1] = "the texture's";
    return s;
}

// A GUI function from its parameters as Tide writes them:
// "string label, mut float value, float min, float max", or with one the call
// makes, "string label, mut string value, out bool entered".
static void add_gui(const char *owner, const char *name, const type result, const char *c_name, const char *params,
                    const int gui, const char *doc)
{
    signature *s = add(owner, name, result, c_name, 0, T_NONE, T_NONE, T_NONE);
    s->gui = gui;
    s->doc = doc;
    sb names = {0};
    for (const char *p = params; *p;) {
        const char *end = strchr(p, ',');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        char buf[64];
        snprintf(buf, sizeof buf, "%.*s", (int)n, p);
        const bool out = strncmp(buf, "out ", 4) == 0;
        const bool mut = out || strncmp(buf, "mut ", 4) == 0; // An out one goes by address too
        char *type_text = buf + (mut ? 4 : 0);
        char *space = strchr(type_text, ' ');
        *space = '\0';
        type t = {TY_ERROR, NULL};
        if (strcmp(type_text, "string") == 0) t = T_STR;
        else if (strcmp(type_text, "Anchor") == 0) t = T_ANCHOR;
        else if (strcmp(type_text, "GUITheme") == 0) t = T_THEME;
        else builtin_type_named(str_from(type_text), &t);
        if (out) s->out |= 1u << s->argc;
        if (mut) s->mut |= 1u << s->argc;
        s->params[s->argc++] = t;
        sb_printf(&names, "%s%s", names.len ? ", " : "", space + 1);
        p = end ? end + 2 : p + n;
    }
    s->param_names = permanent(names.data ? names.data : "");
}

// A widget in both GUI, at a rect, and GUILayout, laid out: tide_gui_<c> and
// tide_gui_layout_<c>.
static void add_widget(const char *name, const type result, const char *c, const char *params, const int gui,
                       const char *doc)
{
    char c_name[64];
    char with_rect[256];
    snprintf(with_rect, sizeof with_rect, params[0] ? "Rect rect, %s" : "Rect rect", params);
    snprintf(c_name, sizeof c_name, "tide_gui_%s", c);
    add_gui("GUI", name, result, c_name, with_rect, gui, doc);
    snprintf(c_name, sizeof c_name, "tide_gui_layout_%s", c);
    add_gui("GUILayout", name, result, c_name, params, gui, doc);
}

// Its parameters' names, as calls and editors show them: "a, b"
static signature *named(signature *s, const char *param_names)
{
    s->param_names = param_names;
    return s;
}

static void describe(signature *s, const char *param_names, const char *doc)
{
    s->param_names = param_names;
    s->doc = doc;
}

// A draw setting in its two forms: `name`, around a block, which puts back what
// it found when the block ends (c_push), and Set`name`, for the draws that
// follow (c_set). `what` says what it sets, and `pack` names the function that
// makes the one value both take of their arguments, or is NULL. `argc`
// parameters, each a `const type *`.
static void add_setting(const char *owner, const char *name, const char *c_push, const char *c_set, const char *pack,
                        const char *param_names, const char *what, const int argc, ...)
{
    type params[MAX_PARAMS];
    va_list types;
    va_start(types, argc);
    for (int i = 0; i < argc; i++) params[i] = *va_arg(types, const type *);
    va_end(types);
    char set_name[64];
    snprintf(set_name, sizeof set_name, "Set%s", name);
    sb around = {0}, after = {0};
    sb_printf(&around, "%s For the draws in its block: what it found is put back when the block ends, however the block "
                       "is left. To set it for the draws that follow instead, `%s.%s`.", what, owner, set_name);
    sb_printf(&after, "%s For the draws after it, in this view and the views that follow, until it's set again: every "
                      "frame starts over. Around some draws only, `%s.%s(...) { ... }`.", what, owner, name);
    for (int form = 0; form < 2; form++) {
        signature *g = add(owner, form ? permanent(set_name) : name, T_NONE, form ? c_set : c_push, 0, T_NONE, T_NONE, T_NONE);
        for (int i = 0; i < argc; i++) g->params[i] = params[i];
        g->argc = argc;
        g->gui = form ? DRAW_SET : DRAW_BLOCK;
        g->pack = pack;
        g->param_names = param_names;
        g->doc = permanent(form ? after.data : around.data);
    }
}

// A setting's Set form with no arguments, which puts it back as each frame starts.
static void add_unset(const char *owner, const char *name, const char *c_name, const char *doc)
{
    signature *g = add(owner, name, T_NONE, c_name, 0, T_NONE, T_NONE, T_NONE);
    g->gui = DRAW_SET;
    g->doc = doc;
}

// A Draw function of up to MAX_PARAMS parameters: `argc` of them, each a `const type *`.
static signature *add_draw(const char *name, const char *c_name, const char *param_names, const char *doc, const int argc, ...)
{
    signature *s = add("Draw", name, T_NONE, c_name, 0, T_NONE, T_NONE, T_NONE);
    va_list types;
    va_start(types, argc);
    for (int i = 0; i < argc; i++) s->params[i] = *va_arg(types, const type *);
    va_end(types);
    s->argc = argc;
    describe(s, param_names, doc);
    return s;
}

static void build_signatures(void)
{
    if (signature_count > 0) return;

    const type transfer_types[] = {T_F, T_F3, T_COLOR};
    for (int i = 0; i < 3; i++) {
        const type t = transfer_types[i];
        describe(add("Math", "ToLinear", t, c_function("tolinear", t), 1, t, T_NONE, T_NONE), "value",
                 "Converts sRGB to linear light. RGB clamps to [0,1], NaN gives zero; Color alpha is unchanged.");
        describe(add("Math", "ToDisplay", t, c_function("todisplay", t), 1, t, T_NONE, T_NONE), "value",
                 "Converts linear light to sRGB. RGB clamps to [0,1], NaN gives zero; Color alpha is unchanged.");
    }

    for (int n = 2; n <= 4; n++) {
        const type v = vector_type(true, n);
        named(add("Math", "Dot", T_F, c_function("dot", v), 2, v, v, T_NONE), "a, b");
        named(add("Math", "Length", T_F, c_function("length", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "LengthSq", T_F, c_function("lengthsq", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Distance", T_F, c_function("distance", v), 2, v, v, T_NONE), "a, b");
        named(add("Math", "DistanceSq", T_F, c_function("distancesq", v), 2, v, v, T_NONE), "a, b");
        describe(add("Math", "Normalize", v, c_function("normalize", v), 1, v, T_NONE, T_NONE), "vector",
                 "The vector at length 1. One too short to have a direction, like a move with no key held, gives "
                 "zero, never NaN.");
        named(add("Math", "Reflect", v, c_function("reflect", v), 2, v, v, T_NONE), "direction, normal");
        named(add("Math", "Csum", T_F, c_function("csum", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Cmin", T_F, c_function("cmin", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Cmax", T_F, c_function("cmax", v), 1, v, T_NONE, T_NONE), "vector");
    }
    named(add("Math", "Cross", T_F3, "tide_cross_f3", 2, T_F3, T_F3, T_NONE), "a, b");
    for (int n = 1; n <= 4; n++) {
        const type v = vector_type(false, n);
        const type f = vector_type(true, n);
        describe(add("Math", "AsInt", v, c_function("asint", f), 1, f, T_NONE, T_NONE), "value",
                 "The same 32 bits as an int, component by component. This reinterprets float bits without a numeric conversion; Math.AsFloat reverses it.");
        describe(add("Math", "AsFloat", f, c_function("asfloat", v), 1, v, T_NONE, T_NONE), "bits",
                 "The same 32 bits as a float, component by component. This reinterprets int bits without a numeric conversion; Math.AsInt reverses it.");
        describe(add("Math", "Hash", (type){TY_INT, NULL}, c_function("hash", v), 1, v, T_NONE, T_NONE), "value",
                 "A well-mixed int from 0 to 2147483647, the same for the same value on every machine: random numbers "
                 "from cells, indices and seeds, like `Math.Hash(int3(x, y, seed)) % 6`. It's xxHash32 of the "
                 "value's bytes, without the top bit. A frag or vert gets the same number on every GPU.");
    }
    describe(add("Math", "Hash", (type){TY_INT, NULL}, "tide_hash_l", 1, (type){TY_LONG, NULL}, T_NONE, T_NONE), "value",
             "A well-mixed int from 0 to 2147483647, the same for the same value on every machine: xxHash32 of the "
             "long's 8 bytes, without the top bit. A GPU has no long: a frag or vert hashes its halves, "
             "`Math.Hash(int2(int(x), int(x >> 32)))`, which is the same number.");
    for (int n = 1; n <= 4; n++) {
        const type f = vector_type(true, n);
        describe(add("Math", "Hash", (type){TY_INT, NULL}, c_function("hash", f), 1, f, T_NONE, T_NONE), "value",
                 "xxHash32 of the float's exact bits, component by component, without the top bit. The same as Math.Hash(Math.AsInt(value)); positive and negative zero hash differently.");
    }

    // Noise (engine/src/noise.c): a point, and a seed a call can leave out.
    // On the GPU it's the same formulas (shader.c), so a frag draws what the match computed.
    for (int n = 2; n <= 3; n++) {
        const type v = vector_type(true, n);
        describe(defaulted(add("Math", "Perlin", T_F, c_function("perlin", v), 2, v, T_WHOLE, T_NONE), "0"), "point, seed",
                 "Gradient (Perlin) noise at a point: smooth, from -1 to 1, and 0 at every whole number, so its features "
                 "are about a unit across. Scale the point for finer or coarser noise, and add octaves for detail. "
                 "The same point gives the same number on every machine, and on every GPU up to its rounding; another "
                 "seed is another field of noise.");
        describe(defaulted(add("Math", "Simplex", T_F, c_function("simplex", v), 2, v, T_WHOLE, T_NONE), "0"), "point, seed",
                 "Simplex noise at a point: smooth, about -1 to 1, with no grid showing through, and cheaper than "
                 "Perlin in 3D. Its features are about a unit across. The same point gives the same number on every "
                 "machine; another seed is another field of noise.");
        describe(defaulted(add("Math", "Cellular", T_F2, c_function("cellular", v), 2, v, T_WHOLE, T_NONE), "0"), "point, seed",
                 "Cellular (Worley) noise at a point: a feature point in every unit cell, and the distances to the nearest "
                 "one (x) and the next nearest (y), from 0 to about 1.4. `y - x` is 0 on the borders between cells. "
                 "The same point gives the same distances on every machine; another seed moves every feature point.");
    }

    // A Random's methods: tide/random.h, with the generator first, by address,
    // as each steps it. Formulas follow Unity.Mathematics' Random.
    const type r_int = {TY_INT, NULL};
    describe(add("Random", "NextInt", r_int, "tide_random_next_int", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A random int from 0 to 2147483647, like `Math.Hash`'s, so `%` never goes negative.");
    describe(add("Random", "NextInt", r_int, "tide_random_next_int_below", 1, r_int, T_NONE, T_NONE), "max",
             "A random int from 0 up to `max`, `max` excluded: `NextInt(6)` is 0 to 5. 0 when `max` isn't above 0.");
    describe(add("Random", "NextInt", r_int, "tide_random_next_int_between", 2, r_int, r_int, T_NONE), "min, max",
             "A random int from `min` up to `max`, `max` excluded: `NextInt(1, 7)` is a die. `min` when `max` isn't above it.");
    describe(add("Random", "NextFloat", T_F, "tide_random_next_float", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A random float from 0 up to 1, 1 excluded.");
    describe(add("Random", "NextFloat", T_F, "tide_random_next_float_below", 1, T_F, T_NONE, T_NONE), "max",
             "A random float from 0 up to `max`, `max` excluded. 0 when `max` isn't above 0.");
    describe(add("Random", "NextFloat", T_F, "tide_random_next_float_between", 2, T_F, T_F, T_NONE), "min, max",
             "A random float from `min` up to `max`, `max` excluded. `min` when `max` isn't above it.");
    describe(add("Random", "NextBool", T_BOOL, "tide_random_next_bool", 0, T_NONE, T_NONE, T_NONE), NULL,
             "True or false, each as likely.");
    describe(add("Random", "NextFloat2", T_F2, "tide_random_next_float2", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A float2 with each component from 0 up to 1: a point in the unit square.");
    describe(add("Random", "NextFloat2", T_F2, "tide_random_next_float2_between", 2, T_F2, T_F2, T_NONE), "min, max",
             "A float2 with each component from `min`'s up to `max`'s: a point in a rectangle.");
    describe(add("Random", "NextFloat3", T_F3, "tide_random_next_float3", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A float3 with each component from 0 up to 1: a point in the unit cube.");
    describe(add("Random", "NextFloat3", T_F3, "tide_random_next_float3_between", 2, T_F3, T_F3, T_NONE), "min, max",
             "A float3 with each component from `min`'s up to `max`'s: a point in a box.");
    describe(add("Random", "NextFloat2Direction", T_F2, "tide_random_next_float2_direction", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A float2 of length 1, every direction as likely.");
    describe(add("Random", "NextFloat3Direction", T_F3, "tide_random_next_float3_direction", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A float3 of length 1, every direction as likely.");
    describe(add("Random", "NextQuaternionRotation", T_Q, "tide_random_next_quaternion_rotation", 0, T_NONE, T_NONE, T_NONE), NULL,
             "A rotation, every one as likely.");

    // Double hashes and vector geometry
    for (int n = 1; n <= 4; n++) {
        const type v = double_vector_type(n);
        describe(add("Math", "Hash", (type){TY_INT, NULL}, c_function("hash", v), 1, v, T_NONE, T_NONE), "value",
                 "xxHash32 of the double's exact binary64 bits, component by component, without the top bit; signed zeros hash differently.");
    }
    for (int n = 2; n <= 4; n++) {
        const type v = double_vector_type(n);
        const type scalar = {TY_DOUBLE, NULL};
        named(add("Math", "Dot", scalar, c_function("dot", v), 2, v, v, T_NONE), "a, b");
        named(add("Math", "Length", scalar, c_function("length", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "LengthSq", scalar, c_function("lengthsq", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Distance", scalar, c_function("distance", v), 2, v, v, T_NONE), "a, b");
        named(add("Math", "DistanceSq", scalar, c_function("distancesq", v), 2, v, v, T_NONE), "a, b");
        describe(add("Math", "Normalize", v, c_function("normalize", v), 1, v, T_NONE, T_NONE), "vector",
                 "A double vector at length 1; a squared length at or below the smallest normal double, or NaN, gives zero.");
        named(add("Math", "Reflect", v, c_function("reflect", v), 2, v, v, T_NONE), "direction, normal");
        named(add("Math", "Csum", scalar, c_function("csum", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Cmin", scalar, c_function("cmin", v), 1, v, T_NONE, T_NONE), "vector");
        named(add("Math", "Cmax", scalar, c_function("cmax", v), 1, v, T_NONE, T_NONE), "vector");
    }
    named(add("Math", "Cross", double_vector_type(3), "tide_cross_d3", 2, double_vector_type(3), double_vector_type(3), T_NONE), "a, b");

    // Quaternions
    named(add("Math", "Dot", T_F, "tide_dot_q", 2, T_Q, T_Q, T_NONE), "a, b");
    describe(add("Math", "Normalize", T_Q, "tide_normalize_q", 1, T_Q, T_NONE, T_NONE), "rotation",
             "The quaternion at length 1, which a rotation has to be. One too short, like a field nothing set, "
             "gives the identity, never NaN.");
    named(add("Math", "Mul", T_Q, "tide_mul_q", 2, T_Q, T_Q, T_NONE), "a, b");
    named(add("Math", "Mul", T_F3, "tide_rotate_q", 2, T_Q, T_F3, T_NONE), "rotation, vector");
    named(add("Math", "Rotate", T_F3, "tide_rotate_q", 2, T_Q, T_F3, T_NONE), "rotation, vector");
    named(add("Math", "Inverse", T_Q, "tide_inverse_q", 1, T_Q, T_NONE, T_NONE), "rotation");
    named(add("Math", "Conjugate", T_Q, "tide_conjugate_q", 1, T_Q, T_NONE, T_NONE), "rotation");
    named(add("Math", "Slerp", T_Q, "tide_slerp_q", 3, T_Q, T_Q, T_F), "a, b, t");
    named(add("Math", "Nlerp", T_Q, "tide_nlerp_q", 3, T_Q, T_Q, T_F), "a, b, t");
    named(add("Math", "Forward", T_F3, "tide_forward_q", 1, T_Q, T_NONE, T_NONE), "rotation");
    named(add("Math", "Up", T_F3, "tide_up_q", 1, T_Q, T_NONE, T_NONE), "rotation");
    named(add("Math", "Right", T_F3, "tide_right_q", 1, T_Q, T_NONE, T_NONE), "rotation");
    named(add("Math", "Angle", T_F, "tide_angle_q", 2, T_Q, T_Q, T_NONE), "a, b");

    // Matrices
    for (int n = 2; n <= 4; n++) {
        const type m = matrix_type(n);
        const type v = vector_type(true, n);
        char mul_vec[64];
        snprintf(mul_vec, sizeof mul_vec, "tide_mul_%s_%s", type_suffix(m), type_suffix(v));
        named(add("Math", "Mul", m, c_function("mul", m), 2, m, m, T_NONE), "a, b");
        named(add("Math", "Mul", v, mul_vec, 2, m, v, T_NONE), "matrix, vector");
        named(add("Math", "Transpose", m, c_function("transpose", m), 1, m, T_NONE, T_NONE), "matrix");
        named(add("Math", "Inverse", m, c_function("inverse", m), 1, m, T_NONE, T_NONE), "matrix");
        named(add("Math", "Determinant", T_F, c_function("determinant", m), 1, m, T_NONE, T_NONE), "matrix");
    }
    named(add("Math", "Transform", T_F3, "tide_transform_f4x4", 2, T_F4X4, T_F3, T_NONE), "matrix, point");
    named(add("Math", "Rotate", T_F3, "tide_rotate_f4x4", 2, T_F4X4, T_F3, T_NONE), "matrix, vector");

    // Double matrices
    for (int n = 2; n <= 4; n++) {
        const type m = double_matrix_type(n);
        const type v = double_vector_type(n);
        char mul_vec[64];
        snprintf(mul_vec, sizeof mul_vec, "tide_mul_%s_%s", type_suffix(m), type_suffix(v));
        named(add("Math", "Mul", m, c_function("mul", m), 2, m, m, T_NONE), "a, b");
        named(add("Math", "Mul", v, mul_vec, 2, m, v, T_NONE), "matrix, vector");
        named(add("Math", "Transpose", m, c_function("transpose", m), 1, m, T_NONE, T_NONE), "matrix");
        named(add("Math", "Inverse", m, c_function("inverse", m), 1, m, T_NONE, T_NONE), "matrix");
        named(add("Math", "Determinant", T_D, c_function("determinant", m), 1, m, T_NONE, T_NONE), "matrix");
    }
    named(add("Math", "Transform", double_vector_type(3), "tide_transform_d4x4", 2, double_matrix_type(4), double_vector_type(3), T_NONE), "matrix, point");
    named(add("Math", "Rotate", double_vector_type(3), "tide_rotate_d4x4", 2, double_matrix_type(4), double_vector_type(3), T_NONE), "matrix, vector");

    // Ways to build quaternions and matrices
    describe(add("quaternion", "AxisAngle", T_Q, "tide_axisangle_q", 2, T_F3, T_F, T_NONE),
             "axis, angle", "A rotation of `angle` radians around `axis`.");
    describe(add("quaternion", "Euler", T_Q, "tide_euler_q", 1, T_F3, T_NONE, T_NONE),
             "radians", "A rotation from Euler angles in radians: Z first, then X, then Y.");
    signature *euler = add("quaternion", "Euler", T_Q, "tide_euler_q", 3, T_F, T_F, T_F);
    euler->pack = "tide_f3";
    describe(euler, "x, y, z", "A rotation from Euler angles in radians: Z first, then X, then Y.");
    describe(add("quaternion", "LookRotation", T_Q, "tide_lookrotation_q", 2, T_F3, T_F3, T_NONE),
             "forward, up", "A rotation that looks along `forward`, with `up` as up.");
    describe(add("quaternion", "FromToRotation", T_Q, "tide_fromto_q", 2, T_F3, T_F3, T_NONE),
             "from, to", "The shortest rotation between directions of any length. Zero or nonfinite directions give identity; "
             "opposite directions use a deterministic perpendicular axis.");
    describe(add("float4x4", "TRS", T_F4X4, "tide_trs_f4x4", 3, T_F3, T_Q, T_F3),
             "translation, rotation, scale", "A transform: scale, then rotate, then translate.");
    describe(add("float4x4", "Translate", T_F4X4, "tide_translate_f4x4", 1, T_F3, T_NONE, T_NONE),
             "translation", "A translation matrix.");
    describe(add("float4x4", "Scale", T_F4X4, "tide_scaling_f4x4", 1, T_F3, T_NONE, T_NONE),
             "scale", "A scale matrix, without rotation or translation.");
    signature *perspective = add("float4x4", "PerspectiveFov", T_F4X4, "tide_perspectivefov_f4x4", 3, T_F, T_F, T_F);
    perspective->argc = 4;
    perspective->params[3] = T_F;
    describe(perspective, "verticalFov, aspect, near, far",
             "A perspective projection, for `Draw.Camera(transform, projection)`: `verticalFov` in radians, and "
             "`aspect` the screen's width over its height. It takes what a camera sees, looking down -z as "
             "OpenGL's and Unity's views do, to the screen, from `near` to `far`.");
    signature *ortho = add("float4x4", "Ortho", T_F4X4, "tide_ortho_f4x4", 3, T_F, T_F, T_F);
    ortho->argc = 4;
    ortho->params[3] = T_F;
    describe(ortho, "width, height, near, far",
             "An orthographic projection, for `Draw.Camera(transform, projection)`: a box `width` by `height` "
             "around the camera's axis, from `near` to `far`, with no perspective.");

    describe(add("double4x4", "TRS", double_matrix_type(4), "tide_trsq_d4x4", 3, double_vector_type(3), T_Q, double_vector_type(3)),
             "translation, rotation, scale", "Scale, then rotate with a quaternion widened before matrix arithmetic, then translate.");
    describe(add("double4x4", "TRS", double_matrix_type(4), "tide_trs_d4x4", 3, double_vector_type(3), double_matrix_type(3), double_vector_type(3)),
             "translation, rotation, scale", "Scale, then rotate with a double3x3, then translate.");
    describe(add("double4x4", "Translate", double_matrix_type(4), "tide_translate_d4x4", 1, double_vector_type(3), T_NONE, T_NONE),
             "translation", "A translation matrix.");
    describe(add("double4x4", "Scale", double_matrix_type(4), "tide_scaling_d4x4", 1, double_vector_type(3), T_NONE, T_NONE),
             "scale", "A scale matrix, without rotation or translation.");
    signature *double_perspective = add("double4x4", "PerspectiveFov", double_matrix_type(4), "tide_perspectivefov_d4x4", 3, T_D, T_D, T_D);
    double_perspective->argc = 4;
    double_perspective->params[3] = T_D;
    describe(double_perspective, "verticalFov, aspect, near, far",
             "A binary64 perspective projection: `verticalFov` in radians, and "
             "`aspect` the screen's width over its height. It takes what a camera sees, looking down -z as "
             "OpenGL's and Unity's views do, to the screen, from `near` to `far`.");
    signature *double_ortho = add("double4x4", "Ortho", double_matrix_type(4), "tide_ortho_d4x4", 3, T_D, T_D, T_D);
    double_ortho->argc = 4;
    double_ortho->params[3] = T_D;
    describe(double_ortho, "width, height, near, far",
             "A binary64 orthographic projection: a box `width` by `height` "
             "around the camera's axis, from `near` to `far`, with no perspective.");

    // Sound, in local code: tide/audio.h. Codegen passes the frame's audio list first, and a Clip through
    // tide_clip_of, which finds its samples in the pack.
    {
        signature *play = add("Audio", "Play", T_NONE, "tide_audio_play", 3, T_CLIP, T_F, T_F);
        play->optional = 2;
        play->defaults[1] = "1";
        play->defaults[2] = "1";
        describe(play, "clip, volume, pitch",
                 "Plays a clip once, from its start: a one-shot the mixer owns from then on, with nothing to stop it. `volume` "
                 "1 is the clip as it is, and `pitch` 1 its own speed (2 an octave up). Plain stereo, from nowhere in particular.");
        signature *unity = add("Audio", "Play", T_NONE, "tide_audio_play_external", 2, T_UNITY_CLIP, T_F, T_NONE);
        unity->optional = 1;
        unity->defaults[1] = "1";
        describe(unity, "clip, volume",
                 "In a game made in Unity: plays one of Unity's AudioClips once, through Unity's own audio, at `volume`. "
                 "It's Unity's sound: Tide's buses, effects and `Sound` fields have nothing of it. The clip is a local "
                 "field a prefab or a scene sets in Unity's inspector; unset, and outside Unity, nothing plays.");
        signature *flat = add("Audio", "Play", T_NONE, "tide_audio_play_at2", 4, T_CLIP, T_F2, T_F);
        flat->params[3] = T_F;
        flat->optional = 2;
        flat->defaults[2] = "1";
        flat->defaults[3] = "1";
        describe(flat, "clip, position, volume, pitch",
                 "Plays a clip once from `position` in the world (z 0): heard from the side it's on against the listener, "
                 "and quieter with its distance (at its volume within 1 unit, silent past 50, unless the view sets a falloff).");
        signature *placed = add("Audio", "Play", T_NONE, "tide_audio_play_at", 4, T_CLIP, T_F3, T_F);
        placed->params[3] = T_F;
        placed->optional = 2;
        placed->defaults[2] = "1";
        placed->defaults[3] = "1";
        describe(placed, "clip, position, volume, pitch",
                 "Plays a clip once from `position` in the world: heard from the side it's on against the listener, and quieter "
                 "with its distance (at its volume within 1 unit, silent past 50, unless the view sets a falloff).");
    }

    describe(add("Audio", "SetListener", T_NONE, "tide_audio_set_listener", 2, T_F3, T_Q, T_NONE), "position, rotation",
             "Where this frame's spatial sounds are heard from, and which way it faces (its right is +x turned by `rotation`): "
             "for the frames after too, until it's set again or the frame ends. Without it, the origin, facing +z.");
    describe(add("Audio", "SetListener", T_NONE, "tide_audio_set_listener2", 1, T_F2, T_NONE, T_NONE), "center",
             "The listener at a 2D place (z 0), facing +z: a sound to its right is heard on the right.");
    describe(add("Audio", "SetFalloff", T_NONE, "tide_audio_set_falloff", 2, T_F, T_F, T_NONE), "near, far",
             "How a spatial sound's volume falls off with its distance from the listener: at its volume within `near`, "
             "silent past `far`, and as `near / distance` between, scaled to reach 0 at `far`. 1 and 50 without it.");

    // Drawing, in views: tide/draw.h. Codegen passes the view's draw list first.
    describe(add("Draw", "Clear", T_NONE, "tide_draw_clear", 1, T_COLOR, T_NONE, T_NONE),
             "color", "Fills the whole screen, or what the clip leaves of it, and clears depth and stencil. No blend, tint "
             "or transform changes a clear.");
    describe(add("Draw", "ClearDepth", T_NONE, "tide_draw_clear_depth", 0, T_NONE, T_NONE, T_NONE),
             "", "Sets depth back alone, over the whole screen or what the clip leaves of it: colors and stencil stay, "
             "and the 3D meshes drawn after are in front of everything drawn before.");
    // The settings: what the draws after them, or in their block, are drawn with (tide/draw.h's Settings)
    add_setting("Draw", "Blend", "tide_draw_push_blend", "tide_draw_set_blend", NULL, "mode",
                "How what's drawn goes over what's there: `Blend.Alpha` (by its alpha, each frame's first), `Blend.Add` "
                "(added to it, as light is), `Blend.Multiply` (what's there times it) or `Blend.Replace` (in its place, "
                "alpha too). It's the window's: a render target has its own, `target.Blend`.",
                1, &T_BLEND);
    add_unset("Draw", "SetBlend", "tide_draw_unset_blend", "Back to `Blend.Alpha`, as each frame starts.");
    add_setting("Draw", "Tint", "tide_draw_push_tint", "tide_draw_set_tint", NULL, "color",
                "What everything drawn has its color multiplied by, alpha too: `Color(1, 1, 1, 0.5)` fades it by half. "
                "It's the window's: a render target has its own, `target.Tint`. In a block, it multiplies the tint "
                "there is.",
                1, &T_COLOR);
    add_unset("Draw", "SetTint", "tide_draw_unset_tint", "No tint, as each frame starts.");
    // Stencil: both forms, with or without what's stored
    static const char stencil_doc[] =
        "What the draws do with stencil, a number from 0 to 255 for each pixel beside its depth: they draw only where "
        "`test` passes, `value` against the number stored there (`StencilTest.Equal`: where it's `value`; "
        "`StencilTest.Less`: where `value` is less than it; `StencilTest.Always`, each frame's first: everywhere), and "
        "where they draw, `operation` says what becomes of the stored number.";
    add_setting("Draw", "Stencil", "tide_draw_push_stencil", "tide_draw_set_stencil", "tide_stencil_tested", "test, value",
                stencil_doc, 2, &T_STENCIL_TEST, &T_WHOLE);
    add_setting("Draw", "Stencil", "tide_draw_push_stencil", "tide_draw_set_stencil", "tide_stencil_stored",
                "test, value, operation", stencil_doc, 3, &T_STENCIL_TEST, &T_WHOLE, &T_STENCIL_OP);
    add_unset("Draw", "SetStencil", "tide_draw_unset_stencil",
              "No stencil test, and nothing stored, as each frame starts.");
    static const char transform_doc[] =
        "Moves, turns and scales the 2D draws (shapes, text and 2D meshes), in the units they're in, about (0, 0): scaled, then turned by "
        "`rotation` (radians, from +x towards +y), then moved by `offset`. Shapes stay shapes; text that's only moved "
        "and scaled as much each way stays fitted to pixels, and turned or stretched text is drawn without. In a "
        "block, it's inside the transform there is.";
    add_setting("Draw", "Transform", "tide_draw_push_transform", "tide_draw_set_transform", "tide_draw_transform_moved",
                "offset", transform_doc, 1, &T_F2);
    add_setting("Draw", "Transform", "tide_draw_push_transform", "tide_draw_set_transform", "tide_draw_transform_turned",
                "offset, rotation", transform_doc, 2, &T_F2, &T_F);
    add_setting("Draw", "Transform", "tide_draw_push_transform", "tide_draw_set_transform", "tide_draw_transform_scaled",
                "offset, rotation, scale", transform_doc, 3, &T_F2, &T_F, &T_F);
    add_setting("Draw", "Transform", "tide_draw_push_transform", "tide_draw_set_transform", "tide_draw_transform_trs",
                "offset, rotation, scale", transform_doc, 3, &T_F2, &T_F, &T_F2);
    add_setting("Draw", "Transform", "tide_draw_push_transform", "tide_draw_set_transform", "tide_draw_transform_matrix",
                "matrix",
                "Puts the 2D draws through a matrix, in the units they're in: its first two columns are where (1, 0) "
                "and (0, 1) go, and its third where (0, 0) does. In a block, it's inside the transform there is.",
                1, &T_F3X3);
    add_setting("Draw", "Transform", "tide_draw_push_transform_3d", "tide_draw_set_transform_3d", NULL, "transform",
                "Puts the 3D meshes through `transform` on their way to the world, each after its own. In a block, it's "
                "inside the transform there is.",
                1, &T_F4X4);
    add_unset("Draw", "SetTransform", "tide_draw_unset_transforms", "No transform, 2D or 3D, as each frame starts.");
    add_setting("Draw", "Depth", "tide_draw_push_depth", "tide_draw_set_depth", NULL, "mode",
                "What the 3D meshes do with depth: `Depth.ReadWrite` (each frame's first: a mesh is hidden behind what's "
                "nearer and hides what's drawn behind it later, whatever the order), `Depth.Read` (hidden behind what's "
                "nearer, and hides nothing: what's see-through, drawn after what's solid, like decals, glass and smoke), "
                "`Depth.None` (drawn over whatever is there), `Depth.Only` (read and written, and no color: a pre-pass, "
                "whose frag can still discard and cover) or `Depth.Equal` (drawn only where its depth is the one there, "
                "writing none: lit after a pre-pass, each covered pixel once). Only 3D meshes have depth: the 2D draws "
                "(shapes, text and 2D meshes) draw over what's there, in order, whatever this says.",
                1, &T_DEPTH);
    add_unset("Draw", "SetDepth", "tide_draw_unset_depth", "Back to `Depth.ReadWrite`, as each frame starts.");
    add_setting("Draw", "DepthBias", "tide_draw_push_depth_bias", "tide_draw_set_depth_bias", NULL, "constant, slope",
                "Depth offset for 3D draws: positive pushes away from the camera. Constant is truncated precision steps; slope scales depth slope. Blocks restore the prior setting.", 2, &T_F, &T_F);
    add_setting("Draw", "DepthBias", "tide_draw_push_no_depth_bias", "tide_draw_unset_depth_bias", NULL, "", "Restore no bias.", 0);
    add_setting("Draw", "Cull", "tide_draw_push_cull", "tide_draw_set_cull", NULL, "side",
                "Which side of the 3D meshes' triangles isn't drawn: `Cull.Back` (each frame's first: a triangle seen "
                "from behind isn't drawn, so what's solid costs half its triangles), `Cull.Front` (only the backs are: "
                "the inside of a shell) or `Cull.None` (both sides: what's flat or see-through, like a leaf or a "
                "pane). The front of a triangle is the side its corners go clockwise on, whatever transform or camera "
                "it's drawn through, one that mirrors too. A face that's missing is usually a triangle wound the other "
                "way. Only 3D meshes' triangles have a back: the 2D draws draw whichever way they're wound.",
                1, &T_CULL);
    add_unset("Draw", "SetCull", "tide_draw_unset_cull", "Back to `Cull.Back`, as each frame starts.");
    add_setting("Draw", "FrustumCulling", "tide_draw_push_frustum_culling", "tide_draw_set_frustum_culling", NULL, "enabled",
                "Skip 3D instances whose bounds are wholly outside this destination's camera. Enabled each frame. "
                "Custom verts and skinned meshes need explicit Bounds; unknown bounds keep the draw. "
                "This changes drawing only, never view execution or match simulation.", 1, &T_BOOL);
    add_unset("Draw", "SetFrustumCulling", "tide_draw_unset_frustum_culling", "Enable frustum culling, as each frame starts.");
    add_setting("Draw", "Occlusion", "tide_draw_push_occlusion", "tide_draw_set_occlusion", NULL, "enabled",
                "Leave out the instances of 3D lists drawn instanced that the depth already drawn in the frame surely "
                "hides, tested on the GPU: they'd fail the depth test, so the pixels are the same. Off each frame, as "
                "measuring that depth costs GPU time: worth it where much is hidden behind what's drawn first. Needs "
                "bounds, as frustum culling does. This changes drawing only, never views or the match.",
                1, &T_BOOL);
    add_unset("Draw", "SetOcclusion", "tide_draw_unset_occlusion", "Turn occlusion culling off, as each frame starts.");
    add_setting("Draw", "Bounds", "tide_draw_push_bounds", "tide_draw_set_bounds", NULL, "center, size",
                "A conservative mesh-local box for frustum culling: center and full size, before the instance transform "
                "and Draw.Transform. Include all skinning or custom vertex displacement. Invalid bounds keep the draw.",
                2, &T_F3, &T_F3);
    add_setting("Draw", "Bounds", "tide_draw_push_no_bounds", "tide_draw_unset_bounds", NULL, "",
                "Use geometry bounds where known; custom verts and skinned meshes remain uncullable without bounds.", 0);
    // Levels of detail (docs/spec.md): a mesh asset marked [LOD] has simpler versions, which a draw picks among
    add_setting("Draw", "LOD", "tide_draw_push_lod", "tide_draw_set_lod", NULL, "level",
                "Which level of detail the meshes marked `[LOD]` draw at, in place of the one each would pick by how "
                "big it is on screen: `0` is the full mesh, `1` the first simpler one, and a number past a mesh's last "
                "level is its last. Every instance of an instanced draw has it, in the order they're given. A mesh "
                "with no levels draws as it always does.",
                1, &T_WHOLE);
    add_setting("Draw", "LOD", "tide_draw_push_no_lod", "tide_draw_unset_lod", NULL, "",
                "Back to each mesh marked `[LOD]` picking its own level of detail, by how big it is on screen, as each "
                "frame starts.", 0);
    add_setting("Draw", "LODPixels", "tide_draw_push_lod_pixels", "tide_draw_set_lod_pixels", NULL, "pixels",
                "How many screen pixels of estimated error an automatic LOD may have: 1 by default. Higher values "
                "allow coarser meshes at the same distance; values below 1 retain more detail. Nonpositive or "
                "nonfinite values restore 1. A forced LOD level wins over this tolerance.", 1, &T_F);
    add_setting("Draw", "LODPixels", "tide_draw_push_no_lod_pixels", "tide_draw_unset_lod_pixels", NULL, "",
                "Restore the default automatic LOD error tolerance of 1 pixel.", 0);
    add_setting("Draw", "LODCamera", "tide_draw_push_lod_camera_3d", "tide_draw_set_lod_camera_3d", NULL,
                "position, rotation, fieldOfView",
                "The camera the meshes marked `[LOD]` pick their level of detail through, in place of the one they're "
                "drawn through, which stays as it is: a shadow map told the player's camera casts, for each mesh, the "
                "level the player sees. It's taken as the window's camera, so the pixels it counts are the window's.",
                3, &T_F3, &T_Q, &T_F);
    add_setting("Draw", "LODCamera", "tide_draw_push_lod_camera_matrices", "tide_draw_set_lod_camera_matrices", NULL,
                "transform, projection",
                "The camera the meshes marked `[LOD]` pick their level of detail through, as matrices: what "
                "`Draw.CameraTransform()` and `Draw.CameraProjection()` give of the camera to pick by. The draws still "
                "go through their destination's own camera.",
                2, &T_F4X4, &T_F4X4);
    add_setting("Draw", "LODCamera", "tide_draw_push_no_lod_camera", "tide_draw_unset_lod_camera", NULL, "",
                "Back to picking levels of detail through the camera the meshes are drawn through, as each frame "
                "starts.", 0);
    add_setting("Draw", "Camera", "tide_draw_push_camera", "tide_draw_set_camera", NULL, "center, size",
                "The 2D camera, which the shapes, text and 2D meshes go through: `center` is the world position at the "
                "middle of the screen and `size` is half the visible height, like Unity's orthographic size. The 3D "
                "camera is the version with a position, a rotation and a field of view, or with matrices.",
                2, &T_F2, &T_F);
    add_setting("Draw", "Screen", "tide_draw_push_screen", "tide_draw_set_screen", NULL, "",
                "The 2D draws are in the screen's pixels: from the top left, with y down, as the GUI's are.", 0);
    add_setting("Draw", "Camera", "tide_draw_push_camera_3d", "tide_draw_set_camera_3d", NULL,
                "position, rotation, fieldOfView",
                "The 3D camera the 3D meshes go through: where it is, which way it looks (along its rotation's +z), and "
                "how much it sees up and down, in degrees, like Unity's Camera.fieldOfView. It sees from 0.3 units in "
                "front of it on, however far.",
                3, &T_F3, &T_Q, &T_F);
    add_setting("Draw", "Camera", "tide_draw_push_camera_matrices", "tide_draw_set_camera_matrices", NULL,
                "transform, projection",
                "The 3D camera with any projection: `transform` places the camera in the world, looking along its +z, "
                "and `projection` (`float4x4.PerspectiveFov`, `float4x4.Ortho`) takes what it sees to the screen, the "
                "screen's shape included.",
                2, &T_F4X4, &T_F4X4);
    add_unset("Draw", "SetCamera", "tide_draw_unset_cameras",
              "The cameras each frame starts with, both: the 2D one with the origin at the middle of the screen, a world "
              "unit a pixel, and the 3D one at the origin, looking along +z, seeing 60 degrees up and down.");
    describe(add("Draw", "Circle", T_NONE, "tide_draw_circle", 3, T_F2, T_F, T_COLOR),
             "center, radius, color", "A filled circle.");
    describe(add("Draw", "WireCircle", T_NONE, "tide_draw_wire_circle", 3, T_F2, T_F, T_COLOR),
             "center, radius, color", "A circle outline.");
    describe(add("Draw", "Rect", T_NONE, "tide_draw_rect", 3, T_F2, T_F2, T_COLOR),
             "center, size, color", "A filled rectangle.");
    describe(add("Draw", "WireRect", T_NONE, "tide_draw_wire_rect", 3, T_F2, T_F2, T_COLOR),
             "center, size, color", "A rectangle outline.");
    describe(add("Draw", "Line", T_NONE, "tide_draw_line", 3, T_F2, T_F2, T_COLOR),
             "from, to, color", "A line a pixel wide.");
    // The shapes with smooth edges: tide/draw.h's, under the functions above
    add_draw("Line", "tide_draw_thick_line", "from, to, width, color",
               "A line `width` thick, with round ends and smooth edges.", 4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("WireCircle", "tide_draw_thick_wire_circle", "center, radius, width, color",
               "A circle outline `width` thick, inside its radius, with smooth edges.", 4, &T_F2, &T_F, &T_F, &T_COLOR);
    add_draw("WireRect", "tide_draw_thick_wire_rect", "center, size, width, color",
               "A rectangle outline `width` thick, inside its size, with smooth edges.", 4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("Rect", "tide_draw_rect_rotated", "center, size, rotation, color",
               "A filled rectangle turned about its center, with smooth edges. `rotation` is in radians, from +x "
               "towards +y: counterclockwise under a camera, clockwise on the screen.",
               4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("RoundRect", "tide_draw_round_rect", "center, size, radius, color",
               "A filled rectangle whose corners are round, by `radius`: up to half its smaller side, which makes a pill.",
               4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("Rect", "tide_draw_rect_area", "rect, color",
             "An antialiased rectangle at a Rect. No theme is needed. Unlike the center/size version, its edges keep fractional pixel positions.",
             2, &T_RECT, &T_COLOR);
    add_draw("Rect", "tide_draw_rect_area_radius", "rect, radius, color",
             "An antialiased rectangle with round corners. The radius is clamped to half its smaller side.",
             3, &T_RECT, &T_F, &T_COLOR);
    add_draw("Shadow", "tide_draw_shadow_area_default", "rect, radius, size",
             "A soft shadow under a box at `rect` with corners `radius`: black at 0.4, fading out over `size` pixels, a "
             "quarter of `size` lower. Draw it before the box.", 3, &T_RECT, &T_F, &T_F);
    add_draw("Shadow", "tide_draw_shadow_area", "rect, radius, size, color",
             "A soft shadow in `color` under a box at `rect` with corners `radius`, fading out over `size` pixels, a "
             "quarter of `size` lower. Draw it before the box; a light color makes a glow.", 4, &T_RECT, &T_F, &T_F, &T_COLOR);
    add_draw("Rect", "tide_draw_rect_area_corners", "rect, radii, color",
             "An antialiased rectangle with independent corner radii: top left, top right, bottom right, bottom left. Each is clamped to half its smaller side.",
             3, &T_RECT, &T_F4, &T_COLOR);
    add_draw("RoundRect", "tide_draw_round_rect_rotated", "center, size, radius, rotation, color",
               "A filled rectangle with round corners, turned about its center. `rotation` is in radians, from +x "
               "towards +y: counterclockwise under a camera, clockwise on the screen.",
               5, &T_F2, &T_F2, &T_F, &T_F, &T_COLOR);
    add_draw("WireRoundRect", "tide_draw_wire_round_rect", "center, size, radius, width, color",
               "The outline of a rectangle with round corners, `width` thick, inside its size.",
               5, &T_F2, &T_F2, &T_F, &T_F, &T_COLOR);
    add_draw("Ellipse", "tide_draw_ellipse", "center, radii, color",
               "A filled ellipse: `radii` is half its width and half its height.", 3, &T_F2, &T_F2, &T_COLOR);
    add_draw("Ellipse", "tide_draw_ellipse_rotated", "center, radii, rotation, color",
               "A filled ellipse turned about its center. `rotation` is in radians, from +x towards +y: "
               "counterclockwise under a camera, clockwise on the screen.",
               4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("WireEllipse", "tide_draw_wire_ellipse", "center, radii, width, color",
               "An ellipse outline `width` thick, inside its radii, as wide all the way round.",
               4, &T_F2, &T_F2, &T_F, &T_COLOR);
    add_draw("Arc", "tide_draw_arc", "center, radius, start, sweep, width, color",
               "Part of a ring: of the circle outline `width` thick inside `radius`, what's from the angle `start` on "
               "for `sweep`, in radians from +x towards +y (counterclockwise under a camera, clockwise on the screen; "
               "the other way round for a sweep under 0), cut straight across at both ends. A width of the radius "
               "is a slice of a disc, and a sweep of a whole turn or more the whole ring.",
               6, &T_F2, &T_F, &T_F, &T_F, &T_F, &T_COLOR);
    add_draw("Shape", "tide_draw_shape", "shape",
               "The general shape, which RoundRect, Ellipse, the thick outlines and the thick Line are short for: a "
               "`Shape`'s box or ellipse, turned, with a fill that can go from `color` at its top to `color2` at its "
               "bottom, an outline inside its edge, and an edge that can fade outwards (`soft` above 0: a glow, a "
               "shadow) or inwards (under 0).",
               1, &T_SHAPE);
    static const char text_doc[] =
        "Text, `size` high: a line's height, with its capitals in the line's middle. `position` is its top left "
        "corner, or with an `anchor`, that place of its box: `Anchor.MiddleCenter` centers it there, "
        "`Anchor.UpperRight` ends its first line there. Upper is towards the top of the screen, under a camera too, "
        "and each line of several is against the anchor's side. `font` is what it's in: `Font.Regular` (the "
        "default), `Font.Bold`, an `asset Font` or one `Font.Decode` read.";
    add_draw("Text", "tide_draw_text", "text, position, size, color", text_doc, 4, &T_STR, &T_F2, &T_F, &T_COLOR);
    // With an anchor, the font is one a call can leave out; a font alone goes after the color
    defaulted(add_draw("Text", "tide_draw_text_at", "text, position, size, color, anchor, font", text_doc,
                         6, &T_STR, &T_F2, &T_F, &T_COLOR, &T_ANCHOR, &T_FONT), "Font.Regular");
    add_draw("Text", "tide_draw_text_at", "text, position, size, color, font", text_doc,
               5, &T_STR, &T_F2, &T_F, &T_COLOR, &T_FONT);
    static const char measure_doc[] =
        "How big `Draw.Text` would draw `text` at `size` now, in `font` (`Font.Regular` without "
        "one): the width of its widest line in x and the height of its lines in y, in the units the 2D draws are "
        "in. One line is `size` high. It's the box an anchor names a place of: "
        "`Draw.Text(text, center, size, color, Anchor.MiddleCenter)` centers it.";
    describe(defaulted(add("Draw", "MeasureText", T_F2, "tide_draw_measure_text", 3, T_STR, T_F, T_FONT), "Font.Regular"),
             "text, size, font", measure_doc);
    static const char mesh_doc[] =
        "A 2D mesh, drawn where its vertices are, through the 2D camera: triangles, three of `indices` each, places "
        "in `vertices`. Each pixel is its corners' colors blended "
        "across the triangle, times `texture`'s at their uvs: a Texture, which an asset, a render target's color "
        "and a grid of colors or of floats with a size are (a grid's cell (0, 0) is at uv (0, 0)). `filter` is how "
        "it's read between pixels, `Filter.Bilinear`, `Filter.Point`, `Filter.Trilinear` (its smaller images too, "
        "where it's drawn smaller than it is) or `Filter.Anisotropic` (that, and along what a pixel covers where "
        "it's seen at a shallow angle), and `wrap`, after the filter, what a uv past "
        "0 or 1 reads: the pixels at the texture's edge (`Wrap.Clamp`), the texture again (`Wrap.Repeat`), or again "
        "the other way round each time (`Wrap.Mirror`). A call that leaves one out has the texture's own, which is "
        "what its declaration says (`[Filter]`, `[Wrap]`), and blended and clamped without one.";
    describe(add("Draw", "Mesh", T_NONE, "tide_draw_mesh_lists", 2, T_VERTICES, T_INDICES, T_NONE),
             "vertices, indices", mesh_doc);
    // The texture is a Texture, which a Grid2<Color> and a Grid2<float> are where one is wanted; its filter
    // and its wrap, where the call says them, are the texture's for this draw (gen_expr)
    describe(sampled(add("Draw", "Mesh", T_NONE, "tide_draw_mesh_texture", 3, T_VERTICES, T_INDICES, T_TEXTURE), 3),
             "vertices, indices, texture, filter, wrap", mesh_doc);
    // A texture in one call, upright over a box: its filter and its wrap after the rest, as a mesh's are after its
    // texture, and white where it says no color (gen_expr)
    static const char sprite_doc[] =
        "A texture drawn upright over a box, through the 2D camera: `center` and `size` as `Draw.Rect`'s, the "
        "texture's top left corner at the box's top left (the top being towards the top of the screen, under a camera "
        "too), each pixel times `color`, white where the call says none. A negative width or height mirrors it. "
        "`part` is the part of the texture it shows, in uvs: (0, 0) its top left corner and (1, 1) its bottom right, as "
        "a sheet's frame or an atlas's picture is. `rotation` turns it about its center, in radians from +x towards +y: "
        "counterclockwise under a camera, clockwise on the screen. `filter` and `wrap`, after the rest, are how it's "
        "read, as `Draw.Mesh`'s are: the texture's own where the call leaves them out.";
    sampled(add_draw("Sprite", "tide_draw_sprite", "texture, center, size, filter, wrap", sprite_doc,
                     3, &T_TEXTURE, &T_F2, &T_F2), 3);
    sampled(add_draw("Sprite", "tide_draw_sprite", "texture, center, size, color, filter, wrap", sprite_doc,
                     4, &T_TEXTURE, &T_F2, &T_F2, &T_COLOR), 4);
    sampled(add_draw("Sprite", "tide_draw_sprite_rotated", "texture, center, size, rotation, color, filter, wrap",
                     sprite_doc, 5, &T_TEXTURE, &T_F2, &T_F2, &T_F, &T_COLOR), 5);
    sampled(add_draw("Sprite", "tide_draw_sprite_part", "texture, center, size, part, color, filter, wrap", sprite_doc,
                     5, &T_TEXTURE, &T_F2, &T_F2, &T_RECT, &T_COLOR), 5);
    sampled(add_draw("Sprite", "tide_draw_sprite_part_rotated",
                     "texture, center, size, part, rotation, color, filter, wrap", sprite_doc,
                     6, &T_TEXTURE, &T_F2, &T_F2, &T_RECT, &T_F, &T_COLOR), 6);
    static const char mesh3_doc[] =
        "A 3D mesh, placed in the world by `transform`, through the 3D camera: triangles, three of `indices` each, "
        "places in `vertices`, the nearest in front. Each pixel is its corners' colors blended across the "
        "triangle, times `texture`'s at their uvs, read with `filter` between its pixels and, for a uv past 0 or 1, "
        "as `wrap` says: the texture's own where the call leaves them out. Lists that don't change aren't copied "
        "again, and a mesh drawn again and again in a row is drawn at once.";
    describe(add("Draw", "Mesh", T_NONE, "tide_draw_mesh3_lists", 3, T_VERTICES3, T_INDICES, T_F4X4),
             "vertices, indices, transform", mesh3_doc);
    signature *texture_sampled3 = add("Draw", "Mesh", T_NONE, "tide_draw_mesh3_texture", 3, T_VERTICES3, T_INDICES, T_F4X4);
    texture_sampled3->params[3] = T_TEXTURE;
    describe(sampled(texture_sampled3, 4), "vertices, indices, transform, texture, filter, wrap", mesh3_doc);
    static const char instanced_doc[] =
        "Draws one mesh for each element of `instances`, in order: a List<float4x4> of 3D transforms, or a List<T> "
        "of structs whose fields a vert or frag reads through a read-only T parameter. A 3D struct's float4x4 "
        "transform places it; without one it uses the identity. A vert places 2D instances. "
        "A SkinnedMesh<V> can replace the vertices and indices: an optional Pose pose field animates each item; "
        "without it the model uses authored rest. Invalid poses skip their item.";
    describe(add("Draw", "Instanced", T_NONE, "tide_draw_mesh3_instances_lists", 3, T_VERTICES3, T_INDICES, T_TRANSFORMS),
             "vertices, indices, instances", instanced_doc);
    signature *instances_texture_sampled = add("Draw", "Instanced", T_NONE, "tide_draw_mesh3_instances_texture", 3,
                                              T_VERTICES3, T_INDICES, T_TRANSFORMS);
    instances_texture_sampled->params[3] = T_TEXTURE;
    describe(sampled(instances_texture_sampled, 4), "vertices, indices, instances, texture, filter, wrap", instanced_doc);
    describe(add("Draw", "Instanced", T_NONE, "tide_draw_mesh_shaded_instances", 3, T_VERTICES, T_INDICES, T_INSTANCES),
             "vertices, indices, instances", instanced_doc);
    describe(add("Draw", "Instanced", T_NONE, "tide_draw_mesh_shaded_instances", 3, T_VERTICES3, T_INDICES, T_INSTANCES),
             "vertices, indices, instances", instanced_doc);
    // The checker resolves model and Pose types itself; this entry gives editors the public call's order.
    describe(add("Draw", "SkinnedMesh", T_NONE, "tide_draw_mesh_shaded", 3, T_NONE, T_F4X4, T_NONE),
             "model, transform, pose", "Draws a SkinnedMesh<V> at transform, deformed by pose before its vert runs. "
             "Optional texture, vert, frag and draw values follow the pose. Reuse the same pose for color and shadow passes.");
    add_setting("Draw", "Clip", "tide_draw_push_clip", "tide_draw_set_clip", NULL, "rect",
                "Only what's inside `rect` draws: from (x, y) to (x + width, y + height), in the units the 2D draws "
                "are in. In a block, it's what of `rect` is inside the clip there is.",
                1, &T_RECT);
    add_unset("Draw", "SetClip", "tide_draw_unset_clip", "No clip, as each frame starts: everything draws again.");
    // The checker takes these itself (check_window_target): they're here for editors
    static const char window_target_doc[] =
        "A render target that's always the window's size, or that part of it (`RenderTarget.Window(0.5)` is half as "
        "wide and half as high), at the display's full resolution. It's made again, empty, whenever the window's "
        "size or the display's scale changes, so it's for what a view draws again every frame, like a pass over "
        "the whole screen, and it's never resized by hand. `RenderTarget.Window(samples: 4)` draws each of its pixels "
        "with 4 samples (1, 2, 4 or 8), which smooths the edges of the triangles drawn into it: a frame drawn into "
        "one and brought to the window with `Draw.Blit` is an antialiased frame.";
    describe(add("RenderTarget", "Window", T_TARGET, "tide_render_target_window", 0, T_NONE, T_NONE, T_NONE), NULL,
             window_target_doc);
    describe(add("RenderTarget", "Window", T_TARGET, "tide_render_target_screen", 1, T_F, T_NONE, T_NONE), "factor",
             window_target_doc);
    static const char window_format_doc[] =
        "A render target that's always the window's size, or that part of it, which holds what its formats say, one "
        "for each of its color images, four at the most: `RenderTarget.Window(Format.Rgba8, Format.Rgba16f)` holds "
        "two, which a frag's `out Color` parameters go to in order. `Format.Depth`, by itself, is depth alone, "
        "with no color image, for a pass whose depth a frag reads afterwards (`target.depth`). It's made again, "
        "empty, whenever the window's size or the display's scale changes. Its samples come last, by name: "
        "`RenderTarget.Window(Format.Rgba16f, samples: 4)`.";
    describe(add("RenderTarget", "Window", T_TARGET, "tide_render_target_window_as", 1, T_FORMAT, T_NONE, T_NONE), "format",
             window_format_doc);
    describe(add("RenderTarget", "Window", T_TARGET, "tide_render_target_screen_as", 2, T_F, T_FORMAT, T_NONE), "factor, format",
             window_format_doc);

    describe(add("Draw", "UnityMesh", T_NONE, "tide_draw_external_mesh", 3, T_UNITY_MESH, T_UNITY_MATERIAL, T_F4X4),
             "mesh, material, transform",
             "In a game made in Unity: draws one of Unity's meshes with one of Unity's materials, placed by `transform`, where "
             "this call is in the frame's drawing. Unity draws it, through its own camera, into the screen alone (a render "
             "target of Tide's gets nothing of it), with every submesh in that material. Both are local fields a prefab or a "
             "scene sets in Unity's inspector; with either unset, and outside Unity, it draws nothing.");
#define PRIMITIVE_SHADER_DOC " Optional textures, a vert, a frag, and shader values follow the color. Shaders take Vertex3."
    describe(add("Draw", "Cube", T_NONE, "tide_draw_cube", 3, T_F3, T_F3, T_COLOR),
             "center, size, color", "A filled cube, centered in the world, with the full size along each axis." PRIMITIVE_SHADER_DOC);
    signature *cube = add("Draw", "Cube", T_NONE, "tide_draw_cube_rotated", 3, T_F3, T_F3, T_Q);
    cube->argc = 4;
    cube->params[3] = T_COLOR;
    describe(cube, "center, size, rotation, color",
             "A filled cube, rotated around its center, with the full size along each axis." PRIMITIVE_SHADER_DOC);
    describe(add("Draw", "Sphere", T_NONE, "tide_draw_sphere", 3, T_F3, T_F, T_COLOR),
             "center, radius, color", "A filled sphere, centered in the world." PRIMITIVE_SHADER_DOC);
    signature *cylinder = add("Draw", "Cylinder", T_NONE, "tide_draw_cylinder", 3, T_F3, T_F, T_F);
    cylinder->argc = 4;
    cylinder->params[3] = T_COLOR;
    describe(cylinder, "center, radius, height, color",
             "A filled cylinder, centered in the world, along the y axis." PRIMITIVE_SHADER_DOC);
    signature *rotated_cylinder = add("Draw", "Cylinder", T_NONE, "tide_draw_cylinder_rotated", 3, T_F3, T_F, T_F);
    rotated_cylinder->argc = 5;
    rotated_cylinder->params[3] = T_Q;
    rotated_cylinder->params[4] = T_COLOR;
    describe(rotated_cylinder, "center, radius, height, rotation, color",
             "A filled cylinder, rotated around its center from the y axis." PRIMITIVE_SHADER_DOC);
    describe(add("Draw", "Plane", T_NONE, "tide_draw_plane", 3, T_F3, T_F2, T_COLOR),
             "center, size, color", "A filled plane, centered in the world, with its size along x and z." PRIMITIVE_SHADER_DOC);
    signature *plane = add("Draw", "Plane", T_NONE, "tide_draw_plane_rotated", 3, T_F3, T_F2, T_Q);
    plane->argc = 4;
    plane->params[3] = T_COLOR;
    describe(plane, "center, size, rotation, color", "A filled plane, rotated around its center from the xz plane." PRIMITIVE_SHADER_DOC);
#undef PRIMITIVE_SHADER_DOC

    describe(add("Draw", "WorldToScreen", T_F2, "tide_draw_world_to_screen", 1, T_F2, T_NONE, T_NONE),
             "position", "A world point through the current 2D camera, in screen pixels from the top left, with y down. "
             "A float3 goes through the 3D camera instead.");
    describe(add("Draw", "ScreenToWorld", T_F2, "tide_draw_screen_to_world", 1, T_F2, T_NONE, T_NONE),
             "position", "A screen point in pixels from the top left, with y down, through the current 2D camera to the "
             "world. A float3, with a depth in z, goes through the 3D camera instead.");
    describe(add("Draw", "WorldToScreen", T_F3, "tide_draw_world_to_screen_3d", 1, T_F3, T_NONE, T_NONE),
             "position", "A world point through the current 3D camera: screen pixels from the top left, with y down, "
             "and normalized depth in z (0 at the near plane, 1 at the far plane).");
    describe(add("Draw", "ScreenToWorld", T_F3, "tide_draw_screen_to_world_3d", 1, T_F3, T_NONE, T_NONE),
             "position", "A screen point through the current 3D camera to the world: x and y in pixels from the top left, "
             "with y down, and normalized depth in z (0 at the near plane, 1 at the far plane).");
    describe(add("Draw", "ScreenRayOrigin", T_F3, "tide_draw_screen_ray_origin", 1, T_F2, T_NONE, T_NONE),
             "position", "The world origin on the near plane of a ray through this screen point in pixels from the top left.");
    describe(add("Draw", "ScreenRayDirection", T_F3, "tide_draw_screen_ray_direction", 1, T_F2, T_NONE, T_NONE),
             "position", "The normalized world direction of a ray through this screen point in pixels from the top left.");
    // The cameras as matrices: what the conversions above go through
    describe(add("Draw", "WorldToClip", T_F4X4, "tide_draw_world_to_clip", 0, T_NONE, T_NONE, T_NONE),
             "", "The current 3D camera as one matrix, from the world to clip space, fitted to the shape of what it "
             "draws into: what the GPU multiplies a 3D mesh's positions by, the turn of z included. Keep a target's "
             "for a frag that looks a pixel up in what the target saw, as a shadow map's does.");
    describe(add("Draw", "CameraTransform", T_F4X4, "tide_draw_camera_transform", 0, T_NONE, T_NONE, T_NONE),
             "", "Where the current 3D camera is in the world, as a matrix: it looks along its +z, with +y up. "
             "`Draw.Camera(Draw.CameraTransform(), Draw.CameraProjection())` is the same camera.");
    describe(add("Draw", "CameraProjection", T_F4X4, "tide_draw_camera_projection", 0, T_NONE, T_NONE, T_NONE),
             "", "The current 3D camera's projection, fitted to the shape of what it draws into: from what the camera "
             "sees, looking down -z, to clip space, as `float4x4.PerspectiveFov` and `float4x4.Ortho` make them.");
    describe(add("Draw", "WorldToScreenMatrix", T_F3X3, "tide_draw_world_to_screen_matrix", 0, T_NONE, T_NONE, T_NONE),
             "", "The current 2D camera as a matrix: what `WorldToScreen` does to a float2 as (x, y, 1), into screen "
             "pixels from the top left, with y down. The identity inside `Screen`.");
    // The window's height comes with the call (see gen_expr)
    describe(add("Screen", "Flip", T_F2, "tide_draw_screen_flip", 1, T_F2, T_NONE, T_NONE),
             "position", "The same point counted from the screen's other edge. Devices count pixels from the bottom "
             "left, with y up, and the screen, the GUI and `ScreenToWorld` from the top left, with y down: "
             "`Screen.Flip(devices.pointer.position)` is where the pointer is on the screen. It's its own inverse, so "
             "it takes a screen position to the devices' too.");

    // Text's methods: tide/text.h, with the text first. Positions and lengths
    // count characters, and are clamped to the text, never out of range.
    const type t_int = {TY_INT, NULL};
    // Shards: what a sharded game's code can ask about the border (docs/spec.md, Shards)
    describe(add("Shards", "Owns", T_BOOL, "tide_shard_owns_now", 1, (type){TY_ENTITY, NULL}, T_NONE, T_NONE), "entity",
             "Whether this shard owns the entity now, so code running here can change it at once. Code that changes an "
             "entity another shard owns waits until this one does, and runs again then: see `Shards.delay`. Always true "
             "in a game that isn't sharded, or a match that isn't split.");
    describe(add("Shards", "Together", T_NONE, "tide_shard_together", 2, (type){TY_ENTITY, NULL}, (type){TY_ENTITY, NULL}, T_NONE),
             "a, b",
             "For a library's code: the two entities act on each other from now on, like two bodies that touch, so a "
             "sharded world keeps them on one shard until as many `Shards.Apart(a, b)` say they don't. Nothing in a game "
             "that isn't sharded.");
    {
        const type kinds[4] = {{TY_FLOAT3, NULL}, {TY_DOUBLE3, NULL}, {TY_FLOAT2, NULL}, {TY_DOUBLE2, NULL}};
        for (int i = 0; i < 4; i++) {
            describe(add("Shards", "Spans", T_NONE, "tide_shard_spans", 3, (type){TY_ENTITY, NULL}, kinds[i], kinds[i]),
                     "entity, center, size",
                     "For a library's code: the entity covers that box this tick, past its position, like a floor or a "
                     "terrain, so every shard near any of it has a copy of it. Say it each tick it does. Nothing in a game "
                     "that isn't sharded: `Shards.on` says which, so the work of finding the box can be left out.");
        }
    }
    describe(add("Shards", "Apart", T_NONE, "tide_shard_apart", 2, (type){TY_ENTITY, NULL}, (type){TY_ENTITY, NULL}, T_NONE),
             "a, b",
             "For a library's code: one `Shards.Together(a, b)` no longer holds, like two bodies that stopped touching. "
             "With none left, the two go where each is. Nothing in a game that isn't sharded.");
    describe(add("Shards", "Of", t_int, "tide_shard_of", 1, (type){TY_ENTITY, NULL}, T_NONE, T_NONE), "entity",
             "For a view or a local handler: the number of the shard that owns the entity, as this machine sees it, "
             "from 0, like a map coloring each shard's own. -1 for an entity no shard this machine follows has. "
             "Always 0 in a game that isn't sharded.");
    // Debug: output for whoever runs the game, which changes nothing in the match
    describe(add("Debug", "Log", T_NONE, "tide_debug_log", 1, T_STR, T_NONE, T_NONE), "text",
             "Prints a line: to the terminal under `tide run`, the browser's console on the web and the system's log on "
             "Android. Anywhere: systems, views, handlers, functions. A tick run again after a rollback logs again, so "
             "prefix match state with `Time.tick`.");
    describe(defaulted(add("Debug", "Assert", T_NONE, "tide_debug_assert", 2, T_BOOL, T_STR, T_NONE), "\"\""), "condition, message",
             "Nothing while the condition holds. When it doesn't, the program stops, naming the file, the line, the "
             "source line and the message, if it has one.");
    describe(add("string", "Contains", T_BOOL, "tide_str_contains", 1, T_STR, T_NONE, T_NONE),
             "value", "Whether `value` is in the text.");
    describe(add("string", "StartsWith", T_BOOL, "tide_str_starts_with", 1, T_STR, T_NONE, T_NONE),
             "value", "Whether the text starts with `value`.");
    describe(add("string", "EndsWith", T_BOOL, "tide_str_ends_with", 1, T_STR, T_NONE, T_NONE),
             "value", "Whether the text ends with `value`.");
    describe(add("string", "IndexOf", t_int, "tide_str_index_of", 1, T_STR, T_NONE, T_NONE),
             "value", "Where `value` first is in the text, counting characters from 0, or -1.");
    describe(add("string", "Substring", T_STR, "tide_str_substring_from", 1, t_int, T_NONE, T_NONE),
             "start", "The text from character `start` on.");
    describe(add("string", "Substring", T_STR, "tide_str_substring", 2, t_int, t_int, T_NONE),
             "start, length", "`length` characters of the text, from character `start`.");
    // Methods of a Color and a Rect, called as text's are, with the value first
    // Easing curves: a progress from 0 to 1 shaped, as an animation's is
    describe(add("Math", "EaseIn", T_F, "tide_ease_in_f", 1, T_F, T_NONE, T_NONE), "t",
             "`t` from 0 to 1, starting slowly and speeding up (cubic). Past the ends it's at them, and NaN is 0.");
    describe(add("Math", "EaseOut", T_F, "tide_ease_out_f", 1, T_F, T_NONE, T_NONE), "t",
             "`t` from 0 to 1, starting fast and settling (cubic): what most UI that arrives uses.");
    describe(add("Math", "EaseInOut", T_F, "tide_ease_in_out_f", 1, T_F, T_NONE, T_NONE), "t",
             "`t` from 0 to 1, slow at both ends and fast in the middle (cubic): for something that moves from one place to another.");
    describe(add("Math", "EaseInBack", T_F, "tide_ease_in_back_f", 1, T_F, T_NONE, T_NONE), "t",
             "`t` from 0 to 1, pulling back a little below 0 before going: an anticipation.");
    describe(add("Math", "EaseOutBack", T_F, "tide_ease_out_back_f", 1, T_F, T_NONE, T_NONE), "t",
             "`t` from 0 to 1, overshooting 1 by about 10% and settling back: a pop.");
    // A value on its way to another: by a step at the most, and by a share of what's left that's the same
    // however the seconds are cut into frames or ticks
    const type towards_types[] = {T_F, T_F2, T_F3};
    for (int i = 0; i < 3; i++) {
        const type t = towards_types[i];
        describe(add("Math", "MoveTowards", t, c_function("movetowards", t), 3, t, t, T_F), "current, target, step",
                 "`current` moved at most `step` closer to `target`, never past it: `speed = Math.MoveTowards(speed, "
                 "wanted, 20 * time.dt)`. A point moves along the straight line to the other.");
        signature *damp = add("Math", "Damp", t, c_function("damp", t), 4, t, t, T_F);
        damp->params[3] = T_F;
        describe(damp, "current, target, rate, dt",
                 "`current` eased towards `target`: closer by the same share every second whatever `dt` is, where "
                 "`Math.Lerp(a, b, dt * 10)` depends on the frame rate. `rate` is how fast, in shares a second: at 10, "
                 "about two thirds of the way in a tenth of a second.");
    }
    describe(add("Math", "DeltaAngle", T_F, "tide_deltaangle_f", 2, T_F, T_F, T_NONE), "from, to",
             "The shortest turn from one angle to another, in radians, over -PI and up to PI: 0.2 from 6.2 to 0.1, "
             "not -6.1.");
    describe(add("Math", "WrapAngle", T_F, "tide_wrapangle_f", 1, T_F, T_NONE, T_NONE), "angle",
             "The same angle over -PI and up to PI, like a yaw kept from growing as it turns.");
    describe(add("Math", "MoveTowardsAngle", T_F, "tide_movetowardsangle_f", 3, T_F, T_F, T_F), "current, target, step",
             "`current` turned at most `step` radians towards `target`, the short way round: `yaw = "
             "Math.MoveTowardsAngle(yaw, wanted, turnSpeed * time.dt)`. It isn't wrapped: `Math.WrapAngle` does that.");
    describe(add("Rect", "Contains", T_BOOL, "tide_rect_contains", 1, T_F2, T_NONE, T_NONE),
             "point", "Whether the point is in the rect, like the pointer over a slot: its left and top edges are in, "
             "its right and bottom ones out, so rects side by side share no point.");
    describe(add("Rect", "Inset", T_RECT, "tide_rect_inset", 1, T_F, T_NONE, T_NONE),
             "amount", "The rect with every edge moved in by `amount`, or out by one under 0, like a border's inside: "
             "`Draw.Rect(slot.Inset(1), 4, fill)`. One too small is left with no size at its middle.");
    describe(add("Color", "WithAlpha", T_COLOR, "tide_color_with_alpha", 1, T_F, T_NONE, T_NONE),
             "alpha", "The color with this alpha, its red, green and blue as they are: `glow.WithAlpha(0.5 * fade)`.");
    describe(add("Rect", "MoveInside", T_RECT, "tide_rect_move_inside", 1, T_RECT, T_NONE, T_NONE),
             "bounds", "The rect moved, not resized, as little as it takes to be inside `bounds`, like a tooltip kept on "
             "the screen: `tip.MoveInside(Screen.rect)`. Wider or taller than them, its left or top edge is at theirs.");
    describe(add("string", "ToUpper", T_STR, "tide_str_to_upper", 0, T_NONE, T_NONE, T_NONE),
             NULL, "The text in upper case: ASCII letters only, for now.");
    describe(add("string", "ToLower", T_STR, "tide_str_to_lower", 0, T_NONE, T_NONE, T_NONE),
             NULL, "The text in lower case: ASCII letters only, for now.");
    describe(add("string", "Trim", T_STR, "tide_str_trim", 0, T_NONE, T_NONE, T_NONE),
             NULL, "The text without spaces, tabs and new lines at its start and end.");
    describe(add("string", "Replace", T_STR, "tide_str_replace", 2, T_STR, T_STR, T_NONE),
             "from, to", "The text with every `from` in it replaced by `to`.");
    // The same of one character, a char: after the text ones, which a call with text picks
    describe(add("string", "Contains", T_BOOL, "tide_str_contains_char", 1, T_CHR, T_NONE, T_NONE),
             "character", "Whether the character is in the text.");
    describe(add("string", "StartsWith", T_BOOL, "tide_str_starts_with_char", 1, T_CHR, T_NONE, T_NONE),
             "character", "Whether the text starts with the character.");
    describe(add("string", "EndsWith", T_BOOL, "tide_str_ends_with_char", 1, T_CHR, T_NONE, T_NONE),
             "character", "Whether the text ends with the character.");
    describe(add("string", "IndexOf", t_int, "tide_str_index_of_char", 1, T_CHR, T_NONE, T_NONE),
             "character", "Where the character first is in the text, counting characters from 0, or -1.");
    describe(add("string", "Replace", T_STR, "tide_str_replace_char", 2, T_CHR, T_CHR, T_NONE),
             "from, to", "The text with every character `from` in it replaced by `to`; `'\\0'`, which is no character, takes them out.");

    // Text as bytes and in pieces (tide/list.h), and numbers out of text (tide/text.h): the same on every
    // platform, so the match can use them
    describe(add("string", "ToBytes", T_BYTES, "tide_str_to_bytes", 0, T_NONE, T_NONE, T_NONE),
             NULL, "The text's bytes, as UTF-8: what `string.FromBytes` reads back.");
    describe(add("string", "Split", T_PATHS, "tide_str_split", 1, T_STR, T_NONE, T_NONE),
             "separator", "The pieces of the text between each `separator` and the next, empty ones too: one piece, the "
             "whole text, when the separator isn't in it or is empty.");
    describe(add("string", "Split", T_PATHS, "tide_str_split_char", 1, T_CHR, T_NONE, T_NONE),
             "separator", "The pieces of the text between each of that character and the next, empty ones too.");
    add_gui("int", "TryParse", T_BOOL, "tide_str_parse_int", "string text, out int value", 0,
            "Whether the whole text is an int, which goes to `value`: digits, with a `-` before them for a negative "
            "one. Anything else (spaces, a `+`, a point, a number past an int's range) gives false, and 0.");
    add_gui("long", "TryParse", T_BOOL, "tide_str_parse_long", "string text, out long value", 0,
            "Whether the whole text is a long, which goes to `value`: digits, with a `-` before them for a negative "
            "one. Anything else gives false, and 0.");
    add_gui("float", "TryParse", T_BOOL, "tide_str_parse_float", "string text, out float value", 0,
            "Whether the whole text is a number, which goes to `value` as the nearest float: `-12.5`, `.5`, `1e-3`. "
            "The same bits on every platform. Anything else (spaces, a `+`, `NaN`, a number past a float's range) "
            "gives false, and 0.");

    // The GUI, in views: tide/gui.h. Codegen passes the view's GUI first, then
    // the widget's ID, then a mut argument's address.
    add_widget("Label", T_NONE, "label", "string text", 0, "Text.");
    add_widget("Label", T_NONE, "label_sized", "string text, float size", 0,
               "Text at a size of its own, in pixels, like a heading: `GUILayout.Label(\"Settings\", 24)`. Its line is "
               "as tall as a widget with that text size.");
    add_gui("double", "TryParse", T_BOOL, "tide_str_parse_double", "string text, out double value", 0,
            "Reads the whole decimal text as the nearest double, ties to even, with identical bits on every platform. Invalid text or overflow gives false and zero.");

    add_widget("Button", T_BOOL, "button", "string text", GUI_ID, "A button. Returns whether it was pressed.");
    add_widget("Toggle", T_BOOL, "toggle", "string text, mut bool value", GUI_ID,
               "A checkbox for `value`. Returns whether it changed it.");
    add_widget("Slider", T_BOOL, "slider", "string label, mut float value, float min, float max", GUI_ID,
               "A slider for `value`, from `min` to `max`. Returns whether it changed it.");
    add_widget("IntSlider", T_BOOL, "int_slider", "string label, mut int value, int min, int max", GUI_ID,
               "A slider for a whole number, from `min` to `max`. Returns whether it changed it.");
    add_widget("IntField", T_BOOL, "int_field", "string label, mut int value", GUI_ID,
               "A field to type a whole number into. Returns whether it changed `value`.");
    add_widget("FloatField", T_BOOL, "float_field", "string label, mut float value", GUI_ID,
               "A field to type a number into. Returns whether it changed `value`.");
    add_widget("Float2Field", T_BOOL, "float2_field", "string label, mut float2 value", GUI_ID,
               "Fields for a float2's x and y. Returns whether they changed `value`.");
    add_widget("Float3Field", T_BOOL, "float3_field", "string label, mut float3 value", GUI_ID,
               "Fields for a float3's x, y and z. Returns whether they changed `value`.");
    add_widget("Float4Field", T_BOOL, "float4_field", "string label, mut float4 value", GUI_ID,
               "Fields for a float4's x, y, z and w. Returns whether they changed `value`.");
    add_widget("ColorField", T_BOOL, "color_field", "string label, mut Color value", GUI_ID,
               "A color's swatch, and fields for its r, g, b and a. Returns whether they changed `value`.");
    add_widget("TextField", T_BOOL, "text_field", "string label, mut string value", GUI_ID,
               "A field to type text into. It changes `value` as the player types, and returns whether it did.");
    // ...and the ones that say whether the player entered what they typed: tide_gui_<field>_entered
    add_widget("TextField", T_BOOL, "text_field_entered", "string label, mut string value, out bool entered", GUI_ID,
               "With `out entered`, it also says whether the player entered the text: true in the frame Enter ends "
               "the typing in this field, like `GUILayout.TextField(\"Code\", lobby.code, out var entered);`.");
    add_widget("IntField", T_BOOL, "int_field_entered", "string label, mut int value, out bool entered", GUI_ID,
               "With `out entered`, it also says whether the player entered the number: true in the frame Enter, or "
               "a gamepad's south button, ends the typing in this field.");
    add_widget("FloatField", T_BOOL, "float_field_entered", "string label, mut float value, out bool entered", GUI_ID,
               "With `out entered`, it also says whether the player entered the number: true in the frame Enter, or "
               "a gamepad's south button, ends the typing in this field.");
    add_gui("GUILayout", "Space", T_NONE, "tide_gui_layout_space", "float size", 0,
            "Empty space: down in a vertical container, across in a horizontal one.");
    add_gui("GUILayout", "Reserve", T_RECT, "tide_gui_layout_reserve", "float2 size", 0,
            "Reserves a fixed-size layout slot for custom content. Returns its rect in GUI pixels; draws nothing.");
    add_gui("GUILayout", "Reserve", T_RECT, "tide_gui_layout_reserve_flexible", "float2 size, float minWidth, bool expandWidth", 0,
            "Reserves layout space that can shrink to minWidth and optionally expand to the column's width.");
    add_gui("GUI", "Target", T_NONE, "tide_gui_begin_target", "RenderTarget target, Rect shown", GUI_CONTAINER | GUI_SKIPS,
            "The widgets in this block draw into `target`, laid out in its logical pixels, its size the screen's for them. "
            "`shown` is where the game shows the target on the screen: the pointer reaches the widgets through it. "
            "Draw what shows the target after the block, inside `GUI.Draw`, to show this frame's widgets.");
    add_gui("GUI", "Target", T_NONE, "tide_gui_begin_target_unshown", "RenderTarget target", GUI_CONTAINER | GUI_SKIPS,
            "The widgets in this block draw into `target`, with no pointer: the keyboard and the gamepad reach them, "
            "for a target shown in a way the pointer can't follow, like a mesh in the world.");
    add_gui("GUI", "Draw", T_NONE, "tide_gui_begin_draw", "", GUI_CONTAINER | GUI_DRAW | GUI_SKIPS,
            "Draw calls in this block join the GUI in declaration order, above its panel. Starts in screen pixels "
            "and restores the GUI's drawing settings when the block ends. Helpers draw into the same list.");
    add_gui("GUI", "Key", T_NONE, "tide_gui_begin_key", "int key", GUI_CONTAINER | GUI_KEY,
            "Gives this block a stable data key. Its controls retain identity when loop items move or disappear. "
            "Use unique keys for siblings; zero is a valid key.");
    add_gui("GUI", "Key", T_NONE, "tide_gui_begin_key_long", "long key", GUI_CONTAINER | GUI_KEY,
            "A stable 64-bit data key for this block's controls, independent of loop order.");
    add_gui("GUI", "Key", T_NONE, "tide_gui_begin_key_text", "string key", GUI_CONTAINER | GUI_KEY,
            "A stable text key for this block's controls, independent of loop order. Labels can change without changing the key.");
    add_gui("GUILayout", "Vertical", T_NONE, "tide_gui_begin_vertical", "", GUI_ID | GUI_CONTAINER,
            "Stacks the widgets in its block top to bottom.");
    add_gui("GUILayout", "Horizontal", T_NONE, "tide_gui_begin_horizontal", "", GUI_ID | GUI_CONTAINER,
            "Puts the widgets in its block side by side.");
    add_gui("GUILayout", "Scroll", T_NONE, "tide_gui_begin_layout_scroll", "float2 size, mut float2 offset",
            GUI_ID | GUI_CONTAINER | GUI_SKIPS | GUI_SCROLL,
            "A clipped layout viewport. Offset is in pixels from the content's top left. Wheel input scrolls the innermost hovered viewport and bubbles at its edge; navigation reveals the focused control.");
    add_gui("GUI", "Scroll", T_NONE, "tide_gui_begin_scroll", "Rect rect, mut float2 offset",
            GUI_ID | GUI_CONTAINER | GUI_SKIPS | GUI_SCROLL, "A clipped viewport at an explicit Rect, with layout content inside it.");
    add_gui("GUI", "FocusNext", T_NONE, "tide_gui_focus_next", "", 0,
            "Gives the next enabled control focus. Call conditionally immediately before that control.");
    add_gui("GUI", "ClearFocus", T_NONE, "tide_gui_clear_focus", "", 0,
            "Clears keyboard and gamepad focus. A number field keeps valid editing when it next runs.");
    add_gui("GUILayout", "Area", T_NONE, "tide_gui_begin_area_at", "Anchor anchor", GUI_ID | GUI_CONTAINER,
            "A panel on the screen, sized to its block's widgets, at one of nine anchors like `Anchor.MiddleCenter`.");
    add_gui("GUILayout", "Area", T_NONE, "tide_gui_begin_area", "Rect rect", GUI_ID | GUI_CONTAINER,
            "A panel on the screen at `rect`, with its block's widgets laid out inside.");
    add_gui("GUILayout", "Modal", T_NONE, "tide_gui_begin_modal", "Anchor anchor, mut bool open",
            GUI_ID | GUI_CONTAINER | GUI_SKIPS,
            "A panel over the whole screen while `open` is true, like a pause menu. While it's up, the widgets "
            "outside it don't work, the game and views get no input, and back (Escape or the east button) closes "
            "it.");
    add_gui("GUI", "Disabled", T_NONE, "tide_gui_begin_disabled", "bool disabled", GUI_CONTAINER,
            "Grays out the widgets in its block while `disabled` is true: they're drawn faded and can't be "
            "clicked, focused or typed into. They stay where they are, laid out as usual.");
    // A widget a view draws itself: the GUI handles its input, and draws nothing.
    // Generated C has it as Tide's GUIControl (tide_gui_control_value), and a
    // theme as tide/gui.h's (tide_gui_set_theme_value, tide_gui_begin_theme_value).
    add_gui("GUI", "Control", T_CONTROL, "tide_gui_control_value", "Rect rect", GUI_ID,
            "A widget this view draws itself, at `rect`: the GUI handles its input as a button's, and draws "
            "nothing. It says whether it's `hovered`, `pressed` (the pointer holds it), `focused` (the keyboard and "
            "gamepad are on it) and `clicked`. A press on it never reaches the input's `Sample` or the other views; "
            "Tab, the arrows, the d-pad and the left stick move the focus to it with the other widgets, and Enter, "
            "Space and the south button click it. `GUI.Disabled` and modals stop it like any widget.");
    add_gui("GUI", "Control", T_CONTROL, "tide_gui_control_value_shape", "Rect rect, bool focus, bool round", GUI_ID,
            "The same, round with `round`: the pointer and the fingers are on it inside the oval its rect bounds, so "
            "round buttons whose squares overlap are each pressed where they're drawn, and a square's corners are "
            "the game's.");
    add_gui("GUI", "Control", T_CONTROL, "tide_gui_control_value_focus", "Rect rect, bool focus", GUI_ID,
            "The same, and whether the keyboard and the gamepad can be on it. With `focus` false it's the pointer's "
            "and the fingers' alone: Tab, the arrows and the d-pad pass it by, and it never takes the keyboard from "
            "the game. A touch button over a match, whose action has a key of its own.");
    // Values eased from frame to frame, told apart as widgets are: by where they're called, a loop's turn
    // and GUI.Key
    static const char *const animate_doc =
        "`target`, eased toward from where it was last frame: a value that jumps, like a menu's open state, a "
        "bar's fill or a color, moves there smoothly instead, about 99% of the way in `seconds`. Call it every "
        "frame: it starts at its target, and starts over after a frame it isn't called in.";
    static const char *const animate_from_doc =
        "`target`, eased toward from where it was last frame, about 99% of the way in `seconds`. It starts at "
        "`from` the first frame it's called, and after a frame it isn't: `GUI.Animate(1, 0.3, 0)` fades in as it "
        "first appears.";
    add_gui("GUI", "Animate", T_F, "tide_gui_animate", "float target, float seconds", GUI_ID, animate_doc);
    add_gui("GUI", "Tween", T_F, "tide_gui_tween", "float target, float seconds", GUI_ID,
            "`target`, reached at a constant speed: each change takes exactly `seconds`, from wherever the value is, "
            "and turning back midway takes as long as it went. Shape it with an ease: "
            "`Math.EaseInOut(GUI.Tween(open ? 1 : 0, 0.4))`. It starts at its target.");
    add_gui("GUI", "Tween", T_F, "tide_gui_tween_from", "float target, float seconds, float from", GUI_ID,
            "`target`, reached at a constant speed in `seconds`, starting at `from` the first frame it's called: "
            "`GUI.Tween(1, 0.3, 0)` runs 0 to 1 once as something appears.");
    add_gui("GUI", "Animate", T_F2, "tide_gui_animate_float2", "float2 target, float seconds", GUI_ID, animate_doc);
    add_gui("GUI", "Animate", T_COLOR, "tide_gui_animate_color", "Color target, float seconds", GUI_ID, animate_doc);
    add_gui("GUI", "Animate", T_F, "tide_gui_animate_from", "float target, float seconds, float from", GUI_ID,
            animate_from_doc);
    add_gui("GUI", "Animate", T_F2, "tide_gui_animate_float2_from", "float2 target, float seconds, float2 from", GUI_ID,
            animate_from_doc);
    add_gui("GUI", "Animate", T_COLOR, "tide_gui_animate_color_from", "Color target, float seconds, Color from", GUI_ID,
            animate_from_doc);
    add_gui("GUI", "Navigate", T_NONE, "tide_gui_navigate", "", 0,
            "A menu is up: the arrows, the d-pad and the left stick can start moving the focus between widgets, "
            "though the game plays with them (the match reads the devices, or a view reads them). Without it they "
            "only move a focus that's there, which Tab starts, "
            "so they never take a HUD's button away from the game. Call it every frame the menu is up.");
    add_gui("GUI", "SetTheme", T_NONE, "tide_gui_set_theme_value", "GUITheme theme", 0,
            "How the GUI's own widgets look from here on: in this view and the ones after it, until it's set again "
            "or the frame ends. Every frame starts with the default look. For some widgets alone, wrap them: "
            "`GUI.Theme(theme) { ... }`.");
    add_gui("GUI", "Theme", T_NONE, "tide_gui_begin_theme_value", "GUITheme theme", GUI_CONTAINER,
            "How the GUI's own widgets look in its block: after it, they look as they did before. For the views "
            "that follow too, `GUI.SetTheme(theme)`.");
    // Widgets that read the devices themselves, like a library's: what they use of them
    add_gui("GUI", "ClaimPointer", T_NONE, "tide_gui_claim_pointer_at", "Rect rect", 0,
            "This view has a widget of its own at `rect`: while the pointer is on it, the mouse's buttons and "
            "scroll, the pointer's press and the primary touch are hidden from the input's `Sample` and from the "
            "other views, as on a button, and this view goes on reading them. Call it every frame the widget is "
            "there: a press on it is the view's from the frame it lands in, a finger's too.");
    add_gui("GUI", "ClaimPointer", T_NONE, "tide_gui_claim_pointer", "", 0,
            "This view is using the pointer, wherever it is, like a widget of its own that's being dragged: the "
            "mouse's buttons and scroll, the pointer's press and the primary touch are hidden from the input's "
            "`Sample` and from the other views, and this view goes on reading them. Call it every frame it "
            "does: a claim hides from the next frame on. For a widget at a rect, give the rect.");
    add_gui("GUI", "ClaimKeyboard", T_NONE, "tide_gui_claim_keyboard", "", 0,
            "This view is using the keyboard, for a widget of its own: the keys and what's typed are hidden from "
            "the input's `Sample` and from the other views, as typing in a field is. This view goes on reading "
            "them. Call it every frame the widget has the keyboard: a claim hides from the next frame on.");
    add_gui("GUI", "ShowKeyboard", T_NONE, "tide_gui_show_keyboard", "", 0,
            "The player is typing into a widget of this view's own: phones show their keyboard, as they do for a "
            "text field. Call it every frame they are.");
    // The mouse's cursor: a frame's ask, as the keyboard's is, which the GUI collects
    add_gui("Cursor", "Lock", T_NONE, "tide_gui_lock_cursor", "", 0,
            "Locks the mouse's cursor for a camera that looks around: it's hidden and stays where it is, and "
            "`devices.mouse.delta` keeps coming however far the mouse goes. Call it every frame the game wants the "
            "mouse: the cursor comes back once no view asks. The system may refuse, or take the cursor back (when "
            "the player presses Escape, until their next click or key press), so read `Cursor.locked` for whether it "
            "holds.");

    describe(add("File", "Exists", T_BOOL, "tide_file_exists", 1, T_STR, T_NONE, T_NONE), "path",
             "Whether a file exists on this machine. Returns false for missing or inaccessible paths.");
    describe(add("File", "Create", T_NONE, "tide_file_create", 1, T_STR, T_NONE, T_NONE), "path", "Creates or replaces an empty file. Fails with IOError.");
    describe(add("File", "ReadAllText", T_STR, "tide_file_read_all_text", 1, T_STR, T_NONE, T_NONE), "path", "Reads the whole file as UTF-8 text. Fails with IOError.");
    describe(add("File", "WriteAllText", T_NONE, "tide_file_write_all_text", 2, T_STR, T_STR, T_NONE), "path, contents", "Creates or replaces a UTF-8 text file. Fails with IOError.");
    describe(add("File", "AppendAllText", T_NONE, "tide_file_append_all_text", 2, T_STR, T_STR, T_NONE), "path, contents", "Appends UTF-8 text, creating the file if missing. Fails with IOError.");
    describe(add("File", "ReadAllBytes", T_BYTES, "tide_file_read_all_bytes", 1, T_STR, T_NONE, T_NONE), "path", "Reads the whole file into List<byte>. Fails with IOError.");
    describe(add("File", "WriteAllBytes", T_NONE, "tide_file_write_all_bytes", 2, T_STR, T_BYTES, T_NONE), "path, contents", "Creates or replaces a binary file. Fails with IOError.");
    describe(defaulted(add("File", "Copy", T_NONE, "tide_file_copy", 3, T_STR, T_STR, T_BOOL), "false"), "source, destination, overwrite",
             "Copies a file, over one that's there only with `overwrite`. Fails with IOError.");
    describe(defaulted(add("File", "Move", T_NONE, "tide_file_move", 3, T_STR, T_STR, T_BOOL), "false"), "source, destination, overwrite",
             "Moves a file, over one that's there only with `overwrite`. Fails with IOError.");
    describe(add("File", "Delete", T_NONE, "tide_file_delete", 1, T_STR, T_NONE, T_NONE), "path", "Deletes a file. A missing file succeeds. Fails with IOError.");
    describe(add("Directory", "Exists", T_BOOL, "tide_directory_exists", 1, T_STR, T_NONE, T_NONE), "path", "Whether a directory exists on this machine.");
    describe(add("Directory", "CreateDirectory", T_NONE, "tide_directory_create_directory", 1, T_STR, T_NONE, T_NONE), "path", "Creates missing parents; an existing directory succeeds. Fails with IOError.");
    describe(defaulted(add("Directory", "GetFiles", T_PATHS, "tide_directory_get_files", 2, T_STR, T_BOOL, T_NONE), "false"), "path, recursive",
             "Lists file paths sorted by name, with `recursive` those of the folders inside too. Fails with IOError.");
    describe(defaulted(add("Directory", "GetDirectories", T_PATHS, "tide_directory_get_directories", 2, T_STR, T_BOOL, T_NONE), "false"),
             "path, recursive", "Lists directory paths sorted by name, with `recursive` those inside them too. Fails with IOError.");
    describe(defaulted(add("Directory", "Delete", T_NONE, "tide_directory_delete", 2, T_STR, T_BOOL, T_NONE), "false"), "path, recursive",
             "Deletes a directory: an empty one, or with `recursive` everything in it. Fails with IOError.");
    describe(add("Directory", "Move", T_NONE, "tide_directory_move", 2, T_STR, T_STR, T_NONE), "source, destination", "Moves a directory, refusing an existing destination. Fails with IOError.");
    describe(add("Path", "Combine", T_STR, "tide_path_combine", 2, T_STR, T_STR, T_NONE), "first, second", "Combines two paths without accessing storage.");
    describe(add("Path", "GetFileName", T_STR, "tide_path_get_file_name", 1, T_STR, T_NONE, T_NONE), "path", "Returns the last path segment.");
    describe(add("Path", "GetDirectoryName", T_STR, "tide_path_get_directory_name", 1, T_STR, T_NONE, T_NONE), "path", "Returns the parent path, or an empty string.");
    describe(add("Path", "GetExtension", T_STR, "tide_path_get_extension", 1, T_STR, T_NONE, T_NONE), "path", "Returns the extension, including its dot, or an empty string.");
    describe(add("Storage", "Flush", T_NONE, "tide_storage_flush_begin", 0, T_NONE, T_NONE, T_NONE), NULL, "Await until preceding filesystem changes are committed to persistent storage. Fails with IOError.");
    // Web.Request(url) is in no table: it's a call of Tide's own code (see web_prelude in builtins.h)
    describe(add("Web", "Fetch", T_BYTES, "tide_web_fetch_begin", 1, T_STR, T_NONE, T_NONE), "url",
             "Await a URL's bytes, fetched over HTTP or HTTPS by this machine: `var bytes = await Web.Fetch(url)`. "
             "Local code only, like File. Fails with IOError: NotFound for a page that isn't there (404), InvalidPath "
             "for a URL that isn't http:// or https://, and Failed for anything else (no connection, another status, "
             "a body over 64 MiB, or on the web a server whose CORS refuses the page).");
}

// ---------------------------------------------------------------------------
// Static members: constants reached through a type or Math.

static const struct {
    const char *owner;
    const char *member;
    type_kind kind;
    const char *c_constant;
} members[] = {
    {"Application", "title", TY_STRING, "tide_str_from_cstr(tide_game_title)"},
    {"Shards", "delay", TY_INT, "tide_shard_delay_now"},
    {"Shards", "on", TY_BOOL, "TIDE_SHARDS_ON"}, // Whether the game is sharded: false compiles a library's shard work away
    {"Application", "persistentDataPath", TY_STRING, "tide_application_persistent_data_path(tide_l->tide_io)"},
    {"Application", "temporaryCachePath", TY_STRING, "tide_application_temporary_cache_path(tide_l->tide_io)"},
    {"Math", "PI", TY_FLOAT, "TIDE_PI_F"},
    {"Math", "TAU", TY_FLOAT, "TIDE_TAU_F"},
    {"Math", "E", TY_FLOAT, "TIDE_E_F"},
    {"double", "PI", TY_DOUBLE, "0x1.921fb54442d18p+1"},
    {"double", "TAU", TY_DOUBLE, "0x1.921fb54442d18p+2"},
    {"double", "E", TY_DOUBLE, "0x1.5bf0a8b145769p+1"},
    {"quaternion", "identity", TY_QUATERNION, "tide_identity_q()"},
    {"double2x2", "identity", TY_DOUBLE2X2, "tide_identity_d2x2()"},
    {"double3x3", "identity", TY_DOUBLE3X3, "tide_identity_d3x3()"},
    {"double4x4", "identity", TY_DOUBLE4X4, "tide_identity_d4x4()"},
    {"float2x2", "identity", TY_FLOAT2X2, "tide_identity_f2x2()"},
    {"float3x3", "identity", TY_FLOAT3X3, "tide_identity_f3x3()"},
    {"float4x4", "identity", TY_FLOAT4X4, "tide_identity_f4x4()"},
    {"Color", "white", TY_COLOR, "TIDE_COLOR_WHITE"},
    {"Color", "black", TY_COLOR, "TIDE_COLOR_BLACK"},
    {"Color", "red", TY_COLOR, "TIDE_COLOR_RED"},
    {"Color", "green", TY_COLOR, "TIDE_COLOR_GREEN"},
    {"Color", "blue", TY_COLOR, "TIDE_COLOR_BLUE"},
    {"Color", "yellow", TY_COLOR, "TIDE_COLOR_YELLOW"},
    {"Color", "cyan", TY_COLOR, "TIDE_COLOR_CYAN"},
    {"Color", "magenta", TY_COLOR, "TIDE_COLOR_MAGENTA"},
    {"Color", "gray", TY_COLOR, "TIDE_COLOR_GRAY"},
    {"Color", "clear", TY_COLOR, "TIDE_COLOR_CLEAR"},
    {"Color", "none", TY_COLOR, "TIDE_COLOR_NONE"},
    {"Clip", "none", TY_CLIP, "((tide_clip_ref){0})"},
    {"Clip", "Microphone", TY_CLIP, "TIDE_CLIP_MICROPHONE"},
    {"Font", "Regular", TY_FONT, "((tide_font_ref){0})"},
    {"Font", "Bold", TY_FONT, "((tide_font_ref){1})"},
    {"Draw", "window", TY_RENDER_TARGET, "((tide_render_target){.id = TIDE_RENDER_WINDOW})"},
    {"Draw", "list", TY_DRAW_LIST, "tide_draw_render_target(tide_draw, (tide_render_target){.id = TIDE_RENDER_WINDOW})"},
    {"Screen", "width", TY_FLOAT, "tide_ui->width"},
    {"Screen", "height", TY_FLOAT, "tide_ui->height"},
    {"Screen", "rect", TY_RECT, "((tide_rect){0.0f, 0.0f, tide_ui->width, tide_ui->height})"},
    {"Screen", "safeArea", TY_RECT, "tide_gui_safe_area(tide_ui)"},
    {"Screen", "scale", TY_FLOAT2, "tide_f2(tide_draw->screen_scale.x > 0.0f ? tide_draw->screen_scale.x : 1.0f, tide_draw->screen_scale.y > 0.0f ? tide_draw->screen_scale.y : 1.0f)"},
    // In views and the functions they call. The input's Sample reads it of its own devices (see check_member).
    {"Cursor", "locked", TY_BOOL, "tide_ui->devices.mouse.locked"},
    // In local code and the functions it calls: what the host said of this frame (tide_local_frame_time)
    {"Frame", "dt", TY_FLOAT, "tide_l->tide_frame_seconds"},
};

#define MEMBER_COUNT (sizeof members / sizeof members[0])

// What editors say of members[i], for the ones a type and a name don't explain; else NULL.
static const char *member_doc(const size_t i)
{
    if (strcmp(members[i].owner, "Screen") == 0 && strcmp(members[i].member, "scale") == 0) {
        return "Physical pixels per logical window pixel, as a float2 for x and y. Read-only frame metadata, "
               "like Screen.width and Screen.height. A host that supplies no scale uses (1, 1).";
    }
    if (strcmp(members[i].owner, "Screen") == 0 && strcmp(members[i].member, "safeArea") == 0) {
        return "The part of the screen nothing of the system's covers: a phone's camera cutout, its rounded corners, "
               "its bars drawn over the game. In the screen's pixels from the top left, as Screen.rect; the whole "
               "screen where nothing is over it. Anchored GUI areas and modals keep inside it by themselves; put "
               "a HUD's and touch controls' rects in it.";
    }
    if (strcmp(members[i].owner, "Color") == 0 && strcmp(members[i].member, "none") == 0) {
        return "No color, where one can be left out: a `Shape`'s `color2` by default, for a fill of one color. It's "
               "not a color to draw with: its alpha is under 0, so nothing shows.";
    }
    if (strcmp(members[i].owner, "Clip") == 0 && strcmp(members[i].member, "none") == 0) {
        return "No clip, which is a `Clip`'s default: a `Sound` with it plays nothing, or, with an `effect`, is a source "
               "that effect makes sound for from silence.";
    }
    if (strcmp(members[i].owner, "Clip") == 0 && strcmp(members[i].member, "Microphone") == 0) {
        return "The microphone, as a clip a `Sound` plays: the voice is what the capture device hears, mono, which its "
               "`effect` can filter and its bus plays or mutes (`volume` 0 to only process). The device is open while a "
               "frame names such a `Sound` playing, and the system asks the player first on phones and the web: until "
               "they allow it, silence. A one-shot (`Audio.Play`) of it plays nothing.";
    }
    if (strcmp(members[i].owner, "Font") == 0 && strcmp(members[i].member, "Regular") == 0) {
        return "The engine's font, its regular weight: what text is in where nothing says another, a `Font`'s default.";
    }
    if (strcmp(members[i].owner, "Font") == 0 && strcmp(members[i].member, "Bold") == 0) {
        return "The engine's font, its bold weight, a file of its own: a game only carries it when its code says "
               "`Font.Bold`. A character it has no glyph for is drawn in the regular weight.";
    }
    if (strcmp(members[i].owner, "Cursor") == 0) {
        return "Whether the window holds the mouse's cursor right now: what the system says, not what `Cursor.Lock` "
               "asked. A browser only locks it at a click or a key press, Escape gives the cursor back to the player "
               "until the next one, and a window that loses the focus lets it go too. Views read it, and the input's "
               "`Sample`.";
    }
    if (strcmp(members[i].owner, "Frame") == 0) {
        return "The seconds since this machine's previous frame started, as its host gave them: what moves things "
               "that aren't the match's, like particles and menus, at the same speed whatever the display's rate. "
               "It's there with no match too. Local code reads it: views, local handlers and tasks, and the "
               "functions they call. The match's is `Time.dt`, a tick's length. It's all `Frame` has: for a clock, add "
               "it up in a field of local state and wrap it where it repeats.";
    }
    return NULL;
}

// ---------------------------------------------------------------------------

bool builtin_draw_owner(const str name)
{
    return str_eq_c(name, "Draw");
}

int builtin_primitive_min_args(const str name)
{
    if (str_eq_c(name, "Cylinder")) return 4;
    return str_eq_c(name, "Sphere") || str_eq_c(name, "Cube") || str_eq_c(name, "Plane") ? 3 : 0;
}

bool builtin_old_draw_owner(const str name)
{
    return str_eq_c(name, "Draw2D") || str_eq_c(name, "Draw3D");
}

bool builtin_frame_clock(const str name)
{
    // In lower case: a clock is asked for as a field ('time') and as a function ('Time()')
    static const char *const clocks[] = {
        "t", "time", "now", "clock", "seconds", "elapsed", "elapsedtime", "elapsedseconds", "totaltime", "totalseconds",
        "sincestart", "timesincestart", "timesincestartup", "realtimesincestartup", "realtime", "unscaledtime",
        "timeasdouble", "timestamp", "uptime", "runtime",
    };
    for (size_t i = 0; i < sizeof clocks / sizeof clocks[0]; i++) {
        if (strlen(clocks[i]) != (size_t)name.len) continue;
        bool same = true;
        for (int k = 0; k < name.len && same; k++) same = tolower((unsigned char)name.ptr[k]) == clocks[i][k];
        if (same) return true;
    }
    return false;
}

bool builtin_owner(const str name)
{
    type ignored;
    return str_eq_c(name, "Math") || builtin_draw_owner(name) || builtin_old_draw_owner(name) || str_eq_c(name, "GUI") || str_eq_c(name, "GUILayout")
        || str_eq_c(name, "Screen") || str_eq_c(name, "Cursor") || str_eq_c(name, "Frame") || str_eq_c(name, "Debug")
        || str_eq_c(name, "File") || str_eq_c(name, "Directory") || str_eq_c(name, "Path")
        || str_eq_c(name, "Application") || str_eq_c(name, "Storage") || str_eq_c(name, "Web") || str_eq_c(name, "Audio")
        || str_eq_c(name, "Json") || str_eq_c(name, "Audience") || str_eq_c(name, "Shards")
        || builtin_type_named(name, &ignored);
}

// Widest type of a component-wise call's arguments, or false if they don't fit
// together. `default` takes whatever type the others give.
static bool unify(const expr *e, const bool ints_ok, type *out)
{
    int dim = 1;
    bool is_float = !ints_ok;
    bool is_double = false;
    bool color = false;
    for (int i = 0; i < e->args.count; i++) {
        if (e->args.items[i]->kind == E_DEFAULT) continue;
        const type t = e->args.items[i]->type;
        if (t.kind == TY_COLOR) { // Channel by channel, alpha too: with colors and numbers, never a vector
            color = true;
            continue;
        }
        if (t.kind == TY_CHAR) continue; // Its code point, an int, as a char is wherever an int goes
        if (t.kind == TY_LONG) { is_double = true; continue; }
        if (!type_is_numeric(t)) return false;
        const int d = type_dim(t);
        if (d > 1) {
            if (dim > 1 && d != dim) return false;
            dim = d;
        }
        if (type_is_float_based(t)) is_float = true;
        if (type_is_double_based(t)) is_double = true;
    }
    if (is_double) {
        bool actual_double = false;
        for (int i = 0; i < e->args.count; i++) actual_double |= type_is_double_based(e->args.items[i]->type);
        if (!actual_double || color) return false;
    }
    if (color && dim > 1) return false;
    *out = color ? T_COLOR : is_double ? double_vector_type(dim) : vector_type(is_float, dim);
    return true;
}

// Whether the arguments are ints and longs, with a long among them: then the
// call is the long version, and the ints widen.
static bool unify_long(const expr *e, type *out)
{
    bool any_long = false;
    for (int i = 0; i < e->args.count; i++) {
        if (e->args.items[i]->kind == E_DEFAULT) continue;
        const type t = e->args.items[i]->type;
        if (!type_is_integer(t)) return false;
        any_long |= t.kind == TY_LONG;
    }
    *out = (type){TY_LONG, NULL};
    return any_long;
}

// Whether an argument written `out var entered` or `out _` waits for its
// parameter to say its type.
static bool out_untyped(const expr *arg)
{
    return arg->is_out && arg->out_local && arg->out_local->type_name.len == 0;
}

static void arg_list(const expr *e, char *buf, const size_t size)
{
    size_t len = 0;
    buf[0] = '\0';
    for (int i = 0; i < e->args.count && len + 1 < size; i++) {
        const expr *arg = e->args.items[i];
        const char *what = arg->kind == E_DEFAULT ? "default" : !out_untyped(arg) ? type_name(arg->type)
                         : arg->out_local->discard ? "_" : "var";
        const int n = snprintf(buf + len, size - len, "%s%s%s", i ? ", " : "", arg->is_out ? "out " : "", what);
        if (n > 0) len += (size_t)n;
    }
}

// "Draw.Circle(float2 center, float radius, Color color)", plus " -> float" for results.
static void format_signature(const signature *s, sb *out)
{
    sb_printf(out, "%s.%s(", s->owner, s->name);
    const char *names = s->param_names;
    for (int a = 0; a < s->argc; a++) {
        sb_printf(out, "%s%s%s", a ? ", " : "", s->out & (1u << a) ? "out " : s->mut & (1u << a) ? "mut " : "",
                  signature_type_name(s->params[a]));
        if (names) {
            const char *end = strchr(names, ',');
            const size_t n = end ? (size_t)(end - names) : strlen(names);
            sb_put(out, " ");
            sb_putn(out, names, n);
            names = end ? end + 2 : NULL;
        }
        if (s->defaults[a]) sb_printf(out, " = %s", s->defaults[a]); // One a call can leave out
    }
    if (s->gui & (GUI_CONTAINER | DRAW_BLOCK)) sb_printf(out, "%sBlock content", s->argc ? ", " : "");
    sb_put(out, ")");
    if (s->result.kind != TY_VOID) sb_printf(out, " -> %s", signature_type_name(s->result));
    if ((strcmp(s->owner, "File") == 0 || strcmp(s->owner, "Directory") == 0) && strcmp(s->name, "Exists") != 0)
        sb_put(out, " fails IOError");
    if (strcmp(s->owner, "Storage") == 0 || strcmp(s->owner, "Web") == 0) sb_put(out, " fails IOError");
}

// The parameter of `s` named `name`, or -1.
static int param_named(const signature *s, const str name)
{
    int index = 0;
    for (const char *p = s->param_names; p && *p; index++) {
        const char *end = strchr(p, ',');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        if ((size_t)name.len == n && memcmp(name.ptr, p, n) == 0) return index < s->argc ? index : -1;
        p = end ? end + 2 : NULL;
    }
    return -1;
}

// Whether a call writes names on its arguments that the engine's functions
// take. Mesh and Instanced go by what each argument is, so theirs stay in order.
static bool names_args(const expr *e)
{
    return e->arg_names.count > 0 && !str_eq_c(e->name, "Mesh") && !str_eq_c(e->name, "Instanced")
        && !str_eq_c(e->name, "SkinnedMesh");
}

// Which parameter of `s` each argument of a call is for, as in C#: in order,
// then by the names written. The parameters a call leaves out are the last
// ones. False when the arguments can't be `s`'s.
static bool bind(const signature *s, const expr *e, int *param_of)
{
    const int written = e->args.count;
    if (written > s->argc || written < s->argc - s->optional) return false;
    bool given[MAX_PARAMS] = {false};
    bool named = false;
    for (int i = 0; i < written; i++) {
        const str name = names_args(e) ? e->arg_names.items[i] : (str){"", 0};
        int at = i;
        if (name.len > 0) {
            named = true;
            at = param_named(s, name);
            if (at < 0) return false;
        } else if (named) {
            return false; // After a named one, each is named
        }
        if (given[at]) return false;
        given[at] = true;
        param_of[i] = at;
    }
    for (int k = 0; k < written; k++) {
        if (!given[k]) return false;
    }
    return true;
}

// Whether signature `s` takes the call's arguments. `default`, unchecked yet,
// fits any parameter but a mut one, which changes a variable. An argument
// written `out` goes where it's written, whatever the parameter there is and
// whatever type it declares: what's wrong with it is said once the version is
// picked, as for a function of the game's (check_out_param).
static bool fits(const signature *s, const expr *e)
{
    int param_of[MAX_PARAMS];
    if (!bind(s, e, param_of)) return false;
    for (int i = 0; i < e->args.count; i++) {
        const int a = param_of[i];
        const type want = real_type(s->params[a]);
        const expr *arg = e->args.items[i];
        const bool mut = s->mut & (1u << a);
        if (arg->enum_shorthand) {
            if (mut) return false;
            // .Bold is a Font where one goes, and an enum's member where that enum has it
            const bool font = str_eq_c(arg->member, "Regular") || str_eq_c(arg->member, "Bold");
            if (want.kind == TY_FONT) {
                if (!font) return false;
                continue;
            }
            if (want.kind != TY_ENUM) return false;
            if (font && want.decl && want.decl->members.count) {
                bool has = false;
                for (int m = 0; m < want.decl->members.count && !has; m++) has = str_eq(want.decl->members.items[m].name, arg->member);
                if (!has) return false;
            }
            continue;
        }
        if (arg->is_out && (out_untyped(arg) || (s->out & (1u << a)))) continue;
        // A type the program doesn't have, like Grid2<Color> where no grid is one: nothing is it
        if (mesh_type(want)) return false;
        if (arg->kind == E_DEFAULT) {
            if (mut) return false;
            continue;
        }
        // A mut argument is the variable itself, so its type matches exactly.
        if (mut ? want.kind != arg->type.kind || want.decl != arg->type.decl : !type_assignable(want, arg->type)) {
            return false;
        }
    }
    return true;
}

// Whether a later version of signatures[first]'s function fits the call too,
// with another type where a `default` is: then nothing says which one it
// means. Reports it.
static bool default_ambiguous(const int first, const expr *e)
{
    const signature *s = &signatures[first];
    for (int j = first + 1; j < signature_count; j++) {
        const signature *other = &signatures[j];
        if (strcmp(other->owner, s->owner) != 0 || strcmp(other->name, s->name) != 0 || !fits(other, e)) continue;
        int mine[MAX_PARAMS];
        int theirs[MAX_PARAMS];
        bind(s, e, mine);
        bind(other, e, theirs);
        // Concrete operands still determine precision beside a default. In
        // Dot(default, float3(...)), widening both operands to double3 is a
        // worse fit than retaining float3, rather than a new ambiguity.
        bool better = false, no_worse = true;
        for (int i = 0; i < e->args.count; i++) {
            const expr *arg = e->args.items[i];
            if (arg->kind == E_DEFAULT || arg->enum_shorthand || out_untyped(arg)) continue;
            const type t = real_type(s->params[mine[i]]);
            const type u = real_type(other->params[theirs[i]]);
            if (t.kind == u.kind && t.decl == u.decl) continue;
            if (!type_assignable(u, t)) no_worse = false;
            else if (!type_assignable(t, u)) better = true;
        }
        if (better && no_worse) continue;
        for (int i = 0; i < e->args.count; i++) {
            const type t = real_type(s->params[mine[i]]);
            const type u = real_type(other->params[theirs[i]]);
            if ((e->args.items[i]->kind != E_DEFAULT && !e->args.items[i]->enum_shorthand)
                || (t.kind == u.kind && t.decl == u.decl)) continue;
            diag_error(e->args.items[i]->at, "'%s' could be %s or %s here: %s.%s has a version for each",
                       e->args.items[i]->enum_shorthand ? "enum shorthand" : "default",
                       signature_type_name(s->params[mine[i]]), signature_type_name(other->params[theirs[i]]), s->owner, s->name);
            diag_note("write the value itself instead, so the call says which version it means");
            return true;
        }
    }
    return false;
}

bool builtin_list_param(const str owner, const str name, const int index, const expr *list, type *out)
{
    build_signatures();
    // The type its first element names, if it names one
    const expr *first = list && list->args.count > 0 ? list->args.items[0] : NULL;
    const bool named = first && first->kind == E_LITERAL;
    bool found = false, several = false, picked = false;
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner) || !str_eq_c(name, s->name) || s->argc <= index) continue;
        const type t = real_type(s->params[index]);
        if (t.kind != TY_LIST || mesh_type(t)) return false;
        const type element = t.decl->fields.items[0].type;
        if (named && element.kind == TY_STRUCT && str_eq(element.decl->name, first->name)) {
            *out = t;
            picked = true;
        }
        if (picked) continue;
        if (found && t.decl != out->decl) several = true;
        *out = t;
        found = true;
    }
    return picked || (found && !several);
}

type resolve_builtin_call(const str owner, expr *e)
{
    int defaults = 0; // `default` arguments take the type of the version the others pick
    for (int i = 0; i < e->args.count; i++) {
        const expr *arg = e->args.items[i];
        if (arg->kind == E_DEFAULT || arg->enum_shorthand) defaults++;
        // `out var entered` takes its parameter's type, where a version has an `out` parameter
        else if (out_untyped(arg) && builtin_takes_out(owner, e->name)) continue;
        else if (arg->type.kind == TY_ERROR) return (type){TY_ERROR, NULL};
    }
    e->call = CALL_BUILTIN;
    e->arg_want.count = 0;

    if (str_eq_c(owner, "Math")) {
        for (size_t i = 0; i < COMPONENTWISE_COUNT; i++) {
            if (!str_eq_c(e->name, componentwise[i].name)) continue;
            if (e->args.count != componentwise[i].argc) {
                diag_error(e->at, "Math.%s takes %d argument%s, not %d", componentwise[i].name, componentwise[i].argc,
                           componentwise[i].argc == 1 ? "" : "s", e->args.count);
                return (type){TY_ERROR, NULL};
            }
            if (defaults == e->args.count) {
                diag_error(e->args.items[0]->at, "Math.%s takes numbers and vectors of any size, so 'default' could be any of them",
                           componentwise[i].name);
                diag_note("write the value itself instead, like '0' or 'float3(0)'");
                return (type){TY_ERROR, NULL};
            }
            type target;
            if (componentwise[i].ints && unify_long(e, &target)) { // Longs, with ints: the long version
                for (int a = 0; a < e->args.count; a++) vec_push(e->arg_want, target);
                e->c_callee = c_function(componentwise[i].name, target);
                return target;
            }
            if (!unify(e, componentwise[i].ints, &target)) {
                char args[256];
                arg_list(e, args, sizeof args);
                diag_error(e->at, "Math.%s can't take (%s)", componentwise[i].name, args);
                diag_note("it takes numbers, vectors and colors; vectors in one call must be the same size, and a color "
                          "goes with colors and numbers");
                return (type){TY_ERROR, NULL};
            }
            for (int a = 0; a < e->args.count; a++) vec_push(e->arg_want, target);
            e->c_callee = c_function(componentwise[i].name, target);
            return target;
        }
    }

    build_signatures();
    bool known = false;
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner) || !str_eq_c(e->name, s->name)) continue;
        known = true;
        if (!fits(s, e)) continue;
        if (defaults > 0 && default_ambiguous(i, e)) return (type){TY_ERROR, NULL};
        for (int a = 0; a < s->argc; a++) vec_push(e->arg_want, real_type(s->params[a]));
        // Arguments written with names go in the parameters' order: what was
        // written stays in `written`, and is worked out in that order
        if (names_args(e)) {
            int param_of[MAX_PARAMS];
            bind(s, e, param_of);
            bool in_order = true;
            for (int k = 1; k < e->args.count; k++) in_order &= param_of[k - 1] < param_of[k];
            if (!in_order) {
                expr **ordered = arena_alloc(sizeof(expr *) * (size_t)e->args.count);
                for (int k = 0; k < e->args.count; k++) {
                    ordered[param_of[k]] = e->args.items[k];
                    vec_push(e->arg_order, param_of[k]);
                }
                e->settled = true;
                e->written.items = e->args.items;
                e->written.count = e->written.cap = e->args.count;
                e->args.items = ordered;
                e->args.cap = e->args.count;
            }
            e->names_taken = true;
        }
        e->c_callee = s->c_name;
        e->c_pack = s->pack;
        e->arg_mut = s->mut;
        e->arg_out = s->out;
        e->gui = s->gui;
        return real_type(s->result);
    }

    if (!known) {
        if (str_eq_c(owner, "Math") && str_eq_c(e->name, "NormalizeSafe")) {
            diag_error(e->at, "Math.NormalizeSafe is gone: write Math.Normalize");
            diag_note("Math.Normalize no longer gives NaN for a vector too short to normalize: it gives zero, and "
                      "the identity for a quaternion");
            suggest_replacement(e->name, "Normalize");
            return (type){TY_ERROR, NULL};
        }
        diag_error(e->at, STR_FMT " has no %s '" STR_FMT "'", STR_ARG(owner), str_eq_c(owner, "Random") ? "method" : "function",
                   STR_ARG(e->name));
        if (str_eq_c(owner, "Draw")) {
            diag_note("Draw has the window's shapes, text, meshes and primitives, its settings (Blend, Tint, Transform, "
                      "Clip, Camera, Screen, Depth, Cull, Stencil), the conversions, the cameras' matrices, MeasureText, Blit, "
                      "window and list; "
                      "a render target has the same, as its methods");
        }
        suggestion s = suggest_start(e->name);
        for (size_t i = 0; i < COMPONENTWISE_COUNT && str_eq_c(owner, "Math"); i++) {
            suggest_consider_c(&s, componentwise[i].name);
        }
        for (int i = 0; i < signature_count; i++) {
            if (str_eq_c(owner, signatures[i].owner)) suggest_consider_c(&s, signatures[i].name);
        }
        suggest_note(&s);
        return (type){TY_ERROR, NULL};
    }
    char args[256];
    arg_list(e, args, sizeof args);
    diag_error(e->at, "no version of " STR_FMT "." STR_FMT " takes (%s)", STR_ARG(owner), STR_ARG(e->name), args);
    bool changes = false;
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner) || !str_eq_c(e->name, s->name)) continue;
        sb line = {0};
        format_signature(s, &line);
        diag_note("%s", line.data);
        changes |= s->mut != 0;
    }
    if (changes) diag_note("a mut argument is the variable it changes, so its type is exactly the parameter's");
    // A text's anchor and its weight: which comes first, and what measuring takes of them
    int anchor_at = -1, font_at = -1;
    for (int i = 0; i < e->args.count; i++) {
        const type t = e->args.items[i]->type;
        if (t.kind == TY_ENUM && t.decl == anchor_decl && anchor_at < 0) anchor_at = i;
        if (t.kind == TY_FONT && font_at < 0) font_at = i;
    }
    if (str_eq_c(owner, "Draw") && str_eq_c(e->name, "Text") && font_at >= 0 && anchor_at > font_at) {
        diag_note("the anchor comes before the font: 'Draw.Text(text, position, size, color, Anchor.MiddleCenter, "
                  "Font.Bold);'");
    } else if (str_eq_c(owner, "Draw") && str_eq_c(e->name, "Text") && (anchor_at >= 0 || font_at >= 0)
               && (anchor_at >= 0 ? anchor_at : font_at) < 4) {
        diag_note("an anchor and a font come after the color: 'Draw.Text(text, position, size, Color.white, "
                  "Anchor.MiddleCenter);'");
    }
    if (str_eq_c(owner, "Draw") && str_eq_c(e->name, "MeasureText") && anchor_at >= 0) {
        diag_note("a text is as big at every anchor: MeasureText gives its box, which an anchor names a place of, so "
                  "leave the anchor out");
    }
    if (str_eq_c(owner, "Draw") && str_eq_c(e->name, "Shape")) {
        diag_note("a Shape is written with the fields it sets, like 'Draw.Shape(Shape { center = position, size = "
                  "float2(4, 2), radius = 1, color = Color.red });'");
    }
    if (str_eq_c(owner, "GUI") && (str_eq_c(e->name, "SetTheme") || str_eq_c(e->name, "Theme"))) {
        diag_note("a GUITheme is written with the fields it changes, like 'GUI." STR_FMT "(GUITheme { control = Color.red, "
                  "radius = 8 })%s'", STR_ARG(e->name), str_eq_c(e->name, "Theme") ? " { ... }" : ";");
    }
    return (type){TY_ERROR, NULL};
}

type resolve_builtin_member(const str owner, expr *e)
{
    for (size_t i = 0; i < MEMBER_COUNT; i++) {
        if (str_eq_c(owner, members[i].owner) && str_eq_c(e->member, members[i].member)) {
            e->c_constant = members[i].c_constant;
            return (type){members[i].kind, NULL};
        }
    }
    diag_error(e->at, STR_FMT " has no member '" STR_FMT "'", STR_ARG(owner), STR_ARG(e->member));
    suggestion s = suggest_start(e->member);
    for (size_t i = 0; i < MEMBER_COUNT; i++) {
        if (str_eq_c(owner, members[i].owner)) suggest_consider_c(&s, members[i].member);
    }
    suggest_note(&s);
    return (type){TY_ERROR, NULL};
}

bool builtin_takes_out(const str owner, const str name)
{
    build_signatures();
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (s->out && str_eq_c(owner, s->owner) && str_eq_c(name, s->name)) return true;
    }
    return false;
}

bool builtin_out_versions(const str owner, const str name, sb *names, sb *example)
{
    build_signatures();
    const signature *with[8]; // Each function once, in the order they were added
    int count = 0;
    bool known = false;
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner)) continue;
        if (str_eq_c(name, s->name)) known = true;
        if (!s->out) continue;
        bool listed = false;
        for (int k = 0; k < count; k++) listed = listed || strcmp(with[k]->name, s->name) == 0;
        if (!listed && count < 8) with[count++] = s;
    }
    if (!known || count == 0) return false;
    for (int k = 0; k < count; k++) sb_printf(names, "%s%s", k == 0 ? "" : k == count - 1 ? " and " : ", ", with[k]->name);
    sb_printf(example, "%s.%s(", with[0]->owner, with[0]->name);
    const char *p = with[0]->param_names;
    for (int a = 0; a < with[0]->argc && p; a++) {
        const char *end = strchr(p, ',');
        sb_printf(example, "%s%s", a ? ", " : "", with[0]->out & (1u << a) ? "out var " : "");
        sb_putn(example, p, end ? (size_t)(end - p) : strlen(p));
        p = end ? end + 2 : NULL;
    }
    sb_put(example, ")");
    return true;
}

str builtin_param_name(const expr *e, const int index)
{
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (s->c_name != e->c_callee) continue; // Each version has its own
        const char *p = s->param_names;
        for (int k = 0; p && *p; k++) {
            const char *end = strchr(p, ',');
            if (k == index) return (str){p, (int)(end ? (size_t)(end - p) : strlen(p))};
            p = end ? end + 2 : NULL;
        }
    }
    return str_from("value");
}

const char *builtin_function_owner(const str name)
{
    build_signatures();
    for (size_t i = 0; i < COMPONENTWISE_COUNT; i++) {
        if (str_eq_c(name, componentwise[i].name)) return "Math";
    }
    for (int i = 0; i < signature_count; i++) {
        if (str_eq_c(name, signatures[i].name)) return signatures[i].owner;
    }
    return NULL;
}

// ---------------------------------------------------------------------------
// For editors

static const char *componentwise_doc(const char *name)
{
    static const struct {
        const char *name;
        const char *doc;
    } docs[] = {
        {"Clamp", "Clamps `x` between `a` and `b`, component by component. NaN gives `a`."},
        {"Min", "The smaller of `a` and `b`, component by component. If one is NaN, the other."},
        {"Max", "The larger of `a` and `b`, component by component. If one is NaN, the other."},
        {"Lerp", "Linear interpolation: `a + (b - a) * t`, component by component. Between two colors, channel by channel."},
        {"Unlerp", "The `t` for which Lerp(a, b, t) gives `x`."},
        {"SmoothStep", "Smooth Hermite interpolation between 0 and 1 as `x` goes from `a` to `b`."},
        {"Step", "1 where `x >= edge`, 0 elsewhere."},
        {"Saturate", "Clamps between 0 and 1. NaN gives 0."},
        {"Round", "Rounds to the nearest integer; ties go to even."},
        {"Frac", "The fractional part: `x - Floor(x)`."},
        {"Rsqrt", "1 / Sqrt(x)."},
        {"Radians", "Degrees to radians."},
        {"Degrees", "Radians to degrees."},
        {"Atan2", "The angle of the point (x, y) in radians. Takes (y, x), as in Unity."},
    };
    for (size_t i = 0; i < sizeof docs / sizeof docs[0]; i++) {
        if (strcmp(docs[i].name, name) == 0) return docs[i].doc;
    }
    return "Component by component, on numbers, vectors and colors.";
}

static const char *componentwise_params(const int argc, const char *name)
{
    if (strcmp(name, "Clamp") == 0) return "x, a, b";
    if (strcmp(name, "Lerp") == 0) return "a, b, t";
    if (strcmp(name, "Unlerp") == 0 || strcmp(name, "SmoothStep") == 0) return "a, b, x";
    if (strcmp(name, "Step") == 0) return "edge, x";
    if (strcmp(name, "Atan2") == 0) return "y, x";
    if (strcmp(name, "Pow") == 0) return "x, y";
    return argc == 1 ? "x" : argc == 2 ? "a, b" : "a, b, c";
}

// "Circle(${1:center}, ${2:radius}, ${3:color})" from "center, radius, color":
// the first `count` parameters, the ones every call writes.
static void format_snippet(const char *name, const char *param_names, const int count, sb *out)
{
    sb_printf(out, "%s(", name);
    int index = 1;
    for (const char *p = param_names; p && *p && index <= count;) {
        const char *end = strchr(p, ',');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        sb_printf(out, "%s${%d:", index > 1 ? ", " : "", index);
        sb_putn(out, p, n);
        sb_put(out, "}");
        index++;
        p = end ? end + 2 : NULL;
    }
    sb_put(out, ")");
}

void builtin_list_members(const str owner, void (*visit)(void *user, const builtin_member *m), void *user)
{
    build_signatures();

    if (str_eq_c(owner, "Math")) {
        for (size_t i = 0; i < COMPONENTWISE_COUNT; i++) {
            const char *params = componentwise_params(componentwise[i].argc, componentwise[i].name);
            sb detail = {0};
            sb_printf(&detail, "Math.%s(%s)", componentwise[i].name, params);
            sb snippet = {0};
            format_snippet(componentwise[i].name, params, componentwise[i].argc, &snippet);
            const builtin_member m = {componentwise[i].name, true, detail.data, componentwise_doc(componentwise[i].name),
                                      snippet.data};
            visit(user, &m);
        }
    }

    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner)) continue;
        bool seen = false; // Overloads appear once, under their first signature.
        for (int j = 0; j < i; j++) {
            if (strcmp(signatures[j].owner, s->owner) == 0 && strcmp(signatures[j].name, s->name) == 0) seen = true;
        }
        if (seen) continue;
        sb detail = {0};
        format_signature(s, &detail);
        // Its other versions: how many, after the first one's signature, and each under the first one's doc,
        // with what it says of its own
        sb doc = {0};
        const char *said[MAX_SIGNATURES];
        int said_count = 0;
        int others = 0;
        for (int j = i + 1; j < signature_count; j++) {
            const signature *o = &signatures[j];
            if (strcmp(o->owner, s->owner) != 0 || strcmp(o->name, s->name) != 0) continue;
            if (others++ == 0 && s->doc) {
                sb_put(&doc, s->doc);
                said[said_count++] = s->doc;
            }
            sb_put(&doc, "\n\n```tide\n");
            format_signature(o, &doc);
            sb_put(&doc, "\n```");
            bool repeats = !o->doc;
            for (int k = 0; k < said_count && !repeats; k++) repeats = strcmp(said[k], o->doc) == 0;
            if (repeats) continue;
            sb_printf(&doc, "\n%s", o->doc);
            said[said_count++] = o->doc;
        }
        if (others) sb_printf(&detail, " (+%d version%s)", others, others == 1 ? "" : "s");
        sb snippet = {0};
        if (s->param_names) format_snippet(s->name, s->param_names, s->argc - s->optional, &snippet);
        else sb_printf(&snippet, "%s($1)", s->name);
        if (s->gui & (GUI_CONTAINER | DRAW_BLOCK)) sb_put(&snippet, "\n{\n\t$0\n}");
        const builtin_member m = {s->name, true, detail.data, others ? doc.data : s->doc, snippet.data};
        visit(user, &m);
    }

    for (size_t i = 0; i < MEMBER_COUNT; i++) {
        if (!str_eq_c(owner, members[i].owner)) continue;
        sb detail = {0};
        sb_printf(&detail, "%s.%s: %s", members[i].owner, members[i].member, type_name((type){members[i].kind, NULL}));
        const builtin_member m = {members[i].member, false, detail.data, member_doc(i), NULL};
        visit(user, &m);
    }
}

void builtin_signatures(const str owner, const str name, void (*visit)(void *user, const char *label, const char *doc),
                        void *user)
{
    build_signatures();
    for (size_t i = 0; i < COMPONENTWISE_COUNT && str_eq_c(owner, "Math"); i++) {
        if (!str_eq_c(name, componentwise[i].name)) continue;
        sb label = {0};
        sb_printf(&label, "Math.%s(%s)", componentwise[i].name,
                  componentwise_params(componentwise[i].argc, componentwise[i].name));
        visit(user, label.data, componentwise_doc(componentwise[i].name));
        return;
    }
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner) || !str_eq_c(name, s->name)) continue;
        sb label = {0};
        format_signature(s, &label);
        visit(user, label.data, s->doc);
    }
}

bool builtin_describe(const str owner, const str name, sb *out)
{
    build_signatures();
    bool found = false;

    for (size_t i = 0; i < COMPONENTWISE_COUNT && str_eq_c(owner, "Math"); i++) {
        if (!str_eq_c(name, componentwise[i].name)) continue;
        sb_printf(out, "Math.%s(%s)\n", componentwise[i].name,
                  componentwise_params(componentwise[i].argc, componentwise[i].name));
        sb_printf(out, "\n%s", componentwise_doc(componentwise[i].name));
        return true;
    }

    // Each version's doc once, as versions share them (Draw.Mesh's in 2D and in 3D)
    const char *docs[MAX_SIGNATURES];
    int doc_count = 0;
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        if (!str_eq_c(owner, s->owner) || !str_eq_c(name, s->name)) continue;
        format_signature(s, out);
        sb_put(out, "\n");
        bool seen = !s->doc;
        for (int j = 0; j < doc_count && !seen; j++) seen = docs[j] == s->doc;
        if (!seen) docs[doc_count++] = s->doc;
        found = true;
    }
    if (found) {
        for (int j = 0; j < doc_count; j++) sb_printf(out, "\n%s\n", docs[j]);
        return true;
    }

    for (size_t i = 0; i < MEMBER_COUNT; i++) {
        if (str_eq_c(owner, members[i].owner) && str_eq_c(name, members[i].member)) {
            sb_printf(out, "%s.%s: %s", members[i].owner, members[i].member, type_name((type){members[i].kind, NULL}));
            if (member_doc(i)) sb_printf(out, "\n\n%s", member_doc(i));
            return true;
        }
    }
    return false;
}

void builtin_each_signature(void (*visit)(void *user, const builtin_signature_info *s), void *user)
{
    build_signatures();
    for (int i = 0; i < signature_count; i++) {
        const signature *s = &signatures[i];
        builtin_signature_info info = {0};
        info.owner = s->owner;
        info.name = s->name;
        info.result = signature_type_name(s->result);
        info.argc = s->argc;
        for (int k = 0; k < s->argc; k++) info.params[k] = signature_type_name(s->params[k]);
        info.param_names = s->param_names;
        info.doc = s->doc;
        info.c_name = s->c_name;
        info.mut = s->mut;
        info.out = s->out;
        info.optional = s->optional;
        info.defaults = s->defaults;
        info.block = (s->gui & (GUI_CONTAINER | DRAW_BLOCK)) != 0;
        visit(user, &info);
    }
}

void builtin_each_componentwise(void (*visit)(void *user, const char *name, int argc, bool ints, const char *param_names,
                                              const char *doc),
                                void *user)
{
    for (size_t i = 0; i < COMPONENTWISE_COUNT; i++) {
        const char *name = componentwise[i].name;
        visit(user, name, componentwise[i].argc, componentwise[i].ints, componentwise_params(componentwise[i].argc, name),
              componentwise_doc(name));
    }
}

void builtin_each_member(void (*visit)(void *user, const char *owner, const char *name, const char *type, const char *doc),
                         void *user)
{
    for (size_t i = 0; i < MEMBER_COUNT; i++) {
        visit(user, members[i].owner, members[i].member, type_name((type){members[i].kind, NULL}), member_doc(i));
    }
}

// ---------------------------------------------------------------------------
// Settings

static const setting settings[] = {
    {"startScene", TY_VOID, "Main", "The prefab or scene the program starts in. Name its declaration, such as Levels.Start; --scene overrides it."},
    {"maxRewind", TY_FLOAT, "0", "Maximum historical physics query age in seconds. Zero disables collider history. "
     "Input viewTime is engine-stamped and server-validated; games still validate firing and aim."},
    {"title", TY_STRING, "the game's name",
     "The window's title. Without it, it's the game's name: its folder's under tide, its target's under CMake. "
     "`--title` and CMake's `TITLE` take precedence."},
    {"tickRate", TY_INT, "60",
     "How many times a second the match ticks, from 1 to 1000: `Time.dt` is 1 / tickRate, and code reads the rate "
     "as `Time.tickRate`. The machine that runs "
     "the match decides, and every player ticks at its rate. A new rate takes effect when a match starts."},
    {"maxPlayers", TY_INT, "16",
     "How many players a match takes, from 1 to 65536. The world keeps an input for each, and every player's "
     "input goes to every other each tick, so a match's traffic grows with the square of its players. Builds "
     "with different maxPlayers can't play together."},
    {"appId", TY_STRING, "dev.tide.<the game's name>",
     "The app's ID on phones, like `com.studio.game`: what Android and iOS, and their app stores, know it by, the "
     "same for every version. Parts of letters and digits, each starting with a letter, between dots. Without it, "
     "builds are `dev.tide.<the game's name>`, which is fine for testing; `tide build --android --release` needs one."},
    {"version", TY_STRING, "1.0",
     "The version people see, like `1.2.0`: one to three numbers between dots, which Android and iOS both take. "
     "Each build's version code, which app stores order updates by, goes up by itself."},
    {"hostMigration", TY_BOOL, "false",
     "When the machine running a room's match leaves or stops answering, another player's machine takes the match "
     "over from the last tick it verified, and the others join it again as the same players. Private scenes the new "
     "host wasn't in are lost, so a game with host migration keeps no secrets. `Session.End()` ends a match instead."},
    {"prediction", TY_ENUM, "Prediction.Rollback",
     "How clients keep up with the match. `Prediction.Rollback`: a client runs ahead of the server with no input "
     "delay, guessing other players' inputs, and runs ticks again when a guess was wrong; when that costs more than a "
     "frame's budget, it delays its input a tick at a time until it fits. `Prediction.Delay`: clients never predict: "
     "inputs are delayed so every player's reach the server before its tick, and ticks run once, as the server "
     "confirms them, at the cost of input delay."},
    {"predictionRange", TY_FLOAT, "none",
     "With `Prediction.Rollback`: how far from this player's own entities a client predicts, in world units. "
     "Entities farther than that aren't run in its predicted ticks: they stay as the server last confirmed them, "
     "and what's near meets them there as they are. They tick once each, as the server confirms them, as with "
     "`Prediction.Delay`. Where an entity is comes from its `[Position]` fields, or its `Transform`; one with "
     "neither is always predicted. Without it, a client predicts everything."},
    {"stats", TY_BOOL, "false",
     "Shows the stats in the window's bottom right corner: one line, the frame rate, and the ping in a match another "
     "machine runs. A click or a tap on it, or F8, opens it to the rest: what a frame's work takes, the bandwidth, "
     "the tick, the entity count, the threads, the memory, what draws and in how many draw calls, and the systems "
     "that took longest in the last tick. Nothing is measured for them until then. It's part of the build, so what "
     "`tide build` makes shows them too: take it out before players get the game, unless the frame rate is theirs "
     "to see. `tide run --stats` shows them open."},
    {"shards", TY_BOOL, "false",
     "Splits the match's world across servers by where things are, for worlds bigger than one server holds: each "
     "region a shard of its own, with entities moving between them as they move. Game code doesn't change; code that "
     "changes something across a border waits until its shard owns it. Needs `reach`. Where an entity is comes "
     "from its `[Position]` fields, or its `Transform`."},
    {"reach", TY_FLOAT, "none",
     "With `shards`: how far anything in the game looks or acts, in world units: sight, an attack's range, a query "
     "for what's nearby. Code near a border sees that far across it, and no region is narrower than twice it."},
    {"debugViews", TY_BOOL, "false",
     "The engine's debug views are on in the game: F7 shows the profiler, which says where a frame's time goes (the "
     "match's ticks, each view, drawing) and a tick's (each system, then its changes and events). Nothing is measured "
     "until it's shown. Starting the game with `--debug-views` turns them on too, whatever this says."},
    {"ticksAlongsideViews", TY_BOOL, "false",
     "On the machine that runs the match, a tick runs on the job threads while the frame draws, so a frame with a "
     "tick takes the longer of the two rather than both. For that, views show the match as of the frame before: "
     "what's drawn is one frame older, and input is felt that much later, though it reaches the match as soon. "
     "A game's C that both the match's code and its views call is then called from two threads at once. Nothing "
     "changes on a machine that joined a match another runs. `--ticks-alongside` turns it on too, whatever this says."},
};

#define SETTING_COUNT (sizeof settings / sizeof settings[0])

const setting *setting_named(const str name)
{
    for (size_t i = 0; i < SETTING_COUNT; i++) {
        if (str_eq_c(name, settings[i].name)) return &settings[i];
    }
    return NULL;
}

const setting *settings_list(int *count)
{
    *count = (int)SETTING_COUNT;
    return settings;
}

static const char web_prelude_text[] =
    "// What Web.Request(url) gives: a request to send, built up a call at a time.\n"
    "// Each call gives the request with that one thing changed, so they chain:\n"
    "// 'await Web.Request(url).SetMethod(\"POST\").SetBody(bytes).Send()'.\n"
    "struct WebRequest\n"
    "{\n"
    "    string url;\n"
    "    string method = \"GET\";\n"
    "    string headers; // A line each: \"Name: value\"\n"
    "    List<byte> body;\n"
    "    float timeout;  // Seconds its answer may take; 0 or less is no limit\n"
    "\n"
    "    // The request with this method, like \"POST\" or \"DELETE\".\n"
    "    WebRequest SetMethod(string value)\n"
    "    {\n"
    "        return WebRequest { url = url, method = value, headers = headers, body = body, timeout = timeout };\n"
    "    }\n"
    "\n"
    "    // The request with this header too, like SetHeader(\"Content-Type\", \"text/plain\").\n"
    "    WebRequest SetHeader(string name, string value)\n"
    "    {\n"
    "        var line = $\"{name.Replace(\"\\n\", \" \")}: {value.Replace(\"\\n\", \" \")}\\n\";\n"
    "        return WebRequest { url = url, method = method, headers = $\"{headers}{line}\", body = body, timeout = timeout };\n"
    "    }\n"
    "\n"
    "    // The request with these bytes as its body.\n"
    "    WebRequest SetBody(List<byte> bytes)\n"
    "    {\n"
    "        return WebRequest { url = url, method = method, headers = headers, body = bytes, timeout = timeout };\n"
    "    }\n"
    "\n"
    "    // The request with a time limit: Send fails with IOError.TimedOut when its\n"
    "    // whole answer hasn't come in this many seconds. 0 or less is no limit.\n"
    "    WebRequest SetTimeout(float seconds)\n"
    "    {\n"
    "        return WebRequest { url = url, method = method, headers = headers, body = body, timeout = seconds };\n"
    "    }\n"
    "}\n"
    "\n"
    "// What a request's Send gives: the answer's status, like 200 or 404, and its body.\n"
    "struct WebResponse\n"
    "{\n"
    "    int status;\n"
    "    List<byte> body;\n"
    "}\n"
    "\n"
    "WebRequest " WEB_REQUEST_MAKER "(string url)\n"
    "{\n"
    "    return WebRequest { url = url };\n"
    "}\n";

const char *web_prelude(size_t *len)
{
    *len = sizeof web_prelude_text - 1;
    return web_prelude_text;
}

// Fills' own Tide code: Draw.Rect and Draw.Shape with a function that colors them
// (DRAW_FILL_RECT, DRAW_FILL_SHAPE), and the Gradient functions that make one: a
// line each, as one string literal would be longer than C promises to hold.
static const char *const draw_prelude_lines[] = {
    "// Fills: Draw.Rect and Draw.Shape with a function that colors them, run on",
    "// the GPU for each pixel, and Gradient's functions, which are such functions.",
    "// Every fill of a game is one shader: a fill's function is part of its",
    "// instance, so fills drawn one after another are drawn together.",
    "",
    "// One filled shape, as its vert and frag read it.",
    "struct TideFillItem",
    "{",
    "    float2 center;",
    "    float2 size;",
    "    float2 turn;      // Its rotation's cos and sin",
    "    float4 radii;     // Its corners': top left, top right, bottom right, bottom left",
    "    float outline;    // An outline this wide inside its edge...",
    "    Color outlineColor;",
    "    float soft;       // How far its edge fades: outwards, or inwards under 0",
    "    float ellipse;    // 1 for the ellipse that fits its size",
    "    float3 screen;    // The window's size in pixels, and how many of the display's each is",
    "    Func<float2, Color> fill;",
    "    Func<float2, float2, Color> sized; // ...or one that takes the shape's size too, where `bySize` is 1",
    "    float bySize;",
    "}",
    "",
    "// A quad's corner, from -1 to 1, to around the shape and as far as its edge",
    "// fades, in the shape's own frame. Its uv is where it is in that frame, and its",
    "// color says how big one of the display's pixels is there and which way is up.",
    "vert TideFillPlace(mut Vertex vertex, TideFillItem shape)",
    "{",
    "    float2 corner = vertex.position;",
    "    float2 across = shape.turn;",
    "    float2 down = float2(-shape.turn.y, shape.turn.x);",
    "    // Where the transform and the camera put its middle, and a step along each of its axes and up the world",
    "    vertex.position = shape.center;",
    "    float4 middle = this.clip;",
    "    vertex.position = shape.center + across;",
    "    float4 right = this.clip;",
    "    vertex.position = shape.center + down;",
    "    float4 below = this.clip;",
    "    vertex.position = shape.center + float2(0, 1);",
    "    float4 up = this.clip;",
    "    float2 at = middle.xy / middle.w;",
    "    float2 pixels = shape.screen.xy * 0.5 * shape.screen.z; // The display's pixels across half the clip space",
    "    float alongX = Math.Length((right.xy / right.w - at) * pixels);",
    "    float alongY = Math.Length((below.xy / below.w - at) * pixels);",
    "    // One pixel, in the shape's units: one unit where the screen's size isn't known, and never more than the",
    "    // shape is across, so a transform that flattens it can't make its quad huge",
    "    mut float pixel = shape.screen.x > 0 && shape.screen.y > 0 ? 1 / Math.Max(Math.Min(alongX, alongY), 0.000001) : 1;",
    "    pixel = Math.Min(pixel, Math.Max(Math.Max(shape.size.x, shape.size.y), 1));",
    "    float2 local = corner * (shape.size * 0.5 + float2(Math.Max(shape.soft, 0) + 2 * pixel));",
    "    vertex.position = shape.center + across * local.x + down * local.y;",
    "    vertex.uv = local;",
    "    // In the GUI's pixels y goes down the screen; in a world, up it, and its top is then where y is greatest",
    "    vertex.color = Color(pixel, up.y / up.w > at.y ? 1 : 0, 0, 1);",
    "}",
    "",
    "// A color with its alpha worked into it, which blends without darkening",
    "// toward clear. An alpha out of 0 to 1, like Color.none's, is the nearest in it.",
    "float4 TidePremultiplied(Color c)",
    "{",
    "    float a = Math.Saturate(c.a);",
    "    return float4(c.r * a, c.g * a, c.b * a, a);",
    "}",
    "",
    "// A color with its alpha worked into it as it was, times `cover`.",
    "Color TideStraight(float4 p, float cover)",
    "{",
    "    mut Color color = Color(0, 0, 0, 0);",
    "    if (p.w > 0) color = Color(p.x / p.w, p.y / p.w, p.z / p.w, p.w * cover);",
    "    return color;",
    "}",
    "",
    "// How far `p` is outside the shape's edge, under 0 inside it.",
    "float TideFillDistance(float2 p, float2 extent, float4 radii, float ellipse)",
    "{",
    "    // One return at its end, as ANGLE's D3D11 warns of a value an early one might leave unset",
    "    mut float d = 0;",
    "    if (ellipse > 0.5)",
    "    {",
    "        float2 e = Math.Max(extent, float2(0.000001));",
    "        float k = Math.Length(p / e);",
    "        float slope = Math.Length(p / (e * e));",
    "        d = slope > 0 ? (k - 1) * k / slope : -Math.Min(e.x, e.y);",
    "    }",
    "    else",
    "    {",
    "        float r = p.y < 0 ? (p.x < 0 ? radii.x : radii.y) : (p.x < 0 ? radii.w : radii.z);",
    "        float2 q = Math.Abs(p) - extent + float2(r);",
    "        d = Math.Length(Math.Max(q, float2(0))) + Math.Min(Math.Max(q.x, q.y), 0) - r;",
    "    }",
    "    return d;",
    "}",
    "",
    "frag TideFillPaint(Vertex vertex, out Color color, TideFillItem shape)",
    "{",
    "    float pixel = vertex.color.r;",
    "    mut float2 p = vertex.uv;",
    "    if (vertex.color.g > 0.5) p.y = -p.y; // Its top is up the screen",
    "    float d = TideFillDistance(p, shape.size * 0.5, shape.radii, shape.ellipse) / pixel; // In the display's pixels",
    "    mut float cover = Math.Saturate(0.5 - d);",
    "    float soft = shape.soft / pixel;",
    "    if (soft > 0)",
    "    {",
    "        float glow = Math.Saturate(1 - (d + 0.5) / (soft + 1));",
    "        cover = glow * glow;",
    "    }",
    "    else if (soft < 0)",
    "    {",
    "        float glow = Math.Saturate(1 + (d - 0.5) / (1 - soft));",
    "        cover = cover * glow * glow;",
    "    }",
    "    float2 uv = Math.Saturate(p / Math.Max(shape.size, float2(0.000001)) + float2(0.5));",
    "    mut Color fill = Color(0, 0, 0, 0);",
    "    if (shape.bySize > 0.5) fill = shape.sized(uv, shape.size);",
    "    else fill = shape.fill(uv);",
    "    mut float4 paint = TidePremultiplied(fill);",
    "    if (shape.outline > 0)",
    "        paint = Math.Lerp(TidePremultiplied(shape.outlineColor), paint, Math.Saturate(0.5 - (d + shape.outline / pixel)));",
    "    color = TideStraight(paint, cover);",
    "}",
    "",
    "void TideFillDraw(TideFillItem item)",
    "{",
    "    if (!(item.size.x > 0) || !(item.size.y > 0)) return;",
    "    List<Vertex> quad = [Vertex { position = float2(-1, -1) }, Vertex { position = float2(1, -1) },",
    "                         Vertex { position = float2(1, 1) }, Vertex { position = float2(-1, 1) }];",
    "    List<int> corners = [0, 1, 2, 0, 2, 3];",
    "    List<TideFillItem> items = [item];",
    "    Draw.Instanced(quad, corners, items, TideFillPlace, TideFillPaint);",
    "}",
    "",
    "float3 TideFillScreen()",
    "{",
    "    return float3(Screen.width, Screen.height, (Screen.scale.x + Screen.scale.y) * 0.5);",
    "}",
    "",
    "// Each no more than half the smaller side, and none under 0.",
    "float4 TideFillRadii(float2 size, float4 radii)",
    "{",
    "    float most = Math.Min(size.x, size.y) * 0.5;",
    "    return Math.Clamp(radii, float4(0), float4(most));",
    "}",
    "",
    "TideFillItem TideFillRectItem(Rect rect, float4 radii)",
    "{",
    "    float2 size = float2(rect.width, rect.height);",
    "    return TideFillItem { center = float2(rect.x, rect.y) + size * 0.5, size = size, turn = float2(1, 0),",
    "                          radii = TideFillRadii(size, radii), screen = TideFillScreen() };",
    "}",
    "",
    "TideFillItem TideFillShapeItem(Shape shape)",
    "{",
    "    float most = Math.Min(shape.size.x, shape.size.y) * 0.5;",
    "    return TideFillItem { center = shape.center, size = shape.size,",
    "                          turn = float2(Math.Cos(shape.rotation), Math.Sin(shape.rotation)),",
    "                          radii = TideFillRadii(shape.size, float4(shape.radius)),",
    "                          outline = Math.Clamp(shape.outline, 0, most), outlineColor = shape.outlineColor,",
    "                          soft = shape.soft, ellipse = shape.ellipse ? 1 : 0, screen = TideFillScreen() };",
    "}",
    "",
    "void TideFillRect(Rect rect, float radius, Func<float2, Color> fill)",
    "{",
    "    TideFillRect(rect, float4(radius), fill);",
    "}",
    "",
    "void TideFillRect(Rect rect, float4 radii, Func<float2, Color> fill)",
    "{",
    "    mut var item = TideFillRectItem(rect, radii);",
    "    item.fill = fill;",
    "    TideFillDraw(item);",
    "}",
    "",
    "void TideFillShape(Shape shape, Func<float2, Color> fill)",
    "{",
    "    mut var item = TideFillShapeItem(shape);",
    "    item.fill = fill;",
    "    TideFillDraw(item);",
    "}",
    "",
    "// The same with a fill that takes the shape's size too, in the units it's drawn in",
    "void TideFillRectSized(Rect rect, float radius, Func<float2, float2, Color> fill)",
    "{",
    "    TideFillRectSized(rect, float4(radius), fill);",
    "}",
    "",
    "void TideFillRectSized(Rect rect, float4 radii, Func<float2, float2, Color> fill)",
    "{",
    "    mut var item = TideFillRectItem(rect, radii);",
    "    item.sized = fill;",
    "    item.bySize = 1;",
    "    TideFillDraw(item);",
    "}",
    "",
    "void TideFillShapeSized(Shape shape, Func<float2, float2, Color> fill)",
    "{",
    "    mut var item = TideFillShapeItem(shape);",
    "    item.sized = fill;",
    "    item.bySize = 1;",
    "    TideFillDraw(item);",
    "}",
    "",
    "// The same into a render target, whose size its pixels go by",
    "void TideFillDraw(RenderTarget target, TideFillItem item)",
    "{",
    "    if (!(item.size.x > 0) || !(item.size.y > 0)) return;",
    "    List<Vertex> quad = [Vertex { position = float2(-1, -1) }, Vertex { position = float2(1, -1) },",
    "                         Vertex { position = float2(1, 1) }, Vertex { position = float2(-1, 1) }];",
    "    List<int> corners = [0, 1, 2, 0, 2, 3];",
    "    List<TideFillItem> items = [item];",
    "    target.Instanced(quad, corners, items, TideFillPlace, TideFillPaint);",
    "}",
    "",
    "float3 TideFillScreen(RenderTarget target)",
    "{",
    "    return float3(target.size.x, target.size.y, (Screen.scale.x + Screen.scale.y) * 0.5);",
    "}",
    "",
    "void TideFillRect(RenderTarget target, Rect rect, float radius, Func<float2, Color> fill)",
    "{",
    "    TideFillRect(target, rect, float4(radius), fill);",
    "}",
    "",
    "void TideFillRect(RenderTarget target, Rect rect, float4 radii, Func<float2, Color> fill)",
    "{",
    "    mut var item = TideFillRectItem(rect, radii);",
    "    item.screen = TideFillScreen(target);",
    "    item.fill = fill;",
    "    TideFillDraw(target, item);",
    "}",
    "",
    "void TideFillShape(RenderTarget target, Shape shape, Func<float2, Color> fill)",
    "{",
    "    mut var item = TideFillShapeItem(shape);",
    "    item.screen = TideFillScreen(target);",
    "    item.fill = fill;",
    "    TideFillDraw(target, item);",
    "}",
    "",
    "void TideFillRectSized(RenderTarget target, Rect rect, float radius, Func<float2, float2, Color> fill)",
    "{",
    "    TideFillRectSized(target, rect, float4(radius), fill);",
    "}",
    "",
    "void TideFillRectSized(RenderTarget target, Rect rect, float4 radii, Func<float2, float2, Color> fill)",
    "{",
    "    mut var item = TideFillRectItem(rect, radii);",
    "    item.screen = TideFillScreen(target);",
    "    item.sized = fill;",
    "    item.bySize = 1;",
    "    TideFillDraw(target, item);",
    "}",
    "",
    "void TideFillShapeSized(RenderTarget target, Shape shape, Func<float2, float2, Color> fill)",
    "{",
    "    mut var item = TideFillShapeItem(shape);",
    "    item.screen = TideFillScreen(target);",
    "    item.sized = fill;",
    "    item.bySize = 1;",
    "    TideFillDraw(target, item);",
    "}",
    "",
    "// Between `count` colors spread evenly from 0 to 1, at `t`: blended with",
    "// their alpha in them, so a gradient to clear fades without darkening.",
    "Color TideGradientAt(float t, int count, Color a, Color b, Color c, Color d)",
    "{",
    "    float along = Math.Saturate(t) * (count - 1);",
    "    int i = Math.Min(int(along), count - 2);",
    "    float f = along - i;",
    "    // Each set before it's chosen between, as ANGLE's D3D11 warns of a color picked by nested ?:",
    "    mut Color from = a;",
    "    mut Color to = b;",
    "    if (i == 1)",
    "    {",
    "        from = b;",
    "        to = c;",
    "    }",
    "    else if (i >= 2)",
    "    {",
    "        from = c;",
    "        to = d;",
    "    }",
    "    return TideStraight(Math.Lerp(TidePremultiplied(from), TidePremultiplied(to), f), 1);",
    "}",
    "",
    "// Where a pixel is along a gradient, 0 to 1: across the shape at `angle`",
    "// (setup.y; setup.x 0), so its corners are at the ends, or out from its middle",
    "// (setup.x 1), 1 at the middle of its sides. setup.z is how many colors.",
    "float TideGradientAlong(float2 uv, float3 setup)",
    "{",
    "    float2 from = uv - float2(0.5);",
    "    float2 way = float2(Math.Cos(setup.y), Math.Sin(setup.y));",
    "    float reach = (Math.Abs(way.x) + Math.Abs(way.y)) * 0.5;",
    "    return setup.x > 0.5 ? Math.Length(from) * 2 : Math.Dot(from, way) / Math.Max(reach, 0.000001) * 0.5 + 0.5;",
    "}",
    "",
    "Func<float2, Color> TideGradient(float3 setup, Color a, Color b, Color c, Color d)",
    "{",
    "    return (float2 uv) => TideGradientAt(TideGradientAlong(uv, setup), int(setup.z), a, b, c, d);",
    "}",
    "",
    "namespace Gradient",
    "{",
    "    // From `top` at the shape's top to `bottom` at its bottom.",
    "    Func<float2, Color> Vertical(Color top, Color bottom) { return TideGradient(float3(0, 1.5707964, 2), top, bottom, bottom, bottom); }",
    "    Func<float2, Color> Vertical(Color top, Color middle, Color bottom) { return TideGradient(float3(0, 1.5707964, 3), top, middle, bottom, bottom); }",
    "    Func<float2, Color> Vertical(Color a, Color b, Color c, Color d) { return TideGradient(float3(0, 1.5707964, 4), a, b, c, d); }",
    "    // From `left` at the shape's left to `right` at its right.",
    "    Func<float2, Color> Horizontal(Color left, Color right) { return TideGradient(float3(0, 0, 2), left, right, right, right); }",
    "    Func<float2, Color> Horizontal(Color left, Color middle, Color right) { return TideGradient(float3(0, 0, 3), left, middle, right, right); }",
    "    Func<float2, Color> Horizontal(Color a, Color b, Color c, Color d) { return TideGradient(float3(0, 0, 4), a, b, c, d); }",
    "    // Across the shape at `angle`, in radians from +x towards +y, from `from` at one corner to `to` at the other.",
    "    Func<float2, Color> Linear(float angle, Color from, Color to) { return TideGradient(float3(0, angle, 2), from, to, to, to); }",
    "    Func<float2, Color> Linear(float angle, Color from, Color middle, Color to) { return TideGradient(float3(0, angle, 3), from, middle, to, to); }",
    "    Func<float2, Color> Linear(float angle, Color a, Color b, Color c, Color d) { return TideGradient(float3(0, angle, 4), a, b, c, d); }",
    "    // From `inner` at the shape's middle out to `outer` at the middle of its sides, and past them to its corners.",
    "    Func<float2, Color> Radial(Color inner, Color outer) { return TideGradient(float3(1, 0, 2), inner, outer, outer, outer); }",
    "    Func<float2, Color> Radial(Color inner, Color middle, Color outer) { return TideGradient(float3(1, 0, 3), inner, middle, outer, outer); }",
    "    Func<float2, Color> Radial(Color a, Color b, Color c, Color d) { return TideGradient(float3(1, 0, 4), a, b, c, d); }",
    "}",
};

// A prelude's lines as one text, each ended by a newline: made once.
static const char *joined(const char *const *lines, const size_t count, char **text, size_t *length)
{
    if (!*text) {
        size_t n = 0;
        for (size_t i = 0; i < count; i++) n += strlen(lines[i]) + 1;
        *text = malloc(n + 1);
        if (!*text) {
            fprintf(stderr, "tidec: out of memory\n");
            exit(1);
        }
        size_t at = 0;
        for (size_t i = 0; i < count; i++) {
            const size_t k = strlen(lines[i]);
            memcpy(*text + at, lines[i], k);
            (*text)[at + k] = '\n';
            at += k + 1;
        }
        (*text)[at] = '\0';
        *length = n;
    }
    return *text;
}

const char *draw_prelude(size_t *len)
{
    static char *text;
    static size_t length;
    joined(draw_prelude_lines, sizeof draw_prelude_lines / sizeof draw_prelude_lines[0], &text, &length);
    *len = length;
    return text;
}

static bool has_text(const char *text, const size_t len, const char *word)
{
    const size_t n = strlen(word);
    for (size_t i = 0; i + n <= len; i++) {
        if (text[i] == word[0] && memcmp(text + i, word, n) == 0) return true;
    }
    return false;
}

bool web_prelude_wanted(const char *text, const size_t len)
{
    // IOError.TimedOut is a request's own error, which only a program with this code has (add_builtins in check.c)
    return has_text(text, len, "Web.Request") || has_text(text, len, "WebRequest") || has_text(text, len, "WebResponse")
        || has_text(text, len, "IOError.TimedOut");
}

// What a load of the server's store comes back as, and a listing of its keys, as an event and as what an awaited
// listing gives (STORAGE_PRELUDE_PATH)
#define STORAGE_LOADED_TEXT                                                                                            \
    "// What Storage.Load asked the server's store for, as it comes back in a later\n"                                \
    "// tick: sent to the entity the load named, or to the world. `found` is false,\n"                                \
    "// and `bytes` empty, where the store has nothing under the key. `failed` is\n"                                  \
    "// true where what's under it couldn't be read: not the same as nothing there,\n"                                \
    "// so a game doesn't make it afresh and save over it.\n"                                                         \
    "event Loaded\n"                                                                                                  \
    "{\n"                                                                                                             \
    "    string key;\n"                                                                                               \
    "    List<byte> bytes;\n"                                                                                         \
    "    bool found;\n"                                                                                               \
    "    bool failed;\n"                                                                                              \
    "}\n"
#define STORAGE_LISTED_TEXT                                                                                            \
    "// What Storage.List found in the server's store, as it comes back in a later\n"                                 \
    "// tick: sent to the entity the listing named, or to the world. `keys` are the\n"                                \
    "// keys that start with `prefix`, past `after` where the listing went on after\n"                                \
    "// one, sorted by their bytes: 1,024 at the most, and `more` is true where there\n"                              \
    "// are keys past the last, which a listing after it has. `failed` is true where\n"                               \
    "// the store couldn't be listed, and `keys` is then empty.\n"                                                    \
    "event Listed\n"                                                                                                  \
    "{\n"                                                                                                             \
    "    string prefix;\n"                                                                                            \
    "    string after;\n"                                                                                             \
    "    List<string> keys;\n"                                                                                        \
    "    bool more;\n"                                                                                                \
    "    bool failed;\n"                                                                                              \
    "}\n"                                                                                                             \
    "\n"                                                                                                              \
    "// What `await Storage.List(prefix)` gives a match task: the keys, as a Listed\n"                                \
    "// event has them, and whether there are `more` past the last, which\n"                                          \
    "// `await Storage.List(prefix, keys[keys.count - 1])` goes on with.\n"                                           \
    "struct StorageKeys\n"                                                                                            \
    "{\n"                                                                                                             \
    "    List<string> keys;\n"                                                                                        \
    "    bool more;\n"                                                                                                \
    "}\n"

static const char storage_loaded_text[] = STORAGE_LOADED_TEXT;
static const char storage_listed_text[] = STORAGE_LISTED_TEXT;
static const char storage_both_text[] = STORAGE_LOADED_TEXT "\n" STORAGE_LISTED_TEXT;

const char *storage_prelude(const unsigned wanted, size_t *len)
{
    if ((wanted & STORAGE_PRELUDE_LOADED) && (wanted & STORAGE_PRELUDE_LISTED)) {
        *len = sizeof storage_both_text - 1;
        return storage_both_text;
    }
    if (wanted & STORAGE_PRELUDE_LISTED) {
        *len = sizeof storage_listed_text - 1;
        return storage_listed_text;
    }
    *len = sizeof storage_loaded_text - 1;
    return storage_loaded_text;
}

static bool word_char(const char ch)
{
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

// Which of the words `Load` and `List` follow `Storage` and `.` in code, with
// spaces or line breaks between them if any, and not in a comment
unsigned storage_prelude_wanted(const char *text, const size_t len)
{
    unsigned wanted = 0;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '/' && i + 1 < len && text[i + 1] == '/') {
            while (i < len && text[i] != '\n') i++;
            continue;
        }
        if (text[i] == '/' && i + 1 < len && text[i + 1] == '*') {
            for (i += 2; i + 1 < len && !(text[i] == '*' && text[i + 1] == '/'); i++) {}
            i++;
            continue;
        }
        if (text[i] != 'S' || (i > 0 && word_char(text[i - 1])) || len - i < 7 || memcmp(text + i, "Storage", 7) != 0) continue;
        size_t at = i + 7;
        while (at < len && (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\n')) at++;
        if (at >= len || text[at] != '.') continue;
        at++;
        while (at < len && (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\n')) at++;
        if (len - at < 4 || (len - at > 4 && word_char(text[at + 4]))) continue;
        if (memcmp(text + at, "Load", 4) == 0) wanted |= STORAGE_PRELUDE_LOADED;
        if (memcmp(text + at, "List", 4) == 0) wanted |= STORAGE_PRELUDE_LISTED;
    }
    return wanted;
}

// Whether `name` (`n` bytes) is declared somewhere in the texts as a fill
// function: "Color Name(float2 ...".
static bool declares_fill(const char *const *texts, const size_t *lens, const int count, const char *name, const size_t n)
{
    for (int f = 0; f < count; f++) {
        const char *text = texts[f];
        const size_t len = lens[f];
        for (size_t i = 0; i + 6 + n + 8 <= len; i++) {
            if (memcmp(text + i, "Color ", 6) != 0 || (i > 0 && (isalnum((unsigned char)text[i - 1]) || text[i - 1] == '_')))
                continue;
            size_t at = i + 6;
            while (at < len && text[at] == ' ') at++;
            if (at + n + 8 > len || memcmp(text + at, name, n) != 0) continue;
            at += n;
            while (at < len && text[at] == ' ') at++;
            if (at + 8 <= len && memcmp(text + at, "(float2 ", 8) == 0) return true;
        }
    }
    return false;
}

// The last argument of the call whose '(' is at `open`: where it starts and
// how long it is, spaces trimmed, or false where the call doesn't close.
static bool last_argument(const char *text, const size_t len, const size_t open, size_t *start, size_t *n)
{
    int depth = 0;
    size_t from = open + 1;
    for (size_t i = open; i < len; i++) {
        const char ch = text[i];
        if (ch == '"') { // Past a string, whose commas and brackets are its own
            for (i++; i < len && text[i] != '"'; i++) {
                if (text[i] == 92) i++; // A backslash escapes what follows it
            }
            continue;
        }
        if (ch == '(' || ch == '[' || ch == '{') depth++;
        else if (ch == ')' || ch == ']' || ch == '}') {
            if (--depth == 0) {
                size_t a = from, b = i;
                while (a < b && isspace((unsigned char)text[a])) a++;
                while (b > a && isspace((unsigned char)text[b - 1])) b--;
                *start = a;
                *n = b - a;
                return true;
            }
        } else if (ch == ',' && depth == 1) from = i + 1;
    }
    return false;
}

bool draw_prelude_wanted(const char *const *texts, const size_t *lens, const int count)
{
    // A fill is a Func<float2, Color> that colors a shape: a Gradient's, or one of the game's kept as that type,
    // written as a lambda where a Draw.Rect or a Draw.Shape takes it, or a function's name there
    for (int f = 0; f < count; f++) {
        if (has_text(texts[f], lens[f], "Gradient.") || has_text(texts[f], lens[f], "Func<float2, Color>")
            || has_text(texts[f], lens[f], "Func<float2,Color>") || has_text(texts[f], lens[f], "Func<float2, float2, Color>")
            || has_text(texts[f], lens[f], "Func<float2,float2,Color>")) return true;
    }
    static const char *const calls[] = {".Rect(", ".Shape("}; // Draw's, and a render target's
    for (int f = 0; f < count; f++) {
        const char *text = texts[f];
        const size_t len = lens[f];
        for (int k = 0; k < 2; k++) {
            const size_t m = strlen(calls[k]);
            for (size_t i = 0; i + m <= len; i++) {
                if (memcmp(text + i, calls[k], m) != 0) continue;
                size_t start, n;
                if (!last_argument(text, len, i + m - 1, &start, &n) || n == 0) continue;
                const char *arg = text + start;
                bool name = true;
                for (size_t j = 0; j < n; j++) {
                    if (j + 1 < n && arg[j] == '=' && arg[j + 1] == '>') return true; // A lambda
                    name &= isalnum((unsigned char)arg[j]) || arg[j] == '_' || arg[j] == '.';
                }
                if (!name) continue;
                size_t last = n; // A qualified name's own
                while (last > 0 && arg[last - 1] != '.') last--;
                if (n > last && declares_fill(texts, lens, count, arg + last, n - last)) return true;
            }
        }
    }
    return false;
}

// Baked poses' own Tide code: a crowd's animation, posed once on the CPU and
// kept on the GPU, each instance skinned there from the rows it shows
// (BAKED_PRELUDE_PATH). A line each, as the fills' are.
static const char *const baked_prelude_lines[] = {
    "// Baked poses: a crowd's animation, posed once on the CPU and kept on the",
    "// GPU, where each instance is skinned from the rows it shows. A row is one",
    "// pose's skinning: for each bone, its model matrix times the inverse of its",
    "// rest one, as three float4s (the matrix's top three rows). A mesh with bones",
    "// (`Mesh<V>` with `joints` and `weights`) is the model at rest, so a corner",
    "// goes where its bones' rows take it.",
    "",
    "// Where one instance is in a BakedPoses: the row it shows, going on to",
    "// another, and the rows it fades from after a jump between clips.",
    "struct BakedFrame",
    "{",
    "    int4 rows;      // x: the row shown, y: the row it goes on to; z and w: the same of the rows it fades from",
    "    float4 blend;   // x: how far x is on to y; y: how far z is on to w; z: how much x and y show over z and w (1: all); w: 1 where each corner follows its heaviest bone alone",
    "",
    "    // This frame shown `shown` of the way (0 to 1) over `from`, which it fades from.",
    "    BakedFrame FadedFrom(BakedFrame from, float shown)",
    "    {",
    "        return BakedFrame { rows = int4(rows.x, rows.y, from.rows.x, from.rows.y),",
    "                            blend = float4(blend.x, from.blend.x, Math.Saturate(shown), blend.w) };",
    "    }",
    "",
    "    // ...each corner following its heaviest bone alone (or not): a far",
    "    // instance's, cheaper, where joints blending can't be seen.",
    "    BakedFrame HeaviestBone(bool alone)",
    "    {",
    "        return BakedFrame { rows = rows, blend = float4(blend.x, blend.y, blend.z, alone ? 1 : 0) };",
    "    }",
    "}",
    "",
    "namespace BakedFrame",
    "{",
    "    // One row, still.",
    "    BakedFrame Row(int row)",
    "    {",
    "        return BakedFrame { rows = int4(row, row, row, row), blend = float4(0, 0, 1, 0) };",
    "    }",
    "",
    "    // `t` of the way (0 to 1) from one row to the next.",
    "    BakedFrame Between(int row, int next, float t)",
    "    {",
    "        return BakedFrame { rows = int4(row, next, row, next), blend = float4(Math.Saturate(t), 0, 1, 0) };",
    "    }",
    "}",
    "",
    "// A clip's rows in a BakedPoses: `count` of them from `first`, evenly over",
    "// its `duration`. A clip that loops has no row at its end, which is its start.",
    "struct BakedClip",
    "{",
    "    int first;",
    "    int count;",
    "    float duration;",
    "    bool loops;",
    "",
    "    // Its frame `seconds` in: between the two rows round it. Past the end it",
    "    // stays on its last row, or goes round where it loops; before 0, its first.",
    "    BakedFrame At(float seconds)",
    "    {",
    "        if (count <= 1 || !(duration > 0)) return BakedFrame.Row(first);",
    "        int steps = loops ? count : count - 1;",
    "        mut float along = seconds / duration;",
    "        if (loops) along = along - Math.Floor(along);",
    "        along = Math.Clamp(along, 0, 1) * steps;",
    "        int whole = Math.Min(int(Math.Floor(along)), steps);",
    "        int row = loops ? whole % steps : whole;",
    "        int next = loops ? (row + 1) % steps : Math.Min(row + 1, steps);",
    "        return BakedFrame.Between(first + row, first + next, along - whole);",
    "    }",
    "}",
    "",
    "// One bone's skinning in a row: the top three rows of its matrix, whose",
    "// fourth is 0, 0, 0, 1. Blended as rows, a matrix is made once a corner.",
    "struct BakedBone",
    "{",
    "    float4 x;",
    "    float4 y;",
    "    float4 z;",
    "",
    "    float4x4 Matrix()",
    "    {",
    "        return float4x4(float4(x.x, y.x, z.x, 0), float4(x.y, y.y, z.y, 0), float4(x.z, y.z, z.z, 0), float4(x.w, y.w, z.w, 1));",
    "    }",
    "",
    "    BakedBone Times(float w)",
    "    {",
    "        return BakedBone { x = x * w, y = y * w, z = z * w };",
    "    }",
    "",
    "    BakedBone Plus(BakedBone b)",
    "    {",
    "        return BakedBone { x = x + b.x, y = y + b.y, z = z + b.z };",
    "    }",
    "",
    "    // A point, and a direction, through the matrix these rows are the top of",
    "    float3 Point(float3 p)",
    "    {",
    "        var q = float4(p, 1);",
    "        return float3(Math.Dot(x, q), Math.Dot(y, q), Math.Dot(z, q));",
    "    }",
    "",
    "    float3 Direction(float3 d)",
    "    {",
    "        var q = float4(d, 0);",
    "        return float3(Math.Dot(x, q), Math.Dot(y, q), Math.Dot(z, q));",
    "    }",
    "",
    "    BakedBone Toward(BakedBone b, float t)",
    "    {",
    "        return BakedBone { x = Math.Lerp(x, b.x, t), y = Math.Lerp(y, b.y, t), z = Math.Lerp(z, b.z, t) };",
    "    }",
    "}",
    "",
    "namespace BakedBone",
    "{",
    "    BakedBone Of(float4x4 m)",
    "    {",
    "        return BakedBone { x = float4(m.c0.x, m.c1.x, m.c2.x, m.c3.x), y = float4(m.c0.y, m.c1.y, m.c2.y, m.c3.y),",
    "                           z = float4(m.c0.z, m.c1.z, m.c2.z, m.c3.z) };",
    "    }",
    "}",
    "",
    "// A place on a bone that rows carry (BakedPoses.AddSocket)",
    "struct BakedSocket",
    "{",
    "    int bone;",
    "    BakedBone at;           // Where it is in the model at rest",
    "}",
    "",
    "// A model's poses, baked. Made for its rest pose, `BakedPoses.Of(model.defaultPose)`,",
    "// filled once (rows from clips, `AddClip`, or from poses the game makes,",
    "// `Add`), then given to each draw of its instances, after the frag: the GPU",
    "// keeps its rows while they don't change.",
    "struct BakedPoses",
    "{",
    "    int bones;              // Bones a row: the skeleton's",
    "    int rows;               // Rows so far",
    "    List<BakedBone> skins;  // Row by row, bone by bone",
    "    List<BakedSocket> sockets;",
    "    List<float4x4> unbind;  // Each bone's rest model matrix, inverted",
    "    List<float4x4> restAt;  // ...and as it is",
    "    Pose rest;",
    "",
    "    // A row of `pose`, a pose of the model's skeleton: its number, or -1 for",
    "    // a pose of another skeleton, or once the rows hold as many bones as the",
    "    // GPU's list does (699,050: 1024 by 2048 pixels, three a bone).",
    "    mut int Add(Pose pose)",
    "    {",
    "        if (pose.skeleton.bones.count != bones || bones <= 0) return -1;",
    "        if ((rows + 1) * bones > 699050) return -1;",
    "        var models = pose.Models();",
    "        if (models.count != bones) return -1;",
    "        for (int b = 0; b < bones; b++) skins.Add(BakedBone.Of(Math.Mul(models[b], unbind[b])));",
    "        rows++;",
    "        return rows - 1;",
    "    }",
    "",
    "    // A clip's rows, `rate` a second (whole steps over its duration), as it",
    "    // plays on this model: one of another file binds by its bones' names, as",
    "    // `pose.Sample` binds it. Its rows stop where the GPU holds no more.",
    "    mut BakedClip AddClip(Animation clip, float rate, Playback playback)",
    "    {",
    "        float duration = Math.Max(clip.duration, 0);",
    "        bool loops = playback == Playback.Loop;",
    "        mut int steps = 1;",
    "        if (duration > 0 && rate > 0) steps = Math.Max(1, int(Math.Ceil(duration * rate - 0.0001)));",
    "        int count = duration > 0 ? (loops ? steps : steps + 1) : 1;",
    "        mut var made = BakedClip { first = rows, duration = duration, loops = loops && duration > 0 };",
    "        mut var pose = rest;",
    "        for (int k = 0; k < count; k++)",
    "        {",
    "            pose.Sample(clip, duration * k / steps, Playback.Clamp);",
    "            if (Add(pose) < 0) break;",
    "            made.count++;",
    "        }",
    "        return made;",
    "    }",
    "",
    "    mut BakedClip AddClip(Animation clip, float rate)",
    "    {",
    "        return AddClip(clip, rate, Playback.Clamp);",
    "    }",
    "",
    "    // A place on a bone that rows carry, as a prop in a hand: `offset` from",
    "    // the bone, in its space. Its number, for Socket; -1 for a bone of none",
    "    // of the skeleton's.",
    "    mut int AddSocket(Bone bone, float4x4 offset)",
    "    {",
    "        if (bone.index < 0 || bone.index >= bones) return -1;",
    "        sockets.Add(BakedSocket { bone = bone.index, at = BakedBone.Of(Math.Mul(restAt[bone.index], offset)) });",
    "        return sockets.count - 1;",
    "    }",
    "",
    "    mut int AddSocket(Bone bone)",
    "    {",
    "        return AddSocket(bone, float4x4.identity);",
    "    }",
    "",
    "    // One bone's rows in `frame`, blended. Identity for a bone the skeleton hasn't got.",
    "    BakedBone BoneRows(BakedFrame frame, int bone)",
    "    {",
    "        if (bone < 0 || bone >= bones) return BakedBone { x = float4(1, 0, 0, 0), y = float4(0, 1, 0, 0), z = float4(0, 0, 1, 0) };",
    "        mut var a = skins[frame.rows.x * bones + bone].Toward(skins[frame.rows.y * bones + bone], frame.blend.x);",
    "        if (frame.blend.z < 1)",
    "        {",
    "            var b = skins[frame.rows.z * bones + bone].Toward(skins[frame.rows.w * bones + bone], frame.blend.y);",
    "            a = b.Toward(a, Math.Saturate(frame.blend.z));",
    "        }",
    "        return a;",
    "    }",
    "",
    "    // One bone's skinning in `frame`: its model matrix there times its rest one inverted.",
    "    float4x4 BoneSkin(BakedFrame frame, int bone)",
    "    {",
    "        return BoneRows(frame, bone).Matrix();",
    "    }",
    "",
    "    // Four bones' rows `t` of the way from row `from` to row `to` (each a",
    "    // row's first bone), summed by weight. Every bone is read, as a branch on",
    "    // a weight costs more on the GPU than the read it saves (notes/benchmarks.md).",
    "    BakedBone Weighed(int from, int to, float t, int4 joints, float4 weights)",
    "    {",
    "        var a = skins[from + joints.x].Toward(skins[to + joints.x], t);",
    "        var b = skins[from + joints.y].Toward(skins[to + joints.y], t);",
    "        var c = skins[from + joints.z].Toward(skins[to + joints.z], t);",
    "        var d = skins[from + joints.w].Toward(skins[to + joints.w], t);",
    "        return BakedBone { x = a.x * weights.x + b.x * weights.y + c.x * weights.z + d.x * weights.w,",
    "                           y = a.y * weights.x + b.y * weights.y + c.y * weights.z + d.y * weights.w,",
    "                           z = a.z * weights.x + b.z * weights.y + c.z * weights.z + d.z * weights.w };",
    "    }",
    "",
    "    // A corner's skinning in `frame` as rows, by its bones and their weights,",
    "    // which sum to 1. Its heaviest bone's alone where the frame says",
    "    // (HeaviestBone). A joint the skeleton hasn't got reads another bone's",
    "    // rows, or zeros: the mesh's joints are the skeleton's.",
    "    BakedBone SkinRows(BakedFrame frame, int4 joints, float4 weights)",
    "    {",
    "        int now = frame.rows.x * bones;",
    "        int next = frame.rows.y * bones;",
    "        if (frame.blend.w > 0.5) // Each instance's corners all go one way here, so this costs no corner the other's work",
    "        {",
    "            mut var one = skins[now + joints.x].Toward(skins[next + joints.x], frame.blend.x);",
    "            if (frame.blend.z < 1)",
    "            {",
    "                var from = skins[frame.rows.z * bones + joints.x].Toward(skins[frame.rows.w * bones + joints.x], frame.blend.y);",
    "                one = from.Toward(one, Math.Saturate(frame.blend.z));",
    "            }",
    "            return one;",
    "        }",
    "        mut var m = Weighed(now, next, frame.blend.x, joints, weights);",
    "        if (frame.blend.z < 1)",
    "            m = Weighed(frame.rows.z * bones, frame.rows.w * bones, frame.blend.y, joints, weights).Toward(m, Math.Saturate(frame.blend.z));",
    "        return m;",
    "    }",
    "",
    "    // ...as a matrix.",
    "    float4x4 Skin(BakedFrame frame, int4 joints, float4 weights)",
    "    {",
    "        return SkinRows(frame, joints, weights).Matrix();",
    "    }",
    "",
    "    // Where socket `socket` is in `frame`, in the model: its bone's",
    "    // skinning times where it is at rest. Identity for one there isn't.",
    "    float4x4 Socket(BakedFrame frame, int socket)",
    "    {",
    "        if (socket < 0 || socket >= sockets.count) return float4x4.identity;",
    "        var s = sockets[socket];",
    "        return Math.Mul(BoneSkin(frame, s.bone), s.at.Matrix());",
    "    }",
    "}",
    "",
    "namespace BakedPoses",
    "{",
    "    // Poses baked for a model whose rest pose is `rest`: the pose its mesh",
    "    // with bones is at, `model.defaultPose`.",
    "    BakedPoses Of(Pose rest)",
    "    {",
    "        mut var poses = BakedPoses { bones = rest.skeleton.bones.count, rest = rest };",
    "        var models = rest.Models();",
    "        for (int b = 0; b < models.count; b++)",
    "        {",
    "            poses.restAt.Add(models[b]);",
    "            poses.unbind.Add(Math.Inverse(models[b]));",
    "        }",
    "        return poses;",
    "    }",
    "}",
    "",
    "// What an instance shows, kept from frame to frame (a local field of its",
    "// entity's): a jump to another clip, or other rows, fades from what it",
    "// showed over `fadeSeconds`, where it would snap.",
    "struct BakedFader",
    "{",
    "    float fadeSeconds = 0.2;",
    "    BakedFrame shown;       // What it showed last, without its fade",
    "    BakedFrame from;        // What it fades from",
    "    int motion;             // What it showed: a clip's first row, or the game's own number",
    "    bool showing;           // Whether it has shown anything (Cut: not)",
    "    float faded = 1;        // How far its fade is, 0 to 1",
    "",
    "    // `clip`, `seconds` in, `dt` after the last frame.",
    "    mut BakedFrame Play(BakedClip clip, float seconds, float dt)",
    "    {",
    "        return Show(clip.At(seconds), clip.first, dt);",
    "    }",
    "",
    "    // `frame`, of `kind` (the game's number for what it shows: a change of",
    "    // it is a jump), `dt` after the last frame. A jump in the middle of a",
    "    // fade fades from whichever of the two showed more.",
    "    mut BakedFrame Show(BakedFrame frame, int kind, float dt)",
    "    {",
    "        if (showing && kind != motion)",
    "        {",
    "            if (faded >= 0.5) from = shown;",
    "            faded = 0;",
    "        }",
    "        if (!showing) faded = 1;",
    "        motion = kind;",
    "        showing = true;",
    "        shown = frame;",
    "        faded = Math.Saturate(faded + Math.Max(dt, 0) / Math.Max(fadeSeconds, 0.000001));",
    "        if (faded >= 1) return frame;",
    "        return frame.FadedFrom(from, Math.SmoothStep(0, 1, faded));",
    "    }",
    "",
    "    // The next frame shown snaps, with no fade: after a time unseen.",
    "    mut void Cut()",
    "    {",
    "        showing = false;",
    "    }",
    "}",
    "",
    "// A mesh with bones, as BakedSkin reads it: an `asset Mesh<BakedVertex>` of",
    "// a skinned model's file.",
    "struct BakedVertex",
    "{",
    "    float3 position;",
    "    float3 normal;",
    "    float2 uv;",
    "    int4 joints;",
    "    float4 weights;",
    "}",
    "",
    "// An instance BakedSkin draws: where, which frame, and a tint for the frag.",
    "struct BakedInstance",
    "{",
    "    float4x4 transform = float4x4.identity;",
    "    BakedFrame frame;",
    "    Color tint = Color.white;",
    "}",
    "",
    "// The vert that skins a BakedVertex from its instance's frame:",
    "// `Draw.Instanced(mesh, items, texture, BakedSkin, MyFrag, poses)`.",
    "vert BakedSkin(mut BakedVertex vertex, BakedInstance item, BakedPoses poses)",
    "{",
    "    var skin = poses.SkinRows(item.frame, vertex.joints, vertex.weights);",
    "    vertex.position = skin.Point(vertex.position);",
    "    vertex.normal = Math.Normalize(skin.Direction(vertex.normal));",
    "}",
};

const char *baked_prelude(size_t *len)
{
    static char *text;
    static size_t length;
    joined(baked_prelude_lines, sizeof baked_prelude_lines / sizeof baked_prelude_lines[0], &text, &length);
    *len = length;
    return text;
}

bool baked_prelude_wanted(const char *const *texts, const size_t *lens, const int count)
{
    // Its types' names: a game that bakes poses names BakedPoses, and one that draws them a BakedFrame or BakedSkin
    static const char *const names[] = {"BakedPoses", "BakedFrame", "BakedClip", "BakedFader", "BakedSkin", "BakedInstance",
                                        "BakedVertex"};
    for (int f = 0; f < count; f++) {
        for (size_t k = 0; k < sizeof names / sizeof names[0]; k++) {
            if (has_text(texts[f], lens[f], names[k])) return true;
        }
    }
    return false;
}
