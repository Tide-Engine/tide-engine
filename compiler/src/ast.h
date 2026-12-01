#pragma once

#include "common.h"
#include "lexer.h"
#include "skinned_language.h"

// Components and archetypes a game can have. Components are bits of a mask,
// which spawn sites, filters and archetypes are made of.
#define MAX_COMPONENTS 256
#define MAX_ARCHETYPES 1024
#define COMP_WORDS (MAX_COMPONENTS / 64)
#define MAX_RESIDENT_FIELDS 8 // Match singleton fields, matching tide/resident.h's resident kinds

typedef struct comp_mask {
    uint64_t w[COMP_WORDS];
} comp_mask;

static inline comp_mask mask_none(void)
{
    return (comp_mask){{0}};
}

static inline comp_mask mask_bit(const int i)
{
    comp_mask m = {{0}};
    m.w[i / 64] = (uint64_t)1 << (i % 64);
    return m;
}

static inline bool mask_has(const comp_mask m, const int i)
{
    return (m.w[i / 64] >> (i % 64)) & 1u;
}

static inline comp_mask mask_or(const comp_mask a, const comp_mask b)
{
    comp_mask m;
    for (int i = 0; i < COMP_WORDS; i++) m.w[i] = a.w[i] | b.w[i];
    return m;
}

static inline comp_mask mask_and(const comp_mask a, const comp_mask b)
{
    comp_mask m;
    for (int i = 0; i < COMP_WORDS; i++) m.w[i] = a.w[i] & b.w[i];
    return m;
}

// a without b's bits
static inline comp_mask mask_andnot(const comp_mask a, const comp_mask b)
{
    comp_mask m;
    for (int i = 0; i < COMP_WORDS; i++) m.w[i] = a.w[i] & ~b.w[i];
    return m;
}

static inline bool mask_eq(const comp_mask a, const comp_mask b)
{
    for (int i = 0; i < COMP_WORDS; i++) {
        if (a.w[i] != b.w[i]) return false;
    }
    return true;
}

static inline bool mask_any(const comp_mask a)
{
    for (int i = 0; i < COMP_WORDS; i++) {
        if (a.w[i]) return true;
    }
    return false;
}

// Whether every bit of a is in b.
static inline bool mask_subset(const comp_mask a, const comp_mask b)
{
    for (int i = 0; i < COMP_WORDS; i++) {
        if (a.w[i] & ~b.w[i]) return false;
    }
    return true;
}

static inline bool mask_intersects(const comp_mask a, const comp_mask b)
{
    for (int i = 0; i < COMP_WORDS; i++) {
        if (a.w[i] & b.w[i]) return true;
    }
    return false;
}

typedef struct decl decl;
typedef struct expr expr;
typedef struct stmt stmt;
typedef struct property property;

// Skinned values use ordinary structs and the ordinary list ownership rules.
// Catalog members are compile-time views over the model's immutable bytes.
typedef enum skinned_kind {
    SKIN_NONE, SKIN_MESH, SKIN_ANIMATIONS, SKIN_SKELETON, SKIN_BONES,
    SKIN_ANIMATION, SKIN_BONE, SKIN_POSE, SKIN_TRANSFORM, SKIN_BLEND_SHAPES, SKIN_BLEND_SHAPE,
    SKIN_HUMANOID_RIG, SKIN_RETARGET_MAP,
} skinned_kind;

typedef struct skinned_member {
    str name;
    str source_name;
    int index;
    bool explicit_name; // Contract aliases use the exact export; inferred members already know it.
    str source_file; // Original path for combined animation catalog completion/hover.
} skinned_member;

// ---------------------------------------------------------------------------
// Types

typedef enum type_kind {
    TY_ERROR, // Already reported; suppresses follow-up errors.
    TY_VOID,
    TY_BOOL,
    TY_BYTE,      // byte: an unsigned 8-bit integer; arithmetic promotes to int
    TY_CHAR,      // char: one character, a Unicode code point in an int's 32 bits. It goes where an int does; an int becomes one with char(n)
    TY_INT,
    TY_LONG,       // long: a 64-bit int. An int converts to it implicitly; floats convert both ways only explicitly
    TY_INT2,
    TY_INT3,
    TY_INT4,
    TY_FLOAT,
    TY_FLOAT2,
    TY_FLOAT3,
    TY_FLOAT4,
    TY_QUATERNION,
    TY_FLOAT2X2,
    TY_FLOAT3X3,
    TY_FLOAT4X4,
    TY_ENTITY,
    TY_LOCAL_ENTITY, // LocalEntity: an entity of the local world, which only local code can hold
    TY_PLAYER,     // PlayerID
    TY_COLOR,
    TY_STRING,     // Text: literals, and function parameters and locals that hold them
    TY_RECT,       // Rect: a GUI rectangle, x and y from the top left, width and height
    TY_ACTION,      // Action: a function's last parameter, the code its caller writes in braces after the call
    TY_DRAW_LIST,  // DrawList: the frame's draw list, `Draw.list`, which only an extern function takes
    TY_TEXTURE,    // Texture: a local reference to pixels or a render target's color image
    TY_DEPTH_TEXTURE, // DepthTexture: a local reference to a render target's depth, which a frag or vert reads
    TY_CUBEMAP,    // Cubemap: a local reference to six images a frag or vert reads by a direction: an asset's, or one drawn into
    TY_TEXTURE_ARRAY, // TextureArray: a local reference to layers of images a frag or vert reads by a uv and a layer
    TY_DEPTH_TEXTURE_ARRAY, // DepthTextureArray: a TextureArray's depth, each layer's, which a frag or vert reads
    TY_RENDER_TARGET, // RenderTarget: a local drawing destination; Draw.window names the window
    TY_CLIP,       // Clip: a sound of the game's pack, this machine's to play (an asset's, or a copy of one)
    TY_RESIDENT,   // Resident: a C library's state the world keeps as pages (tide/resident.h): a match singleton's field, which only C reads
    TY_LIST,       // List<T>: decl is the list type, whose one field is its element
    TY_MAP,        // Map<K, V>: decl is the map type, whose fields are its key and its value
    TY_SET,        // Set<K>: decl is the set type, whose one field is its key
    TY_GRID,       // Grid2<T> and Grid3<T>: decl is the grid type, whose one field is its cell
    TY_ARRAY,      // T[N]: decl is the array type (DECL_ARRAY), whose one field is its element and array_length N
    TY_MESH,       // Raw imported geometry; ordinary Mesh<V> values use its checked asset-reference struct.
    TY_WORLD,      // World: a system's, view's or handler's parameter, which reads (or with mut, changes) any entity's components by handle
    TY_QUERY,      // A read-only entity set, borrowed by helpers; decl is its compiler-only row struct
    TY_COMPONENT,
    TY_SINGLETON,
    TY_INPUT,      // The game's input declaration
    TY_RECORD,     // Built-in read-only data: Devices, Keyboard, Button, ...
    TY_STRUCT,     // A struct: plain data, copied like any value
    TY_EVENT,      // An event's value: what `Send` sends and a handler receives
    TY_ENUM,       // A value of an enum: one of its members, an int underneath
    TY_OPTIONAL,   // T?: a value or nothing. decl is a DECL_RESULT whose field 0 is the value
    TY_FAILABLE,   // What a function that `fails` gives: its value (field 0, maybe void) or its error (field 1)
    TY_DOUBLE,    // IEEE binary64; appended to preserve existing type identities
    TY_DOUBLE2,
    TY_DOUBLE3,
    TY_DOUBLE4,
    TY_DOUBLE2X2,
    TY_DOUBLE3X3,
    TY_DOUBLE4X4,
    TY_FONT,      // Font: a local reference to a font of this machine's registry (tide/font.h): Font.Regular, Font.Bold, an asset's or a decoded one
    TY_GPU_LIST,  // GPUList<T>: a list that lives on the GPU, this machine's (tide_gpu_list); decl's one field is its element
    TY_TEXTURE3D, // Texture3D: machine-local volume, sampled continuously on all three axes
    // DepthCubemap: a depth cube's depth (Cubemap(size, Format.Depth)), six faces of it, which a frag or vert reads by a
    // direction as a DepthTexture is read by a uv. Appended, as TY_DOUBLE was, to keep the kinds before it as they are
    TY_DEPTH_CUBEMAP,
    // UnityEngine.Mesh, UnityEngine.Material and UnityEngine.AudioClip: objects of the program Tide runs inside
    // (Unity's own assets), which only that program has. A local field holds one, set there; code hands it to a draw
    // or a play and compares it, and reads nothing of it. A number each (tide_external_ref), 0 for none.
    TY_UNITY_MESH,
    TY_UNITY_MATERIAL,
    TY_UNITY_CLIP,
} type_kind;

typedef struct type {
    type_kind kind;
    decl *decl; // For components, singletons, inputs, records, structs and events.
} type;

// ---------------------------------------------------------------------------
// Files and names

// One source file of a program, or one `namespace Name { ... }` block of a
// file: where declarations get their namespace, and what their code reads
// names through. A block's unit has its file's source and its `using`s, and
// the namespace its name makes inside the one it's written in. Both are in
// program.units, a file's before its blocks', each block where it opens.
typedef struct unit {
    const source *src;
    str ns;           // `namespace Game.Combat;`, or empty for the global namespace
    loc ns_at;
    VEC(str) usings;  // `using Physics;`: the file's, which its blocks share
    VEC(loc) using_at;
    const struct unit *outer; // A block's: the file or the block it's written in. NULL for a file
    str ns_written;   // A block's name as written, at ns_at: `Combat` in a file of `namespace Game;`, where ns is Game.Combat
    loc block_at;     // A block's `namespace` word
    loc open_at;      // ...its '{'
    loc close_at;     // ...and its '}'; no line where it's missing
    // The column its declarations start at, which is how a parser that
    // recovers and the editors tell where one starts: 1 in a file, and in a
    // block that of its first line after the '{', or four past its
    // `namespace` word, as the formatter puts them.
    int decl_col;
} unit;

// A type as it's written: a name, maybe qualified, what it takes in <>, and
// `?` after it. The parser builds one for every place a type is written (a
// field's, a parameter's, a local's, a constant's, an asset's, what a function
// returns or fails with, the types in <>, what's after `is`), and the checker
// resolves it into a `type` (resolve_type in check.c). `text` is the type as
// messages and editors write it: "List<Grid2<Color>>", "Map<K, V>" with that
// comma and space, "int?".
typedef struct type_ref {
    decl *alias; // The authored alias name, while the checked type keeps its underlying identity.
    str name;    // "List", "Combat.Health", "int"
    loc at;      // Where it starts: its namespace if it's qualified
    loc name_at; // Its last part: the name itself
    VEC(struct type_ref *) args; // What's in its <>, in order; none for a plain name
    VEC(loc) arg_mut;           // Func's argument qualifiers: the `mut` location, or zero for read-only.
    VEC(expr *) sizes;           // T[N][M]: what's in each [] after it, the first the outer; constant expressions
    bool optional;   // `T?`
    struct type_ref *failure; // Task<T fails E>: the declared completion error type
    loc question_at; // ...the '?'
    str text;        // As written, without spaces but the one after a map's comma
    loc end;         // Just past its last token
} type_ref;

// One parameter of a declaration that's named with its parameters, as C#'s
// `cref` names an overload: `Position` or `with Player` in
// [After(Move(Position, with Player))]. Its type as written, with neither a
// name nor `mut`.
typedef struct sig_item {
    int mode;      // PARAM_READ, PARAM_WITH, PARAM_WITHOUT or PARAM_QUERY
    bool verified; // `verified Health`, `with verified Dead`: a view's, from the world the server has
    str type_name; // "ownership" for `with ownership`; empty for a query
    const type_ref *type_ref; // ...as written; NULL for `ownership` and a query
    loc at;        // Where it starts
    loc type_at;   // The type's name (the last part if it's qualified)
    loc type_qual_at;
    VEC(struct sig_item) query; // PARAM_QUERY: its own parameters
    const struct param *param;  // The parameter it names, once checked
} sig_item;

typedef VEC(sig_item) sig_items;

// A name that may be qualified by a namespace: Health, Combat.Health.
typedef struct qname {
    str text;    // Without spaces: "Combat.Health"
    loc at;      // The first part
    loc name_at; // The last part: the name itself
    struct decl *decl; // What it names, once checked
    const struct enum_member *enum_member; // Ordering attributes: a phase in this enum
    bool has_signature;  // Written with its parameters, `Move(Position, with Player)`: which of the declarations that share the name
    sig_items signature;
} qname;

// [Before(Physics.Integrate)]
// `where T : comparable` after a generic's type parameters: one rule of one parameter, as written. What each
// rule is, the checker says (check_type_rules), into decl.param_rules.
typedef struct type_rule {
    str param;
    loc param_at;
    str rule;
    loc rule_at;
} type_rule;

// A type argument whose `where` rule needs its struct's operators, which are known once every signature is.
typedef struct pending_rule {
    const struct decl *generic;
    type arg;
    int param;
    loc at;
} pending_rule;

enum {
    RULE_EQUATABLE = 1,  // `equatable`: == and != take it
    RULE_COMPARABLE = 2, // `comparable`: <, <=, > and >= take it (and == and !=)
    RULE_HASHABLE = 4,   // `hashable`: a map's key or a set's element can be it
};

typedef struct attribute {
    str name;
    loc at;
    VEC(qname) args;     // On declarations, names: [After(Physics.Gravity)]
    VEC(expr *) values;  // Constant values: field bounds, NativeName's text, or Stage's optional offset
    expr *call; // Retarget uses ordinary positional and named call arguments.
} attribute;

// ---------------------------------------------------------------------------
// Declarations

// The values an image field, parameter or local is given (field.image_assignments, param.image_assignments,
// stmt.image_assignments).
typedef VEC(const expr *) image_origins;

typedef struct field {
    str name;
    str type_name;
    loc at;      // The name
    type type;
    expr *default_value; // Constant expression, or NULL for zero.
    loc type_at; // The type's name (the last part if it's qualified)
    VEC(attribute) attributes; // Bounds, [Snap], [Absolute], and view correction roles
    int view_correction; // 0: ordinary interpolation, 1: [Position], 2: [Rotation]
    loc type_qual_at; // Where the type starts: its namespace if it's qualified
    bool hidden; // The engine's own, in generated C only: a scene's visibility and players
    int leaf;    // In the device records: 1 + where its values start among its record's (a value is one)
    bool window; // ...a position in this machine's window, which the match can't read
    bool typed;  // ...what the keyboard typed, as text: a frame's, which only views read, and no device value
    bool is_local; // `local List<Vertex3> verts;` in a match component or singleton: this machine's, outside the match
    loc local_at;  // ...the `local` keyword
    const type_ref *type_ref; // The type as written; NULL for the engine's own fields and a container's
    // A list, a grid, a map or a set that code the GPU runs reads: for each part of an element (shader_leaves),
    // whether any frag or vert of the game reads it. Only those are sent. NULL: nothing reads its elements there
    bool *gpu_leaves;
    // [Native]: a C library's state, which means nothing on another shard. A component's is 0 wherever its
    // entity is copied or arrives; a singleton's is each shard's own (shard_codegen.inc)
    bool native;
    // `since.Snap()` somewhere: it counts its own snaps in a hidden int after the fields, tide_snaps_<name>,
    // and views draw it as it is between two ticks whose counts differ
    bool snap_counted;
    // Every value an image field can hold, as far as the compiler sees, for format inference (storage images, numeric
    // outputs and reads, [Linear] sources): assignments, struct literals' initializers, and an `out` or `mut`
    // argument's place (expr.image_place). The default is an origin too, apart
    image_origins image_assignments;
} field;

typedef enum param_mode {
    PARAM_READ,
    PARAM_MUT,
    PARAM_WITH,
    PARAM_WITHOUT,
    PARAM_EVENT, // An event handler's trigger: `event(Hit hit)`, always its first parameter
    PARAM_SENDER, // A command handler's authenticated PlayerID, following its payload
    PARAM_IN,    // `in Stats stats`, an extern function's: C gets a read-only pointer to the value
    PARAM_QUERY, // `query (Body body, with Fighter) fighters`: a selection, or a helper's borrowed row requirements
} param_mode;

// One value the devices send, like keyboard.space or gamepad.leftStick.
typedef struct device_leaf {
    const char *path;          // Its C access from tide_devices: "keyboard.space"
    const struct field *field; // Its field in the device records
} device_leaf;

#define DEVICE_WORDS 4 // Bits for up to 256 device leaves

