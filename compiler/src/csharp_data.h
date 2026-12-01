#pragma once

#include <stdbool.h>
#include <stddef.h>

// The C# a game's Tide types have for game C# and scripts (notes/csharp-front-end.md, In Unity, One data struct a
// type): a struct of each type a `.tide` file or a package declares, `Tide.Game[.<Tide namespace>].<Name>`,
// implementing Tide's marker interface, its fields in Tide.Api's types, and each enum in the same namespaces. Written
// here once for both that use it: tide unity's com.tide.game (compiler/cli/unity_code.c, from a build's schema and
// outline) and `tidec --csharp-data` (csharp_api.c, from the checked sources, for tide-cs outside Unity).

// Where the C# goes
typedef struct csharp_out {
    void (*put)(void *user, const char *s, size_t n);
    void *user;
} csharp_out;

void csharp_put(const csharp_out *o, const char *s);

// The C# of a game's type a field holds, by its Tide name (`Combat.Health`): malloc'd, or NULL for one C# has none of
typedef char *(*csharp_named)(void *user, const char *tide, size_t n);

// The C# of a Tide type as text ("List<Combat.Hit>", "int[4]", "Map<string, int>#map-order-2", what's after '#'
// aside): Tide.Api's types for Tide's own (Unity.Mathematics' vectors, UnityEngine.Color and Rect, C#'s collections,
// Tide.Entity, Tide.Grid2<T>), `named`'s for the game's. NULL for one C# has none of here (a rendering resource, an
// array of arrays, what `named` refuses). An array's length goes into `length` (0 for none). malloc'd.
char *csharp_data_type(const char *tide, size_t n, csharp_named named, void *user, int *length);

// A delegate of a function's type that has a `mut` parameter, which C#'s Func can't say, named `name`:
// `public delegate void CoverageFunction(SurfaceInput p0, ref Coverage p1);` and its line ending, after `indent`;
// NULL for a type C# has none of here. A function's type without `mut` is C#'s Func or Action (csharp_data_type).
// malloc'd.
char *csharp_data_delegate(const char *func, size_t n, const char *name, const char *indent, csharp_named named, void *user);

// Tide.Api's C# of a scalar or vector Tide names `tide` ("float3": global::Unity.Mathematics.float3), or NULL
const char *csharp_data_prim(const char *tide, size_t n);

// The C# of a handle of what this machine has, by its Tide name ("Texture": global::Tide.Texture; "Mesh", which takes
// one type argument, `generic`: global::Tide.Mesh): rendering resources, sounds, fonts, C's resident state and Unity's
// own objects (UnityEngine.Mesh, Material, AudioClip). NULL for another name.
const char *csharp_data_resource(const char *tide, size_t n, bool *generic);

// A Tide name as C# writes it: a keyword with @, which C# reads as the name itself (so the lowering's is Tide's)
void csharp_data_word(const csharp_out *o, const char *s, size_t n);

// The C# of a Tide type's name under `base` ("global::Tide.Game"): global::Tide.Game.Combat.Health. malloc'd.
char *csharp_data_full(const char *base, const char *tide);

// A float as a [Default] says it: 0.5f, float.NaN. `buf` holds 40.
void csharp_data_float(char *buf, size_t size, float v);

// A doc comment for Rider's and Visual Studio's hovers: `doc` (its lines), then `where`, a paragraph naming the
// declaration and its file; nothing for neither.
void csharp_data_summary(const csharp_out *o, const char *indent, const char *doc, const char *where);

typedef struct csharp_data_field {
    const char *name;    // Tide's
    const char *cs;      // Its C# (csharp_data_type): NULL leaves the field out
    int length;          // An array's, for [Length]; 0 for none
    const char *doc;     // Its summary, or NULL
    const char *initial; // What its [Default(...)] says ("1f", "0f, 1f, 0f"), or NULL for none
    bool local;          // A field of the type's local part: [Local]
} csharp_data_field;

typedef struct csharp_data_struct {
    const char *name;  // Tide's, with its namespace: "Box3D.Body"
    const char *kind;  // Tide's kind of it ("component", "singleton", "event", "input", "scene"; another has no marker)
    bool local;        // Wholly this machine's: [Local]
    const char *doc;   // Its declaration's doc, or NULL
    const char *file;  // Where it's declared, as a user names it ("the box3d package's box3d.tide"): NULL, no summary
    const csharp_data_field *fields;
    int field_count;
    const char *nested; // Declarations inside it, before its fields (each line indented), or NULL
} csharp_data_struct;

// The type's data struct, in its namespace under Tide.Game: `public partial struct`, so another file adds to it
void csharp_data_put_struct(const csharp_out *o, const csharp_data_struct *s);

typedef struct csharp_data_enum {
    const char *name;  // Tide's, with its namespace
    const char *ns;    // Its C# namespace after Tide.Game, or NULL
    const char *cs;    // Its C# name
    const char *doc, *file; // As a struct's
    int count;
    const char *const *ids;  // Each member's C# name, NULL for one left out
    const int *values;
    const char *const *docs; // Each member's doc, or NULL for none of any
    int size;                // Its bytes: 1 (`: byte`), 2 (`: ushort`), else an int's 4
} csharp_data_enum;

void csharp_data_put_enum(const csharp_out *o, const csharp_data_enum *e);
