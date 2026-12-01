#pragma once

#include "ast.h"

// Helpers for Tide's built-in types.

// Looks up a built-in type by name: bool, int, float, float3, quaternion, ...
bool builtin_type_named(str name, type *out);

// What a built-in type that takes types accepts for each: the one table the
// parser (what's in the <>, and what a syntax error says of it) and the
// checker (what may go there, and where one can be inside another:
// resolve_generic in check.c) read. List<T>, Map<K, V>, Set<K>, Grid2<T>,
// Grid3<T> and Mesh<V> take theirs in <>; `T?` and `fails E` take theirs
// around them.
typedef enum generic_arg {
    GENERIC_ELEMENT, // A list's element or a map's value: any value, containers among them, but a grid (which is never copied)
    GENERIC_KEY,     // A map's or set's key: a value with a hash and ==, of a fixed size (no containers, no text in structs)
    GENERIC_CELL,    // A grid's cell: a plain value, side by side with the others in its chunk (no containers, no text)
    GENERIC_VALUE,   // What a T? holds: any value a function can return
    GENERIC_ERROR,   // What a function fails with: a value, never a T?
    GENERIC_VERTEX,  // A mesh's vertex: a struct of the game's with a float3 position, or Vertex3 (resolve_mesh in check.c)
} generic_arg;

typedef struct generic_form {
    const char *name;
    int arity;
    generic_arg args[2];
    const char *hints[2]; // What each type in the <> is, for a syntax error
    const char *comma;    // ...what's between them
    const char *close;    // ...and what closes it
} generic_form;

// The form a name takes types in <> with, or NULL: List, Map, Set, Grid2, Grid3, Mesh.
const generic_form *generic_form_named(str name);

// The forms around a type: T? and `fails E`.
extern const generic_form generic_optional;
extern const generic_form generic_fails;

// The built-in types' names in their table's order, for tidec --csharp-api: the one at `index`, or NULL past the
// last; and the forms that take types in <>, the same way.
const char *builtin_type_at(int index, type_kind *kind);
const generic_form *generic_form_at(int index);

// Offers every built-in type name to a "did you mean" suggestion.
void suggest_builtin_types(suggestion *s);

// Number of components: 1 for byte, int, float and double, 2-4 for vectors, 0 for anything else.
int type_dim(type t);

// Binary32 scalars/vectors and binary64 scalars/vectors/matrices.
bool type_is_float_based(type t);
bool type_is_double_based(type t);
// The scalar of a numeric type: int, float or double (byte retains byte).
type type_scalar(type t);
// byte, int or an int vector.
bool type_is_int_based(type t);

// byte, int, float or double (dim 1), and their vectors (dim 2-4). Not long.
bool type_is_numeric(type t);

// byte, int or long.
bool type_is_integer(type t);

// A raw imported mesh collection; ordinary Mesh values use checked reference structs.
bool type_is_asset_collection(type t);

// The model value a checked Asset<T> resolves, without acquiring ownership.
type type_asset_reference_value(const decl *reference);
bool type_asset_reference_accepts(const decl *reference, type asset);

// 2, 3 or 4 for float/double square matrices; 0 otherwise.
int matrix_dim(type t);

// A type's bytes and alignment in generated C. Generated types have no padding
// the compiler adds: tidec writes it out as members, so a struct's layout is
// its fields' in order, each on its own alignment, and the checker knows a
// value's size as the C compiler will have it. Numeric int/float vectors are
// four-byte aligned; long and double scalars/vectors are eight-byte aligned.
typedef struct layout {
    int size; // LAYOUT_MOST for anything bigger
    int align;
} layout;

#define LAYOUT_MOST 2147483647

layout type_layout(type t);

// The layout of a declaration's fields together: a struct's, a component's.
// With `pad`, room for an int a field and one more, it's also given the
// padding before each field (pad[i] before field i) and after the last.
layout decl_layout_padded(const decl *d, int *pad);
layout decl_layout(const decl *d);

// Elements an array holds at the most, all of its lengths together...
#define TIDE_ARRAY_MOST 4096

// ...but for a long array: one of more than that, which only an audio
// declaration's state holds (a delay line: an echo's, a reverb's). Whether a
// value of type `t` is one, or has one in it through arrays and structs. Such
// a value is never copied, as a copy would be hundreds of kilobytes on the
// audio thread's stack: it's read and written where it is, an element at a
// time, or passed on by its address. Asked once every struct's fields are
// resolved, with no struct that holds itself: a struct remembers its answer.
bool type_holds_long_array(type t);

// Whether views see values of type `t` blended between the last two ticks:
// floats, doubles and what's made of them. A struct blends if any of its fields do.
bool type_blends(type t);

// The int/float scalar or vector with `dim` components.
type vector_type(bool is_float, int dim);
type double_vector_type(int dim);
type matrix_type(int dim);
type double_matrix_type(int dim);
type matrix_column(type t);

// Can a value of type `from` be stored where `to` is expected? Exact matches,
// plus byte/char -> int/long/float/double, int -> long/float/double, long -> double,
// float -> double and matching int/float -> double vectors. Errors are accepted.
bool type_assignable(type to, type from);
// A grid that's a texture where one is wanted: a Grid2<Color>, or a Grid2<float> (one channel).
bool type_is_texture_grid(type t);
type type_number_grid_role(type t); // Grid2<float2>, <float4>, <int>, <byte>: float2, float4, int; else TY_ERROR
bool type_is_array_grid(type t);

// Suffix of the tide/math.h functions for a type: f3, i2, q, f4x4, ...
const char *type_suffix(type t);

// Name for error messages.
const char *type_name(type t);

// C type for generated code.
const char *type_c_name(type t);