typedef struct param {
    // A command's trigger: its payload, which its code reads by its fields' names, as it was written
    // (`command(int slot) PickCard(...)` reads `slot`). It has no name of its own in the code
    bool command_payload;
    str sample_role; // [Raw(T)]: the numeric type sampled or stored through this image parameter.
    // `[Raw] Texture masks`, `[Linear] Texture albedo` (and a borrowed asset collection's, `[Raw] List<Texture>
    // maps`): a read-only parameter that carries the role, which every call's argument has and which its own uses
    // keep (check.c, check_raw_uses and check_linear_uses)
    bool raw_role, linear_role;
    loc role_at;
    // A function's image parameter: what its body assigns it, and the places of the calls it hands it to as `out` or
    // `mut`, which a caller's `out` or `mut` argument then holds (field.image_assignments)
    image_origins image_assignments;
    const struct field *call_binding; // A shader function slot, stored in its named binding value.
    const struct expr *capture_source; // Compiler-only source identity of a lambda capture.
    bool owner_context; // Entity identity borrowed from an attached component argument.
    bool owner_world;   // Its owning world is needed too; no stored component metadata.
    param_mode mode;
    str type_name;
    const type_ref *type_ref; // The type as written; NULL for `ownership` and the parameters the checker makes
    str name; // Empty for with/without, and for a trigger without a name: `event(Spawned)`.
    loc at;   // The first token, a modifier or the type
    type type;
    loc type_at;      // The type's name (the last part if it's qualified)
    loc type_qual_at; // Where the type starts: its namespace if it's qualified
    loc name_at;
    bool read;    // The body names it
    bool written; // The body assigns through it
    bool heap_written; // A function's: its code can change text, lists or grids through it (check.c, settle_heap_passes)
    bool c_passed;     // A function's: its code hands it, whole or in part, to C, itself or through other functions (settle_c_lends)
    bool c_indirect; // Internal CPU ABI: a proven read-only aggregate can borrow its caller's storage
    bool ownership; // `with ownership`, `without ownership`: by whether this machine's player owns the entity; no type, `type_at` is the word
    bool scene;     // `with scene Arena`, `without scene Arena`: by whether the entity is a loaded Arena's; no type, ...
    struct decl *scene_of; // ...but the scene, once the checker found it
    // `verified Health health`, `with verified Dead`, `event(verified Died died)`: from the world the server has
    // confirmed, in a view; in a local handler's trigger, once the server confirmed the tick that sent the event
    bool verified;
    loc verified_at; // ...the word
    // `query (previous Trooper other) others`: a system's query binding that reads every entity's component as it was
    // when this tick started, whatever has run since in the tick. It waits for no system and no system waits for it
    // (parallel.c); the tick keeps those components' pages from its start (previous_codegen.inc)
    bool previous;
    loc previous_at; // ...the word
    // `event(Changed<Health.value> c)`: a trigger heard when a match field changed over a tick. type_name is
    // the field's path, "Health.value", type_at its first part; the checker makes the event (check_changed)
    bool changed;
    bool placement_local; // `local Component value`: access to machine-local storage of a shared component type
    loc placement_at;
    bool function_param; // A method's or function's: a copy, or with mut, the caller's variable itself
    // `world.Edit<Party>(id, party) { ... }`'s `party`: the Edit call. A `mut` component of the entity it names, in
    // scope in the block alone, as the code's own `mut` parameter is for its entity; not one of the code's params
    const struct expr *edit;
    // `out Health health`, a function's or method's, as C#'s: the call makes the caller's variable, which starts
    // unassigned in the code and is assigned on every path that returns. Its mode is PARAM_MUT, as for everything
    // else it's a variable the call changes, by address. An extern function's `out List<byte> image` is a list C
    // makes the elements of, through a tide_list_out (tide/list.h). A frag's `out Color color` is its pixel's
    // color, and a vert's `out FromLamp lamp` a struct it hands the frag it's drawn with, which reads it blended
    // across the triangle: the same rules for the code, with the GPU in the caller's place
    bool is_out;
    loc out_at; // ...the word
    int output; // A frag's `out Color`: which of its outputs it is, from 0, in the order they're written
    bool place;  // A vert's `out float4`: where it puts its vertex itself, in clip space (decl.place)
    struct expr *default_value; // ...and what a call that leaves it out passes, `float multiplier = 1`: a constant expression, or NULL
    str default_text;           // ...as its declaration writes it, for messages and editors: "1"
    str mode_word;       // `mut` or `out` as a system, view, handler, frag or vert writes it, for what editors offer in its place
    bool *reads;         // A frag's or vert's: for each field of its type, whether the code reads it
    bool *local_reads;   // ...and for each of its type's local fields (its local_part's)
    bool whole;          // ...or reads it as a value, all its fields at once
    bool *gpu_leaves;    // A function's list, grid, map or set, in code the GPU runs: the parts of an element it reads (field.gpu_leaves)
    bool *given_reads;   // A function's struct, singleton or component that holds a list, in code the GPU runs: the fields it
    bool *given_local_reads; // reads of it, and of its local fields, which each caller then reads of what it passed (given_struct)
    // A function's GPUList<T>, in code the GPU runs: it writes the list, Adds to it, or uses atomics on it, itself or
    // through a function it passes it to; each call writes what it passes (settle_gpu_list_writes)
    bool gpu_written, gpu_adds, gpu_atomic;
    bool task_ref;       // An async function's component or singleton: its task gets it again each time it goes on
    // A function's or method's singleton that it starts a task with, itself or through a function it passes it to:
    // the task gets the world's own again each time it goes on, so every call passes its own parameter, never a copy
    bool task_own;
    loc task_own_at;     // ...where it first does
    // A match component or singleton with local fields (its type's local_part):
    bool local_use;      // The code reads or writes its local fields, itself or through a function it passes it to
    loc local_use_at;    // ...where it first does
    bool local_written;  // ...and writes one
    bool local_shared;   // The outer binding shares live attached storage with local-field queries
    bool task_fields;    // A view's or handler's that starts a task with it, which uses its local fields: both write the entity's row
    bool match_write;    // A helper's: it changes the match's fields of it, itself or through another helper
    loc match_write_at;  // ...where it first does
    VEC(struct param) query; // PARAM_QUERY's read-only bindings and component filters
    comp_mask query_need_mask;
    comp_mask query_without_mask;
    bool query_local; // The candidates belong to the local world rather than the match
    const struct decl *query_of; // Its first component, which says whose its entities are; NULL with none
    // A view's query with `verified` bindings or filters, as a view's own
    // (decl.verified_need): what its entities need and lack in the world the
    // server confirmed, and whether it goes through that world's entities (all
    // of it is `verified`) or the drawn world's that are in both
    comp_mask query_verified_need;
    comp_mask query_verified_without;
    bool query_verified_entities;
    bool query_verified_join;
    // A view's or a local handler's over the match: its entries are made before
    // the code runs, as it sees the match (blended, or as its event's tick left it)
    bool query_rows;
    struct param *query_source; // A nested binding or filter's containing query parameter
} param;

static inline bool param_binding(const param *p) { return p->mode == PARAM_READ || p->mode == PARAM_MUT; }

// Why a system waits for one that runs before it in the tick (see parallel.c).
typedef enum conflict_kind {
    CONFLICT_BOTH_WRITE,     // Both write the data
    CONFLICT_EARLIER_READS,  // The earlier system reads what this one writes
    CONFLICT_EARLIER_WRITES, // The earlier system writes what this one reads
    CONFLICT_TEXT,           // Both change one owner's text, lists or grids (`data`): its heap
    CONFLICT_SHARED_HEAP,    // Each changes text, lists or grids of an owner (`data`, NULL for the match's tasks) that
                             // shares a heap with the other's: the match's own, or two names with one id
    CONFLICT_TASKS,          // Both start tasks: the match keeps them in the order they start
    CONFLICT_ENTITIES,       // One is in C, which is handed the entity table, and the other spawns into it
} conflict_kind;

typedef struct conflict {
    struct decl *data; // A component or singleton
    conflict_kind kind;
    // Where the two meet in only some of its fields: the first of them, and how many more. NULL: all of it
    const struct field *field;
    int more_fields;
} conflict;

// A view's or listener's filter by whether this machine's player owns the entity (decl.ownership).
// `with ownership`: it has an Owner, whose player is Session.player. `without
// ownership`: every other entity, with an Owner or without.
enum {
    OWNERSHIP_NONE,
    OWNERSHIP_WITH,
    OWNERSHIP_WITHOUT,
};

// An async function's world (decl.task_side): what it does decides where it can run.
enum {
    TASK_EITHER, // Neither changes the match nor uses local state: it runs in whichever world starts it
    TASK_MATCH,
    TASK_LOCAL,
};

// A component code reaches through its World parameter or a query, beyond
// the entity the system runs for. It's access to every entity's, which the
// schedule counts as the system's own.
typedef struct world_use {
    struct decl *component;
    bool writes;  // Some call is a Set
    loc at;       // The first call that names it
    loc write_at; // ...and the first Set
    bool query_read; // A query parameter also reads this component's candidate rows
    bool through_world; // Some World call names it
    bool write_edits;   // The first Set is an Edit, for what's said of it
} world_use;

typedef struct system_wait {
    struct decl *on;         // A system earlier in the tick
    VEC(conflict) conflicts; // The data they share; empty if only an attribute orders them
    bool ordered;            // [After] or [Before] orders them
    struct decl *through;    // Another system it waits for that already waits for `on`, or NULL
} system_wait;

typedef enum decl_kind {
    DECL_PREFAB, // A named authored entity tree; neither a component nor a runtime value type.
    DECL_COMPONENT,
    DECL_SINGLETON,
    DECL_SYSTEM,
    DECL_INPUT,  // input PlayerInput { fields; PlayerInput(Devices devices) { ... } }
    DECL_RECORD, // Built-in device data; not in program.decls
    DECL_STRUCT, // struct Stats { fields }: a value type for fields and locals
    DECL_METHOD, // bool IsDead() { ... } in a struct or component; in its `methods`, not program.decls
    DECL_FUNCTION, // void Heal(mut Stats stats, float amount) { ... }: code other code calls; `extern` ones are C's
    DECL_EVENT,    // event Hit { fields }: something that happened, sent with Send
    DECL_ENUM,     // enum Page { Title, Options }: a type with named values
    DECL_LIST,     // List<T>, one per element type: its one field is the element; in program.lists
    DECL_MAP,      // Map<K, V> or Set<K>, one per key and value type: fields key and (maps) value; in program.maps
    DECL_GRID,     // Grid2<T> or Grid3<T>, one per cell type and dimensions: its one field is the cell; in program.grids
    DECL_ARRAY,    // T[N], one per element type and length: its one field is the element, array_length N; in program.arrays
    DECL_MESH,     // Mesh<V>, one per vertex struct: its one field is the vertex; in program.meshes
    DECL_RESULT,   // T? or `T fails E`, one per combination: field 0 is the value, field 1 the error; in program.results
    DECL_CONST,    // const int MAX_HEALTH = 100;: a value code reads by name, the same on every machine
    DECL_SETTINGS, // settings { tickRate = 30; }: the engine's settings, as fields; in program.settings
    DECL_SHADER,   // frag Shade(...) { ... } and vert Wave(...) { ... }: code the GPU runs for a mesh's pixels or vertices
    DECL_ASSET,    // asset Grid2<Color> hero = "art/hero.png";: a file's contents under a name, read-only, packed with the game
    DECL_ALIAS,    // using Name = Type;: a namespace-scoped name for an existing closed type.
    DECL_GENERIC,  // T Max<T>(T a, T b) { ... }: a generic function, never checked or generated as written; each
                   // instantiation is a DECL_FUNCTION of its own (generic_instances). With an owner, a struct's
                   // method with type parameters of its own (owner.generic_methods), each instantiation a DECL_METHOD
    DECL_GENERIC_STRUCT, // struct Pair<T> { ... }: a generic struct, never checked or generated as written; each
                         // instantiation is a DECL_STRUCT of its own, Pair<int> (generic_instances)
    DECL_GPU_LIST, // GPUList<T>, one per element type: its one field is the element; in program.gpu_lists
} decl_kind;

// How a frag or vert reads a texture: a color, or a target's depth, as a
// number (depth.Sample) or compared with one of its own (depth.Compare). The
// values are tide/draw.h's tide_shader_read's.
// READ_CUBE is a Cubemap's color, read by a direction.
// READ_DATA is a list's elements, as numbers: read by their place (shader.c, Lists).
// READ_SIZE is compiler-only metadata in uniforms, never a runtime texture binding.
// READ_ARRAY is a TextureArray's colors, READ_DEPTH_ARRAY its depth read as a number and READ_COMPARE_ARRAY compared
// (a compiler-only kind: the runtime's texture read is DEPTH_ARRAY, its sampler's COMPARE).
typedef enum shader_read {
    READ_COLOR, READ_DEPTH, READ_COMPARE, READ_CUBE, READ_DATA, READ_SIZE, READ_ARRAY, READ_DEPTH_ARRAY, READ_COMPARE_ARRAY,
    READ_VOLUME, READ_NUMBER, READ_INT, READ_NUMBER_VOLUME, READ_INT_VOLUME,
    // A typed float image read through a filtering sampler (blended, or at a mip level): a color's binding and sampler,
    // numbers as stored, and zero where no image is given
    READ_NUMBER_BLEND,
    // A typed array's layers, or a typed cube's six faces held as layers, of 32-bit floats or ints: loaded exactly
    // from a texture_2d_array, with no sampler (a cube's face and its texel worked out from the direction)
    READ_NUMBER_LAYERS, READ_INT_LAYERS
} shader_read;

// A grid a frag or vert samples: a field of one of its parameters, and how.
typedef struct shader_sample {
    int param;    // -1 for an asset's grid
    int field;    // -1 for a direct Texture parameter; otherwise its component or singleton field
    bool local;   // The field is one of its type's local fields (its local_part's)
    int filter;   // Its Filter's number, tide_filter's: the nearest cell, blended, or between its smaller images too
    const struct decl *asset; // A Grid2<Color> or Texture asset sampled by name, or NULL
    int wrap;     // What a uv past 0 and 1 reads: its Wrap's number, tide_wrap's
    shader_read read; // A DepthTexture's: which of its two ways it's read
    // Whether how it's read is known here: the Sample says its filter and its wrap, or it's of a grid field
    // or an asset by name, whose declaration's it then has, worked into `filter` and `wrap`
    // (declared_sampling). A Texture's that isn't (a frag's own Texture parameter, a Texture field) is read as
    // the Texture it's given says, which each draw's run carries (tide_draw_run.sampling)
    bool filter_said, wrap_said;
    bool write; // A kernel's image store; the same source may not be sampled in that run
    int image_color; // A bound RenderTarget's selected color image
} shader_sample;

// A texture a function or method samples, in code the GPU runs: its own
// parameter's, which each call names, or an asset's by its name, and how the
// Sample is written. A frag or vert that reaches the function samples the
// texture it's called with that way (shader.c, pass_samples).
typedef struct function_sample {
    int param;                // Which of the function's parameters it samples: -1 for an asset...
    // ...whose name this is, where the function samples it, or a field of a component or singleton it's given, as it
    // names it: `stage.shadow` of its parameter, or `shadow` of its receiver (shader.c, Textures of what's given)
    const struct expr *asset;
    shader_read read;
    int filter, wrap;         // As the Sample says them: -1 for what it leaves to the texture
    bool explicit_level;     // SampleLevel does not ask for derivatives
    bool gradients;          // SampleGrad supplies its derivatives, including through helper chains
    loc at;                   // The Sample
    bool warned, refused;     // That it can't read between a texture's smaller images there was said, once each way
    bool write;
} function_sample;

// One of an enum's members: `Options`, or `Options = 3`.
typedef struct enum_member {
    str name;
    loc at;
    struct expr *value; // The value written after '=', or NULL for the one after the previous member's
    int64_t number;     // Its value, once checked
} enum_member;

// A type Json.Read<T> or Json.Write is called with. Generated C has a function
// for each way it's used (tide_json_read<n>, tide_json_read_bytes<n> and
// tide_json_write<n>, by its place in program.json_roots), which calls the
// reader or the writer of the type and of each type in it (decl.json_reads,
// decl.json_writes).
typedef struct json_root {
    type type;
    type result;      // T?, what reading it gives
    bool reads_text;  // Json.Read<T>(text)
    bool reads_bytes; // Json.Read<T>(bytes)
    bool writes;      // Json.Write(value)
} json_root;

// A channel commands are in: an enum's member, named by [Channel]
typedef struct command_channel {
    struct decl *enumeration;
    const enum_member *member;
} command_channel;

