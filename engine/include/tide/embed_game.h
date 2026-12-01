#pragma once

// What a game's generated C gives tide/embed.h (tidec --embed): each frame's
// view packet, its commands from another program, its scenes by name, and
// what of its types its data layout (tide/layout.h) doesn't say.
//
// The view packet is what views would see this frame, as plain bytes another
// language reads in place: no pointers, nothing the compiler pads, every
// count checkable against its size.
//
//   header, 48 bytes:  u32 magic "TIDV", u32 version, u64 the game's hash
//                      (tide_game.hash), u32 size, u32 flags (1: in a
//                      match), u32 tick, u32 verified tick, f32 alpha,
//                      u32 entities, u32 sections, u32 0
//   entities, 32 bytes each: u64 birth, u64 lineage, u32 flags (1: this
//                      machine's player owns it, 2: a player owns it, 4: a
//                      local entity, this machine's, whose birth and lineage
//                      are its local world's, a namespace of their own),
//                      u32 prefab (UINT32_MAX: none; the game's prefab, by
//                      its number among tide_embed_game.prefabs, a local
//                      entity says where it's the root of one that local
//                      code spawned or loaded: the match's say none yet),
//                      u32 parent (its place
//                      among the entities, UINT32_MAX: a root; a local
//                      entity's is a local entity's), u32 born (optional
//                      presentation metadata; logical identity is solely the
//                      complete birth/lineage key). The match's entities come
//                      first, then the local entities the other program shows
//                      (tide_packet.shown_local), in a match or not.
//   sections, each from an 8-byte boundary, a 24-byte header first:
//                      u32 kind, u32 type (the layout's type), u32 count,
//                      u32 stride, u32 bytes (after the header), u32 0
//     COMPONENT, COMPONENT_LOCAL: count u32 rows (places among the
//                      entities), up to 8 bytes, then count values. A
//                      component's section has the local entities' rows of it
//                      after the match's, in its own type and layout (the
//                      layout's local placement of a component, which the
//                      local world keeps, names no section)
//     SINGLETON, SINGLETON_LOCAL: one value (a local singleton's is a
//                      SINGLETON of its own type, in the embed's packet,
//                      outside a match too)
//     STRINGS:         count {u32 offset, u32 length} entries, then the bytes
//                      they're in, each entry's from a multiple of 8 of them,
//                      so it's read in place. A text, list, map, set or grid field of a
//                      value holds an entry's place + 1 here (a map's or set's
//                      in its first word, the rest zero), 0 for empty. Text is
//                      its UTF-8; a list, its elements side by side; a map, u32
//                      count, u32 0, its keys side by side (to 8 bytes), then
//                      its values, in the order they were added; a set, the
//                      same with no values; a grid, 12 i32s {dims, cell bytes,
//                      shift[3], size[3] (0 where open), chunks, 0, 0, 0},
//                      then each chunk: i32 chunk position[3], 0,
//                      then its cells (tide_grid_place's order, to 8 bytes).
//                      Each holds the packet's handles of what it holds in turn.
//     EVENTS:          count records, in the order they were heard (stride
//                      0): the match's events this machine heard since the
//                      last packet, as its local handlers hear them, each a
//                      40-byte header: u32 size (the record's, a multiple of
//                      8), u32 type (the schema's), u32 flags (1: heard as
//                      predicted, as `local event(Hit hit)` hears it; 2: once
//                      the server confirmed its tick, as `local event(verified
//                      Hit hit)`), u32 tick, u64 target birth, u64 target
//                      lineage (zeros: the world), u32 target place (among
//                      the entities, UINT32_MAX: none, or not the same entity
//                      now), u32 0; then its value, its text and lists in
//                      STRINGS.

#include <stdbool.h>
#include <stdint.h>

#include "tide/layout.h"
#include "tide/entity.h"
#include "tide/list.h"

