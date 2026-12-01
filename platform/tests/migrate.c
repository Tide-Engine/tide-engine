// Carrying a world over to a build whose data layout changed (tide/migrate.h):
// the rules, on an old and a new layout written by hand, then the layout tidec
// describes for platform/tests/migrate.tide.

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "tide/checkpoint.h"
#include "tide/migrate.h"
#include "tide_test.h"

extern const tide_layout tide_game_layout;

#define FIELD(T, f, type, kind, dim, decl) {#f, type, kind, dim, decl, offsetof(T, f), sizeof(((T *)0)->f), 0, false}

TIDE_TEST(migrate_preserves_logical_entity_clock_at_a_changed_header_offset)
{
    typedef struct before_header { uint64_t padding, clock, occurrences[2], main_occurrence; } before_header;
    typedef struct after_header { uint64_t padding[3], clock, occurrences[3], main_occurrence; } after_header;
    tide_layout before = {.match = {.size = sizeof(before_header), .input = -1,
        .identity_clock = offsetof(before_header, clock),
        .lifecycle_occurrences = offsetof(before_header, occurrences), .lifecycle_count = 2,
        .main_occurrence = offsetof(before_header, main_occurrence)}};
    tide_layout after = {.match = {.size = sizeof(after_header), .input = -1,
        .identity_clock = offsetof(after_header, clock),
        .lifecycle_occurrences = offsetof(after_header, occurrences), .lifecycle_count = 3,
        .main_occurrence = offsetof(after_header, main_occurrence)}};
    uint8_t bytes[128] = {0};
    const uint64_t clock = (UINT64_C(1) << 40) + 73;
    memcpy(bytes + before.match.identity_clock, &clock, sizeof clock);
    const uint64_t occurrences[2] = {7, (UINT64_C(1) << 38) + 11};
    memcpy(bytes + before.match.lifecycle_occurrences, occurrences, sizeof occurrences);
    const uint64_t main_occurrence = (UINT64_C(1) << 34) + 9;
    memcpy(bytes + before.match.main_occurrence, &main_occurrence, sizeof main_occurrence);
    tide_writer writer = {bytes, sizeof bytes, before.match.size, false, false};
    tide_entities empty = {0};
    tide_entities_pack(&empty, &writer);
    tide_write_u32(&writer, 0);
    TIDE_REQUIRE(!writer.overflow);
    void *migrated = NULL;
    uint32_t size = 0;
    tide_migration result;
    TIDE_REQUIRE(tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    uint64_t actual = 0;
    memcpy(&actual, (const uint8_t *)migrated + after.match.identity_clock, sizeof actual);
    TIDE_CHECK(actual == clock);
    uint64_t carried[3];
    memcpy(carried, (const uint8_t *)migrated + after.match.lifecycle_occurrences, sizeof carried);
    TIDE_CHECK(carried[0] == occurrences[0] && carried[1] == occurrences[1] && carried[2] == 0);
    memcpy(&actual, (const uint8_t *)migrated + after.match.main_occurrence, sizeof actual);
    TIDE_CHECK(actual == main_occurrence);
    free(migrated);

    after.match.main_occurrence = after.match.size - 1;
    uint32_t layout_size = 0;
    void *layout_bytes = tide_layout_pack(&after, &layout_size);
    TIDE_REQUIRE(layout_bytes != NULL);
    TIDE_CHECK(tide_layout_unpack(layout_bytes, layout_size) == NULL);
    free(layout_bytes);
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    after.match.main_occurrence = offsetof(after_header, main_occurrence);
    before.match.main_occurrence = 0;
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    before.match.main_occurrence = offsetof(before_header, main_occurrence);

    // A missing, zero or out-of-bounds clock cannot silently restart IDs.
    memset(bytes + before.match.identity_clock, 0, sizeof clock);
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    TIDE_CHECK(migrated == NULL && size == 0 && strstr(result.failed, "clock") != NULL);
    before.match.identity_clock = before.match.size - 1;
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    before.match.identity_clock = 0;
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
    before.match.identity_clock = offsetof(before_header, clock);
    before.match.lifecycle_count = UINT32_MAX;
    TIDE_CHECK(!tide_migrate_world(&before, &before.match, bytes, writer.size, &after, &after.match, &migrated, &size, &result));
}

typedef struct aligned_local {
    int64_t kept, added;
} aligned_local;

static void aligned_local_defaults(void *value)
{
    // Fail portably before a typed store: Windows ASan does not check alignment.
    TIDE_REQUIRE((uintptr_t)value % _Alignof(aligned_local) == 0);
    *(aligned_local *)value = (aligned_local){.added = 99};
}

TIDE_TEST(migrate_local_defaults_are_aligned_at_every_packed_offset)
{
    const tide_layout_field fields[] = {
        FIELD(aligned_local, kept, "long", TIDE_LAYOUT_LONG, 1, -1),
        FIELD(aligned_local, added, "long", TIDE_LAYOUT_LONG, 1, -1),
    };
    const tide_layout_type old_type = {"Unit local", sizeof(int64_t), false, 1, fields, NULL};
    const tide_layout_type new_type = {"Unit local", sizeof(aligned_local), false, 2, fields, aligned_local_defaults};
    const tide_layout_place attached = {0, 0, false};
    tide_layout before = {.type_count = 1, .types = &old_type,
        .local = {.input = -1, .attached_count = 1, .attached = &attached}};
    tide_layout after = {.type_count = 1, .types = &new_type, .local = before.local};
    const tide_entity entities[] = {{3, 1}, {7, 5}, {9, 3}};
    const int64_t values[] = {INT64_C(0x1122334455667788), -7, 42};
    const uint32_t born[] = {15, 27, 39};
    for (uint32_t prefix = 1; prefix <= _Alignof(aligned_local); prefix++) {
        before.local.size = after.local.size = prefix;
        for (uint32_t count = 1; count <= 3; count++) {
            uint8_t packed[256] = {0};
            tide_writer writer = {packed, sizeof packed, prefix, false, false};
            tide_entities empty = {0};
            tide_entities_pack(&empty, &writer);
            tide_write_u32(&writer, 0); // No queued changes
            tide_write_u32(&writer, count);
            tide_write_bytes(&writer, entities, count * sizeof *entities);
            tide_write_bytes(&writer, values, count * sizeof *values);
            tide_write_bytes(&writer, born, count * sizeof *born);
            TIDE_REQUIRE(!writer.overflow);
            void *bytes = NULL;
            uint32_t size = 0;
            tide_migration migration;
            TIDE_REQUIRE(tide_migrate_world(&before, &before.local, packed, writer.size,
                &after, &after.local, &bytes, &size, &migration));
            tide_reader reader = {bytes, size, prefix, false};
            TIDE_REQUIRE(tide_entities_unpack(&empty, &reader));
            TIDE_CHECK(tide_read_u32(&reader) == 0);
            TIDE_CHECK(tide_read_u32(&reader) == count);
            const void *ids = tide_read_bytes(&reader, count * sizeof *entities);
            TIDE_REQUIRE(ids != NULL);
            TIDE_CHECK(memcmp(ids, entities, count * sizeof *entities) == 0);
            for (uint32_t row = 0; row < count; row++) {
                aligned_local value;
                const void *at = tide_read_bytes(&reader, sizeof value);
                TIDE_REQUIRE(at != NULL);
                memcpy(&value, at, sizeof value);
                TIDE_CHECK(value.kept == values[row] && value.added == 99);
            }
            for (uint32_t row = 0; row < count; row++) TIDE_CHECK(tide_read_u32(&reader) == born[row]);
            TIDE_CHECK(!reader.failed && reader.at == size);
            tide_entities_free(&empty);
            free(bytes);
        }
    }
}

typedef struct byte_before {
    uint8_t a, b, c, keep;
    int32_t narrow;
} byte_before;

typedef struct byte_after {
    int32_t a;
    int64_t b;
    float c;
    uint8_t keep, narrow;
} byte_after;

static void byte_after_defaults(void *value)
{
    memset(value, 0, sizeof(byte_after));
    ((byte_after *)value)->narrow = 9;
}

typedef struct double_before {
    uint8_t small;
    int32_t count;
    int64_t large;
    float scalar;
    tide_float3 vector;
    double retained;
    double narrowed;
} double_before;

typedef struct double_after {
    double small, count, large, scalar;
    tide_double3 vector;
    double retained;
    float narrowed;
} double_after;

static void double_after_defaults(void *value)
{
    memset(value, 0, sizeof(double_after));
    ((double_after *)value)->narrowed = 7.0f;
}

TIDE_TEST(migrate_double_fields_widen_and_narrowing_resets_to_defaults)
{
    const tide_layout_field before_fields[] = {
        FIELD(double_before, small, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(double_before, count, "int", TIDE_LAYOUT_INT, 1, -1),
        FIELD(double_before, large, "long", TIDE_LAYOUT_LONG, 1, -1),
        FIELD(double_before, scalar, "float", TIDE_LAYOUT_FLOAT, 1, -1),
        FIELD(double_before, vector, "float3", TIDE_LAYOUT_FLOAT, 3, -1),
        FIELD(double_before, retained, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_before, narrowed, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
    };
    const tide_layout_field after_fields[] = {
        FIELD(double_after, small, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_after, count, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_after, large, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_after, scalar, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_after, vector, "double3", TIDE_LAYOUT_DOUBLE, 3, -1),
        FIELD(double_after, retained, "double", TIDE_LAYOUT_DOUBLE, 1, -1),
        FIELD(double_after, narrowed, "float", TIDE_LAYOUT_FLOAT, 1, -1),
    };
    const tide_layout_type before_type = {"Numbers", sizeof(double_before), false, 7, before_fields, NULL};
    const tide_layout_type after_type = {"Numbers", sizeof(double_after), false, 7, after_fields, double_after_defaults};
    const tide_layout_place place = {0, 0, false};
    const tide_layout before = {.type_count = 1, .types = &before_type,
        .match = {.size = sizeof(double_before), .singleton_count = 1, .singletons = &place, .input = -1}};
    const tide_layout after = {.type_count = 1, .types = &after_type,
        .match = {.size = sizeof(double_after), .singleton_count = 1, .singletons = &place, .input = -1}};
    uint8_t packed[1024];
    const double_before header = {255, -123, INT64_C(5000000000), .125f, {1, 2, 3}, 1000000000.125, 123};
    tide_writer writer = {packed, sizeof packed, 0, false, false};
    tide_write_bytes(&writer, &header, sizeof header);
    tide_entities entities = {0};
    tide_entities_pack(&entities, &writer);
    tide_write_u32(&writer, 0);
    TIDE_REQUIRE(!writer.overflow);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration migration;
    TIDE_REQUIRE(tide_migrate_world(&before, &before.match, packed, writer.size, &after, &after.match,
                                   &bytes, &size, &migration));
    TIDE_REQUIRE(size >= sizeof(double_after));
    double_after result;
    memcpy(&result, bytes, sizeof result);
    TIDE_CHECK(result.small == 255 && result.count == -123 && result.large == 5000000000.0);
    TIDE_CHECK(result.scalar == .125 && result.vector.x == 1 && result.vector.y == 2 && result.vector.z == 3);
    TIDE_CHECK(result.retained == 1000000000.125 && result.narrowed == 7.0f);
    TIDE_CHECK(tide_layout_fields_reset(&before, &after) == 1);
    free(bytes);
    tide_entities_free(&entities);
}

TIDE_TEST(migrate_byte_fields_widen_and_keep_their_unsigned_value)
{
    const tide_layout_field before_fields[] = {
        FIELD(byte_before, a, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(byte_before, b, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(byte_before, c, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(byte_before, keep, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(byte_before, narrow, "int", TIDE_LAYOUT_INT, 1, -1),
    };
    const tide_layout_field after_fields[] = {
        FIELD(byte_after, a, "int", TIDE_LAYOUT_INT, 1, -1),
        FIELD(byte_after, b, "long", TIDE_LAYOUT_LONG, 1, -1),
        FIELD(byte_after, c, "float", TIDE_LAYOUT_FLOAT, 1, -1),
        FIELD(byte_after, keep, "byte", TIDE_LAYOUT_BYTE, 1, -1),
        FIELD(byte_after, narrow, "byte", TIDE_LAYOUT_BYTE, 1, -1),
    };
    const tide_layout_type before_type = {"Bytes", sizeof(byte_before), false, 5, before_fields, NULL};
    const tide_layout_type after_type = {"Bytes", sizeof(byte_after), false, 5, after_fields, byte_after_defaults};
    const tide_layout_place place = {0, 0, false};
    const tide_layout before = {.type_count = 1, .types = &before_type,
        .match = {.size = sizeof(byte_before), .singleton_count = 1, .singletons = &place, .input = -1}};
    const tide_layout after = {.type_count = 1, .types = &after_type,
        .match = {.size = sizeof(byte_after), .singleton_count = 1, .singletons = &place, .input = -1}};
    uint8_t packed[1024];
    const byte_before header = {255, 128, 200, 231, 77};
    tide_writer w = {packed, sizeof packed, 0, false, false};
    tide_write_bytes(&w, &header, sizeof header);
    tide_entities entities = {0};
    tide_entities_pack(&entities, &w);
    tide_write_u32(&w, 0); // Empty command queue.
    TIDE_REQUIRE(!w.overflow);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration migration;
    TIDE_REQUIRE(tide_migrate_world(&before, &before.match, packed, w.size, &after, &after.match,
                                   &bytes, &size, &migration));
    TIDE_REQUIRE(size >= sizeof(byte_after));
    byte_after result;
    memcpy(&result, bytes, sizeof result);
    TIDE_CHECK(result.a == 255 && result.b == 128 && result.c == 200.0f);
    TIDE_CHECK(result.keep == 231 && result.narrow == 9);
    TIDE_CHECK(tide_layout_fields_reset(&before, &after) == 1);
    tide_entities_free(&entities);
    free(bytes);
}

// ---------------------------------------------------------------------------
// The old build: enum Kind { A, B, C }; Ball, Tag and the scene Arena; Rules;
// the input In. Its archetypes: Ball; Ball and Tag; Arena; Tag. Each has the
// entity column, then the scene's, then its components' lanes: 4 bytes each.

enum { OLD_A, OLD_B, OLD_C };

typedef struct old_ball {
    int32_t hits;
    tide_float2 pos;
    int32_t kind;
    int32_t gone;
} old_ball;

typedef struct old_tag {
    int32_t v;
} old_tag;

typedef struct old_arena {
    int32_t size;
} old_arena;

typedef struct old_rules {
    int32_t lives;
    int32_t speed;
} old_rules;

typedef struct old_in {
    float move;
} old_in;

// The struct its world's bytes start with
typedef struct old_world {
    old_rules rules;
    old_in inputs[3];
    old_in previous[3];
} old_world;

static void old_ball_defaults(void *v)
{
    *(old_ball *)v = (old_ball){0};
}

static void old_tag_defaults(void *v)
{
    *(old_tag *)v = (old_tag){0};
}

static void old_arena_defaults(void *v)
{
    *(old_arena *)v = (old_arena){0};
}

static void old_rules_defaults(void *v)
{
    *(old_rules *)v = (old_rules){0};
}

static void old_in_defaults(void *v)
{
    *(old_in *)v = (old_in){0};
}

static const tide_layout_field old_ball_fields[] = {
    FIELD(old_ball, hits, "int", TIDE_LAYOUT_INT, 1, -1),
    FIELD(old_ball, pos, "float2", TIDE_LAYOUT_FLOAT, 2, -1),
    FIELD(old_ball, kind, "Kind", TIDE_LAYOUT_ENUM, 0, 0),
    FIELD(old_ball, gone, "int", TIDE_LAYOUT_INT, 1, -1),
};
static const tide_layout_field old_tag_fields[] = {FIELD(old_tag, v, "int", TIDE_LAYOUT_INT, 1, -1)};
static const tide_layout_field old_arena_fields[] = {FIELD(old_arena, size, "int", TIDE_LAYOUT_INT, 1, -1)};
static const tide_layout_field old_rules_fields[] = {
    FIELD(old_rules, lives, "int", TIDE_LAYOUT_INT, 1, -1),
    FIELD(old_rules, speed, "int", TIDE_LAYOUT_INT, 1, -1),
};
static const tide_layout_field old_in_fields[] = {FIELD(old_in, move, "float", TIDE_LAYOUT_FLOAT, 1, -1)};

enum { OLD_BALL, OLD_TAG, OLD_ARENA, OLD_RULES, OLD_IN };
static const tide_layout_type old_types[] = {
    {"Ball", sizeof(old_ball), false, 4, old_ball_fields, old_ball_defaults},
    {"Tag", sizeof(old_tag), false, 1, old_tag_fields, old_tag_defaults},
    {"Arena", sizeof(old_arena), true, 1, old_arena_fields, old_arena_defaults},
    {"Rules", sizeof(old_rules), false, 2, old_rules_fields, old_rules_defaults},
    {"In", sizeof(old_in), false, 1, old_in_fields, old_in_defaults},
};

static const tide_layout_member old_kinds[] = {{"A", OLD_A}, {"B", OLD_B}, {"C", OLD_C}};
static const tide_layout_enum old_enums[] = {{"Kind", 3, old_kinds}};

static const tide_layout_place old_balls_columns[] = {{OLD_BALL, 2, false}};
static const tide_layout_place old_tagged_columns[] = {{OLD_BALL, 2, false}, {OLD_TAG, 7, false}}; // Ball's 5 lanes, then Tag's
static const tide_layout_place old_arenas_columns[] = {{OLD_ARENA, 2, false}};
static const tide_layout_place old_tags_columns[] = {{OLD_TAG, 2, false}};
static const tide_layout_archetype old_archetypes[] = {
    {true, 1, old_balls_columns},
    {true, 2, old_tagged_columns},
    {true, 1, old_arenas_columns},
    {true, 1, old_tags_columns},
};
static const tide_layout_place old_singletons[] = {{OLD_RULES, offsetof(old_world, rules), false}};

static const tide_layout old_layout = {
    5, old_types, 1, old_enums,
    {sizeof(old_world), 1, old_singletons, 4, old_archetypes, OLD_IN, offsetof(old_world, inputs),
     offsetof(old_world, previous), 3, false, 0, NULL, 0, 0, 0, NULL, 0, NULL, 0, 0, 0, 0, NULL},
    {0},
};

// ---------------------------------------------------------------------------
// The new build: enum Kind : byte { C, A }, without B. Ball's fields moved, hits
// is a float, gone an int2, and extra is new; Tag is gone. Rules has a new field,
// lives is a long and speed is a float. The input has jump. Its archetypes:
// Arena; Ball.

enum { NEW_C, NEW_A };

typedef struct new_ball {
    tide_float2 pos;
    float hits;
    uint8_t kind; // Kind is a byte now
    uint8_t padding[3];
    tide_float3 extra;
    tide_int2 gone;
} new_ball;

typedef struct new_arena {
    int32_t size;
} new_arena;

typedef struct new_rules {
    int32_t added;
    int64_t lives; // A long now: the int converts
    float speed;
} new_rules;

typedef struct new_in {
    float move;
    float jump;
} new_in;

typedef struct new_world {
    uint32_t unused; // The singletons and inputs needn't come first
    new_rules rules;
    new_in inputs[3];
    new_in previous[3];
} new_world;

static void new_ball_defaults(void *v)
{
    *(new_ball *)v = (new_ball){.kind = NEW_A, .extra = {7.0f, 7.0f, 7.0f}};
}

static void new_arena_defaults(void *v)
{
    *(new_arena *)v = (new_arena){0};
}

static void new_rules_defaults(void *v)
{
    *(new_rules *)v = (new_rules){.added = 3, .lives = 1};
}

static void new_in_defaults(void *v)
{
    *(new_in *)v = (new_in){.jump = 1.0f};
}

static const tide_layout_field new_ball_fields[] = {
    FIELD(new_ball, pos, "float2", TIDE_LAYOUT_FLOAT, 2, -1),
    FIELD(new_ball, hits, "float", TIDE_LAYOUT_FLOAT, 1, -1),
    FIELD(new_ball, kind, "Kind", TIDE_LAYOUT_ENUM, 0, 0),
    FIELD(new_ball, extra, "float3", TIDE_LAYOUT_FLOAT, 3, -1),
    FIELD(new_ball, gone, "int2", TIDE_LAYOUT_INT, 2, -1),
};
static const tide_layout_field new_arena_fields[] = {FIELD(new_arena, size, "int", TIDE_LAYOUT_INT, 1, -1)};
static const tide_layout_field new_rules_fields[] = {
    FIELD(new_rules, added, "int", TIDE_LAYOUT_INT, 1, -1),
    FIELD(new_rules, lives, "long", TIDE_LAYOUT_LONG, 1, -1),
    FIELD(new_rules, speed, "float", TIDE_LAYOUT_FLOAT, 1, -1),
};
static const tide_layout_field new_in_fields[] = {
    FIELD(new_in, move, "float", TIDE_LAYOUT_FLOAT, 1, -1),
    FIELD(new_in, jump, "float", TIDE_LAYOUT_FLOAT, 1, -1),
};

enum { NEW_ARENA, NEW_BALL, NEW_RULES, NEW_IN };
static const tide_layout_type new_types[] = {
    {"Arena", sizeof(new_arena), true, 1, new_arena_fields, new_arena_defaults},
    {"Ball", sizeof(new_ball), false, 5, new_ball_fields, new_ball_defaults},
    {"Rules", sizeof(new_rules), false, 3, new_rules_fields, new_rules_defaults},
    {"In", sizeof(new_in), false, 2, new_in_fields, new_in_defaults},
};

static const tide_layout_member new_kinds[] = {{"C", NEW_C}, {"A", NEW_A}};
static const tide_layout_enum new_enums[] = {{"Kind", 2, new_kinds}};

static const tide_layout_place new_arenas_columns[] = {{NEW_ARENA, 2, false}};
static const tide_layout_place new_balls_columns[] = {{NEW_BALL, 2, false}};
static const tide_layout_archetype new_archetypes[] = {
    {true, 1, new_arenas_columns},
    {true, 1, new_balls_columns},
};
static const tide_layout_place new_singletons[] = {{NEW_RULES, offsetof(new_world, rules), false}};

#define NEW_MATCH(archetypes, count)                                                                                \
    {sizeof(new_world), 1, new_singletons, count, archetypes, NEW_IN, offsetof(new_world, inputs),                  \
     offsetof(new_world, previous), 3, false, 0, NULL, 0, 0, 0, NULL, 0, NULL, 0, 0, 0, 0, NULL}

static const tide_layout new_layout = {4, new_types, 1, new_enums, NEW_MATCH(new_archetypes, 2), {0}};

// The same, but the scene Arena is gone: its type and its storage.
static const tide_layout no_arena_layout = {4, new_types, 1, new_enums, NEW_MATCH(new_archetypes + 1, 1), {0}};

// ---------------------------------------------------------------------------

typedef struct old_match {
    uint8_t *bytes;
    uint32_t size;
    uint32_t slots; // Its entity table's
    tide_entity arena, ball1, ball2, tag_only;
} old_match;

// An archetype's rows: its count, then its columns, one after another: the
// entities, their scenes, then each component's lanes.
static void put_rows(tide_writer *w, const uint32_t count, const tide_entity *entities, const tide_entity *scenes,
                     const void *const *components, const uint32_t *sizes, const uint32_t component_count)
{
    tide_write_u32(w, count);
    tide_write_bytes(w, entities, count * (uint32_t)sizeof(tide_entity));
    tide_write_bytes(w, scenes, count * (uint32_t)sizeof(tide_entity));
    for (uint32_t i = 0; i < component_count; i++) {
        const uint32_t width = tide_lane_width(sizes[i]);
        for (uint32_t k = 0; k < sizes[i] / width; k++) {
            for (uint32_t row = 0; row < count; row++) {
                tide_write_bytes(w, (const uint8_t *)components[i] + row * sizes[i] + k * width, width);
            }
        }
    }
}

// An arena with two balls in it, one of them tagged, and an entity that only
// has a tag: its components can't be together in the new build. `waiting` is
// how many changes are waiting to be applied.
static old_match make_old(const uint32_t waiting)
{
    old_match m = {0};
    tide_entities entities = {0};
    const tide_entity gone = tide_entity_create(&entities); // A slot that's free again
    tide_entity_destroy(&entities, gone);
    m.arena = tide_entity_create(&entities);
    tide_entity_set_location(&entities, m.arena, (tide_location){2, 0});
    m.ball1 = tide_entity_create(&entities);
    tide_entity_set_location(&entities, m.ball1, (tide_location){0, 0});
    m.ball2 = tide_entity_create(&entities);
    tide_entity_set_location(&entities, m.ball2, (tide_location){1, 0});
    m.tag_only = tide_entity_create(&entities);
    tide_entity_set_location(&entities, m.tag_only, (tide_location){3, 0});

    old_world header = {.rules = {.lives = 2, .speed = 3}};
    for (int i = 0; i < 3; i++) {
        header.inputs[i].move = (float)i + 0.5f;
        header.previous[i].move = (float)i;
    }
    m.bytes = calloc(1, 4096);
    tide_writer w = {m.bytes, 4096, 0, false, false};
    tide_write_bytes(&w, &header, sizeof header);
    tide_entities_pack(&entities, &w);
    const tide_entity none = {0};
    const old_ball ball1 = {3, {1.0f, 2.0f}, OLD_C, 5};
    const old_ball ball2 = {4, {3.0f, 4.0f}, OLD_B, 6};
    const old_tag tag2 = {8};
    const old_tag tag_only = {1};
    const old_arena arena = {9};
    const uint32_t ball_size[] = {sizeof(old_ball), sizeof(old_tag)};
    put_rows(&w, 1, &m.ball1, &m.arena, (const void *[]){&ball1}, ball_size, 1);
    put_rows(&w, 1, &m.ball2, &m.arena, (const void *[]){&ball2, &tag2}, ball_size, 2);
    put_rows(&w, 1, &m.arena, &m.arena, (const void *[]){&arena}, (const uint32_t[]){sizeof(old_arena)}, 1);
    put_rows(&w, 1, &m.tag_only, &none, (const void *[]){&tag_only}, (const uint32_t[]){sizeof(old_tag)}, 1);
    tide_write_u32(&w, waiting);
    m.size = w.size;
    m.slots = entities.next_unused;
    tide_entities_free(&entities);
    return m;
}

static bool same_entity(const tide_entity a, const tide_entity b)
{
    return tide_entity_equal(a, b);
}

// A table of the new world's bytes: its count, where its entities' and
// scenes' columns start, and its components, gathered from their lanes.
typedef struct new_rows {
    uint32_t count;
    const tide_entity *entities;
    const tide_entity *scenes;
    uint8_t values[128];
} new_rows;

static new_rows read_rows(tide_reader *r, const uint32_t value_size)
{
    new_rows rows = {tide_read_u32(r), NULL, NULL, {0}};
    rows.entities = (const tide_entity *)tide_read_bytes(r, rows.count * (uint32_t)sizeof(tide_entity));
    rows.scenes = (const tide_entity *)tide_read_bytes(r, rows.count * (uint32_t)sizeof(tide_entity));
    const uint32_t width = tide_lane_width(value_size);
    const bool fits = rows.count * value_size <= sizeof rows.values;
    for (uint32_t k = 0; k < value_size / width; k++) {
        const uint8_t *lane = tide_read_bytes(r, rows.count * width);
        for (uint32_t row = 0; fits && lane && row < rows.count; row++) {
            memcpy(rows.values + row * value_size + k * width, lane + row * width, width);
        }
    }
    TIDE_CHECK(fits);
    return rows;
}

TIDE_TEST(migrate_carries_a_world_over_by_name)
{
    const old_match old = make_old(0);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration m;
    TIDE_REQUIRE(tide_migrate_world(&old_layout, &old_layout.match, old.bytes, old.size, &new_layout, &new_layout.match,
                                    &bytes, &size, &m));
    TIDE_CHECK(m.failed[0] == '\0');
    TIDE_CHECK(m.entities_dropped == 1); // The one with only a tag

    // The new world's bytes: its struct, its entities, then Arena's rows and Ball's
    TIDE_REQUIRE(size >= sizeof(new_world));
    new_world n;
    memcpy(&n, bytes, sizeof n);
    tide_reader r = {bytes, size, sizeof n, false};
    tide_entities entities = {0};
    TIDE_REQUIRE(tide_entities_unpack(&entities, &r));
    const new_rows arenas = read_rows(&r, sizeof(new_arena));
    const new_rows balls = read_rows(&r, sizeof(new_ball));
    TIDE_CHECK(tide_read_u32(&r) == 0); // No changes waiting
    TIDE_REQUIRE(!r.failed && r.at == size);

    // Entities keep their IDs; the tagged ball moved in with the other
    TIDE_REQUIRE(arenas.count == 1);
    TIDE_CHECK(same_entity(arenas.entities[0], old.arena) && same_entity(arenas.scenes[0], old.arena));
    new_arena a;
    memcpy(&a, arenas.values, sizeof a);
    TIDE_CHECK(a.size == 9);
    TIDE_REQUIRE(balls.count == 2);
    TIDE_CHECK(same_entity(balls.entities[0], old.ball1) && same_entity(balls.entities[1], old.ball2));
    TIDE_CHECK(same_entity(balls.scenes[0], old.arena) && same_entity(balls.scenes[1], old.arena));
    const tide_location l1 = tide_entity_location(&entities, old.ball1);
    const tide_location l2 = tide_entity_location(&entities, old.ball2);
    const tide_location la = tide_entity_location(&entities, old.arena);
    TIDE_CHECK(l1.archetype == 1 && l1.row == 0 && l2.archetype == 1 && l2.row == 1);
    TIDE_CHECK(la.archetype == 0 && la.row == 0);
    TIDE_CHECK(!tide_entity_alive(&entities, old.tag_only));
    TIDE_CHECK(entities.next_unused == old.slots);

    // Fields by name: moved, converted, by the member's name, new, and reset
    new_ball b[2];
    memcpy(b, balls.values, sizeof b);
    TIDE_CHECK(b[0].pos.x == 1.0f && b[0].pos.y == 2.0f && b[0].hits == 3.0f);
    TIDE_CHECK(b[1].pos.x == 3.0f && b[1].pos.y == 4.0f && b[1].hits == 4.0f);
    TIDE_CHECK(b[0].kind == NEW_C); // C is still there, as another number
    TIDE_CHECK(b[1].kind == NEW_A); // B is gone: the default
    TIDE_CHECK(b[0].extra.x == 7.0f && b[0].extra.z == 7.0f);
    TIDE_CHECK(b[0].gone.x == 0 && b[0].gone.y == 0); // int to int2 doesn't convert

    // Singletons and inputs the same way
    TIDE_CHECK(n.rules.lives == 2 && n.rules.speed == 3.0f && n.rules.added == 3);
    for (int i = 0; i < 3; i++) {
        TIDE_CHECK(n.inputs[i].move == (float)i + 0.5f && n.inputs[i].jump == 1.0f);
        TIDE_CHECK(n.previous[i].move == (float)i && n.previous[i].jump == 1.0f);
    }
    TIDE_CHECK(tide_layout_fields_reset(&old_layout, &new_layout) == 1); // Ball.gone
    tide_entities_free(&entities);
    free(old.bytes);
    free(bytes);
}

TIDE_TEST(migrate_refuses_a_world_whose_scene_is_gone)
{
    const old_match old = make_old(0);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration m;
    TIDE_CHECK(!tide_migrate_world(&old_layout, &old_layout.match, old.bytes, old.size, &no_arena_layout,
                                   &no_arena_layout.match, &bytes, &size, &m));
    TIDE_CHECK(strstr(m.failed, "Arena") != NULL);
    TIDE_CHECK(bytes == NULL);
    free(old.bytes);
}

// Forced (a checkpoint loaded anyway), the scene's entity and every entity in it are dropped, and the rest carried
TIDE_TEST(migrate_forced_drops_the_entities_of_a_scene_thats_gone)
{
    const old_match old = make_old(0);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration m;
    TIDE_CHECK(tide_migrate_world_forced(&old_layout, &old_layout.match, old.bytes, old.size, &no_arena_layout,
                                         &no_arena_layout.match, &bytes, &size, &m));
    TIDE_CHECK(strcmp(m.scene_dropped, "Arena") == 0);
    TIDE_CHECK(m.failed[0] == '\0');
    // The arena, both balls in it, and the entity whose only component (Tag) is gone
    TIDE_CHECK(m.entities_dropped == 4);
    // The new world: its header, then its entities, none of them alive, and no rows
    tide_reader r = {bytes, size, no_arena_layout.match.size, false};
    tide_entities entities = {0};
    TIDE_CHECK(tide_entities_unpack(&entities, &r));
    TIDE_CHECK(!tide_entity_alive(&entities, old.ball1) && !tide_entity_alive(&entities, old.arena));
    TIDE_CHECK(tide_read_u32(&r) == 0);
    tide_entities_free(&entities);
    free(bytes);
    free(old.bytes);
}

TIDE_TEST(migrate_refuses_a_world_with_changes_waiting)
{
    const old_match old = make_old(1);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration m;
    TIDE_CHECK(!tide_migrate_world(&old_layout, &old_layout.match, old.bytes, old.size, &new_layout, &new_layout.match,
                                   &bytes, &size, &m));
    TIDE_CHECK(m.failed[0] != '\0');
    free(old.bytes);
}

TIDE_TEST(migrate_refuses_bytes_that_arent_a_world)
{
    const old_match old = make_old(0);
    void *bytes = NULL;
    uint32_t size = 0;
    tide_migration m;
    TIDE_CHECK(!tide_migrate_world(&old_layout, &old_layout.match, old.bytes, old.size - 3u, &new_layout,
                                   &new_layout.match, &bytes, &size, &m));
    TIDE_CHECK(m.failed[0] != '\0');
    free(old.bytes);
}

// ---------------------------------------------------------------------------
// The layout tidec describes

static const tide_layout_type *type_named(const tide_layout *l, const char *name)
{
    for (uint32_t i = 0; i < l->type_count; i++) {
        if (strcmp(l->types[i].name, name) == 0) return &l->types[i];
    }
    return NULL;
}

// The entity whose Unit is named `name`, or the null entity.
static tide_entity unit_named(const tide_world *w, const char *name)
{
    for (uint32_t i = 0; i < w->entities.next_unused; i++) {
        const tide_entity e = tide_entity_in_slot(&w->entities, i);
        if (!tide_has_Unit(w, e)) continue;
        const tide_str text = tide_text_read(&w->heap, tide_get_Unit(w, e).name);
        if (text.bytes == (int32_t)strlen(name) && memcmp(text.ptr, name, strlen(name)) == 0) return e;
    }
    return (tide_entity){0};
}

// A world's bytes, in a block of their own.
static uint8_t *world_bytes(const tide_world *w, uint32_t *size)
{
    *size = tide_world_pack(w, NULL, 0);
    uint8_t *bytes = malloc(*size);
    tide_world_pack(w, bytes, *size);
    return bytes;
}

// `w`, carried over from `from` (a layout of the same game, by another name)
// to the game's own layout, into `copy`.
static bool carry(const tide_layout *from, const tide_world *w, tide_world *copy, tide_migration *m)
{
    const tide_layout *l = &tide_game_layout;
    uint32_t size;
    uint8_t *bytes = world_bytes(w, &size);
    void *carried = NULL;
    uint32_t carried_size = 0;
    bool ok = tide_migrate_world(from, &from->match, bytes, size, l, &l->match, &carried, &carried_size, m);
    ok = ok && tide_world_unpack(copy, carried, carried_size);
    free(bytes);
    free(carried);
    return ok;
}

// Whether two worlds hold the same, as their bytes and hashes.
static bool same(const tide_world *a, const tide_world *b)
{
    uint32_t a_size;
    uint32_t b_size;
    uint8_t *x = world_bytes(a, &a_size);
    uint8_t *y = world_bytes(b, &b_size);
    const bool equal = a_size == b_size && memcmp(x, y, a_size) == 0;
    free(x);
    free(y);
    return equal && tide_world_hash(a) == tide_world_hash(b);
}

TIDE_TEST(migrate_a_game_to_its_own_layout_changes_nothing)
{
    const tide_layout *l = &tide_game_layout;
    tide_world *w = calloc(1, sizeof *w);
    tide_world *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    tide_world_set_input(w, tide_player_from_index(0), (Controls){.move = {0.5f, -1.0f}});
    tide_world_tick(w);
    tide_migration m;
    TIDE_REQUIRE(carry(l, w, copy, &m));
    TIDE_CHECK(m.entities_dropped == 0);
    TIDE_CHECK(same(w, copy));

    tide_local *local = calloc(1, sizeof *local);
    tide_local *local_copy = calloc(1, sizeof *local_copy);
    tide_local_init(local);
    const uint32_t size = tide_local_pack(local, NULL, 0);
    uint8_t *bytes = malloc(size);
    tide_local_pack(local, bytes, size);
    void *carried = NULL;
    uint32_t carried_size = 0;
    TIDE_REQUIRE(tide_migrate_world(l, &l->local, bytes, size, l, &l->local, &carried, &carried_size, &m));
    TIDE_CHECK(carried_size == size && memcmp(carried, bytes, size) == 0);
    TIDE_CHECK(tide_local_unpack(local_copy, carried, carried_size));
    TIDE_CHECK(tide_layout_fields_reset(l, l) == 0);
    free(bytes);
    free(carried);
    tide_world_free(w);
    tide_world_free(copy);
    tide_local_free(local);
    tide_local_free(local_copy);
    free(w);
    free(copy);
    free(local);
    free(local_copy);
}

// A waiting task carries over to a build where its code and its frame are the
// same, and is dropped where they aren't.
TIDE_TEST(migrate_carries_waiting_tasks_whose_code_is_the_same)
{
    const tide_layout *l = &tide_game_layout;
    TIDE_REQUIRE(l->match.task_count == 1 && l->local.task_count == 1);
    tide_world *w = calloc(1, sizeof *w);
    tide_world *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    tide_world_tick(w);
    TIDE_REQUIRE(w->tide_tasks_handler_Wander.count == 2);
    tide_migration m;
    TIDE_REQUIRE(carry(l, w, copy, &m));
    TIDE_CHECK(m.tasks_dropped == 0);
    TIDE_CHECK(same(w, copy));
    // They go on the same in both
    for (int i = 0; i < 40; i++) {
        tide_world_tick(w);
        tide_world_tick(copy);
    }
    TIDE_CHECK(same(w, copy));
    TIDE_CHECK(!tide_entity_is_null(unit_named(copy, "first!")));

    // From a build where Wander's code was different
    tide_world_init(w, 1.0f / 60.0f);
    tide_world_tick(w);
    tide_layout_tasks other = l->match.tasks[0];
    other.name = "Wander 0000000000000000";
    tide_layout changed = *l;
    changed.match.tasks = &other;
    TIDE_REQUIRE(carry(&changed, w, copy, &m));
    TIDE_CHECK(m.tasks_dropped == 2);
    TIDE_CHECK(copy->tide_tasks_handler_Wander.count == 0);
    TIDE_CHECK(copy->tide_task_order == w->tide_task_order); // The order goes on all the same

    // Local tasks, and the frames they count
    static tide_draw_list draw;
    static tide_gui gui;
    tide_local *local = calloc(1, sizeof *local);
    tide_local *local_copy = calloc(1, sizeof *local_copy);
    tide_local_init(local);
    for (int i = 0; i < 3; i++) tide_frame(NULL, NULL, 1.0f, NULL, NULL, 1.0f, local, &draw, &gui);
    TIDE_REQUIRE(local->tide_tasks_function_Blink.count == 1);
    const uint32_t size = tide_local_pack(local, NULL, 0);
    uint8_t *bytes = malloc(size);
    tide_local_pack(local, bytes, size);
    void *carried = NULL;
    uint32_t carried_size = 0;
    TIDE_REQUIRE(tide_migrate_world(l, &l->local, bytes, size, l, &l->local, &carried, &carried_size, &m));
    TIDE_CHECK(m.tasks_dropped == 0);
    TIDE_REQUIRE(tide_local_unpack(local_copy, carried, carried_size));
    TIDE_CHECK(local_copy->tide_frames == 3 && local_copy->tide_tasks_function_Blink.count == 1);
    for (int i = 0; i < 7; i++) tide_frame(NULL, NULL, 1.0f, NULL, NULL, 1.0f, local_copy, &draw, &gui);
    TIDE_CHECK(local_copy->Menu.shown == 0);
    tide_frame(NULL, NULL, 1.0f, NULL, NULL, 1.0f, local_copy, &draw, &gui); // Frame 10: it started in frame 0
    TIDE_CHECK(local_copy->Menu.shown == 1);
    free(bytes);
    free(carried);
    tide_local_free(local);
    tide_local_free(local_copy);
    free(local);
    free(local_copy);
    tide_world_free(w);
    tide_world_free(copy);
    free(w);
    free(copy);
}

TIDE_TEST(migrate_a_games_defaults_are_its_declared_ones)
{
    const tide_layout_type *t = type_named(&tide_game_layout, "Unit");
    TIDE_REQUIRE(t != NULL);
    TIDE_REQUIRE(t->size == sizeof(Unit));
    Unit u;
    memset(&u, 0xFF, sizeof u);
    const uint64_t mark = tide_scratch_mark();
    t->defaults(&u);
    TIDE_CHECK(tide_scratch_mark() == mark); // The borrowed default text is gone again
    TIDE_CHECK(u.position.x == 0.0f && u.position.y == 0.0f);
    TIDE_CHECK(u.mode == Mode_Run);
    TIDE_CHECK(u.stats.level == 2 && u.stats.speed == 1.5f);
    TIDE_CHECK(u.name.at == 0); // Text starts empty
    TIDE_CHECK(tide_entity_is_null(u.target));
    const tide_layout_type *score = type_named(&tide_game_layout, "Score");
    TIDE_REQUIRE(score != NULL);
    Score s;
    score->defaults(&s);
    TIDE_CHECK(s.points == 10);
}

// Where each build is a program of its own (the web), the old one packs its
// layout for the next: unpacked in another block, it carries a world over the
// same.
TIDE_TEST(migrate_a_packed_layout_works_where_it_goes)
{
    const tide_layout *l = &tide_game_layout;
    uint32_t size = 0;
    void *packed = tide_layout_pack(l, &size);
    TIDE_REQUIRE(packed != NULL);
    void *elsewhere = malloc(size);
    memcpy(elsewhere, packed, size);
    memset(packed, 0xAB, size); // Nothing may point back into the first block
    const tide_layout *unpacked = tide_layout_unpack(elsewhere, size);
    TIDE_REQUIRE(unpacked != NULL);
    TIDE_CHECK(unpacked->type_count == l->type_count && unpacked->enum_count == l->enum_count);
    TIDE_CHECK(strcmp(unpacked->types[0].name, l->types[0].name) == 0);
    TIDE_CHECK(unpacked->types[0].defaults == NULL);

    tide_world *w = calloc(1, sizeof *w);
    tide_world *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    tide_world_tick(w);
    tide_migration m;
    TIDE_REQUIRE(carry(unpacked, w, copy, &m));
    TIDE_CHECK(same(w, copy));
    TIDE_CHECK(tide_layout_fields_reset(unpacked, l) == 0);

    TIDE_CHECK(tide_layout_unpack(elsewhere, 8) == NULL); // Too small to be one
    free(packed);
    free(elsewhere);
    tide_world_free(w);
    tide_world_free(copy);
    free(w);
    free(copy);
}

// A build where Unit's `position` was called `place`: the rest of Unit still
// carries over, text included.
TIDE_TEST(migrate_a_game_keeps_what_has_the_same_name)
{
    const tide_layout *l = &tide_game_layout;
    tide_layout_type *types = malloc(l->type_count * sizeof *types);
    memcpy(types, l->types, l->type_count * sizeof *types);
    tide_layout old = *l;
    old.types = types;
    tide_layout_field *fields = NULL;
    for (uint32_t i = 0; i < old.type_count; i++) {
        if (strcmp(types[i].name, "Unit") != 0) continue;
        fields = malloc(types[i].field_count * sizeof *fields);
        memcpy(fields, types[i].fields, types[i].field_count * sizeof *fields);
        for (uint32_t k = 0; k < types[i].field_count; k++) {
            if (strcmp(fields[k].name, "position") == 0) fields[k].name = "place";
        }
        types[i].fields = fields;
    }
    TIDE_REQUIRE(fields != NULL);

    tide_world *w = calloc(1, sizeof *w);
    tide_world *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    const tide_entity first = unit_named(w, "first");
    TIDE_REQUIRE(!tide_entity_is_null(first));
    Unit before = tide_get_Unit(w, first);
    before.mode = Mode_Jump;
    tide_set_Unit(w, first, before);
    // A number none of Mode's members has, as Mode(3) makes it: there's no name to carry it by
    const tide_entity second = unit_named(w, "unit");
    TIDE_REQUIRE(!tide_entity_is_null(second));
    Unit odd = tide_get_Unit(w, second);
    odd.mode = (Mode)3;
    tide_set_Unit(w, second, odd);
    tide_migration m;
    TIDE_REQUIRE(carry(&old, w, copy, &m));
    const tide_entity carried = unit_named(copy, "first");
    TIDE_REQUIRE(!tide_entity_is_null(carried));
    const Unit after = tide_get_Unit(copy, carried);
    TIDE_CHECK(before.position.x == 1.0f && after.position.x == 0.0f); // Another name: the default
    TIDE_CHECK(after.mode == Mode_Jump);
    TIDE_CHECK(after.stats.level == 2);
    TIDE_CHECK(tide_get_Unit(copy, unit_named(copy, "unit")).mode == Mode_Run); // ...so it's the default again
    TIDE_CHECK(tide_world_entity_count(copy) == tide_world_entity_count(w));
    free(fields);
    free(types);
    tide_world_free(w);
    tide_world_free(copy);
    free(w);
    free(copy);
}

// T? fields carry over by name as what they are, a value or nothing: one with
// no value isn't given its default again, and one whose name is new is.
TIDE_TEST(migrate_carries_optional_fields_as_a_value_or_nothing)
{
    const tide_layout *l = &tide_game_layout;
    tide_layout_type *types = malloc(l->type_count * sizeof *types);
    memcpy(types, l->types, l->type_count * sizeof *types);
    tide_layout old = *l;
    old.types = types;
    tide_layout_field *fields = NULL;
    for (uint32_t i = 0; i < old.type_count; i++) {
        if (strcmp(types[i].name, "Unit") != 0) continue;
        fields = malloc(types[i].field_count * sizeof *fields);
        memcpy(fields, types[i].fields, types[i].field_count * sizeof *fields);
        for (uint32_t k = 0; k < types[i].field_count; k++) {
            if (strcmp(fields[k].name, "reach") == 0) fields[k].name = "range";
        }
        types[i].fields = fields;
    }
    TIDE_REQUIRE(fields != NULL);

    tide_world *w = calloc(1, sizeof *w);
    tide_world *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    const tide_entity first = unit_named(w, "first");
    const tide_entity second = unit_named(w, "unit");
    TIDE_REQUIRE(!tide_entity_is_null(first) && !tide_entity_is_null(second));
    Unit one = tide_get_Unit(w, first);
    TIDE_CHECK(one.rank.ok && one.rank.value == 4 && one.nick.ok && !one.reach.ok);
    one.rank = (tide_optional_int){.value = 9, .ok = true};
    one.reach = (tide_optional_float){.value = 2.5f, .ok = true};
    tide_set_Unit(w, first, one);
    Unit two = tide_get_Unit(w, second);
    two.rank = (tide_optional_int){0}; // Nothing, where the declaration's default is 4
    two.reach = (tide_optional_float){.value = 7.0f, .ok = true};
    tide_set_Unit(w, second, two);

    // To the same layout: each as it was
    tide_migration m;
    TIDE_REQUIRE(carry(l, w, copy, &m));
    Unit after = tide_get_Unit(copy, unit_named(copy, "first"));
    TIDE_CHECK(after.rank.ok && after.rank.value == 9 && after.reach.ok && after.reach.value == 2.5f);
    const tide_str nick = tide_text_read(&copy->heap, after.nick.value);
    TIDE_CHECK(after.nick.ok && nick.bytes == 4 && memcmp(nick.ptr, "nick", 4) == 0);
    after = tide_get_Unit(copy, unit_named(copy, "unit"));
    TIDE_CHECK(!after.rank.ok && after.rank.value == 0 && after.reach.ok && after.reach.value == 7.0f);
    TIDE_CHECK(same(w, copy));
    tide_world_free(copy);
    memset(copy, 0, sizeof *copy);

    // From a build where `reach` had another name: it starts as its default, nothing, and the rest is as it was
    TIDE_REQUIRE(carry(&old, w, copy, &m));
    after = tide_get_Unit(copy, unit_named(copy, "first"));
    TIDE_CHECK(after.rank.ok && after.rank.value == 9 && after.nick.ok);
    TIDE_CHECK(!after.reach.ok && after.reach.value == 0.0f);
    after = tide_get_Unit(copy, unit_named(copy, "unit"));
    TIDE_CHECK(!after.rank.ok && !after.reach.ok);
    free(fields);
    free(types);
    tide_world_free(w);
    tide_world_free(copy);
    free(w);
    free(copy);
}

// The local state's bytes, carried over from layout `from` to the game's own, into `copy`.
static bool carry_local(const tide_layout *from, const tide_local *local, tide_local *copy, tide_migration *m)
{
    const tide_layout *l = &tide_game_layout;
    const uint32_t size = tide_local_pack(local, NULL, 0);
    uint8_t *bytes = malloc(size);
    tide_local_pack(local, bytes, size);
    void *carried = NULL;
    uint32_t carried_size = 0;
    bool ok = tide_migrate_world(from, &from->local, bytes, size, l, &l->local, &carried, &carried_size, m);
    ok = ok && tide_local_unpack(copy, carried, carried_size);
    free(bytes);
    free(carried);
    return ok;
}

static bool local_text_is(const tide_local *local, const tide_text text, const char *want)
{
    const tide_str s = tide_text_read(&local->heap, text);
    return s.bytes == (int32_t)strlen(want) && memcmp(s.ptr, want, strlen(want)) == 0;
}

// The local fields of the match's components and singletons carry over with
// the local state, by name: an entity's as rows of "<Component> local", a
// singleton's as the local singleton they are.
TIDE_TEST(migrate_carries_local_fields_by_name)
{
    static tide_draw_list draw;
    static tide_gui gui;
    const tide_layout *l = &tide_game_layout;
    TIDE_REQUIRE(l->local.attached_count == 1);
    TIDE_REQUIRE(type_named(l, "Unit local") != NULL && type_named(l, "Score local") != NULL);
    TIDE_CHECK(type_named(l, "Unit")->size == sizeof(Unit)); // The match's part, with no local fields

    tide_world *w = calloc(1, sizeof *w);
    tide_local *local = calloc(1, sizeof *local);
    tide_local *copy = calloc(1, sizeof *copy);
    tide_world_init(w, 1.0f / 60.0f);
    tide_local_init(local);
    for (int i = 0; i < 3; i++) tide_frame(w, NULL, 1.0f, NULL, NULL, 1.0f, local, &draw, &gui);
    const tide_entity first = unit_named(w, "first");
    TIDE_REQUIRE(tide_has_Unit_local(local, first) && local->tide_fields_Unit.rows.count == 2);
    TIDE_REQUIRE(tide_get_Unit_local(local, first).drawn == 3 && local->Score_local.shown == 6);

    // To the same layout: all of them, as they were
    tide_migration m;
    TIDE_REQUIRE(carry_local(l, local, copy, &m));
    Unit_local carried = tide_get_Unit_local(copy, first);
    TIDE_CHECK(copy->tide_fields_Unit.rows.count == 2 && tide_has_Unit_local(copy, first));
    TIDE_CHECK(carried.drawn == 3 && carried.fade == 0.125f && local_text_is(copy, carried.seen, "3 times"));
    TIDE_CHECK(copy->Score_local.shown == 6);
    // ...and views go on from there
    tide_frame(w, NULL, 1.0f, NULL, NULL, 1.0f, copy, &draw, &gui);
    TIDE_CHECK(tide_get_Unit_local(copy, first).drawn == 4 && copy->Score_local.shown == 8);

    // From a build where `drawn` was called `frames`: it starts at its default,
    // and the rest carries over
    tide_layout_type *types = malloc(l->type_count * sizeof *types);
    memcpy(types, l->types, l->type_count * sizeof *types);
    tide_layout old = *l;
    old.types = types;
    tide_layout_field *unit_fields = NULL;
    for (uint32_t i = 0; i < old.type_count; i++) {
        if (strcmp(types[i].name, "Unit local") != 0) continue;
        unit_fields = malloc(types[i].field_count * sizeof *unit_fields);
        memcpy(unit_fields, types[i].fields, types[i].field_count * sizeof *unit_fields);
        for (uint32_t k = 0; k < types[i].field_count; k++) {
            if (strcmp(unit_fields[k].name, "drawn") == 0) unit_fields[k].name = "frames";
        }
        types[i].fields = unit_fields;
    }
    TIDE_REQUIRE(unit_fields != NULL);
    TIDE_REQUIRE(carry_local(&old, local, copy, &m));
    carried = tide_get_Unit_local(copy, first);
    TIDE_CHECK(tide_has_Unit_local(copy, first));
    TIDE_CHECK(carried.drawn == 0); // Another name: the default
    TIDE_CHECK(carried.fade == 0.125f && local_text_is(copy, carried.seen, "3 times"));
    TIDE_CHECK(copy->Score_local.shown == 6);

    // From a build whose Unit had no local fields: nothing to carry, and views start them
    tide_layout none = *l;
    none.local.attached_count = 0;
    none.local.attached = NULL;
    tide_local *bare = calloc(1, sizeof *bare);
    tide_local_init(bare);
    bare->Score_local.shown = 5;
    // Its bytes, as that build packed them: with no table of local fields
    {
        const uint32_t size = tide_local_pack(bare, NULL, 0);
        uint8_t *bytes = malloc(size);
        tide_local_pack(bare, bytes, size);
        const uint32_t heap = tide_heaps_packed_size(&bare->heap);
        memmove(bytes + size - heap - 4u, bytes + size - heap, heap); // The empty table's count goes
        void *moved = NULL;
        uint32_t moved_size = 0;
        TIDE_REQUIRE(tide_migrate_world(&none, &none.local, bytes, size - 4u, l, &l->local, &moved, &moved_size, &m));
        TIDE_REQUIRE(tide_local_unpack(copy, moved, moved_size));
        free(bytes);
        free(moved);
    }
    TIDE_CHECK(copy->tide_fields_Unit.rows.count == 0 && copy->Score_local.shown == 5);
    tide_frame(w, NULL, 1.0f, NULL, NULL, 1.0f, copy, &draw, &gui);
    TIDE_CHECK(tide_get_Unit_local(copy, first).drawn == 1 && local_text_is(copy, tide_get_Unit_local(copy, first).seen, "1 times"));

    // What each row's entity was born as carries over with it: the entity it
    // was kept for still has it, and another on its handle gets none of it
    const uint32_t born = tide_entity_born(&w->entities, first);
    TIDE_REQUIRE(born != 0u);
    TIDE_REQUIRE(carry_local(l, local, copy, &m));
    tide_world_tick(w);
    tide_frame(w, NULL, 1.0f, NULL, NULL, 1.0f, copy, &draw, &gui);
    TIDE_CHECK(tide_get_Unit_local(copy, first).drawn == 4);
    TIDE_REQUIRE(carry_local(l, local, copy, &m));
    tide_entity_set_born(&w->entities, first, born == 7u ? 8u : 7u); // As a replay that spawned something else there would
    tide_world_tick(w);
    tide_frame(w, NULL, 1.0f, NULL, NULL, 1.0f, copy, &draw, &gui);
    TIDE_CHECK(tide_get_Unit_local(copy, first).drawn == 1);

    free(unit_fields);
    free(types);
    tide_world_free(w);
    tide_local_free(local);
    tide_local_free(copy);
    tide_local_free(bare);
    free(w);
    free(local);
    free(copy);
    free(bare);
}

// ---------------------------------------------------------------------------
// Checkpoints (tide/checkpoint.h): a world saved with its layout, loaded by a build of another

// A game whose worlds are their packed bytes as they are, for a checkpoint to save and load
static const old_match *checkpoint_saved;
static uint8_t *checkpoint_loaded;
static uint32_t checkpoint_loaded_size;

static uint32_t checkpoint_pack(const void *world, uint8_t *out, const uint32_t capacity)
{
    (void)world;
    if (out && capacity >= checkpoint_saved->size) memcpy(out, checkpoint_saved->bytes, checkpoint_saved->size);
    return checkpoint_saved->size;
}

static bool checkpoint_unpack(void *world, const uint8_t *data, const uint32_t size)
{
    (void)world;
    free(checkpoint_loaded);
    checkpoint_loaded = malloc(size);
    memcpy(checkpoint_loaded, data, size);
    checkpoint_loaded_size = size;
    return true;
}

static void checkpoint_free(void *world)
{
    (void)world;
}

TIDE_TEST(a_checkpoint_loads_into_a_build_of_another_layout)
{
    const old_match old = make_old(0);
    checkpoint_saved = &old;
    const tide_game saving = {.world_size = 64, .hash = 1, .pack_world = checkpoint_pack, .unpack_world = checkpoint_unpack,
                              .free_world = checkpoint_free};
    tide_game loading = saving;
    loading.hash = 2; // Another layout
    const char *folder = "migrate_checkpoints";
    char why[200];
    TIDE_CHECK(!tide_checkpoint_name_ok("../boss", why, sizeof why));
    TIDE_CHECK(!tide_checkpoint_name_ok("", why, sizeof why));
    TIDE_CHECK(tide_checkpoint_save(folder, "arena", &old_layout, &saving, old.bytes, 0, 41, why, sizeof why));
#ifndef __wasm__ // Node's WASI opens no folders on Windows; a page lists through tide run's server, not this
    char names[4][TIDE_CHECKPOINT_NAME];
    TIDE_CHECK(tide_checkpoint_list(folder, names, 4) == 1 && strcmp(names[0], "arena") == 0);
#endif

    // The same build: its bytes as they were
    void *world = NULL;
    int32_t player = -1;
    tide_checkpoint_loaded loaded;
    TIDE_CHECK(tide_checkpoint_load(folder, "arena", &old_layout, &saving, false, &world, &player, &loaded));
    TIDE_CHECK(loaded.same && loaded.tick == 41 && player == 0);
    TIDE_CHECK(checkpoint_loaded_size == old.size && memcmp(checkpoint_loaded, old.bytes, old.size) == 0);
    free(world);

    // Another layout: carried over by name, as a reload carries a world
    TIDE_CHECK(tide_checkpoint_load(folder, "arena", &new_layout, &loading, false, &world, &player, &loaded));
    TIDE_CHECK(!loaded.same && loaded.fields_reset == 1 && loaded.carried.entities_dropped == 1); // Ball.gone; Tag only
    void *expected = NULL;
    uint32_t expected_size = 0;
    tide_migration m;
    TIDE_CHECK(tide_migrate_world(&old_layout, &old_layout.match, old.bytes, old.size, &new_layout, &new_layout.match, &expected,
                                  &expected_size, &m));
    TIDE_CHECK(checkpoint_loaded_size == expected_size && memcmp(checkpoint_loaded, expected, expected_size) == 0);
    free(expected);
    free(world);

    // One whose scene is gone: refused, or forced, the rest
    TIDE_CHECK(!tide_checkpoint_load(folder, "arena", &no_arena_layout, &loading, false, &world, &player, &loaded));
    TIDE_CHECK(strstr(loaded.carried.failed, "the scene Arena is gone") != NULL && world == NULL);
    TIDE_CHECK(tide_checkpoint_load(folder, "arena", &no_arena_layout, &loading, true, &world, &player, &loaded));
    TIDE_CHECK(strcmp(loaded.carried.scene_dropped, "Arena") == 0 && loaded.carried.entities_dropped == 4);
    free(world);

    // Not there, or not one
    TIDE_CHECK(!tide_checkpoint_load(folder, "nowhere", &old_layout, &saving, false, &world, &player, &loaded));
    TIDE_CHECK(strstr(loaded.carried.failed, "there's no checkpoint nowhere") != NULL);
    FILE *f = fopen("migrate_checkpoints/broken.checkpoint", "wb");
    fputs("not a checkpoint", f);
    fclose(f);
    TIDE_CHECK(!tide_checkpoint_load(folder, "broken", &old_layout, &saving, false, &world, &player, &loaded));
    TIDE_CHECK(strstr(loaded.carried.failed, "isn't a checkpoint") != NULL);

    remove("migrate_checkpoints/arena.checkpoint");
    remove("migrate_checkpoints/broken.checkpoint");
    free(checkpoint_loaded);
    checkpoint_loaded = NULL;
    free(old.bytes);
}