typedef struct decl {
    uint32_t causal_sites; // Generated per-invocation causal counter slots.
    decl_kind kind;
    const type_ref *alias_ref;
    type alias_type;
    int alias_state; // 0 unresolved, 1 resolving (cycle guard), 2 resolved.
    str name;
    str qualified; // With its namespace, for messages: "Combat.Health"
    loc at;
    loc end; // The closing brace
    const unit *unit; // The file it's in; NULL for built-ins
    VEC(attribute) attributes;
    bool builtin;
    bool query_row;   // Compiler-only foreach row: entity and named read-only component values
    struct param *query_source; // Its query parameter, for editor binding lookup
    bool is_local;    // `local`: belongs to this machine, not the match. Views are always local code.
    bool native_state; // A singleton with [Native] fields: each shard keeps those, and has the root's other fields
    struct decl *placement_of; // A private local storage specialization; values have the source component's type
    struct decl *local_placement; // The source component's local specialization, created only when used
    loc local_at;     // The `local` keyword
    bool is_scene;    // `scene Arena { ... }`: a DECL_COMPONENT whose entity is a loaded scene
    struct prefab_node *prefab_root;
    struct prefab_instance *prefab_checked; // Neutral authored analysis, including unused prefabs.
    bool is_sparse;   // [Sparse], or a tag made sparse to keep the archetypes within the limit (sparse_fallback): a presence byte and its lanes in every archetype it can reach, not an archetype of its own
    bool kept_previous; // A component some system's query binds `previous`: a tick keeps its pages from its start (previous_codegen.inc)
    bool sparse_fallback; // A tag Add or Remove names that would take the archetypes past the limit if it moved entities (derive_archetypes)
    bool visibility_optional; // Whole-component visibility needs an independent per-row presence byte on clients.
    bool named;       // The built-in Random, Depth and Cull: some code names it, so generated C has it
    int named_members; // Built-in Format: keep old generated enums unchanged until a new member is used.
    // A match component's or singleton's `local` fields are a declaration of
    // their own, its local part: a local one of the same kind and name, which
    // isn't in program.decls. A component's is kept for the match's entities
    // in a table of the local world (tide/attached.h), a row for each entity
    // something was written for; a singleton's is a local singleton.
    struct decl *local_part; // Its local fields, or NULL when it has none
    struct decl *part_of;    // A local part: the component or singleton it's of
    bool is_extern;   // `extern float Noise(float x);`: a DECL_FUNCTION written in C, with no body
    // `virtual` before a declaration with a body (a system, view, handler,
    // function, method, frag or vert) says another package can replace it, and
    // `override` before one replaces it, as in C#. An override is the
    // declaration of the same name and parameters (their types, with a
    // system's filters: what tells overloads apart), and takes its place while
    // compiling: in program.decls and the lists made of it (or its type's
    // `methods`), with its name, its namespace and its attributes, so the
    // schedule, every reference and generated C have the override where the
    // other was. What it replaced is in program.replaced: still checked for
    // errors, and nothing else.
    bool is_virtual;
    loc virtual_at;    // The `virtual` keyword
    bool is_override;
    loc override_at;   // The `override` keyword
    str override_name; // An override's name as written, which can be qualified: "Combat.Move", "Combat.Stats.Hurt"
    loc override_qual_at;     // ...where it starts; `at` is its last part
    struct decl *replaces;    // An override's: the declaration it took the place of
    struct decl *replaced_by; // What an override replaced: the override
    bool placed;              // An override that's in the place of what it replaces
    // The file whose namespace a declaration's name is in, and where its
    // attributes are written: its own (NULL), but for an override in place,
    // the file of what it replaced. Its code still reads names as its own
    // file does (`unit`).
    const struct unit *named_in;
    bool params_checked;      // A system, view or handler whose parameters were checked ahead of the others: a virtual one, or an override
    // `extern system Move(mut Position position, Time time);`: a DECL_SYSTEM written in C, with no body. C is
    // called for each run of rows the system's filters admit, with their components as arrays (tide/rows.h) and
    // the singletons it takes; to the schedule it's the system its signature says
    bool extern_system;
    const char *c_name; // Records: the C struct name. Extern functions and systems: the C function, from [NativeName] or the name.
    const char *gen_name; // Its name in generated C (Combat_Health for Combat.Health), which codegen gives every declaration once, before it writes any
    // Overloads, as in C#: functions that share a name, a type's methods that
    // do, and systems, views, handlers, frags and verts that do. Their
    // parameters tell them apart: their types in order, with a system's
    // filters, whatever their names, `mut` and defaults.
    bool shares_name;     // Another declaration of its kind has its name, where it's declared
    const char *c_suffix; // ...so its name in generated C goes on with its parameters' types: "_float_Weapon"
    const char *signature; // ...and messages and tools write it with them, as code names it: "Move(Position, with Player)"
    // Generics. A DECL_GENERIC's type parameters as written, `T` and `U` of `Max<T, U>`, and how to read it again
    // (parse_generic_instance): each instantiation is parsed anew from its tokens, a syntax tree of its own
    VEC(str) type_params;
    VEC(loc) type_param_at;
    VEC(type_rule) type_rules; // ...what its `where` says of them, as written
    VEC(int) param_rules;      // ...and as checked: each parameter's RULE_ bits
    void *generic_parser;
    VEC(struct decl *) generic_methods; // A struct's methods with type parameters of their own: DECL_GENERICs
    VEC(struct decl *) param_decls;     // ...each type parameter as one name, for tools: a DECL_ALIAS (type_param)
                                        // that no code finds, which every instantiation's own stands for
    struct decl *probe;                 // ...and, when nothing instantiates it, what checked its code (probe_generic)
    VEC(struct decl *) generic_instances; // ...each one made, found by its type arguments
    // An instantiation: the DECL_GENERIC it's of, its type arguments in the parameters' order, and for each of
    // them a DECL_ALIAS (type_param) that its code finds the parameter's name as, which no other code does
    struct decl *generic_of;
    VEC(type) type_args;
    VEC(struct decl *) type_arg_decls;
    const char *generic_name; // As tools and messages write it: "Max<float>"
    loc generic_at;           // The first call that made it, for messages
    int generic_depth;        // How many instantiations made it, one inside another (an endless chain stops)
    bool generic_placed;      // In program.decls: a call picked it, so it's checked and generated
    bool type_param;          // A type parameter's DECL_ALIAS, bound to alias_type; generic_of is the generic it's of
    int type_param_index;     // ...and which of its parameters it is
    bool generic_probe;       // An instantiation with every type parameter unknown (bound to the error type), which
                              // checks what of a generic nothing calls doesn't depend on them; never in the program
    int instance_step;        // A generic struct's instantiation: how far the checker has taken it (check.c, INSTANCE_)
    bool device_group;  // Devices, Keyboard, Mouse, Gamepad, Dpad, Touch, ...: records made of device values
    int leaves_count;   // ...how many
    VEC(int) instances; // ...where each place it has in the devices starts in program.device_leaves
    struct decl *array_of; // Records that are arrays of another, like Touchscreen.touches: the element
    int array_length;      // ...and how many
    int long_arrays;       // A struct: whether it holds an array of more than 4,096 elements (0 not worked out, 1 no, 2 yes: check.c, holds_long_array)
    skinned_kind skin_kind;
    struct decl *asset_ref_of; // Asset<T>: named static/skinned model identity, resolved without ownership on .Value
    bool asset_ref_geometry;   // ...Mesh<V> itself: the identity, or (id < 0) geometry the game made, in two hidden lists
    bool mesh_decoded;         // ...and Mesh<V>.Decode makes one: its adapter goes in the generated C
    bool grid_to_bytes;        // A grid type: cells.ToBytes() is called, so its helper and its cells' repair go in the generated C
    bool grid_from_bytes;      // ...Grid3<T>.FromBytes(bytes) is, the same
    type grid_from_bytes_result; // ...and what that gives: Grid3<T> fails IOError
    bool task_handle; // Task<T>/LocalTask<T>: shared operation identity, not an owned result
    bool task_local;
    type task_value; // The complete result, including optional/failure wrapping
    struct decl *task_origin; // A world-polymorphic creator, until its side is settled
    struct decl *worker_adapter; // Private async entry for a first-class worker call
    bool prioritized_handles;    // A worker: a call that gives a handle says its `priority:`, which its adapter takes last
    struct decl *task_result_store; // Private completed-result storage declaration
    bool handles_tasks; // Values of calls of this async function escape as handles
    unsigned task_access[2]; // Match/local operation registry: 1 read, 2 write
    type skin_vertex;
    struct decl *skin_contract;
    struct decl *skin_animations;
    struct decl *skin_skeleton;
    struct decl *skin_bones;
    VEC(skinned_member) skin_catalog;
    VEC(str) skin_sources; // Known original names, including names unavailable through dot access.
    int skin_metadata_status; // 0 unknown, 1 known; unavailable metadata is never a missing-member error.
    bool skin_inferred;

    // Components, singletons, inputs, records, structs and events
    VEC(field) fields;
    // Local, owned callable values and configured shader stages. Their stored
    // representation is ordinary typed data; no native code pointer is stored.
    bool callable;
    bool generated_callable;
    const char *callable_display;
    struct decl *call_dispatch;
    VEC(type) call_types; // Arguments, then the result.
    unsigned call_mut; // One bit per mutable argument; the result has none.
    VEC(struct decl *) call_targets;
    VEC(int) call_tags;
    VEC(int) call_capture_first;
    struct decl *binding_of;
    struct decl *binding_type;
    VEC(property *) properties; // Computed members; never part of stored state.
    int index; // Component bit / singleton index / event index / system order / list, map or grid number. Constants: 1 while checking, 2 once checked.
    int match_singleton_index; // Match-only ordinal: local singletons/attached fields do not affect seeding or simulation identity.
    int dims;  // Grids: 2 or 3
    bool resized;         // Lists: some code calls Resize, so generated C has its helper
    bool paths;           // Lists and maps: code reaches into an element's fields (`rows[i].x`), so generated C has the helpers that point at one
    bool is_set;          // Maps: a Set<K>, with no values
    struct decl *entry;   // Maps: the struct a foreach over the map gives, `Entry<K, V>`: fields key and value
    struct decl *optional; // Maps: the V? that Get gives, once something calls it
    struct decl *optional_of; // Structs: the T? this one keeps for a field, `int? target;`: its fields are the value and whether there is one
    struct decl *stored;      // A T?: the struct a field of it is kept as (optional_of), once a field is one
    bool tries;           // Maps: some code calls TryGet, so generated C has its helper
    bool tried_previous;  // ...or world.TryGetPrevious of it
    bool tried;           // Components: some code calls world.TryGet of it, so generated C has its helper
    bool world_set_used;  // Components: World.Set needs the owned-value/active-binding helper
    bool world_edit_used; // Components: world.Edit needs its helper, which finds an active binding or loads the row

    // Events
    bool world_event;        // Built-in events the engine sends to the world, never to an entity
    // `command(int slot) PickCard(mut Hand hand)`: a call of it submits its payload to the match, whose one
    // handler receives its sender. On the payload's type, an event of the command's name with a field for each
    // value it's called with, and on its handler, whose trigger is that type
    bool is_command;
    bool match_called; // On a command's type: match code calls it too, with no player and no network
    // On a command's handler: what its first parentheses hold, as written there. The command's own type, or for
    // an override, which has none, what it says the command it replaces is called with
    struct decl *written_payload;
    const struct decl *needs_target; // A handler that takes data from the entity the event is sent to, or NULL
    VEC(struct decl *) handlers;     // Its handlers, in the order they run
    VEC(struct decl *) listeners;    // A match event's local handlers (decl.listens), in the order they run
    // `Changed<Health.value>`, an event the engine records as a tick ends: the match component or singleton
    // whose field changed over the tick, and the field, through the structs it's in, outermost first
    struct decl *watches;
    VEC(const struct field *) watch_path;

    // Structs and components: their methods
    VEC(struct decl *) methods;
    struct decl *preparation; // A scene's prepare(...) block.
    struct decl *preparation_owner; // Its private lifecycle handler's scene.
    bool has_preparation_state;

    // Enums
    VEC(enum_member) members;
    str backing;    // `enum Voxel : byte`: the type it's stored as, or empty for int
    loc backing_at;
    const type_ref *backing_ref; // Authored enum backing type, including a qualified alias.
    int width;      // ...in bytes: 1 (byte), 2 (ushort) or 4 (int), once checked
    int numbered;   // Its members' numbers: 0 not worked out yet, 1 being worked out, 2 worked out (check_enum)

    // Methods and functions
    struct decl *owner;       // A method's struct or component; NULL for a function
    struct decl *placement_method; // Independently parsed body for a component method's local specialization
    bool body_checked; // Prevents repeated checks of lazily instantiated placement methods
    bool is_mut_method;       // `mut void Damage(...)`: it may change the fields
    property *accessor;       // A property's ordinary, inlineable getter or setter.
    bool is_operator;         // `Money operator +(Money a, Money b)`: in a struct, with no value of its own
    bool is_interpolate;      // `Angle Interpolate(Angle from, Angle to, float t)`: how views blend its type, no value of its own
    bool uses_this;           // A component's method that reads `this`, itself or through its other methods: it's given the entity
    struct param *owner_world; // Contextual `world` inside an attached component method.
    bool uses_owner_world; // Reads the receiver's world, directly or through implicit method calls.
    bool borrows_owner_world; // A caller needs world access through component bindings.
    loc this_at;              // ...where it first does
    struct decl *interpolate; // Structs and components: their Interpolate, if they have one
    bool snapped;             // Singletons: something calls .Snap() on it, so it counts its snaps
    bool shown;               // Values with fields, and lists: text shows one somewhere, so it has a text helper
    bool json_reads;          // Structs, enums, lists, maps and arrays: Json.Read reads one somewhere, so it has a reader
    bool json_writes;         // ...and Json.Write writes one, so it has a writer
    tok_kind op;              // An operator's: T_PLUS, T_EQ, ...; T_MINUS is negation with one parameter
    str return_type_name;     // "void" if it returns nothing. A constant's type.
    const type_ref *return_type_ref; // ...as written; NULL for what has none (a system)
    loc return_type_at;       // Its last part, if it's qualified
    loc return_type_qual_at;
    type return_type;
    str fails_name;           // `int Parse(string text) fails ParseError`: the error type, or empty
    const type_ref *fails_ref; // ...as written, or NULL
    loc fails_at;             // The `fails` keyword
    loc fails_type_at;        // The error type's last part
    loc fails_type_qual_at;
    type fails;               // The error type; TY_VOID if it can't fail
    type result;              // What a call gives: return_type, or `return_type fails E` (TY_FAILABLE)

    // Constants, and assets (whose value is their path, a constant text)
    struct expr *value; // A constant expression of its type (return_type)
    // Assets: the files the path resolved to, once checked (asset_files.h); NULL where it couldn't
    struct asset_value *asset;
    VEC(struct expr *) asset_paths; // Checked path literals, including an AnimationCatalog file list.
    int asset_kind;  // The asset_kind its type says, once checked (asset_files.h)
    bool server_asset; // Codegen-only membership in the retained simulation asset closure.
    double import_ms;  // How long reading its files took as it was checked, for a build's report (build_report.h)
    int asset_animation_index; // A singular Animation's checked source clip.
    // How its [Filter] and [Wrap] attributes say a texture of it is sampled, where a draw or a Sample that
    // names it doesn't say: 1 + the enum member's number, or 0 for none (declared_sampling)
    int sample_filter, sample_wrap;
    // [Raw] before it: its pixels are numbers as the file has them, with no alpha worked into them, which
    // only code the GPU runs reads, by its name (declared_raw)
    bool sample_raw;
    bool sample_linear; // [Linear]: sRGB storage read as linear light.
    // [Lossless] before a Texture asset: its pixels are packed exactly, never block-compressed (pack_item)
    bool lossless;
    // [LOD] before it: a mesh's levels of detail are made as the game is built, and its draws pick among them
    bool lod;
    float lod_multiplier; // [LOD(multiplier)]: positive finite error tolerance multiplier, default 1
    // [BlendShapes("jawOpen", "default*")] before a SkinnedMesh asset: the only shapes its import keeps, by name
    // patterns where * is any run of characters (blend_shapes_kept); none when the attribute names none
    bool blend_shapes_chosen;
    VEC(str) blend_shape_patterns;
    // [Parts("Body_LOD0", "Helmet*")] before a SkinnedMesh asset: the only parts (nodes holding meshes) its
    // import keeps, by the same patterns (part_kept)
    bool parts_chosen;
    VEC(str) part_patterns;
    bool asset_many; // A List or Map: a glob's matches, or the one file its path names

    // Systems, views, methods, functions, and an input's Sample
    VEC(param) params;
    stmt *body;
    loc body_at;
    stmt *sanitize; // An input's Sanitize() { ... }
    loc sanitize_at;
    stmt *predict; // An input's Predict() { ... }, on guessed ticks only
    loc predict_at;
    bool is_view;        // A view: a DECL_SYSTEM that runs once per frame, reads the world and draws.
    bool is_handler;     // An event handler: a DECL_SYSTEM that runs when its event is sent, `event(Hit hit) Name(...)`.
    struct decl *event;  // A handler's event
    struct decl *forgets; // A local handler of Forgotten: the match component or singleton whose local fields it hears go
    // A local handler of one of the match's events, `local event(Hit hit) ShowHit(...)`: it runs at the start of a
    // frame, for what the ticks since the last one sent, with the entity's components as the event's turn left them.
    // It's among its event's `listeners`, not its `handlers`, which the tick runs.
    bool listens;
    bool listens_verified; // ...once the server confirmed the tick: `local event(verified Hit hit)`
    bool embed_tap;        // ...made by tidec --embed, not written: what it hears goes to another program (tide/embed.h)
    bool per_entity;     // Runs once per matching entity, not once per tick.
    bool entity_local;   // Its entities are the local world's (views of local components)
    bool draws;          // A function that draws or uses the GUI, itself or through the functions it calls
    loc draws_at;        // ...where it first does
    bool plays;          // Plays sounds (Audio), itself or through the functions it calls: local code's
    loc plays_at;
    bool render_resources; // Uses local rendering handles, directly or through its calls
    bool reads_texture_size; // Frame-host metadata: not available to parallel loop workers
    loc render_resources_at;
    bool uses_io;         // Filesystem access, directly or through helpers: this machine's local state
    loc io_at;
    bool io_network;      // ...and what it first reaches is the network (Web.Fetch), for the message
    bool uses_fetch;      // Awaits Web.Fetch itself: its task's frame keeps the fetch's ticket
    unsigned awaits_store; // Awaits Storage.Load (1) or Storage.List (2) itself: its frame keeps the request and answer
    bool uses_gpu_read;   // Awaits a GPU list's Read or ReadCount itself: its task's frame keeps the read's ticket
    bool steers;          // Reads what moves the GUI's focus (the arrows, the d-pad, the left stick), directly or through
                          // helpers: a view that does plays with them, so they don't start moving the focus
    bool frame_time;      // Reads Frame.dt, directly or through helpers: this machine's local state has it
    loc frame_time_at;
    bool rolls;           // Rolls with Random.NextInt and the like, directly or through helpers: it's handed a generator
    loc rolls_at;
    bool reads_seed;      // Reads Random.seed, directly or through helpers: a function is handed the match's seed
    bool reads_tweaks;    // Reads a tweak in a dev build (BIND_TWEAK), directly or through helpers: a function is handed them
    loc reads_seed_at;
    bool frame_devices;  // ...and whether that's reading this frame's Devices, not drawing
    bool frame_cursor;   // ...or using its cursor: Cursor.Lock and Cursor.locked
    bool takes_action;   // A function whose last parameter is an Action: inlined where it's called
    bool borrows_queries; // A synchronous helper whose query parameters borrow its callers' selections
    bool borrows_asset_collections; // CPU-only resource collections (owned or borrowed), propagated through helpers
    bool calls_c;        // Code that calls an extern function, itself or through others: its calls run in order
    bool reaches_extern; // ...of which a game's own extern C, which could reach a value its caller lends (calls_c
                         // also marks the engine's resource and I/O builtins, which only need their order kept)
    bool c_self_indirect; // Private CPU ABI for a proven read-only aggregate method receiver
    bool writes_text;    // A system that writes text, lists or grids into its world: its heap, which one system changes at a time
    loc writes_text_at;  // ...where it first does
    // ...and whose they are: components, singletons and events that hold some, and NULL for the match's own
    // (note_heap_owner in check.c). A function's or method's: what it sends, spawns or adds holding some.
    VEC(struct decl *) heap_owners;
    // A system's: whether its own code sets visibility groups' audiences (Visibility.Set(group, audience)), which in
    // runs on threads its rows log for its `done` to set in its entities' order (VISIBILITY_LOGGED); and whether
    // anything else of it changes the match's own heap (a NULL owner above), which keeps its rows in order
    bool sets_groups;
    bool match_heap_written;
    bool writes_text_at_logged; // writes_text_at is a logged Set's, which keeps nothing in order: the next write's goes there
    // A component's, singleton's or event's: the id of the heap its text, lists and grids are in, 0 for the
    // match's own (assign_heaps in check.c), and whether C can write it, which keeps it there
    uint16_t heap_id;
    bool c_written;
    bool heap_runs;      // ...and a system changes it in runs, each run's blocks in a heap of its own (system_heap_runs)
    // A per-entity system that changes singletons only in statements nothing of its rows reads back: its rows
    // go to threads, and those statements run from a log in the rows' order (codegen.c, gather_codegen.inc;
    // set by analyze_parallelism)
    bool gathers;
    bool gathers_little; // ...or would, but adding is most of what its rows do: it stays in order (system_one_thread says so)
    bool spawns;         // A system that spawns or loads scenes: entity IDs are handed out in order
    bool starts_tasks;   // Code that starts tasks, calling an async function without await: they're the world's, in order
    loc starts_at;       // ...where it first does
    const char *starts_what; // ...and for a function or method, which starts them as the code that calls it would (itself
                             // or through the functions and methods it calls), what, for messages: "starts 'Countdown'"

    // Async functions and handlers: they run as tasks, which can wait
    bool is_async;       // `async`
    bool is_worker;      // `local worker`: owned calculation, awaited by local tasks
    bool uses_workers;   // Awaits a worker, directly or in an awaited task
    loc worker_at;
    // Build code (docs/spec.md, Build code): a `build` function runs only while the game builds. An asset or a
    // constant made by code has a function of its own (build_fn), which tidec makes from its body or its value:
    // `void <name>(mut T <name>)`, T its editable form. Its result (built) is what the game is built with.
    bool is_build;        // `build`, or a function tidec made for an asset's or a constant's code
    loc build_at;         // ...the word, or the declaration it was made for
    struct decl *build_fn;    // An asset or a constant: the function that makes its value, or NULL
    struct decl *build_owner; // That function: the asset or constant it makes
    struct build_value *built; // An asset or a constant: what its code made, once it has run (build_code.h)
    // A list constant written out, `const List<int> QUAD = [0, 1, 2];`, directly or through the constant it names: its
    // [a, b, c], whose elements C and the GPU read where it's indexed (no list is made for `QUAD[i]` or `QUAD.count`),
    // and the array type of as many (`int[3]`; TY_ERROR for an empty list), which they index it as.
    struct expr *list_literal;
    type list_array;
    // Purity (compiler/src/purity.c, docs/spec.md, Pure functions): a function or method with code is pure when
    // its result comes from its arguments alone and running it leaves nothing changed. Worked out once every
    // body is checked (infer_purity); `impure_why` says the first thing that keeps it from being pure
    // ("rolls with Random"), `impure_at` where, and `impure_through` the function it calls there that isn't,
    // when that's why.
    bool pure;
    const char *impure_why;
    loc impure_at;
    const struct decl *impure_through;
    // `cached float4 Eyepiece(...)`: called again with equal arguments, it gives the result it remembers
    // (cached_codegen.inc). Only a pure function's can be.
    bool is_cached;
    loc cached_at;
    // `dev command GiveAmmo { ... }`: only in a dev build (codegen_options.dev); code without it can't use it
    bool is_dev;
    loc dev_at;
    const struct decl *written_in; // A lambda's function: the declaration whose code it's written in
    // `tweak float KickUp = 0.00012;`: a DECL_CONST whose value a .tweaks file can change (its value, then, is the file's).
    // A dev build reads it from the match's TideTweaks (BIND_TWEAK), which a tweak's change goes through
    bool is_tweak;
    loc tweak_at;
    // A dev build's TideSetField (inspect_prelude): its handler's body is the generated C's, tide_inspect_apply
    bool inspect_set;
    struct expr *code_value; // ...the value the code gives it, where a .tweaks file gives another (then `value`)
    loc tweaked_at;          // ...and where, at its name
    const char *tweaked_text; // ...and its value there, as the file writes it
    const char *tweaked_file; // ...in this .tweaks file, absolute
    const struct decl *tweak_owner; // A tweak field's type: `component Gun { tweak float kick = 0.1; }`, read as gun.kick
    VEC(struct decl *) tweaks;      // ...and a type's tweak fields, which are tweaks in a namespace of its name, Gun.kick
    bool is_audio;       // `audio Name(mut Samples samples, ...)`: a DECL_FUNCTION the audio thread runs once a block
    int audio_state;     // ...the parameter that's its state (`mut`, kept between blocks), or -1
    int audio_knobs;     // ...and the one that's its knobs (read-only, a copy the frame gave), or -1
    bool makes_text;     // Makes text, a list, a map, a set or reads a grid, itself: scratch memory, which the audio thread has none of
    loc makes_text_at;
    loc async_at;        // The `async` keyword
    int task_side;       // An async function's world, from what it does: TASK_EITHER, TASK_MATCH or TASK_LOCAL
    loc task_side_at;    // ...where it first decides
    bool task_root;      // Something starts it without await: its tasks have a table of their own
    bool runs_in[2];     // Worlds it runs in, the match's ([0]) and the local one ([1]): codegen makes each
                         // ...and for a function or method that starts tasks, the worlds its callers run in
    VEC(struct decl *) awaits;  // Async functions it awaits, once each: their frames are in its own
    VEC(loc) await_at;          // ...and where it first awaits each
    VEC(struct decl *) callees; // Functions it calls, once each
    VEC(loc) callee_at;         // ...and where it first calls each
    uint64_t device_uses[DEVICE_WORDS]; // Device values it reads through parameters, a bit per device leaf
    loc position_at;     // ...where it first reads a position in the window that way (the mouse's, a touch's)
    const char *position_what; // ...whose: "the mouse's position"
    VEC(world_use) world_uses; // Query reads and World access, by component: query declaration order, then first body use
    // The components its queries bind `previous`: read as the tick started, from pages the tick keeps, so they're
    // no access of the schedule's (parallel.c) and never among world_uses; tools say them apart
    VEC(struct decl *) previous_reads;
    loc previous_read_at; // ...and where its World first reads one (GetPrevious), itself or through a function: local code and tasks can't
    // A function or method that takes the World: what it reaches through it, itself and through the
    // functions it passes it on to (its world_uses, once every body is checked), says which worlds it's
    // handed in generated C: the match's (`tide_w`, which it changes if it sets), this machine's (`tide_l`)
    bool world_match;
    bool world_local;
    bool world_sets;
    // A function or method that sends, spawns or changes entities, itself or through the functions and
    // methods it calls, does it as the code that calls it would: in the match ([0]) or on this machine
    // ([1]). Nothing is wrong with it by itself: a call from code that couldn't do it is (check_acts).
    // In generated C it's handed that world, and the scene its spawns join.
    bool acts[2];
    loc acts_at[2];           // ...where it first does: the Send itself, or the call of what does
    const char *acts_what[2]; // ...and what, for messages: "sends 'Hit'"
    bool acts_spawn[2];       // ...a Spawn among it: its entities join the scene of the entity its caller runs for
    bool acts_text;           // ...and what it sends, spawns or adds in the match holds text or lists: the match's heap
    comp_mask need_mask; // Components an entity must have (access and `with`).
    comp_mask without_mask;
    // A view's `verified` parameters and filters name the world the server has
    // confirmed. With components of both worlds, it runs for the entities of
    // the world views draw that are in the confirmed one too, with these there
    // (verified_join). With `verified` components only, it runs for the
    // confirmed world's entities, and need_mask and without_mask are theirs
    // (verified_entities).
    comp_mask verified_need;
    comp_mask verified_without;
    bool verified_join;
    bool verified_entities;
    bool takes_verified; // Some parameter of it is `verified`, a singleton's too: it needs a confirmed world to run
    int ownership;       // OWNERSHIP_WITH or OWNERSHIP_WITHOUT: a view's or listener's ownership filter
    // `with scene`/`without scene` filters: the scenes whose entities it takes, and those it doesn't
    VEC(struct decl *) in_scenes;
    VEC(struct decl *) out_scenes;
    comp_mask query_fields; // Attached local fields reached through queries, including synchronous callees
    comp_mask query_mut_fields; // Query field references that can change a caller's readonly local-field borrow
    VEC(struct decl *) after; // Systems or views that must run first ([After], and [Before] on them)
    struct decl *order_enum; // [Stage]: the enum whose declaration order defines the phases
    const enum_member *order_member;
    int order_offset; // Position within the phase, not added to the enum's value
    loc order_at;
    // A command's ordering: [Channel(Channels.Uploads)], a channel of the
    // game's, numbered from 1 in program.channels (0 is the default
    // channel), or [Unordered], no order at all (TIDE_COMMAND_UNORDERED)
    struct decl *channel_enum;
    const enum_member *channel_member;
    uint32_t channel;
    bool unordered;
    loc channel_at;

    // Systems in the tick, from analyze_parallelism
    VEC(system_wait) waits;       // Earlier systems it must wait for: every one that's its own, and the first few through others
    int waits_unlisted;           // ...and how many more it waits for through others
    VEC(struct decl *) alongside; // Systems it can run at the same time as: the first few
    int alongside_count;          // ...and how many there are
    int stage;                    // 1 + the deepest stage it waits for; 0 before the analysis

    // Frags and verts (DECL_SHADER), and the functions they call
    bool is_frag;                 // A frag; else a vert, or a kernel (is_compute)
    bool is_compute;              // `compute Name(...)`: a kernel, code GPU.Run runs over a size, tied to no draw
    int group[3];                 // A kernel's invocations a group along each axis ([Group(x, y, z)]): 64, 1, 1 when it says none
    bool barrier;                 // A kernel that calls GPU.Barrier(): every invocation of a group runs its body
    // A kernel's GPU lists it Adds to, by the field that names each, once each, itself or through functions it calls;
    // a function's of the structs it's given
    VEC(const field *) adds;
    VEC(const field *) atomics;   // ...and those it calls atomics on (GPUList<int>)
    VEC(const field *) gpu_writes; // ...and every one it writes
    bool cutout;                  // A frag that says how much of its pixel it covers (this.Cutout or this.Coverage): drawn with alpha to coverage
    bool raw_coverage;            // ...with this.Coverage(share): the share as given, not sharpened
    bool writes_depth;            // A frag explicitly replaces its rasterized depth
    bool pixel_front;             // A frag reads this.front
    bool pixel_world;             // A frag reads this.world: pass the world position from its vertices
    bool world_normal;            // A frag or a vert calls instance.Normal: a frag's is handed the matrix normals go through
    int outputs;                  // A frag: the colors it writes, its `out Color` parameters, which go to a target's color images in that order
    struct param *place;          // A vert: its `out float4`, where it puts its vertex itself, in the engine's place; NULL when the engine does
    VEC(shader_sample) samples;   // The grids it samples, once each
    int gpu_state;                // Code checked for the GPU: 1 while it is, 2 once it fits, 3 if it doesn't
    // Grid-reading or GPU-sampling helpers. Grid readers reachable from local
    // workers also have CPU bodies; actual GPU sampling remains GPU-only.
    bool gpu_only;
    bool worker_cpu; // Reachable from a local worker: grid-reading helpers also have CPU bodies.
    bool preparation_cpu; // Synchronous preparation helper chains have cancellation safe points.
    bool loads_scenes;
    unsigned preparation_reads; // Match/local scene metadata, propagated through helpers.
    VEC(struct decl *) sent_events; // Preparation restrictions include synchronous event handlers.
    bool task_cpu; // Reachable synchronous helper of async code: cooperative task stop checks.
    bool gpu_sampling; // Samples GPU resources, directly or transitively; never worker CPU code.
    loc gpu_only_at;
    type_kind gpu_only_reads;     // ...what it reads there: TY_GRID for a grid it takes, or the type it samples
    VEC(const struct decl *) gpu_data; // A function the GPU runs: the assets whose list or grid it reads the numbers of by name, in what it calls too
    VEC(function_sample) gpu_samples;  // ...and the textures it samples, its parameters' and assets', in what it calls too
    bool *self_reads, *self_local_reads; // A method of a type that holds a list, in code the GPU runs: the fields it reads of its receiver
    VEC(struct decl *) bound;     // Views: components and singletons the frags and verts of its mesh draw calls read, which it doesn't take itself
} decl;