#define TIDE_PACKET_MAGIC 0x56444954u // "TIDV"
#define TIDE_PACKET_VERSION 6u
#define TIDE_PACKET_HEADER 48u
#define TIDE_PACKET_ENTITY 32u
#define TIDE_PACKET_SECTION 24u
#define TIDE_PACKET_EVENT 40u // An EVENTS record's header
#define TIDE_PACKET_NONE 0xFFFFFFFFu
#define TIDE_PACKET_LOCAL_ENTITY 4u // An entity's flag: one of this machine's local world

typedef enum tide_packet_kind {
    TIDE_PACKET_COMPONENT = 1,
    TIDE_PACKET_SINGLETON = 2,
    TIDE_PACKET_COMPONENT_LOCAL = 3,
    TIDE_PACKET_SINGLETON_LOCAL = 4,
    TIDE_PACKET_STRINGS = 5,
    TIDE_PACKET_EVENTS = 6,
} tide_packet_kind;

// A packet being written, and what it keeps from frame to frame to write the
// next with: its buffers grow, and stay.
typedef struct tide_packet {
    uint8_t *bytes;
    uint32_t size;
    uint32_t capacity;
    uint32_t sections;
    uint8_t *text; // STRINGS' bytes, and its entries
    uint32_t text_size, text_capacity;
    uint32_t *entries;
    uint32_t entry_count, entry_capacity;
    struct tide_packet_entity_entry *entity_places;
    uint32_t entity_place_capacity, entity_place_count;
    struct tide_packet_entity_entry *local_places; // ...and the local entities', whose handles are another world's
    uint32_t local_place_capacity, local_place_count;
    // What of the match the other program reads, which is all the packet carries: a bit for each of the schema's
    // types below `wanted_types`, set for a component (its local fields with it), a singleton (likewise) or an event
    // that's read. NULL, and any type past them: read. The match's entities are always there. The host's to set before
    // each packet, and to keep where it is: a game's taps read it between two packets.
    const uint64_t *wanted;
    uint32_t wanted_types;
    // Which of this machine's local entities the packet carries: those that have a component whose bit is set here
    // (the schema's types below `shown_local_types`), each with the components `wanted` says. NULL: none. The host's,
    // as `wanted` is.
    const uint64_t *shown_local;
    uint32_t shown_local_types;
    // ...and those that are a local prefab's root whose bit is set here, by the prefab's number among the game's
    // (tide_embed_game.prefabs, below `shown_local_prefab_count`): local code's Spawn or Scene.Load of one. NULL: none.
    // Every local entity carried says its prefab where it's the root of one (its row's prefab), however it's shown.
    const uint64_t *shown_local_prefabs;
    uint32_t shown_local_prefab_count;
    // The last packet written again, with what's wanted now: it carries the events the last one did, where a new
    // frame's carries those heard since
    bool again;
} tide_packet;

// Whether the packet carries the schema's type `type`
static inline bool tide_packet_wants(const tide_packet *p, const uint32_t type)
{
    return !p->wanted || type >= p->wanted_types || (p->wanted[type >> 6] >> (type & 63u) & 1u) != 0;
}

// Whether the packet carries the local entities that have the schema's component `type`
static inline bool tide_packet_shows_local(const tide_packet *p, const uint32_t type)
{
    return p->shown_local && type < p->shown_local_types && (p->shown_local[type >> 6] >> (type & 63u) & 1u) != 0;
}

// ...and the local entities that are the root of the prefab `prefab` (UINT32_MAX: none)
static inline bool tide_packet_shows_local_prefab(const tide_packet *p, const uint32_t prefab)
{
    return p->shown_local_prefabs && prefab < p->shown_local_prefab_count && (p->shown_local_prefabs[prefab >> 6] >> (prefab & 63u) & 1u) != 0;
}

