#pragma once

#include "ast.h"

// Built-in functions and constants reached through a type, `Math`, `Draw`,
// `GUI`, `GUILayout`, `Screen`, `Cursor` or `Frame`: Math.Dot(a, b),
// quaternion.AxisAngle(axis, angle), Draw.Circle(...), GUILayout.Button(text),
// Color.red, Screen.width, Cursor.Lock(), Frame.dt.

// Is `name` something that can own static members: Math, Draw, GUI, GUILayout,
// Screen, Cursor, Frame or a built-in type? The old Draw2D and Draw3D count,
// so that a game can't declare them, and a call of theirs is told the rename.
bool builtin_owner(str name);

// The frame's drawing API: Draw, whose methods a render target has too.
bool builtin_draw_owner(str name);
int builtin_primitive_min_args(str name);
// Draw2D and Draw3D, which Draw took the place of: a call of theirs is an error that names Draw's.
bool builtin_old_draw_owner(str name);

// Whether `name` is a clock's, as code asks Frame for one, in any case:
// Frame.time, Frame.elapsed, Frame.Now(). Frame has 'dt' alone, so the error
// says what to write instead.
bool builtin_frame_clock(str name);

// The program's Anchor enum, which GUILayout.Area and Draw.Text take, its
// Shape struct, which Draw.Shape does, its Blend enum, which Draw.Blend
// does. Call before resolving calls.
void builtins_use(const decl *anchor, const decl *shape, const decl *blend, const decl *depth, const decl *cull);
void builtins_use_io(const decl *bytes, const decl *paths);

// Web.Request's types, which are Tide's own code: WebRequest, with the
// methods that build one, and WebResponse. A program that names any of them
// compiles this source with its files, after them (tidec and tidels both).
// It's Tide so that a request is a struct like a game's, with every rule a
// struct with text and a list has; the compiler knows two things of it,
// Web.Request(url), which is WEB_REQUEST_MAKER's call, and a request's Send.
#define WEB_PRELUDE_PATH "<tide>/web.tide"
#define TWEAKS_PRELUDE_PATH "<tide>/tweaks.tide" // A dev build's TideTweaks, made from the game's tweaks
#define INSPECT_PRELUDE_PATH "<tide>/inspect.tide" // A dev build's TideSetField, the inspector's changes to the match
#define WEB_REQUEST_MAKER "WebRequestTo"
const char *web_prelude(size_t *len);
bool web_prelude_wanted(const char *text, size_t len);
// The server's store (Storage.Save, Load, Delete and List in match code): the
// events a load's and a listing's answers come as, Loaded and Listed, and
// StorageKeys, what an awaited listing gives, are Tide's own code the same way,
// which a program that loads or lists compiles (storage_prelude_wanted: which
// of them its code names; StorageKeys comes with Listed).
#define STORAGE_PRELUDE_PATH "<tide>/storage.tide"
enum { STORAGE_PRELUDE_LOADED = 1, STORAGE_PRELUDE_LISTED = 2 };
const char *storage_prelude(unsigned wanted, size_t *len);
unsigned storage_prelude_wanted(const char *text, size_t len);
// Fills' types and functions, which are Tide's own code the same way:
// Draw.Rect(rect, radius, fill) is DRAW_FILL_RECT's call, and Draw.Shape(shape,
// fill) DRAW_FILL_SHAPE's, where the last argument is a Func<float2, Color>.
// Their vert and frag make every fill one shader, the function's tag and
// captures an instance's, and Gradient's functions return such functions. A
// program whose text shows a fill, in all its files together, compiles it
// (draw_prelude_wanted), as no other pays for its shader.
#define DRAW_PRELUDE_PATH "<tide>/draw.tide"
#define DRAW_FILL_RECT "TideFillRect"
#define DRAW_FILL_SHAPE "TideFillShape"
// ...and with a Func<float2, float2, Color>, which takes the shape's size too
#define DRAW_FILL_RECT_SIZED "TideFillRectSized"
#define DRAW_FILL_SHAPE_SIZED "TideFillShapeSized"
const char *draw_prelude(size_t *len);
bool draw_prelude_wanted(const char *const *texts, const size_t *lens, int count);
// Baked poses' types, methods and vert, Tide's own code the same way: a crowd's
// animation posed once on the CPU (BakedPoses), kept on the GPU, and each
// instance skinned there from the rows it shows (BakedFrame, BakedSkin). A
// program that names one of its types compiles it (baked_prelude_wanted).
#define BAKED_PRELUDE_PATH "<tide>/baked.tide"
const char *baked_prelude(size_t *len);
bool baked_prelude_wanted(const char *const *texts, const size_t *lens, int count);
// Its Format enum, which RenderTarget.Window takes, the same way.
void builtins_use_format(const decl *format);
void builtins_use_stencil(const decl *test, const decl *op);
// Its GUITheme and GUIControl structs, which GUI.SetTheme and GUI.Theme take
// and GUI.Control gives, the same way.
void builtins_use_gui(const decl *theme, const decl *control);

// The types Draw.Mesh takes, as the program has them: List<Vertex>,
// List<Vertex3>, List<int>, Grid2<Color> (NULL when the program has no such
// grid, so nothing is one), Filter, Wrap, and List<float4x4> for Draw.Instanced.
// Call before resolving a draw call.
void builtins_use_mesh(const decl *vertices, const decl *vertices3, const decl *indices, const decl *pixels,
                       const decl *filter, const decl *wrap, const decl *transforms);