struct property {
    str name;
    loc at;
    loc end;
    const type_ref *type_ref;
    decl *owner;
    decl *get;
    decl *set;
};

// ---------------------------------------------------------------------------
// Expressions

typedef enum expr_kind {
    E_INT,
    E_FLOAT,
    E_BOOL,
    E_STRING,  // "text"; `text` holds it without the quotes, escapes as written
    E_NAME,
    E_MEMBER,
    E_CALL,    // name(args): float3(...), Spawn(...)
    E_METHOD,  // object.name(args): e.Add(...)
    E_BINARY,
    E_UNARY,
    E_LITERAL, // Transform { position = ... }
    E_CONDITIONAL, // cond ? lhs : rhs
    E_SWITCH,      // object switch { inits[i].value => args[i] }; NULL label is the final '_'
    E_INTERP,  // $"score {score}": `parts` around the values in `args`, each with its format
    E_INDEX,   // object[lhs]: a list's element
    E_LIST,    // [a, b, c]: a list of `args`, whose type comes from where it goes
    E_THIS,    // this: the entity the code runs for, or the pixel in a frag
    E_DEFAULT, // `default`: the default value of the type where it goes
    E_NULL,    // `null`: the nothing of the T? where it goes
    E_COALESCE,  // lhs ?? rhs: lhs's value, or rhs when it failed or is nothing
    E_IS,        // lhs is Type name: whether lhs holds a value (or error) of that type, which `binding` names
    E_TRY,       // try lhs: lhs's value, or its error passed on to the caller
    E_DEFAULTED, // lhs!: lhs's value, or its type's default when it failed or is nothing
    E_AWAIT,     // await lhs: an async call's value once it's done, or Wait.Ticks(n) and the like
    E_STEP,      // ++lhs, lhs++, --lhs, lhs--: lhs goes up or down by 1, and its value after (or, `postfix`, before) is the expression's
    E_HAS,       // T has float3 normal: whether type `name` has a field `pattern_field` of type `pattern_ref`, a constant
} expr_kind;

// What `x is ...` looks for.
typedef enum is_pattern {
    IS_VALUE,  // is int score: the value
    IS_ERROR,  // is ParseError why: the error
    IS_MEMBER, // is ParseError.Empty: that error, one of an enum's members (enum_member)
} is_pattern;