// Starts the frame's packet: an empty one with room for the header.
void tide_packet_begin(tide_packet *p);
// `size` more bytes at the end, zeroed, from an 8-byte boundary when `align8`: where they go.
uint8_t *tide_packet_grow(tide_packet *p, uint32_t size, bool align8);
// A section of `count` values of `stride` bytes, and for components their rows, at the end: where its values go.
uint8_t *tide_packet_section(tide_packet *p, tide_packet_kind kind, uint32_t type, uint32_t count, uint32_t stride,
                             uint32_t **rows);
// `size` bytes kept in STRINGS: what a field holds for them (0 for none).
uint32_t tide_packet_text(tide_packet *p, const void *bytes, uint32_t size);
// A list's elements of `element` bytes each, side by side, kept in STRINGS: what its field holds (0 for none).
uint32_t tide_packet_list(tide_packet *p, tide_list list, uint32_t element);
// This frame's exact logical-key map. Null is ignored/missing; registering the
// same key again replaces its place (the selected authoritative view wins).
void tide_packet_entity_place(tide_packet *p, tide_entity entity, uint32_t place);
uint32_t tide_packet_find_entity(const tide_packet *p, tide_entity entity);
// ...and the local entities', a map of their own
void tide_packet_local_place(tide_packet *p, tide_entity entity, uint32_t place);
uint32_t tide_packet_find_local(const tide_packet *p, tide_entity entity);
// Ends the packet: STRINGS, then the header's counts.
void tide_packet_end(tide_packet *p, uint64_t hash, bool in_match, uint32_t tick, uint32_t verified_tick, float alpha,
                     uint32_t entities);
void tide_packet_free(tide_packet *p);

// A field of a type the layout calls plain that another language reads otherwise.
typedef enum tide_embed_field_kind {
    TIDE_EMBED_TEXT = 1,   // A packet's STRINGS entry
    TIDE_EMBED_LIST = 2,   // ...of `element` bytes each, `element_type` the layout's type of them, or -1
    TIDE_EMBED_MAP = 3,    // Not in the packet: 0
    TIDE_EMBED_GRID = 4,   // Not in the packet: 0
    TIDE_EMBED_ENTITY = 5, // tide_entity: 64-bit birth and lineage
} tide_embed_field_kind;

typedef struct tide_embed_field {
    int32_t type;      // The layout's type it's a field of
    const char *name;  // ...and its name there
    uint32_t kind;     // tide_embed_field_kind
    uint32_t element;  // A list's element size
    int32_t element_type;
} tide_embed_field;

typedef struct tide_embed_named {
    const char *name;
    int32_t type; // The layout's type
} tide_embed_named;