// ...and the Filter and Wrap alone, which Draw.Sprite takes after the rest.
void builtins_use_sampling(const decl *filter, const decl *wrap);

// The list type owner.name takes as its argument `index`, when every version
// of it that has one takes the same: what `[a, b, c]` written there is. When
// versions take different lists, like Draw.Mesh's Vertex and Vertex3,
// it's the one whose elements `list`'s first one names, as in
// `[Vertex3 { ... }, ...]`.
bool builtin_list_param(str owner, str name, int index, const expr *list, type *out);

// Resolves owner.name(args) for a call whose arguments are already checked.
// Fills e->call, e->c_callee, e->c_pack and e->arg_want, and for the GUI and
// the draw settings e->arg_mut, e->arg_out and e->gui. Reports errors and
// returns TY_ERROR on failure. An argument written `out` goes to the parameter
// in its place, `out` or not: the caller says what's wrong with it.
type resolve_builtin_call(str owner, expr *e);

// Whether a version of owner.name has an `out` parameter, like
// GUILayout.TextField(label, value, out entered): its calls' arguments can say
// `out`.
bool builtin_takes_out(str owner, str name);

// For owner.name with no such version: the functions of `owner` that have one,
// as a sentence lists them ("TextField, IntField and FloatField"), and a call
// of the first with its parameters' names ("GUILayout.TextField(label, value,
// out var entered)"). False, adding nothing, when `owner` has no function
// named `name`, or none with an `out` parameter.
bool builtin_out_versions(str owner, str name, sb *names, sb *example);

// The name of parameter `index` of the function a call was resolved to.
str builtin_param_name(const expr *e, int index);

// Resolves owner.member, such as quaternion.identity. Fills e->c_constant.
type resolve_builtin_member(str owner, expr *e);

// The owner of a built-in function named `name` ("Math" for Sin), or NULL.
const char *builtin_function_owner(str name);

// ---------------------------------------------------------------------------
// For editors (the language server)

typedef struct builtin_member {
    const char *name;
    bool is_function;
    const char *detail;  // "Draw.Circle(float2 center, float radius, Color color)", or "Math.PI: float"; with
                         // " (+1 version)" after a function's first version when it has others
    const char *doc;     // One line, or NULL; then a function's other versions, each as code with what it says of its own
    const char *snippet; // "Circle(${1:center}, ...)" for functions, NULL for constants
} builtin_member;

// Calls `visit` for every static member of `owner`, overloads once.
void builtin_list_members(str owner, void (*visit)(void *user, const builtin_member *m), void *user);

// Appends every signature of owner.name, one per line, then its doc. False if unknown.
bool builtin_describe(str owner, str name, sb *out);

// Calls `visit` with each signature of owner.name, like
// "Draw.Circle(float2 center, float radius, Color color)", and its doc (or NULL).
void builtin_signatures(str owner, str name, void (*visit)(void *user, const char *label, const char *doc), void *user);

// ---------------------------------------------------------------------------
// For tidec --csharp-api, which declares every built-in in C# (csharp_api.h)

typedef struct builtin_signature_info {
    const char *owner;
    const char *name;
    const char *result;        // Its type as Tide writes it: "float2", "List<Vertex>", "Anchor", "void"
    int argc;
    const char *params[8];     // ...and each parameter's
    const char *param_names;   // "center, radius, color", or NULL
    const char *doc;           // Or NULL
    const char *c_name;        // Its C function: an awaited call's ends in "_begin"
    unsigned mut;              // A bit per parameter the call changes
    unsigned out;              // ...and per one it makes (`out`), whose bit in `mut` is set too
    int optional;              // The last `optional` parameters a call can leave out...
    const char *const *defaults; // ...each one's default by its index, as Tide writes it ("1", "Font.Regular")
    bool block;                // A block follows the call: GUILayout.Vertical() { ... }, Draw.Blend(mode) { ... }
} builtin_signature_info;

// Every built-in function's signature, in the table's order, overloads each once.
void builtin_each_signature(void (*visit)(void *user, const builtin_signature_info *s), void *user);

// Math's component-wise functions (Abs, Min, Lerp, ...): `argc` parameters, numbers or vectors of one size, ints too
// with `ints`.
void builtin_each_componentwise(void (*visit)(void *user, const char *name, int argc, bool ints, const char *param_names,
                                              const char *doc),
                                void *user);

// Every static member that's a value (Math.PI, Screen.width, Font.Bold): its owner, name and type as Tide writes it.
void builtin_each_member(void (*visit)(void *user, const char *owner, const char *name, const char *type, const char *doc),
                         void *user);

// ---------------------------------------------------------------------------
// Settings: the engine's, which a game sets in `settings { ... }`

typedef struct setting {
    const char *name;
    type_kind kind;        // What it's set to: TY_INT, TY_STRING, TY_BOOL, or TY_ENUM for one of the engine's enums
    const char *otherwise; // What it is when the game doesn't set it, in words: "60"
    const char *doc;
} setting;

// The setting named `name`, or NULL.
const setting *setting_named(str name);

// Every setting, and how many there are.
const setting *settings_list(int *count);