// What an expression does with a GPU list or a kernel (expr.gpu): docs/spec.md, Compute on the GPU.
typedef enum gpu_op {
    GPU_NONE,
    GPU_COUNT,       // list.count, on the GPU
    GPU_CAPACITY,    // list.capacity
    GPU_REVISION,    // list.contentRevision, on the CPU
    GPU_INDEX,       // list[i], on the GPU; an assignment's target in a kernel writes it
    GPU_MAKE,        // GPUList<T>(capacity)
    GPU_RESIZE,      // list.Resize(capacity)
    GPU_DISPOSE,     // list.Dispose()
    GPU_SET,         // list.Set(items): in the frame's draw list
    GPU_CLEAR,       // list.Clear()
    GPU_SET_COUNT,   // list.SetCount(n)
    GPU_READ,        // await list.Read()
    GPU_READ_COUNT,  // await list.ReadCount()
    GPU_TARGET_READ, // await target.Read()
    GPU_ADD,         // list.Add(v), in a kernel: in invocation order
    GPU_ATOMIC,      // list.AtomicAdd(i, v) and the rest, on a GPUList<int>; `name` says which
    GPU_SHARED_ATOMIC, // ...on an element of a kernel's `shared int[N]`
    GPU_RUN,         // GPU.Run(kernel, over[, values])
    GPU_BARRIER,     // GPU.Barrier()
    GPU_IMAGE_INDEX, // A sampled volume's exact cell, or a kernel's image-store place
} gpu_op;

typedef enum builtin_call {
    CALL_NONE,
    CALL_CONSTRUCT, // float3(...), int(...), quaternion(...), float4x4(...), and an enum's Card(number)
    CALL_ENUM_COUNT, // Enum.Count(): the number of declared members, a compile-time int
    CALL_BUILTIN,   // Math.Dot(...), quaternion.AxisAngle(...): calls c_callee
    CALL_DRAW,      // Draw.Circle(...): calls c_callee with the view's draw list first
    CALL_AUDIO,     // Audio.Play(...): calls c_callee with the frame's audio list first (tide_l->tide_audio)
    CALL_EFFECT,    // Lowpass(knobs): an `audio` declaration as an Effect value, with its knobs copied in
    CALL_SPAWN,
    CALL_ADD,
    CALL_REMOVE,
    CALL_DESTROY,
    CALL_PARENT,    // entity.SetParent(parent[, worldPositionStays]): a checked deferred hierarchy change
    CALL_TRANSFORM, // world.LocalToWorld(entity): explicit reads of ancestor transforms
    CALL_METHOD,    // stats.IsDead(), or IsDead() inside another of Stats' methods
    CALL_FUNCTION,  // Heal(unit.stats, 5), or Combat.Heal(...)
    CALL_SEND,      // Send(RoundOver { ... }), or target.Send(Hit { ... }): type_decl is the event
    CALL_LOAD,      // Scene.Load(Arena { ... }): a spawn whose entity is its own scene; type_decl is the scene
    CALL_UNLOAD,    // Scene.Unload(scene)
    CALL_IS_PREPARED, // Scene.IsPrepared(scene[, player])
    CALL_SESSION,   // Session.Start, Open, Close, Kick, Ban and the rest: `name` says which; type_decl is Start's scene
    CALL_CLIPBOARD, // Clipboard.Copy(text)
    CALL_QUIT,      // Application.Quit()
    CALL_SNAP,      // entity.Snap(), singleton.Snap() or field.Snap(): views draw it as it is this tick; type_decl is a singleton's
    CALL_GUI,       // GUI.Button(...), GUILayout.Horizontal() { ... }: calls c_callee with the GUI first
    CALL_ACTION,    // content(): runs the Action its function was given
    CALL_TEXT,      // name.Contains(...), text's methods: calls c_callee with the text first
    CALL_WORLD,     // world.Get<Health>(e), Has and Set, the World's methods: `name` says which; type_decl is the component
    CALL_LIST,      // items.Add(...), a list's methods: `name` says which
    CALL_MAP,       // scores.Has(k), a map's or a set's methods: `name` says which; type_decl is the map
    CALL_WAIT,      // Wait.Ticks(n), Wait.Seconds(s) and Wait.Frames(n), awaited: `name` says which
    CALL_TASK,      // A shared task handle's Cancel() or completion query
    CALL_GRID,      // cells.Clear(), a grid's methods: `name` says which; type_decl is the grid
    CALL_NEW_GRID,  // Grid2(1024, 1024) or Grid3(...): a grid with that size (0: open), whose type comes from where it goes
    CALL_NEW_MESH,  // Mesh(vertices, indices): a static mesh of the game's own lists, copied
    CALL_MESH_DECODE, // Mesh<V>.Decode(bytes): a static mesh read from a file's bytes; type_decl is the Mesh<V>
    CALL_FONT_DECODE, // Font.Decode(bytes): a font file's bytes read into this machine's registry
    CALL_WRITE_DEPTH, // this.WriteDepth(value), a frag statement
    CALL_DISCARD,   // this.Discard(), in a frag: the pixel isn't drawn
    CALL_DERIVATIVE, // this.Ddx(v), this.Ddy(v) and this.Fwidth(v), in a frag: how fast v changes across a pixel; `name` says which
    CALL_COVER,     // this.Cutout(alpha) and this.Coverage(share), in a frag: how much of the pixel it covers; `name` says which
    CALL_NORMAL,    // instance.Normal(normal), in a frag or a vert: the mesh's normal as it is in the world
    CALL_SKINNED,   // Deterministic model lookup, sampling and pose operations.
    CALL_RANDOM,    // random.NextInt(6), a Random's methods: calls c_callee with the generator's address first
    CALL_ROLL,      // Random.NextInt(6), on the type: calls c_callee with the generator its code was handed
    CALL_JSON,      // Json.Read<T>(text), Json.Write(value), string.FromBytes(bytes) and int.TryParse(text, out value):
                    // calls c_callee with its arguments as values, text a tide_str, and an `out` one by address
    CALL_VISIBILITY, // Shared audience groups and typed whole-component restrictions.
    CALL_GRID_BYTES, // cells.ToBytes() and Grid3<T>.FromBytes(bytes): `name` says which; type_decl is the grid. They only read
    CALL_ENUM_VALUES, // Enum.Values(): an array of every declared member, in declaration order; its type is that array
} builtin_call;

// (VISIBILITY_STORAGE: a call of the server's store, Storage.Save and its kin, which takes the world the same way)
// VISIBILITY_LOGGED: a group's audience set in a per-entity system's own code, which its rows log in runs on threads
// (sets_groups)
enum { VISIBILITY_RECEIVER = 1, VISIBILITY_MUT = 2, VISIBILITY_WORLD = 4, VISIBILITY_COMPONENT = 8, VISIBILITY_STORAGE = 16,
       VISIBILITY_LOGGED = 32 };

// What a GUI call needs besides its arguments, and which form of a draw
// setting a call is (expr.gui).
enum {
    GUI_ID = 1,        // A widget ID, from where it's called
    GUI_CONTAINER = 2, // A block after the call: GUILayout.Vertical() { ... }
    GUI_SKIPS = 4,     // A container whose block doesn't always run: it returns -1 then
    DRAW_BLOCK = 8,    // A draw setting around a block, which puts back what it found: Draw.Blend(...) { ... }
    DRAW_SET = 16,     // ...and its other form, for the draws that follow, which takes no block: Draw.SetBlend(...)
    GUI_KEY = 32,      // A keyed scope uses its source site without occurrence counting
    GUI_DRAW = 64,     // Draw calls in this block record into the GUI's list
    GUI_SCROLL = 128,  // A scroll offset is staged across the block, then checked-written back
};

// How a constructor call builds its value.
typedef enum ctor_form {
    CTOR_SCALAR,         // float(x), int(x)
    CTOR_SPLAT,          // float3(1): every component the same
    CTOR_CONVERT,        // float3(int3), int3(float3)
    CTOR_COMPONENTS,     // float4(v.xy, 1, 2): components from scalars and vectors
    CTOR_QUAT_FROM_F4,   // quaternion(float4)
    CTOR_QUAT_FROM_MAT,  // quaternion(float3x3)
    CTOR_MAT_COLUMNS,    // float3x3(c0, c1, c2)
    CTOR_MAT_SCALARS,    // float2x2(m00, m01, m10, m11), row by row
    CTOR_MAT_FROM_QUAT,  // float3x3(quaternion)
    CTOR_MAT_FROM_ROT_T, // float4x4(float3x3 rotation, float3 translation)
    CTOR_PLAYER,         // PlayerID(index)
    CTOR_COLOR,          // Color(v.xy, b): 3 or 4 components from scalars and vectors; alpha 1 for 3
    CTOR_RECT,           // Rect(x, y, width, height)
    CTOR_ENUM,           // Card(number), Combat.Stance(number): the enum's value with that number; type_decl is the enum
    CTOR_CHAR,           // char(number): the character with that code point, or '\0' for a number none has
} ctor_form;

typedef enum binding_kind {
    BIND_NONE,
    BIND_PARAM,
    BIND_LOCAL,
    BIND_TYPE,  // A component or event name used as a value: Spawn(Player), Send(RoundOver).
    BIND_FIELD, // A field of the input, named directly inside its Sample or Sanitize.
    BIND_NAMESPACE, // `Combat` in Combat.Health
    BIND_DEVICES,   // `Devices`: this machine's devices, in views and the input's Sample
    BIND_CONST,     // A constant, MAX_HEALTH or Combat.MAX_HEALTH: `constant` is it
    BIND_TWEAK,     // A tweak, in a dev build's code that runs: read from the match's TideTweaks or this machine's copy; `constant` is it
    BIND_SHADER,    // A frag or vert named at mesh draw: `type_decl` is it
    BIND_ASSET,     // An asset, hero or Art.hero: `constant` is its declaration, read as a value of its type
} binding_kind;

typedef enum input_edge {
    EDGE_NONE,
    EDGE_DOWN, // input.jump.down: true now, false last tick
    EDGE_UP,   // input.jump.up: false now, true last tick
} input_edge;

typedef struct field_init {
    str name;
    loc at;
    expr *value;
    field *field;
} field_init;

typedef struct prefab_node {
    str name, base;
    loc at;
    const unit *unit;
    loc base_at, base_qual_at;
    decl *base_decl;
    VEC(expr *) components;
    VEC(struct prefab_node *) children;
} prefab_node;

typedef struct prefab_entity {
    str path;
    int parent;
    expr *spawn;
} prefab_entity;

typedef struct prefab_instance {
    decl *declaration;
    int index;
    bool load;
    VEC(prefab_entity) entities;
    VEC(expr *) overrides;
} prefab_instance;

struct expr {
    uint32_t causal_site;
    expr_kind kind;
    loc at;
    const unit *authored_unit; // A copied prefab value keeps its source namespace.
    str prefab_scope;          // Its source prefab instance's root path.
    int prefab_entity;         // Authored entity reference, when prefab_reference is set.
    bool prefab_reference;
    bool prechecked;           // Checked already, to pick what takes it: checking it again gives its type
    bool shared_place; // A property compound operation reuses this receiver path.
    bool pure_seen;    // merge_pure_calls has been here: a node two places hold is gone through once
    prefab_instance *prefab;
    loc end; // E_SWITCH: just past its closing brace, for editor spans
    type type;
    bool lambda;
    VEC(param) lambda_params;
    struct expr *lambda_body;
    struct expr *binding_value; // A draw's named shader binding, before BIND_SHADER.
    bool binding_object;
    bool callable_reference;
    struct expr *callable_source; // Authored function reference, retained for editor navigation.
    struct expr *callable_receiver; // The authored receiver of a lowered callable invocation.

    // E_INT, E_FLOAT. int_value is a case label's value too, worked out by the checker.
    str text;
    int64_t int_value;
    float float_value; // E_FLOAT with is_degrees: the converted, single-precision radians
    bool is_double; // E_FLOAT with a d/D suffix; unsuffixed literals remain float
    bool is_degrees;  // E_FLOAT: a deg suffix; text keeps the source spelling for editors
    bool is_long; // E_INT: a long literal (an L suffix, or a value past int's range)
    bool is_char; // E_INT: a char literal, 'a', whose value is its code point

    // E_BOOL
    bool bool_value;

    // E_NAME, and the callee/method name for E_CALL/E_METHOD
    str name;
    binding_kind bind;
    param *param;       // BIND_PARAM
    stmt *local;        // BIND_LOCAL: the S_VAR declaring it
    decl *type_decl;    // BIND_TYPE, E_LITERAL's type, CALL_SEND's event, and CTOR_ENUM's enum
    decl *type_alias;   // The authored alias, separate from its canonical type declaration.
    decl *constant;     // BIND_CONST, on an E_NAME or E_MEMBER
    bool asset_reference; // BIND_ASSET converted to its checked persistent reference
    bool asset_ref_value; // .Value on a checked static/skinned model Asset<T>

    // E_MEMBER, E_METHOD
    expr *object;
    str member;
    field *field;          // Field of a component, singleton, input or record; BIND_FIELD's field.
    field *snapped_field;  // CALL_SNAP of one field, `f.since.Snap()`: that field (type_decl is its component or singleton)
    property *property;    // Source member, including after lowering its read to a getter call.
    input_edge edge;       // .down / .up on an input field.
    int swizzle_len;       // Vector swizzle: number of components (0 if not a swizzle).
    int swizzle[4];        // Component indices: 0..3 for x, y, z, w.
    const char *c_constant; // Static member such as quaternion.identity, as C.
    const enum_member *enum_member; // Page.Title: the member (type_decl is its enum)
    bool enum_shorthand;   // .Title: object is an implicit enum type, supplied by the expected type
    bool typed_text;       // keyboard.text: what was typed, which C keeps as code points
    bool local_field;      // box.verts: a local field of a match component or singleton, in its local part (`field` is that one's)
    bool raw_sampled;      // A [Raw] Texture asset's name as the object of a Sample, which is the one place it goes
    bool role_noted;       // ...and that it's among the role's uses already (check.c, note_role_use): once each
    // An image origin note_image_place made for an `out` or `mut` argument (check.c): what the callee assigns its
    // parameter, `param` (NULL where that can't be seen: C's, a built-in's, a function value's, an override's, with
    // `method` the function where there is one, for a message)
    bool image_place;
    bool target_colors;    // target.colors: a render target's color images, of which an index reads one (target.colors[1])
                           // ...and cube.faces: a Cubemap's faces, of which an index is one as a RenderTarget (cube.faces[2])
    // await target.Read<T>(image), await target.ReadDepth() (GPU_TARGET_READ): which color image, from 0, and as what
    // (tide/draw.h's tide_target_read: 0 Color, 1 float, 2 float2, 3 float4, 4 int, 5 the depth)
    uint8_t read_image, read_kind;
    // ...of a part (its last two arguments: the first pixel, and how many along each axis), and of a Texture3D's cells
    bool read_part, read_volume;

    // A call of a command, `PickCard(0)` or `fighter.PickCard(0)`: a CALL_SEND whose one argument is the payload
    // the checker made of what was written (`written`), and whose event is the command
    bool command_call;
    // ...with no entity named, in code that runs for an entity of the match: that one, where the command's code
    // takes an entity (decl.needs_target)
    bool implicit_target;
    struct decl *command_value; // E_LITERAL: the payload a command's call makes, of this command's type
    struct expr *command_namespace; // `Shop` of `Shop.Buy(1)`, a command's call written with its namespace (an E_CALL)
    bool payload_value;         // E_MEMBER: a value a command's code reads by name, `slot`, of its payload