typedef struct tide_embed_game {
    uint32_t component_count; // The match's components, by the layout's type: what the packet's sections say
    const int32_t *components;
    const int32_t *component_locals; // ...each one's local fields, or -1
    const bool *component_scenes;    // ...whether it's a scene's: the tag of the entities a loaded scene holds
    uint32_t singleton_count;
    const int32_t *singletons;
    const int32_t *singleton_locals;
    uint32_t command_count;
    const tide_embed_named *commands;
    uint32_t scene_count; // Scenes a match can start in, by name
    const char *const *scenes;
    uint32_t prefab_count;
    const char *const *prefabs;
    uint32_t field_count;
    const tide_embed_field *fields;
    // Types the layout hasn't, the commands' and then the events' this program hears: the schema numbers them after
    // the layout's, in this order
    uint32_t extra_type_count;
    const tide_layout_type *extra_types;
    // Writes the frame's packet: `world` blended from `previous` by `alpha`, as views see it, with this machine's
    // `local` state. `world` NULL outside a match, where the packet has the local singletons alone.
    void (*view)(const void *world, const void *previous, float alpha, const void *local, uint32_t verified_tick,
                 tide_packet *out);
    // Sends a command from another program, as local code's Send: `type` the schema's, to the entity `target` (birth and
    // lineage; zeros for none), `value` its bytes, and for one holding text or lists, theirs after them as STRINGS
    // lays them out (u32 count, its {offset, length} entries, the bytes), each field holding its entry's place + 1, 0
    // for empty. False for a type that's no command, bytes that aren't its, text that isn't UTF-8, a list of what
    // holds text, or one too big for a command, which local code's Send would end the program for.
    bool (*command)(void *local, int32_t type, uint64_t target_birth, uint64_t target_lineage, const void *value,
                    uint32_t size);
    // A tide_start for the scene named `scene`: false for none of that name.
    bool (*start)(void *start, const char *scene);
    // The game's schema as JSON (tide_schema_json) into `out`, as much as `capacity` holds with its NUL: its length
    uint32_t (*schema)(char *out, uint32_t capacity);
    // A match component's, a command's or a local singleton's of the game's value with its fields' declared defaults
    // into `out`, its text and lists empty: false for a type that's none of those or a size that isn't its.
    bool (*defaults)(int32_t type, void *out, uint32_t size);
    // The match's events whose records the packet carries (EVENTS), by the schema's type
    uint32_t event_count;
    const tide_embed_named *events;
    // Gives a local field what another program has for it: the `size` bytes of `value` into the field at `offset` of
    // the local fields `type` (the layout's: a component's, of the entity `birth`/`lineage`, or a singleton's; or, by
    // a component's own type, the component of the local entity `birth`/`lineage`, all of whose fields are local).
    // Only a field that's a Texture of its own takes one, its value a tide_texture_ref, which is all the game's local
    // state takes from outside: false for any other type, offset or size, and for no entity where one is needed.
    bool (*set_local)(void *local, int32_t type, uint32_t offset, uint64_t birth, uint64_t lineage, const void *value,
                      uint32_t size);
    // Writes local state from another program: the whole of the local fields `type` (the layout's: a component's, of
    // the entity `birth`/`lineage`, or a match singleton's), of a local singleton of the game's, or, by a component's
    // own type, of the component of the local entity `birth`/`lineage`, as the view packet lays them out, their text
    // and containers after them as a command's are (u32 count, its {offset, length}
    // entries, the bytes), each held as its entry's place + 1, 0 for empty, and TIDE_EMBED_KEEP (0xFFFFFFFF) for one
    // left as it is. Lists are their elements side by side, maps and sets and grids as the packet's STRINGS has them
    // (a grid's chunks of any size). Rendering resources, sounds, fonts and Tide's own structs keep what they have
    // (tide_embed_local_texture gives a Texture), and inside a container they're zero; a bool that isn't 0 or 1 and a
    // char that's no character are their zero. All or nothing: false, with nothing written, for a type that's no such
    // local state, too few bytes, no entity where one's needed, a handle past what follows, text that isn't UTF-8, or
    // a container that isn't what it says, and for a local entity that isn't there or hasn't the component.
    bool (*write_local)(void *local, int32_t type, uint64_t birth, uint64_t lineage, const void *value, uint32_t size);
    // Components on local entities: each one's local placement (a type of the layout's beside the component's own, of
    // the same value, which the local world keeps) and the component it places, which is what the packet's sections,
    // write_local and set_local name it by
    uint32_t placement_count;
    const int32_t *placements;
    const int32_t *placement_of;
} tide_embed_game;

// The schema another program binds a game by, as JSON: the layout's types with their fields' offsets, what each
// is (a component, a singleton, a component's or singleton's local fields, a component's local placement with the
// component it places ("of"), a command or an event after the layout's, or a struct), whether a component is a scene's, a component's or command's default value (its bytes as
// hex), its enums, commands, events, prefabs and scenes. Into `out`, as much as `capacity` holds with a NUL; returns its whole length, so a call with no
// room says how much to make.
#define TIDE_SCHEMA_ABI 1u
uint32_t tide_schema_json(const tide_layout *layout, const tide_embed_game *embed, uint64_t hash, const char *game,
                          uint32_t tick_rate, char *out, uint32_t capacity);
