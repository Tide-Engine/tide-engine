#pragma once

#include <stdbool.h>
#include <stdint.h>

// A game's data layout, for hot reloading under `tide run` (see tide/host.h):
// its types, and where each world keeps what, by name. With it, a world can be
// carried over to a build of the game whose layout changed. tidec only writes
// it when asked (codegen_options.layout), so games tide builds don't have it.

// How a field carries over to a field of the same name.
typedef enum tide_layout_kind {
    TIDE_LAYOUT_PLAIN,  // As it is, to a field of the same type
    TIDE_LAYOUT_INT,    // int and int vectors (`dim` numbers): also to floats and longs, as ints convert
    TIDE_LAYOUT_FLOAT,  // float and float vectors
    TIDE_LAYOUT_LONG,   // long (`dim` 1): also to floats
    TIDE_LAYOUT_ENUM,   // An enum's member (`decl`), by its name
    TIDE_LAYOUT_STRUCT, // Another type (`decl`), field by field
    TIDE_LAYOUT_BYTE,   // byte (`dim` 1): also to ints, longs and floats
    TIDE_LAYOUT_DOUBLE, // double and double vectors; byte/int/long/float widen into these
} tide_layout_kind;

typedef struct tide_layout_field {
    const char *name;
    const char *type; // Its type's name
    uint32_t kind;    // tide_layout_kind
    uint32_t dim;     // Numeric kinds: how many numbers
    int32_t decl;     // TIDE_LAYOUT_STRUCT: a type; TIDE_LAYOUT_ENUM: an enum
    uint32_t offset;
    uint32_t size;
    // A component's or singleton's field that holds text, lists, maps, sets
    // or grids: the id of the heap they're in (tide/heap.h, A world's heaps),
    // 0 for the world's own. Its handles say that id, so the field only
    // carries over to a build where it's the same.
    uint32_t heap;
    // The engine's own (a command's sequence, a ghost's, a scene's audience): carried over like any other, and in no
    // tool, which neither shows nor changes it (tide/inspect.h)
    bool hidden;
} tide_layout_field;

// A component, singleton, input or struct.
typedef struct tide_layout_type {
    const char *name;
    uint32_t size;
    bool scene; // A scene's component: its entity is the scene
    uint32_t field_count;
    const tide_layout_field *fields;
    void (*defaults)(void *value); // A value with every field's declared default; text and lists empty
} tide_layout_type;

typedef struct tide_layout_member {
    const char *name;
    int32_t value;
} tide_layout_member;

typedef struct tide_layout_enum {
    const char *name;
    uint32_t member_count;
    const tide_layout_member *members;
} tide_layout_enum;

// Where a singleton is in its world's struct, or which column of an
// archetype a component's lanes start at (tide_lane_width bytes of it in each).
typedef struct tide_layout_place {
    int32_t type;
    uint32_t offset;
    // In an archetype: a sparse component, kept as a presence byte at `offset`
    // (1 while the row has it) and its lanes after it, rather than in an
    // archetype of its own.
    bool sparse;
} tide_layout_place;

// An archetype's columns (tide/table.h): the entity, the scene each is in
// (`scenes`), then its components' lanes (after a presence byte, for a sparse one).
typedef struct tide_layout_archetype {
    bool scenes;
    uint32_t component_count;
    const tide_layout_place *components; // Their columns, in order
} tide_layout_archetype;

// A world's table of tasks (tide/table.h, one column): those of an async
// function or handler, named with a fingerprint of its code and its frame's
// layout, so a waiting task only carries over to a build where both are the
// same.
typedef struct tide_layout_tasks {
    const char *name;
    uint32_t size; // A row's
} tide_layout_tasks;

// The match (tide_world) or the local world (tide_local), as its bytes are
// (tide_world_pack): its struct with the storage zeroed, then its entity
// table, its archetypes' tables in this order, its queue, its tables of tasks
// in this order, its tables of local fields in this order, its residents'
// canonical bytes in this order, and its heap.
typedef struct tide_layout_world {
    uint32_t size; // Of its struct
    uint32_t singleton_count;
    const tide_layout_place *singletons;
    uint32_t archetype_count;
    const tide_layout_archetype *archetypes;
    int32_t input;         // The match: the input's type, or -1
    uint32_t inputs;       // ...its players' and the server's inputs, in the struct,
    uint32_t previous;     // ...and last tick's
    uint32_t input_count;
    bool heap;             // It has a heap
    uint32_t task_count;
    const tide_layout_tasks *tasks;
    uint32_t task_order;   // With tasks: where its struct counts the tasks started so far
    uint32_t frames;       // With tasks, the local world: where it counts its frames, which its tasks wait for
    // The local world: what it keeps for the match's entities, the local
    // fields of the match's components (tide/attached.h). Each is a table of
    // three columns: the entity, a value of the place's type, "<Component>
    // local", which carries over by that name, and what the entity was born
    // as.
    uint32_t attached_count;
    const tide_layout_place *attached;
    // The match: its singletons' Resident fields (tide/resident.h), in the order
    // their canonical bytes come after the tables of local fields, each named
    // "Namespace.Singleton.field", which carries over by that name.
    uint32_t resident_count;
    const char *const *residents;
    uint32_t identity_clock; // Match's uint64 logical Entity clock offset; 0 for local/handwritten worlds without one.
    uint32_t lifecycle_occurrences; // Clock-local uint64 occurrence counters, one per public player identity.
    uint32_t lifecycle_count;
    uint32_t main_occurrence; // Clock-local uint64 occurrence of implicit Main roots; 0 when absent.
    // Each of `archetypes`' number among the game's, which its entities' locations name: the match's and the local
    // world's archetypes are numbered together, in the game's order, so a world's need not be 0, 1, 2... NULL: their
    // places in `archetypes` (a layout read back from bytes, which only says what a world was)
    const uint32_t *archetype_numbers;
} tide_layout_world;

typedef struct tide_layout {
    uint32_t type_count;
    const tide_layout_type *types;
    uint32_t enum_count;
    const tide_layout_enum *enums;
    tide_layout_world match;
    tide_layout_world local;
} tide_layout;