    // E_CALL, E_METHOD
    VEC(expr *) args;
    // Arguments written with their parameter's name, `crit: true`, and
    // parameters a call leaves out for their defaults. The parser leaves
    // `args` as written. Where a call names arguments or leaves some out, the
    // checker makes `args` what each parameter gets, in the parameters' order
    // (a parameter's own default where the call wrote nothing, the same
    // expression at every such call), and keeps what was written in `written`.
    VEC(str) arg_names;   // Each argument's name as written, empty for one without; no items when none has one
    VEC(loc) arg_name_at;
    bool settled;         // `args` is in the parameters' order, defaults filled in: `written` has what the call wrote
    VEC(expr *) written;  // The arguments as written, for a settled call (none, when it wrote none)
    VEC(int) arg_order;   // Named arguments out of the parameters' order: each written argument's place in `args`, in the order written, which they're worked out in
    bool names_taken;     // The checker matched the names to parameters; it refuses names on calls that take none
    builtin_call call;
    ctor_form ctor;         // CALL_CONSTRUCT; CTOR_ENUM even where the checker refused the conversion
    const char *c_callee;   // CALL_BUILTIN
    const char *c_pack;     // ...and the function that makes the one value it takes of its arguments, or NULL
    VEC(type) arg_want;     // CALL_BUILTIN, CALL_METHOD and CALL_FUNCTION: the type each argument converts to.
    struct decl *method;    // CALL_METHOD and CALL_FUNCTION: the method or function called
    bool task_start_value; // This async/worker call returns a started task handle
    struct expr *task_source; // Authored engine awaitable before private async lowering
    bool task_completion; // A Task.isRunning/isCompleted/isCancelled property
    comp_mask spawn_mask; // CALL_SPAWN: components the new entity has.
    int spawn_archetype;  // CALL_SPAWN: index into the archetype list.
    bool world_previous;  // CALL_WORLD: world.GetPrevious, TryGetPrevious, HasPrevious: `name` is Get, TryGet or Has, of the tick's start (previous_codegen.inc)
    bool local_world;     // CALL_SPAWN, CALL_ADD, CALL_REMOVE, CALL_DESTROY and CALL_SEND: in the local world
    bool placement_local; // `local Spawn(...)`: explicit machine-local placement; on `Scene`, `local Scene.Load(...)`
    bool switches_scene;  // CALL_LOAD: Scene.Switch, which unloads its world's scenes first
    struct stmt *compare[2]; // CALL_LIST Sort: the two elements its block compares, as read-only locals of the block
    // CALL_WORLD Edit, `world.Edit<Party>(id, party) { ... }`: the block's binding, the entity's component itself, as a
    // `mut` component parameter is (param.edit), which the block's end puts back (gen_world_edit)
    struct param *edit_binding;
    struct stmt *step;    // E_STEP: the assignment it makes, `lhs += 1`, which is all of it when it's a statement
    bool postfix;         // ...written after its variable: the value is what the variable held before
    const char *hoisted;  // Spawns, and calls, units and operators that keep their order: the temporary codegen ran it into, before the statement
    bool kept;            // ...or any value read before a call that writes: `hoisted` is its copy, as it was then
    unsigned arg_mut;     // CALL_GUI: a bit per argument the call changes, which it takes by address
    unsigned arg_out;     // ...and per argument it makes, for an `out` parameter: its bit in arg_mut is set too
    int gui;              // CALL_GUI: GUI_ID and GUI_CONTAINER; CALL_DRAW: DRAW_BLOCK and DRAW_SET
    struct stmt *block;   // A call's block, written in braces after it: Foldout("Audio") { ... }
    bool stacked;         // One of the calls listed with commas before one block: each one's block is the
                          // call after it, and the last one's the block itself
    struct decl *vert;    // mesh draw: the vert and the frag it names, or NULL
    bool instanced;      // Instanced: its third argument supplies the instances
    bool skinned;        // SkinnedMesh: hidden palette/influences before the user vertex stage.
    struct expr *skin_mesh;
    struct expr *skin_pose;
    int skin_operation;  // Checked model/pose operation; shared with generated adapters.
    unsigned visibility_operation; // VISIBILITY_* flags for private generated helpers.
    // E_MEMBER the checker made of a mesh draw's Mesh, 'Draw.Mesh(tree, ...)': 1 for its vertices and 2 for its
    // indices, in the two arguments' places. Both have the Mesh's expression as their object, the same one: it's
    // worked out for the first, and what's written of it again for the second reads what the first left
    int mesh_part;
    bool blit;           // Draw.Blit: source texture, destination target and a frag
    int primitive_args;  // A shaded primitive's geometry arguments before textures and shaders
    bool targeted;       // A RenderTarget receiver supplies this draw's destination
    bool args_checked;   // A Clear's arguments were checked while telling a typed clear from a Color's: once is enough
    bool resource_operation; // RenderTarget creation, resize or disposal: ordered local side effects
    int target_formats;      // RenderTarget(...) of several color images: how many of its last arguments are their formats
    bool target_samples;     // ...which `samples: n` comes after: the call's last argument, and its formats go to C as several, however many
    bool io_operation;       // File/Directory operation: gets this machine's provider
    bool path_operation;     // Pure Path operation: receives tide_str, rather than a C string
    bool storage_flush;      // Storage.Flush, awaited through a provider completion ticket
    bool web_fetch;          // Web.Fetch, awaited the same way: its body is the task's value
    bool web_request;        // ...and a WebRequest's Send, with web_fetch: its object is the request, its value a WebResponse
    bool storage_await;      // Storage.Load(key) or Storage.List(prefix[, after]) awaited by a match task: its answer is the value
    int gpu;                 // What it does with a GPU list or a kernel (gpu_op), or 0
    bool gpu_instances;      // Draw.Instanced over a GPUList: drawn indirect, its instances read on the GPU
    bool gpu_vertices;       // A mesh draw over a GPUList of vertices: each read on the GPU by its index (shader.vertex_storage)
    bool gpu_indices;        // ...and a GPUList<int> of indices, read there too: drawn indirect, as many as the list has
    struct decl *kernel;     // GPU.Run: the kernel it runs
    int draw_dims;        // CALL_DRAW: 0 for a call that selects no destination; else the window's, and a mesh's vertex dimensions
    struct decl *instance_type; // Its List<T> element struct; NULL for List<float4x4>
    struct expr *values;        // mesh draw and Blit: the struct it gives its vert and frag after their names, or NULL
    // A call's one argument written last by its engine's name, kept off `args`, or NULL: a 3D mesh draw's `lod:`
    // multiplier (levels made for the mesh while the game runs), and a local worker call's `priority:`, a
    // WorkerPriority (call_priority). Every pass that goes through a call's parts goes through it.
    struct expr *mesh_lod;
    struct decl *mesh_lod_vertex; // ...and the vertex they weigh
    struct decl *values_type;   // ...and its type: sent once, for the draw
    struct decl *frag;
    struct shader *shader; // ...and what draws it, once planned: NULL for a List<Vertex> or List<Vertex3> with neither
    str type_arg;         // E_METHOD: the type written in <> after its name, world.Get<Health>(e), or empty
    loc type_arg_at;      // ...its last part, if it's qualified
    loc type_arg_qual_at; // ...and where it starts
    const type_ref *type_arg_ref; // ...as written, or NULL
    VEC(const type_ref *) type_args; // E_CALL, E_METHOD: the types written in <> before the arguments, Max<float>(a, b)
    str pattern_field;    // E_HAS: the field's name
    loc pattern_field_at;

    // E_BINARY, E_UNARY; E_CONDITIONAL's two sides. `method` is the struct's
    // operator, if one is used.
    tok_kind op;
    expr *lhs;
    expr *rhs;
    expr *cond; // E_CONDITIONAL

    // E_INTERP: the text before, between and after the values (escapes as written),
    // and each value's format as written ("F2") and as tide/text.h takes it
    VEC(str) parts;
    VEC(str) formats;
    VEC(int32_t) format_codes;

    // E_LITERAL
    VEC(field_init) inits;
    loc qual_at; // Where a qualified name starts (Combat.Health { }); `at` is its last part

    // E_IS: the type after `is` as written ("ParseError", or "ParseError.Empty"),
    // and the local its name declares, an S_VAR with no value
    str pattern;
    const type_ref *pattern_ref; // ...as written (an enum's member reads as a qualified name)
    loc pattern_at;      // Its last part
    loc pattern_qual_at; // Where it starts
    is_pattern looks_for;
    struct stmt *binding;
    bool binding_ok;     // In an if's or loop's condition, joined by &&: its name is in scope where it's true

    // An argument written with `out`, for an `out` parameter, as C#'s. The
    // expression is the variable the call makes: one the code has (`out
    // health`, `out body.health`), or an E_NAME of the local the argument
    // declares (`out var health`, `out Health health`: `out_local`, an S_VAR
    // with no value) or of a place nothing names (`out _`: `out_local` too,
    // with `discard`). Once checked it's bound like any variable, so the code
    // that takes a `mut` argument by address takes it the same way.
    bool is_out;
    loc out_at;             // The word
    struct stmt *out_local; // The local it declares, or the place `out _` makes

    // E_INDEX of the grid a parallel loop goes over, at its step's place plus
    // constants: read from, or written in, the step's window (the loop's
    // `windowed`), this far from its place.
    bool window;
    int window_offset[3];
};

// ---------------------------------------------------------------------------
// Statements

typedef enum stmt_kind {
    S_BLOCK,
    S_IF,
    S_RETURN,
    S_VAR,
    S_ASSIGN,
    S_EXPR,
    S_SWITCH,
    S_BREAK,
    S_WHILE,    // while (cond) then_stmt
    S_FOR,      // for (init; cond; step) then_stmt: each part optional
    S_CONTINUE,
    S_FOREACH,  // foreach (var name in value) then_stmt: `type` is the element's, and it's the variable's declaration
    // parallel (var name in value by by offset offset) then_stmt: a grid's cells
    // or blocks, at once; `type` is a position's, and it's the variable's declaration
    S_PARALLEL,
    S_FAIL,     // fail value;: ends a function that `fails` with an error
} stmt_kind;

// A switch's section: its labels, then the statements they run.
typedef struct switch_case {
    VEC(struct expr *) labels; // `case` values; NULL for `default`
    VEC(loc) label_at;         // Each label's `case` or `default`
    VEC(struct stmt *) body;
} switch_case;

struct stmt {
    uint32_t causal_site;
    stmt_kind kind;
    loc at;

    // S_BLOCK
    VEC(stmt *) stmts;
    loc end; // The closing brace, or where a block cut short by a syntax error ends

    // S_IF, and S_SWITCH's value; S_WHILE and S_FOR, with then_stmt their body
    expr *cond;
    stmt *then_stmt;
    stmt *else_stmt;

    // S_FOR
    stmt *init; // A local, an assignment or a call, or NULL
    stmt *step; // An assignment, i++ or a call, or NULL

    // S_SWITCH
    VEC(switch_case) cases;

    // S_VAR
    bool is_mut;
    bool loop_var; // Declared by a for: only its step changes it, unless it's mut
    bool read;     // Something reads it: its name is somewhere other than where an assignment writes
    bool assigned; // An assignment writes it, after its declaration
    bool unused;   // Nothing reads it (a local a statement declares): the checker warns
    int errors_before; // The errors reported before it was declared: more by its scope's end hide uses
    // A local an `out` argument declares, `out var health`: it has no value of
    // its own, and is unassigned until the call that makes it has run
    bool out_decl;
    bool delayed; // An explicitly typed local declared without an initializer
    // An image local's origins after its declaration, for format inference: what assignments give it, and the places
    // the calls it's handed to as `out` or `mut` make (expr.image_place), as a field's (field.image_assignments)
    image_origins image_assignments;
    bool is_shared; // `shared int[64] sums;`: a kernel's local that its whole group shares (var<workgroup>)
    bool shared_atomic; // ...that atomics are used on: an array<atomic<i32>, N>, each read and write atomic
    loc shared_at;
    bool discard;  // ...or the place `out _` makes for what the call gives, which no code names
    const expr *out_arg; // ...and the argument that declares it
    str type_name; // Empty for `var`. With its namespace if it's qualified.
    const type_ref *type_ref; // ...as written; NULL for `var`
    str name;
    type type;
    loc type_at;      // The type's name (the last part if it's qualified)
    loc name_at;
    loc type_qual_at; // Where the type starts: its namespace if it's qualified

    param *query; // S_FOREACH or S_PARALLEL over a query parameter; its compiler-only row is `type`

    // S_FOREACH and S_PARALLEL: `indexed` written before the loop (a promise), and what the
    // checker found (compiler/src/indexing.c): the bounds its guard puts on the rows'
    // fields, or why it found none
    bool indexed;
    loc indexed_at;
    struct loop_index *index;
    const char *index_why;
    loc index_why_at;
    bool index_guarded; // Its body starts by skipping rows on a condition

    // S_VAR initializer (NULL for the name after `is`), S_ASSIGN value, S_EXPR
    // expression, S_RETURN value (or NULL), S_FAIL error
    expr *value;

    // S_PARALLEL: each step's block (a constant int or vector; NULL for a
    // cell) and where blocks start (NULL for 0), and the block's cells along
    // each axis. A foreach over a grid whose steps only touch their own cell
    // runs as one (`parallel`).
    expr *by;
    expr *offset;
    int block[3];
    bool parallel;
    // A parallel loop whose steps read and write the cells near their places
    // through a window: each task copies the cells its blocks reach, from
    // window_lo to window_hi cells around a block's place, once, and its
    // steps read and write those as plain memory (tide_par_window).
    bool windowed;
    int window_lo[3];
    int window_hi[3];
    // A windowed loop over a grid of one-cell blocks whose every step writes
    // its own cell before anything can end it: the window its steps write
    // needs none of the cells it was found with (writes_own_cell in check.c).
    bool writes_own;

    // S_ASSIGN
    expr *target;
    expr *property_set; // Checked setter call; target is the getter for compound assignments.
    tok_kind op; // T_ASSIGN, a compound one like T_PLUS_ASSIGN, or T_PLUS_PLUS and T_MINUS_MINUS (value 1)
    struct decl *operator_decl; // A compound assignment's struct operator: `money += tip` uses `+`
};

// ---------------------------------------------------------------------------
// Program

// Something a shader reads that a draw supplies: a field of a component, one
// for each instance, or of a singleton, one for each draw. Its floats and ints
// are words of the instance's or the uniforms' float4s and int4s.
typedef struct shader_value {
    const struct decl *source; // The component or singleton; NULL for the transform mesh draw was given
    const field *field;
    bool per_instance;
    int floats, ints;       // Words it takes of each
    int float_at, int_at;   // ...and where they start
    bool vert_reads, frag_reads;
    int frag_float_at, frag_int_at; // An instance's that the frag reads: where it is among what the vertex stage passes on
} shader_value;

// A texture a shader reads: one image, however many ways its code reads it (shader_way), each through a sampler.
typedef struct shader_texture {
    const struct decl *source;
    const field *field;
    bool direct; // Supplied explicitly by Draw.Mesh or Draw.Blit, rather than a field
    int given;   // ...which of the draw's textures, in the order it gives them (shader_given_texture)
    const struct decl *asset; // A Grid2<Color> or Texture asset, sampled by name: neither a field nor the draw's
    // How it's read: a color, a cube, a list's numbers, or a depth (the first way it's read: READ_DEPTH or
    // READ_COMPARE, which its samplers tell apart)
    shader_read read;
    int count_at; // A list's (READ_DATA): the word of the uniforms' ints that says how many elements it has
    int skin; // 0: ordinary texture; 1: skin palette; 2: hidden vertex influences
    bool write;
    unsigned image_format; // tide_gpu_format, determined from every assignment's constructor origin
    int image_color;
} shader_texture;

// The uniform ints a size (shader.sizes) takes: a texture's two, its width and height, and an array's three, its
// layers' count after them.
int shader_size_words(const shader_texture *t);

// One way a shader's code reads one of its textures: the texture, how (a color's filter and wrap, a depth read or
// compared, a cube's filter), and the sampler that reads it so (shader.samplers).
typedef struct shader_way {
    int texture;
    shader_read read;
    int filter; // Its Filter's number, tide_filter's, where it's known here (filter_said)
    int wrap;   // Its Wrap's number, tide_wrap's: 0 where the draw says (a `textured` shader's own)
    bool filter_said, wrap_said; // As its samples' (shader_sample): false for what's left to the Texture it's given
    int sampler;
} shader_way;

// A sampler of a shader's, sampler j at binding 2 + 2j. One whose filter or wrap a Texture value carries (`carried`)
// is that texture's alone, its sampling worked out as each draw goes; any other is how every draw reads, shared by
// every texture read that way.
typedef struct shader_sampler {
    int texture; // The texture it reads first: for a carried one, the one whose Texture says how
    shader_read read; // READ_COLOR, READ_CUBE, READ_DEPTH or READ_COMPARE
    int filter, wrap;
    bool filter_said, wrap_said, carried;
} shader_sampler;

// A GPU list a shader's code names: a field of what the engine supplies (a
// component, a singleton, the values), a storage buffer of the shader's.
typedef enum storage_role { STORAGE_FIELD, STORAGE_INSTANCES, STORAGE_VERTICES, STORAGE_INDICES } storage_role;

typedef struct shader_storage {
    const struct decl *source;
    const field *field;
    storage_role role; // A field's list, or one the draw gives: its instances, its vertices or its indices (no field)
    bool ints;   // Its elements are ints (a GPUList<int>'s): it's in the pool of ints, the other's otherwise
    bool write;  // A kernel writes it: its pool is var<storage, read_write>
    bool atomic; // ...with atomics: the pool of ints is array<atomic<i32>> in that kernel
    bool add;    // ...and Adds to it: in invocation order, through a scratch in its pool
} shader_storage;

// A struct a vert writes for its frag, an `out` parameter of the vert's: the
// fields the frag reads go from the mesh's corners to its pixels, blended.
typedef struct shader_handed {
    const struct decl *type;
    const param *from; // The vert's `out` parameter
    const param *to;   // The frag's parameter of that type; NULL when it takes none
    bool *fields;      // By the struct's field: whether the pixels read it
} shader_handed;

// What draws a mesh: a vertex struct with a vert, a frag, both or neither, one
// for each combination a mesh draw uses (see shader.c). Codegen writes each
// as a tide_shader (tide/draw.h).
typedef struct shader {
    int index;
    struct decl *vertex; // The mesh's vertex: a struct
    struct decl *vert;   // NULL: the vertices as they are
    struct decl *frag;   // NULL: the vertex's color times the texture
    int dims;            // 2 or 3: its position's
    bool textured;       // No frag, and a texture given at the draw, read as that texture says
    bool direct_texture; // The draw supplies a Texture: the one it draws with, or its shader stages' source
    int given_textures;  // ...how many it supplies, in order (shader_given_textures; one at least where it does)
    // ...and for each, where a typed Texture parameter of its vert's or frag's is handed an image of 32-bit floats,
    // its Format (7 R32f, 8 Rgba32f), which a blended read loads exactly; -1 otherwise (direct_texture's alone)
    VEC(int) source_formats;
    bool blit;           // A full destination overwrite with a fixed Vertex quad
    bool primitive;      // A cached built-in Vertex3 mesh
    bool instanced;      // Its draw supplies a list of instances
    bool gpu_instances;  // ...a GPU list's, read from its storage slot (instance_storage), drawn indirect
    bool compute;        // A kernel's: `kernel`, run by GPU.Run, with no vertex, vert or frag
    struct decl *kernel;
    VEC(shader_storage) storage; // The GPU lists its code names, in slot order, each a range of one of two pools
    int storage_at;              // The uniforms' int word its table starts at (tide_shader.storage_table), or -1
    int instance_storage;        // gpu_instances: the slot of the list its instances are read from
    bool gpu_vertices;           // Its vertices are a GPU list's, read by their index from slot vertex_storage: no attributes
    bool gpu_indices;            // ...and its indices too, from slot index_storage, each vertex by its place among them
    int vertex_storage, index_storage;
    int through_at;              // gpu_instances in 3D: the uniforms' float word Draw.Transform's matrix starts at, or -1
    int sides_at;                // ...and where instances have transforms of their own, the float word that says which of
                                 // them a run keeps (tide_shader.instance_sides), or -1
    bool skinned;        // Skin deformation before the optional user vert
    struct decl *instance_type; // Explicit instance data, or NULL for transforms only
    struct decl *values_type;   // The struct its draws give after their vert and frag, sent once for each draw, or NULL
    const field *instance_transform; // The instance struct's optional float4x4 transform
    const field *instance_pose; // A skinned instance's optional CPU Pose
    const field *instance_list;      // A list its code reads of the instance struct, which no draw can send
    VEC(shader_value) values;
    VEC(shader_texture) textures;
    VEC(shader_way) ways;         // Each way its code reads a texture, with the sampler that reads it so
    VEC(shader_sampler) samplers; // Its samplers, apart from its textures: up to 16
    VEC(shader_texture) sizes; // Metadata only: two uniform ints, no sampled texture binding
    VEC(struct decl *) bound; // The components and singletons it reads, in the order its draws pass them
    VEC(shader_handed) handed; // What its vert writes for its frag, in the order the vert takes them
    int instance_floats, instance_ints; // Words
    int skin_base_at; // Instance int word for an atlas matrix base, or -1 for individual palettes
    int uniform_floats, uniform_ints;
    int frag_floats, frag_ints; // Words of the instance the vertex stage passes on to the pixels
    // Its vert or its frag rolls with Random (rolled_at: the word of the uniforms' ints that's the frame's
    // number, which its generators are made of), or reads Random.seed (seed_at: the word that's the seed); -1 for neither
    int rolled_at, seed_at;
    bool *frag_fields;          // By the vertex's field: whether its pixels read it
    bool frag_front;            // The frag reads the triangle side
    bool frag_world;            // ...and whether they read where they are in the world
    bool frag_normals;          // ...and whether they call instance.Normal: the vertex stage passes on what normals go through
    const char *name;           // For messages: "Wave and Shade on BoxVertex"
    const char *wgsl;
    // An instanced 3D draw whose instances come from its list's items alone (and constants): its draws can be
    // listed (tide_draw_mesh_shaded_list), with this vertex stage, which reads each instance's packs from texture
    // `textures.count` by the instance's place in the list, an int attribute, and this WGSL module
    bool listed;
    const char *wgsl_listed;
} shader;

// A mesh draw with a vertex struct of the game's, a vert or a frag, and the
// view (or function) it's in.
typedef struct mesh_draw {
    struct expr *call;
    struct decl *in;
} mesh_draw;

typedef VEC(comp_mask) mask_list;

// An Add or Remove, and whose entity it changes: the system (or handler, or
// view) it runs for, through `this`; the entity a Spawn or Scene.Load made in
// the same code, through a local that isn't mut; or, with neither, any
// entity of its world (one read from a field or a parameter). The archetypes
// derive from the ones each site can reach.
typedef struct change_site {
    comp_mask comps;
    const struct decl *from;
    const struct expr *spawn;
    bool local;
} change_site;

typedef VEC(change_site) change_sites;

// Declarations by a hash of a name of theirs, for the checker (check.c).
typedef struct decl_index {
    int *first;  // By bucket: the first declaration there, or -1
    int *next;   // By declaration: the next one in its bucket, in decls' order, or -1
    int buckets; // A power of two
    int count;   // The declarations it covers
} decl_index;

typedef struct program {
    VEC(expr *) prefab_sites;
    decl *prefab_scene[2]; // Private loaded-root marker, per placement.
    VEC(unit *) units; // Its files, in the order they're parsed: sorted by path
    VEC(decl *) decls; // In source order, file by file, builtins first.
    VEC(decl *) replaced; // What overrides replaced (decl.replaced_by), which is no longer in `decls` or any list made of it
    bool dry;             // A copy of the program that replaced code is checked against: what it would add to the build is dropped
    decl_index by_name;   // ...by namespace and name, once the checker asks
    decl_index by_c_name; // ...and by name in generated C

    // Filled by the checker
    VEC(decl *) components;
    VEC(decl *) singletons;
    VEC(decl *) systems;
    VEC(decl *) views;
    VEC(decl *) handlers; // Every event handler, in the order they run
    VEC(decl *) events;   // Built-in ones first
    VEC(decl *) command_types; // Commands are event-shaped values, with a separate incoming wire API
    VEC(command_channel) channels; // The channels [Channel] names, in order: channel i + 1
    decl *spawned;        // Built-in events
    decl *preparing;      // Private scene-preparation lifecycle event.
    decl *prepared_ack;   // Readiness enters match state through ordinary commands.
    decl *prepared_players;
    decl *preparation_order;
    bool uses_prepared;
    bool uses_storage;   // Match code uses the server's store (Storage.Save, Load, Delete or List), first at storage_at
    loc storage_at;
    bool bare_load;      // ...and some Storage.Load names no entity, at bare_load_at
    loc bare_load_at;
    bool bare_list;      // ...and some Storage.List names no entity, at bare_list_at
    loc bare_list_at;
    type stored_load;    // What an awaited Storage.Load gives (List<byte> fails IOError), where one is awaited
    type stored_list;    // ...and an awaited Storage.List (StorageKeys fails IOError)
    decl *destroyed;
    decl *shown;          // Local availability transitions of match entities/components
    decl *hidden;
    decl *player_joined;
    decl *player_left;
    decl *main;          // The scene named Main, where the program starts
    const char *startup_name; // Explicit compiler/CLI startup override, or NULL.
    decl *startup;       // settings.startScene or the explicit override; prefab or scene.
    decl *startup_create; // Checked Scene.Load factory for an authored prefab startup.
    int main_archetype;  // Main's archetype
    decl *input;         // The input declaration, if any.
    decl *anchor;        // The built-in enum Anchor: where GUILayout.Area goes, and the place of a text's box
    // Whether code names Font.Bold: only then does generated C name the bold
    // weight's file, so only then does the game carry it.
    bool names_bold;
    bool font_decodes;   // It says Font.Decode: generated C has its helper
    bool uses_microphone; // It says Clip.Microphone: its Android app asks to record
    // Whether code names a filter that reads a texture's smaller images (Filter.Trilinear or
    // Filter.Anisotropic): only then does generated C have the members, and only then is a Sample that leaves
    // its filter to the Texture it's given written so that it can read between that texture's smaller images.
    // So a game that doesn't generates the C and the shaders it did. `names_anisotropic`: Filter.Anisotropic
    // itself, whose member generated C has only then.
    bool names_trilinear, names_anisotropic;
    decl *vertex;        // The built-in struct Vertex, a corner of what mesh draw draws
    decl *vertex3;       // The built-in struct Vertex3, a corner of a 3D mesh
    decl *shape;         // The built-in struct Shape, what Draw.Shape draws
    decl *gui_theme;     // The built-in struct GUITheme, how the GUI's widgets look
    decl *gui_control;   // The built-in struct GUIControl, what GUI.Control says of a control
    decl *sound;         // The built-in struct Sound, a sound source a local field keeps: in generated C when named
    decl *bus_enum;      // The game's [Bus] enum, its buses in order (the first is the master); NULL for none
    decl *samples;       // The built-in struct Samples, the block an `audio` declaration reads and writes
    decl *effect;        // The built-in struct Effect, an `audio` declaration with its knobs, which a Sound or a bus takes
    decl *filter;        // The built-in enum Filter, how mesh draw samples its texture
    decl *wrap;          // The built-in enum Wrap, what a uv past a texture's edges reads: in generated C when code names it
    decl *blend;         // The built-in enum Blend, how what's drawn goes over what's there
    decl *depth;         // The built-in enum Depth, what a 3D mesh does with depth: in generated C when code names it
    decl *cull;          // The built-in enum Cull, which side of a 3D mesh's triangles isn't drawn: the same
    decl *format;        // The built-in enum Format, what a render target holds: in generated C when code names it
    decl *stencil_test;  // The built-in enum StencilTest, the test a draw's stencil number passes: the same
    decl *stencil_op;    // The built-in enum StencilOp, what becomes of the stored number where a draw draws: the same
    decl *worker_priority; // The built-in enum WorkerPriority, a local worker call's `priority:`: the same
    decl *io_error;      // The built-in IOError enum, shared with tide/io.h
    VEC(struct expr *) io_calls; // Checked filesystem calls, for result adapters in generated C
    VEC(json_root) json_roots; // The types Json.Read and Json.Write are called with: generated C has their functions
    uint64_t json_vector_reads;  // The vectors, quaternions and colors Json.Read reads, a bit for each type's kind (1 << TY_FLOAT3): each has a reader
    uint64_t json_vector_writes; // ...and the ones Json.Write writes, each with a writer
    bool from_bytes;     // string.FromBytes(bytes) is called: its adapter goes in the generated C
    type from_bytes_result; // ...and what it gives: string?
    bool decodes;        // grid.Decode(bytes) is called: its adapter and tide/png.h go in the generated C
    bool mesh_decodes;   // Mesh<V>.Decode(bytes) is called: tide/mesh_data.h goes in the generated C
    type decode_result;  // ...and what it gives: void fails IOError
    decl *pixel;         // The built-in record Pixel, a frag's parameter: where its pixel is
    decl *placed;        // The built-in record a vert's `this` is: its vertex as the engine would place it
    decl *instance;      // The built-in record Instance, a frag's or vert's: how its mesh was drawn
    decl *invocation;    // The built-in record a kernel's `this` is: which invocation of its run
    VEC(mesh_draw) compute_runs; // Every GPU.Run, and the code it's in
    decl *time;          // The built-in singleton Time
    decl *random;        // The built-in struct Random: a random number generator's state
    // Time.seed, the match's seed: Time's last field while code is checked, and
    // only in the world when something uses it (uses_seed): code that reads it,
    // or a Random in the match's state, which the engine seeds from it.
    field *seed;
    bool uses_seed;
    // Random.NextInt(6) and the like, on the type: whether the match's code rolls so, and local code
    bool rolls_match;
    bool rolls_local;
    bool seed_local; // Local code reads Random.seed: this machine's local state has the match's, as the last frame had it
    // Application.title is read: generated C has the game's title as text
    // (its title setting, or the program's name), and no other game's does.
    bool uses_title;
    bool uses_audio;     // Some code plays sounds: the local state carries the frame's audio list
    bool uses_clip_values; // Clip values need their C type even without assets or audio playback.
    bool uses_texture_size; // Local frames borrow the host's physical target-size resolver
    bool uses_resident;  // A match singleton has a Resident field: the worlds carry its pages, the local state the arenas' registry
    bool quiet_names;    // While a built-in struct's own fields resolve: what they name isn't the game naming it
    VEC(mesh_draw) mesh_draws; // Every mesh draw that draws through a shader
    VEC(shader *) shaders;     // ...and the shaders they draw through, once each
    decl *session;       // The built-in local singleton Session: this machine's part in a match
    decl *connected;     // Built-in local events: this machine joined a match, and left it
    decl *disconnected;
    decl *forgotten;     // ...and a match entity's local fields are going, as it's gone
    VEC(decl *) changed; // The `Changed<Health.value>` events local handlers hear (decl.watches), once each
    VEC(decl *) local_parts; // The local parts of the match's components and singletons (decl.local_part), in their order
    VEC(decl *) start_scenes; // Scenes Session.Start starts matches in
    bool out_args;       // Some call has an `out` argument: generated C declares the locals they make before their statements
    bool uses_text;      // Some code makes text, in the scratch area the run functions clear
    bool uses_heap;      // Some field holds text or a list: the worlds have a heap
    // ...and the entities' places as it began: a match handler reads the tick's start, or a function does through its
    // World, once entities have come, gone and moved
    bool keeps_previous_entities;
    bool keeps_previous; // Some system's query has a `previous` binding: the worlds keep those components as each tick began
    bool local_heap;     // Some local field of the match's does: the local world has a heap, whether the match has or not
    VEC(decl *) lists;   // Every List<T> type the program uses, one per element type
    VEC(decl *) gpu_lists; // ...and every GPUList<T>
    VEC(decl *) maps;    // Every Map<K, V> and Set<K> type, one per key and value type
    VEC(decl *) grids;   // Every Grid2<T> and Grid3<T> type, one per cell type and dimensions
    VEC(decl *) arrays;  // Every T[N] type, one per element type and length
    VEC(decl *) meshes;  // Every Mesh<V> type, one per vertex struct
    VEC(decl *) asset_refs; // Persistent Asset<Mesh<V>> value types
    VEC(decl *) task_handles; // One opaque task type per result and placement
    decl *task_slots[2]; // Compiler-private match/local operation registries
    VEC(decl *) skinned_types; // Owned model values and their inferred/contracted catalog views.
    bool library; // Declarations another program uses (tidec --csharp-data): no entry point is asked of it
    decl *animation, *bone, *skeleton, *pose, *bone_transform, *animations, *bones, *playback;
    decl *blend_shape, *blend_shapes; // Made the first time a program names them, so others keep their C
    decl *humanoid_rig, *humanoid_bone, *humanoid_status, *retarget_map, *retarget_error;
    bool asset_metadata_only; // tidels reads model names without importing geometry or fetching URLs.
    bool calls_merged;        // merge_pure_calls (purity.c) has gone through its code: repeated pure calls are one
    bool calls_as_written;    // ...or is to leave it as written (tidec --no-call-merging), for comparisons
    bool tweaks_live;         // A dev build with tweaks: code reads them from TideTweaks (BIND_TWEAK), which they change through
    VEC(decl *) left_out;     // `dev` declarations a build without dev left out, for code naming one to be told why
    VEC(const char *) tweak_files; // The .tweaks files the build read, absolute
    VEC(source *) given_tweaks;     // The language server's: the .tweaks files it has, read in place of the folders'
    VEC(decl *) results; // Every T? and `T fails E` it uses, one per combination
    VEC(decl *) optional_fields; // What each T? a field has is kept as: a struct of the value and whether there is one (decl.optional_of)
    decl *owner;         // The built-in Owner component.
    decl *transform;     // Shared Transform component; placement determines its world
    bool property_slots; // Property writes through checked array element paths.
    decl *hierarchy[2];  // Private per-world hierarchy state, present only when hierarchy operations are used
    decl *hierarchy_node;
    decl *visibility, *visibility_group, *audience;
    decl *visibility_state, *visibility_policy, *visibility_anchor; // Private groups, overrides and exact hierarchy boundary transforms.
    decl *devices;       // The built-in Devices record.
    VEC(decl *) records; // Built-in records: Devices, Keyboard, Mouse, Gamepad, Dpad, Button.
    VEC(device_leaf) device_leaves; // Each value the devices send: a button, stick, trigger, axis, int or bool
    bool match_devices;  // Systems or handlers take Devices: the input sends the devices too
    uint64_t device_uses[DEVICE_WORDS]; // The leaves match code reads: all the input sends of them
    VEC(decl *) structs; // In an order where each comes after the structs it contains.
    VEC(pending_rule) pending_rules; // `where` rules a struct's operators meet or not, said once every signature is known
    int instance_step; // How far the checker has taken every struct: a generic struct's instantiation made later is taken as far (check.c, INSTANCE_)
    int ready_step;    // ...and the step an instantiation is being taken now (check.c, take_step), 0 for none

    mask_list archetypes;      // Component masks (the components that aren't sparse), in derivation order.
    mask_list possible;        // Per archetype: the sparse components its entities can have (stored with a presence byte each)
    comp_mask sparse_mask;     // The sparse components (decl.is_sparse)
    VEC(bool) archetype_local; // Per archetype: in the local world rather than the match
    VEC(bool) spawn_target;    // Per archetype: does some Spawn create it directly?
    comp_mask spawned_mask;    // Union of components that appear in spawns.
    comp_mask added_mask;      // Components that appear in Add.
    comp_mask removed_mask;    // Components that appear in Remove.
    change_sites adds;         // Every Add, and whose entity it changes
    change_sites removes;      // Every Remove, likewise
    bool uses_destroy;
    VEC(struct fix) fixes;     // Quick fixes for editors

    // The engine's settings for the game (builtins.h), from `settings { ... }`
    VEC(decl *) settings;      // Each block written: a game's are one list, a setting set once among them
    VEC(decl *) assets;        // Every asset declaration, in source order: what the pack holds
    VEC(decl *) build_roots;   // The assets and constants build code makes (decl.build_fn), as the checker found them
    decl *clip_data;           // ClipData: a Clip as an asset's build code edits it (docs/spec.md, Build code)
    decl *mesh_level;          // MeshLevel: a level of detail a mesh asset's build code makes
    const char *game_folder;   // Where the game's .tide/ is (tide says; NULL for tidec on its own): asset hashes and fetched URLs are kept there
    uint32_t tick_rate;        // tickRate, or 0 where it isn't set
    float max_rewind;
    bool uses_rewind_limit;
    decl *view_time;
    uint32_t max_players;      // maxPlayers, or 0 where it isn't set: TIDE_PLAYERS_DEFAULT
    const expr *title;         // title, the text it's set to, or NULL
    const expr *app_id;        // appId, likewise
    const expr *version;       // version, likewise
    bool host_migration;       // hostMigration
    loc host_migration_at;
    bool delay_prediction;     // prediction = Prediction.Delay: clients never predict (tide_prediction)
    bool owned_prediction;     // Prediction.Owned: predict owned entities and descendants
    bool stats;                // stats: the host shows its stats overlay
    bool debug_views;          // debugViews: hosts show their debug views when asked
    bool ticks_alongside;      // ticksAlongsideViews: the host's ticks run beside the frames that draw
    decl *prediction;          // The built-in enum Prediction
    // Shards (`settings { shards = true; reach = 64; }`, docs/spec.md, Shards)
    VEC(uint16_t) heap_ids; // The ids of the match's heaps, ascending from 0, the match's own: its slots (tide/heap.h)
    bool shards;
    double shard_range;        // reach, or 0 where it isn't set
    loc shards_at, shard_range_at;
    // The [Position] vectors of match components, which say where an entity is:
    // it goes by the first of the game's it has, then of the packages', then
    // by its Transform
    VEC(struct field_mark { decl *component; int field; loc at; }) positions;
    // [Together] Entity fields: what one names is kept on the same shard as the entity that has it
    VEC(struct field_mark) together;
    decl *shard_ghost;         // The hidden sparse component a ghost (another shard's entity, read-only) has
    decl *shard_dying;         // ...and the one an entity has while its destroy waits for its Destroyed handlers to run
    decl *shard_anchor;        // ...and the one naming what an entity spawned with no position goes with: the entity whose code spawned it
    // The schedule goes by whole components: a build for a debugger, whose rows are copied whole (codegen.c)
    bool rows_whole;
    decl *shard_state;         // The hidden singleton of what makes a world a shard
    // Prediction near this player alone (`settings { predictionRange = 40; }`, docs/spec.md, Settings)
    double predict_range;      // predictionRange, or 0 where it isn't set: a client predicts everything
    loc predict_range_at;
    decl *predict_far;         // The hidden sparse tag a client's predicted ticks leave out: an entity farther than that
    decl *far_absent;          // What `with Far` names without the setting: a tag no entity ever has
} program;

// A change that fixes a diagnostic, which editors offer as a quick fix.
typedef enum fix_kind {
    FIX_ADD_MUT,    // Writing through a read-only parameter: declare it mut
    FIX_REMOVE_MUT, // A mut parameter that's never written
    FIX_USE_WITH,   // A component parameter that's never used: filter with `with` instead
    FIX_REMOVE_PARAM, // A parameter that's never used and isn't a component's: remove it
    FIX_MUT_LOCAL,  // Writing a read-only local: declare it mut
    FIX_MUT_METHOD, // A read-only method that changes a field or calls a mut method: declare it mut
    FIX_CREATE_FUNCTION,  // A call of an unknown function: declare it, taking the arguments' types
    FIX_CREATE_STRUCT,    // An unknown type where a struct fits: declare one
    FIX_CREATE_COMPONENT, // An unknown type where a component fits: declare one
    FIX_USE_THIS,   // An Entity, LocalEntity or frag's Pixel parameter: remove it, and use `this`
    FIX_UNWRAP,     // A failable call's or a T?'s value that nothing handles: `!` after it, or `try` before it
    FIX_UNUSED_LOCAL, // A local that's never read, with nothing to offer: it's assigned later, or a for declares it
    FIX_REMOVE_LOCAL, // ...whose value does nothing: remove its declaration
    FIX_KEEP_CALL,    // ...whose value is a call that does something: keep the call, as a statement of its own
    FIX_LOCAL_WORD,   // `local` on a field where it means nothing: remove the word
    FIX_ADD_OUT,      // An argument for an `out` parameter, written without the word: `out` before it
    FIX_REMOVE_OUT,   // `out` before an argument no `out` parameter takes: remove the word
    FIX_DISCARD_OUT,  // A local an `out` argument declares that nothing reads: `out _` instead
    // A return, or a function's end, that leaves an `out` parameter (`param`) of `method` unassigned:
    // `x = default;` before it. At the function's name for its end
    FIX_ASSIGN_OUT,
    // An `out` parameter (`param`) of `method` read before it's assigned: `x = default;` as the function
    // starts, or the parameter as `mut`, with the word gone from its calls
    FIX_ASSIGN_FIRST,
    FIX_ADD_VIRTUAL,  // An override of a declaration (`method`) that isn't marked: `virtual` before it
    FIX_ADD_OVERRIDE, // A declaration (`method`) with the name and parameters of a virtual one in another package: `override` before it
} fix_kind;

typedef struct fix {
    fix_kind kind;
    loc at; // Where the diagnostic points
    const param *param;
    const stmt *local;   // FIX_MUT_LOCAL, and the unused local's
    const decl *method;  // FIX_MUT_METHOD; FIX_UNWRAP: the function `try` would pass the error on from, if it fits
    const expr *call;    // FIX_CREATE_FUNCTION; FIX_UNWRAP: the value to unwrap
    str name;            // FIX_CREATE_STRUCT and FIX_CREATE_COMPONENT
} fix;

program *program_new(void);

// Works out which systems in the tick can run at the same time, and why the
// others wait (fills decl.waits, alongside, their counts and stage). Two systems conflict
// when one writes a component or singleton the other reads or writes, unless
// their entities can never be the same (disjoint archetypes). Conflicting
// systems keep their order in the tick, and [Before]/[After] order them too.
// Needs the archetypes.
void analyze_parallelism(program *prog);

// The bytes of a component or singleton a system's generated code touches, a
// byte each of the value's layout: 1 where it can read (`reads`) or write
// (`writes`) it. A size of 0: all of it, or it can't be said. What the schedule
// compares (codegen.c, schedule_bytes_codegen.inc, which asks what decides the
// generated C: a component's bytes come as whole lanes).
typedef struct data_bytes {
    int size;
    const uint8_t *reads, *writes;
} data_bytes;
// Of its parameter `param`, a component or singleton it reads or takes `mut`
data_bytes system_param_bytes(const program *prog, const decl *sys, int param);
// Of `component`, through the loops over its queries (never written): all of it where its World reaches it too
data_bytes system_query_bytes(const program *prog, const decl *sys, const decl *component);
// Where field `f` of `d` is in its layout; false where that can't be said
bool field_bytes(const decl *d, const struct field *f, int *off, int *size);
// Before the first of those for a program: what they worked out for the last one is gone
void schedule_bytes_reset(void);
// Whether a per-entity system only gathers into the singletons it takes `mut` (decl.gathers)
bool system_gather_check(const program *prog, const decl *sys, bool *little);

// Whether a system's entities are split across threads, a task per chunk of
// them: it runs per entity, and what it changes is its entities' own, in no
// order across them. One system at a time changes the heap, and a singleton is
// everyone's. Its spawns get temporary handles until it's done (tide/jobs.h).
// C is trusted: what it does on several threads at once is the game's to get
// right.
bool system_splits(const decl *sys);
bool system_splits_in_order(const decl *sys);
// ...of which those that change their rows' text, lists or grids, in runs (tide/heap.h, A heap in runs),
// and of those, the ones whose rows queue nothing: their runs are each entity's own, by its identity, not
// shares of the order.
bool system_heap_runs(const decl *sys);
bool system_heap_runs_scattered(const decl *sys);
bool system_logs_groups(const decl *sys);

// For a per-entity system written in Tide whose entities don't go across
// threads: the first thing in it that keeps them in order on one, as "it
// changes the singleton Score", and where in the code (line 0 where there's no
// one place). False, with nothing written, for any other system. `quote` wraps
// names, written as code in `from`'s namespace writes them (put_decl_name).
bool system_one_thread(const decl *sys, const char *quote, const decl *from, sb *out, loc *at);

// Whether a system reads through its World or a query a component it also changes
// through a parameter: it runs on one thread, and writes its rows in place, so
// what it reads of the rows it changed is the same on every machine.
bool world_reads_own_writes(const decl *sys);

// The components code reads (writes = false) or writes through World or queries:
// "Transform and Health". `quote` wraps names, written as code in `from`'s
// namespace writes them (qualified without one). Returns how many there are.
int world_use_names(const decl *sys, bool writes, const char *quote, const decl *from, sb *out);
// The components its queries bind `previous` (decl.previous_reads), named the same way: how many
int previous_read_names(const decl *sys, const char *quote, const decl *from, sb *out);

// The loops a statement holds whose steps run at once, on threads: parallel
// loops, and foreach loops over grids that run as one.
int parallel_loops(const stmt *s);

// A grid type's chunk: its cells' size in bytes, and 1 << shift[i] cells
// along axis i (codegen.c).
void grid_shape(const decl *grid, int *cell, int shift[3]);

// Why `sys` waits for `w->on`, like "both write Transform". `quote` wraps names
// ("`" for Markdown).
void describe_wait(const decl *sys, const system_wait *w, const char *quote, sb *out);

// The file whose namespace a declaration's name is in: its own, or for an
// override in place, the file of what it replaced.
static inline const unit *decl_home(const decl *d)
{
    return d->named_in ? d->named_in : d->unit;
}

// A declaration's name as code in `from`'s namespace writes it: short in the
// same namespace, qualified elsewhere, and always qualified without `from`.
void put_decl_name(sb *out, const decl *d, const char *quote, const decl *from);

// The whole tick's schedule as text, for `tidec --schedule`.
void print_schedule(const program *prog, const char *game, sb *out);
// After it, with a run's measured times (the report `tide run --profile` writes, at `path`): what the systems took
// one after another, the longest chain of waits and the costliest systems. False, having said why, if it can't be read.
bool print_schedule_measured(const program *prog, const char *path, sb *out);
// After it: each parallel loop, what a step of it is reckoned to cost and when its steps go to the threads
void print_parallel_loops(const program *prog, sb *out);

// What the game declares, file by file, as JSON (outline.c), for `tidec --outline` and tide unity's outline.json.
void print_outline(const program *prog, sb *out);
// A declaration's doc, as the outline has it: the `//` lines above `at` (or, `trailing`, a comment after it on its line).
// NULL for none.
const char *outline_doc(const source *src, loc at, bool trailing);

// Parses one file into `prog`. Without `recover`, stops at the first syntax
// error and returns false. With it, reports every syntax error it finds and
// keeps what it could read, skipping a broken statement or declaration: for
// editors, which need structure while code is half typed.
bool parse_file(program *prog, const source *src, token *toks, bool recover);
decl *parse_generic_instance(const decl *generic);
decl *parse_generic_struct_instance(const decl *generic);
// --scene's text as one expression (Battle { side = 50 }), or NULL with the error said
expr *parse_expression_text(program *prog, token *toks);
// A .tweaks file's entries: `Name = value;`, each its qualified name, where it is, its value and that value's text
typedef struct tweak_entry {
    str name;
    loc at;
    expr *value;
    str text;
} tweak_entry;
typedef VEC(tweak_entry) tweak_entries;
bool parse_tweaks_file(program *prog, token *toks, tweak_entries *out);

// Whether the attributes starting at toks[i] (a '[') belong to a field: after
// the last ']' come a type name and a field name. Otherwise they belong to a
// declaration. For recovery, which takes a '[' at column 1 as a declaration.
bool attributes_before_field(const token *toks, int i);
bool check(program *prog);

// A bool known from a checked expression: constants, integer and bool
// comparisons, and their conditional and short-circuit expressions. Shared
// by compile-time choices and control-flow checks; no game code is run.
bool fold_bool(const expr *e, bool *out);

// Definite assignment, as C#'s, for what starts unassigned: a function's or
// method's `out` parameters, which its code assigns before it reads them and
// on every path that returns, and the locals `out` arguments declare, which
// are only read where the call that makes them has run (assigned.c). `code`
// is the function or method whose body it is, or NULL for other code.
void check_assigned(program *prog, const decl *code, const stmt *body);
int switch_choice(const expr *e); // A constant switch's selected arm, or -1 for a runtime selector

// Checks every frag and vert, and the functions they call, for what the GPU
// runs, and plans the shader each mesh draw draws through (program.shaders):
// what it reads, how that's laid out, and its WGSL (shader.c).
void plan_shaders(program *prog);

// How the declaration of the texture `texture` names says it's sampled: the
// [Filter] and [Wrap] of an asset (by its name, or an element of its list or
// map) or of a Grid2<Color> field. Each is its enum member's number, or -1
// where the declaration says none, and for an expression that names no
// declaration: a Texture that's a value (a field's, a local's, a target's
// color), which is sampled as each draw and each Sample says.
void declared_sampling(const expr *texture, int *filter, int *wrap);
// Whether a texture's declaration says [Raw]: an asset by its name, or a grid's field.
bool declared_raw(const expr *texture);
type raw_sample_type(const field *image);
type declared_image_type(const expr *image);
type param_sample_type(const param *p); // A [Raw(T)] parameter's T, Color for one with no typed role
bool texture_collection(type t);        // A List<Texture> or a Map<string, Texture>: a glob's, or a parameter of one
bool image_role_fits(const expr *given, type want); // An image read as `want`: its own role, or a float grid's float
unsigned shader_numeric_outputs(const shader *sh);
unsigned shader_output_types(const shader *sh);
int image_target_format(const expr *image, int color, int depth);
// Format inference (image_target_format, and the checker's [Linear] sources) follows the places an image can come
// from, a field's, a function parameter's or a local's origins, each once a query: image_places_begin starts one,
// and image_place_again says whether `place`'s image `color` has been followed in it already, noting it if not. A
// place followed again adds no image: a recursive helper handing its parameter back to itself, or two fields
// assigned from each other, is a cycle with nothing new in it, and a place many paths lead to is read once.
void image_places_begin(void);
bool image_place_again(const void *place, int color);
// The function whose out or mut parameter makes an image no format inference sees into, among the places image
// `e` can come from (a virtual one, an override, C's; NULL for a built-in's or none), for an error's note.
const struct decl *image_unseen_maker(const expr *e);
void note_unseen_image_maker(const expr *e); // ...said as a note, where there's one
bool image_format_accepts(int format, type value);
bool field_is_raw(const field *f);
bool declared_linear(const expr *texture);
bool field_is_linear(const field *f);
// A field's key in JSON: what its [Json("key")] says, as written between the quotes, or its name.
str json_field_key(const field *f);

// Whether a shader reads a local field of the match's component or singleton
// `d`: its draws are handed d's local part too.
bool shader_reads_local(const shader *sh, const decl *d);

// Which of a draw's textures a frag's or vert's Texture parameter `p` is, -1 for one that's none: a draw gives its
// frag's Texture parameters in their order, then its vert's whose names the frag's don't have. A vert's and a
// frag's parameter of the same name are the one texture (docs/spec.md, Several textures a draw gives).
int shader_given_texture(const decl *vert, const decl *frag, const param *p);
// ...and how many textures that is: what the draw gives after its mesh's arguments.
int shader_given_textures(const decl *vert, const decl *frag);
// Whether code the GPU runs hands a function one of type `t` by its name, the frag's or vert's own, never as a value:
// a struct, a singleton or a component that holds a list, or a singleton or a component that holds a texture
// (docs/spec.md, Structs that hold lists; A function samples the textures of a singleton or a component it's handed).
// Only such a one takes its local fields with it.
bool shader_type_given(type t);

// A tide_shader's initializer's fields for its textures, where any isn't a color read through its own sampler:
// `.texture_reads` and `.texture_samplers`.
void shader_put_texture_reads(sb *o, const shader *sh);

// What's sent of the elements of a list, a grid, a map or a set that code the
// GPU runs reads: an element's parts are a struct's fields, each its own
// parts, and anything else one (an array whole). `leaves` says, part by part,
// which the game's frags and verts read (field.gpu_leaves; NULL: all of
// them), and only those go: their floats, then their ints, each in the
// element's order, as a value's words are anywhere.
int shader_leaves(type t);
// The floats and ints of the parts of `t` that `leaves` says are read, from part *leaf on, which moves past it.
void shader_part_words(type t, const bool *leaves, int *leaf, int *floats, int *ints);
// A number for which parts those are, for the draw list to tell two layouts of one list apart: 0 for all of them.
unsigned shader_layout(type t, const bool *leaves);
// The parts read of what the shader's texture `t` holds, a list's elements or a grid's cells: NULL for all.
const bool *shader_texture_leaves(const shader_texture *t);

// Every shader's sources as text, for `tidec --shaders`.
void print_shaders(const program *prog, sb *out);
// ...and each one's SPIR-V into `dir`, as <n>.spv in that order, with a line
// for each in `out`, for `tidec --spirv`: false, having said why, if one's
// WGSL didn't become SPIR-V or a file couldn't be written.
bool write_spirv(const program *prog, const char *dir, sb *out);
// ...or its HLSL, as <n>.hlsl, for `tidec --hlsl` (hlsl.h).
bool write_hlsl(const program *prog, const char *dir, sb *out);
// ...or the kernels of a file of the renderer's own (platform/src/cull.tide) as C, for `tidec --kernels`: each
// one's WGSL, SPIR-V and tide_shader, and an enum of where each field of its values goes (its storage slot, its
// texture and the uniform int that holds its count, its uniform words), which the renderer binds by.
bool write_kernels(const program *prog, const char *path);
