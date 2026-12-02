// Tide inside another program's frame (tide/embed.h), as that program runs
// it: platform/tests/embed.tide, its frames' lengths and input made up here.

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "tide/embed.h"
#include "tide/platform.h"
#include "tide/run.h"
#include "tide/voice.h"
#include "tide_test.h"
#include "gpu.h"
#include "embedded.h"
#if !defined(__wasm__)
#include "shaders_spirv.h"
#endif

TIDE_TEST(embed_render_counts_the_hosts_depth_format)
{
    tide_gpu_record_block_formats(0);
    TIDE_CHECK(tide_gpu_record.depth_bytes() == 4u);
    tide_gpu_record_block_formats(1u << 31);
    TIDE_CHECK(tide_gpu_record.depth_bytes() == 8u);
    tide_gpu_record_block_formats(0);
}

// What the game's view saw at the last frame (embed.tide's Show).
static int seen_ticks = -1, seen_presses = -1;
static float seen_width, seen_height;

void Seen(const int ticks, const int presses, const float width, const float height)
{
    seen_ticks = ticks;
    seen_presses = presses;
    seen_width = width;
    seen_height = height;
}

// The sizes of the other program's images, as the game's view read them at the last frame (embed.tide's Faces).
// The tests reading them draw, so the web's build, which has none of those, keeps nothing.
#if !defined(__wasm__)
static tide_int2 faced_face, faced_bumps, faced_logo;
static int faced_note; // ...and how long its `note` is, a local field beside them with a declared default
#endif

void Faced(const tide_int2 face, const tide_int2 bumps, const tide_int2 logo, const int note)
{
#if !defined(__wasm__)
    faced_face = face;
    faced_bumps = bumps;
    faced_logo = logo;
    faced_note = note;
#else
    (void)face;
    (void)bumps;
    (void)logo;
    (void)note;
#endif
}

static char program[] = "embed";

static tide_embed *start(int argc, char **argv)
{
    seen_ticks = seen_presses = -1;
    return tide_embed_create(&(tide_embed_desc){.game = &tide_host_game_api, .argc = argc, .argv = argv});
}

// `count` frames of a 60th of a second, with `input` in each.
static void frames(tide_embed *e, const int count, const tide_embed_input *input)
{
    for (int i = 0; i < count; i++) tide_embed_frame(e, 1.0f / 60.0f, input, 800.0f, 600.0f, 2.0f);
}

static void hold_key(tide_embed_input *input, const unsigned key, const bool held)
{
    if (held) input->keys[key / 8] |= (uint8_t)(1u << key % 8);
    else input->keys[key / 8] &= (uint8_t)~(1u << key % 8);
}

// Main's match starts on this machine, and ticks at its rate by the frames' lengths: a second of them is 30 ticks.
TIDE_TEST(embed_runs_main)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    TIDE_CHECK(start(1, argv) == NULL); // One at a time
    TIDE_CHECK(tide_embed_abi() == TIDE_EMBED_ABI);
    frames(e, 60, NULL);
    tide_embed_status status;
    tide_embed_status_of(e, &status);
    TIDE_CHECK(status.server);
    TIDE_CHECK(status.state == TIDE_SESSION_CONNECTED);
    TIDE_CHECK(!status.open);
    TIDE_CHECK(status.room[0] == '\0'); // A closed match is in no room
    TIDE_CHECK(seen_ticks >= 27 && seen_ticks <= 30);
    TIDE_CHECK(seen_width == 800.0f && seen_height == 600.0f); // The screen, in logical pixels
    tide_embed_destroy(e);
}

static float loudest(const float *samples, const size_t count)
{
    float most = 0.0f;
    for (size_t i = 0; i < count; i++) {
        const float a = samples[i] < 0.0f ? -samples[i] : samples[i];
        if (a > most) most = a;
    }
    return most;
}

// The frame's sound, which the other program plays (tide_embed_audio): silence till a voice plays, then the game's
// square wave, at the program's rate and channels; and its microphone (tide_embed_microphone), which the status
// asks for while a voice of it plays, heard through that voice.
TIDE_TEST(embed_audio)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    static float out[2 * 4800];
    frames(e, 10, NULL);
    tide_embed_audio(e, out, 4800, 48000, 2);
    TIDE_CHECK(loudest(out, 2 * 4800) == 0.0f);
    tide_embed_input input = {0};
    hold_key(&input, 1, true); // b
    frames(e, 2, &input);
    tide_embed_audio(e, out, 4800, 48000, 2);
    TIDE_CHECK(loudest(out + 2 * 2400, 2 * 2400) > 0.24f && loudest(out, 2 * 4800) < 0.26f);
    TIDE_CHECK(out[2 * 3000] == out[2 * 3000 + 1]); // In the middle
    tide_embed_audio(e, out, 2205, 44100, 1); // A mono program at another rate
    TIDE_CHECK(loudest(out, 2205) > 0.24f && loudest(out, 2205) < 0.26f);
    out[0] = 7.0f;
    tide_embed_audio(e, out, 100, 48000, 0); // No channels: nothing written
    TIDE_CHECK(out[0] == 7.0f);

    tide_embed_status status;
    tide_embed_status_of(e, &status);
    TIDE_CHECK(!status.microphone);
    hold_key(&input, 1, false);
    hold_key(&input, 12, true); // m
    frames(e, 2, &input);
    tide_embed_status_of(e, &status);
    TIDE_CHECK(status.microphone);
    static float heard[2 * 441];
    for (size_t i = 0; i < 2 * 441; i++) heard[i] = 0.5f; // Stereo at 44.1 kHz, which the mixer hears as mono at its rate
    for (int i = 0; i < 40; i++) {
        tide_embed_microphone(e, heard, 441, 44100, 2);
        tide_embed_audio(e, out, 480, 48000, 2);
    }
    TIDE_CHECK(loudest(out, 2 * 480) > 0.45f && loudest(out, 2 * 480) < 0.55f);
    hold_key(&input, 12, false);
    frames(e, 2, &input);
    tide_embed_status_of(e, &status);
    TIDE_CHECK(!status.microphone);

    tide_embed_audio(e, NULL, 0, 0, 0); // The program's audio stopped: its thread renders no more
    tide_embed_destroy(e);
    out[0] = 7.0f;
    tide_embed_audio(e, out, 480, 48000, 2);
    TIDE_CHECK(loudest(out, 2 * 480) == 0.0f); // Silence with the embed gone
    tide_embed_audio(e, NULL, 0, 0, 0);
}

// A voice package's provider runs inside another program as in a window: its frame after the views, its sound in what
// the other program plays, and its stop as the embed ends.
static int voice_frames, voice_stops;
static const float voice_samples[4] = {0.375f, 0.375f, 0.375f, 0.375f};

static void voice_frame(void *self, tide_session *session, tide_audio_frame *audio, const double now)
{
    (void)self;
    (void)now;
    voice_frames += session != NULL;
    tide_audio_voice(audio, &(tide_voice){.id = 77, .clip = {.samples = voice_samples, .frames = 4, .channels = 1,
                                                             .rate = 48000, .id = 77},
                                          .loop = true, .playing = true, .volume = 1.0f, .pitch = 1.0f});
}

static void voice_stop(void *self, tide_session *session)
{
    (void)self;
    (void)session;
    voice_stops++;
}

TIDE_TEST(embed_voice_provider)
{
    static const tide_voice_provider provider = {NULL, voice_frame, voice_stop};
    tide_voice_set(&provider);
    voice_frames = voice_stops = 0;
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 4, NULL);
    TIDE_CHECK(voice_frames == 4);
    static float out[2 * 2400];
    tide_embed_audio(e, out, 2400, 48000, 2);
    TIDE_CHECK(loudest(out + 2 * 1200, 2 * 1200) > 0.37f && loudest(out, 2 * 2400) < 0.38f); // Its voice, once faded in
    tide_embed_audio(e, NULL, 0, 0, 0);
    tide_embed_destroy(e);
    TIDE_CHECK(voice_stops == 1);
    tide_voice_set(NULL);
}

// A key held for one frame between two ticks reaches the next tick's input once, as from a window.
TIDE_TEST(embed_input_reaches_ticks)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    tide_embed_input input = {0};
    frames(e, 10, &input);
    hold_key(&input, 36, true); // space: after the 26 letters and 10 digits, in tide_keyboard's order
    frames(e, 1, &input);
    hold_key(&input, 36, false);
    frames(e, 10, &input);
    TIDE_CHECK(seen_presses == 1);
    tide_embed_destroy(e);
}

// Requests go as local code's do: out of the match and into Main's again; a scene by name isn't taken yet.
TIDE_TEST(embed_requests)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 5, NULL);
    TIDE_CHECK(!tide_embed_request(e, TIDE_REQUEST_START, "Main", 0));
    TIDE_CHECK(!tide_embed_request(e, TIDE_REQUEST_JOIN, "", 0));
    TIDE_CHECK(!tide_embed_request(e, TIDE_REQUEST_COPY, "text", 0));
    TIDE_CHECK(tide_embed_request(e, TIDE_REQUEST_LEAVE, NULL, 0));
    frames(e, 2, NULL);
    tide_embed_status status;
    tide_embed_status_of(e, &status);
    TIDE_CHECK(status.state == TIDE_SESSION_OFFLINE);
    TIDE_CHECK(tide_embed_request(e, TIDE_REQUEST_START, NULL, 0));
    seen_ticks = -1;
    frames(e, 30, NULL);
    tide_embed_status_of(e, &status);
    TIDE_CHECK(status.state == TIDE_SESSION_CONNECTED);
    TIDE_CHECK(seen_ticks >= 12 && seen_ticks <= 15); // A new match, counted from its start
    tide_embed_destroy(e);
}

// A flag that's wrong is left out, and the program goes on, where the standard host would end it.
TIDE_TEST(embed_bad_flags_left_out)
{
    char seed[] = "--seed", bad[] = "lots", dir[] = "--data-dir", dash[] = "-x";
    char *argv[] = {program, seed, bad, dir, dash};
    tide_embed *e = start(5, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    TIDE_CHECK(seen_ticks >= 12);
    tide_embed_destroy(e);
}

// Frames whose lengths make no time (NaN, below 0) add none; the screen falls back to the smallest.
TIDE_TEST(embed_bad_frames)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    const int ticks = seen_ticks;
    float nan_value;
    const uint32_t nan_bits = 0x7fc00000u;
    memcpy(&nan_value, &nan_bits, sizeof nan_value);
    tide_embed_frame(e, nan_value, NULL, nan_value, -5.0f, nan_value);
    tide_embed_frame(e, -1.0f, NULL, nan_value, -5.0f, 0.0f);
    TIDE_CHECK(seen_ticks == ticks);
    TIDE_CHECK(seen_width == 1.0f && seen_height == 1.0f);
    tide_embed_destroy(e);
}

// The layout's type named `name`, or -1.
static int32_t type_named(const char *name)
{
    for (uint32_t i = 0; i < tide_game_layout.type_count; i++) {
        if (strcmp(tide_game_layout.types[i].name, name) == 0) return (int32_t)i;
    }
    return -1;
}

static uint32_t u32_at(const uint8_t *p, const uint32_t at)
{
    uint32_t v;
    memcpy(&v, p + at, sizeof v);
    return v;
}

// The packet's section of `kind` for `type`: its count, its rows (or NULL) and values, as another language finds them.
static const uint8_t *section(const uint8_t *p, const uint32_t size, const uint32_t kind, const int32_t type, uint32_t *count,
                              const uint8_t **rows)
{
    const uint32_t entities = u32_at(p, 36), sections = u32_at(p, 40);
    uint32_t at = TIDE_PACKET_HEADER + entities * TIDE_PACKET_ENTITY;
    for (uint32_t s = 0; s < sections; s++) {
        at = (at + 7u) & ~7u;
        if (at + TIDE_PACKET_SECTION > size) return NULL;
        const uint32_t k = u32_at(p, at), t = u32_at(p, at + 4), n = u32_at(p, at + 8), bytes = u32_at(p, at + 16);
        const uint8_t *data = p + at + TIDE_PACKET_SECTION;
        if (k == kind && (int32_t)t == type) {
            *count = n;
            const bool has_rows = kind == TIDE_PACKET_COMPONENT || kind == TIDE_PACKET_COMPONENT_LOCAL;
            if (rows) *rows = has_rows ? data : NULL;
            return has_rows ? data + ((n * 4u + 7u) & ~7u) : data;
        }
        at += TIDE_PACKET_SECTION + bytes;
    }
    return NULL;
}

// The text or list a packet's handle names, in its STRINGS.
static const uint8_t *strings_entry(const uint8_t *p, const uint32_t size, const tide_handle handle, uint32_t *length)
{
    uint32_t count = 0;
    const uint8_t *entries = section(p, size, TIDE_PACKET_STRINGS, 0, &count, NULL);
    if (!entries || handle == 0 || handle > count) return NULL;
    *length = u32_at(entries, (handle - 1u) * 8u + 4u);
    return entries + count * 8u + u32_at(entries, (handle - 1u) * 8u);
}

// The frame's view packet holds the entity, its components blended as views see them, text and lists, and singletons.
TIDE_TEST(embed_view_packet)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    uint32_t size = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_CHECK(p != NULL && size >= TIDE_PACKET_HEADER);
    TIDE_CHECK(u32_at(p, 0) == TIDE_PACKET_MAGIC && u32_at(p, 4) == TIDE_PACKET_VERSION && u32_at(p, 16) == size);
    uint64_t hash;
    memcpy(&hash, p + 8, sizeof hash);
    TIDE_CHECK(hash == tide_game_api.hash);
    TIDE_CHECK(u32_at(p, 20) == 1u); // In a match
    TIDE_CHECK(u32_at(p, 36) == 2u); // Two entities: Main's scene, and this machine's player's counter
    uint32_t count = 0;
    const uint8_t *rows = NULL;
    const uint8_t *values = section(p, size, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows);
    TIDE_CHECK(values != NULL && count == 1u && u32_at(rows, 0) < 2u);
    const uint32_t entity = TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY;
    TIDE_CHECK(u32_at(p, entity + 16) == 3u); // Owned, and by this machine's player
    TIDE_CHECK(u32_at(p, entity + 24) == TIDE_PACKET_NONE); // A root
    // What it was spawned as: known, as this machine spawned it, and the same frame after frame
    const uint32_t born = u32_at(p, entity + 28);
    TIDE_CHECK(born != 0u);
    Counter counter;
    memcpy(&counter, values, sizeof counter);
    TIDE_CHECK(counter.ticks == seen_ticks);
    uint32_t length = 0;
    const uint8_t *label = strings_entry(p, size, counter.label.at, &length);
    TIDE_CHECK(label && length == 7u && memcmp(label, "counted", 7) == 0);
    const uint8_t *marks = strings_entry(p, size, counter.marks.at, &length);
    int32_t mark[3];
    TIDE_CHECK(marks && length == sizeof mark);
    memcpy(mark, marks, sizeof mark);
    TIDE_CHECK(mark[0] == 4 && mark[1] == 5 && mark[2] == 6);
    const uint8_t *tally = section(p, size, TIDE_PACKET_SINGLETON, type_named("Tally"), &count, NULL);
    TIDE_CHECK(tally != NULL && count == 1u);
    float level;
    memcpy(&level, tally + offsetof(Tally, level), sizeof level);
    TIDE_CHECK(level > 0.3f && level < 0.6f); // About half a second of ticks, blended between the last two
    frames(e, 5, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 2u);
    values = section(p, size, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    TIDE_CHECK(u32_at(p, TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY + 28) == born);
    tide_embed_destroy(e);
}

// How many events of `type` the packet's EVENTS has
static uint32_t heard_of(const uint8_t *p, const uint32_t size, const uint32_t type)
{
    uint32_t count = 0, found = 0, at = 0;
    const uint8_t *records = section(p, size, TIDE_PACKET_EVENTS, 0, &count, NULL);
    for (uint32_t i = 0; records && i < count; i++) {
        found += u32_at(records, at + 4) == type;
        at += u32_at(records, at);
    }
    return found;
}

static void want(uint64_t *bits, const int32_t type)
{
    bits[type >> 6] |= 1ull << (type & 63);
}

// The packet carries what the other program reads (tide_embed_view_want): a component, a singleton or an event
// nothing reads is left out, the entities and what's read are as they were, and a type asked for between two frames
// is in the same frame's packet written again (tide_embed_view_again), with the events it had.
TIDE_TEST(embed_view_carries_what_is_read)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    const int32_t counter = type_named("Counter"), tally = type_named("Tally"), shelf = type_named("Shelf");
    const uint32_t ticked = tide_game_layout.type_count + 2u; // After the commands, Bump and Rename
    const uint32_t types = tide_game_layout.type_count + 3u;
    TIDE_REQUIRE(counter >= 0 && tally >= 0 && shelf >= 0 && types <= 256u);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    const uint32_t whole = size;
    TIDE_CHECK(section(p, size, TIDE_PACKET_COMPONENT, counter, &count, NULL) != NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, shelf, &count, NULL) != NULL);

    // The counter alone: no singleton, and none of Shelf's lists, maps and grid in STRINGS
    uint64_t bits[4] = {0};
    want(bits, counter);
    tide_embed_view_want(e, bits, types, NULL, NULL, 0);
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 16) == size);
    TIDE_CHECK(u32_at(p, 36) == 2u); // The entities are always there
    const uint8_t *rows = NULL;
    const uint8_t *values = section(p, size, TIDE_PACKET_COMPONENT, counter, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    Counter read;
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.ticks == seen_ticks);
    uint32_t length = 0;
    const uint8_t *label = strings_entry(p, size, read.label.at, &length);
    TIDE_CHECK(label && length == 7u && memcmp(label, "counted", 7) == 0);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, tally, &count, NULL) == NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, shelf, &count, NULL) == NULL);
    TIDE_CHECK(size < whole);
    const uint32_t small = size;

    // Asked for after the frame: the same frame's packet again, with the singleton and the counter as it was
    want(bits, tally);
    tide_embed_view_want(e, bits, types, NULL, NULL, 0);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && size > small && u32_at(p, 36) == 2u);
    values = section(p, size, TIDE_PACKET_COMPONENT, counter, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    Counter again;
    memcpy(&again, values, sizeof again);
    TIDE_CHECK(again.ticks == read.ticks && again.presses == read.presses);
    const uint8_t *value = section(p, size, TIDE_PACKET_SINGLETON, tally, &count, NULL);
    TIDE_CHECK(value != NULL && count == 1u);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, shelf, &count, NULL) == NULL);

    // An event nothing hears isn't kept; one that is, is in its frame's packet, and in that packet written again
    uint32_t unheard = 0;
    for (int frame = 0; frame < 30; frame++) {
        frames(e, 1, NULL);
        p = tide_embed_view(e, &size);
        TIDE_REQUIRE(p != NULL);
        unheard += heard_of(p, size, ticked);
    }
    TIDE_CHECK(unheard == 0u);
    want(bits, (int32_t)ticked);
    tide_embed_view_want(e, bits, types, NULL, NULL, 0);
    uint32_t heard = 0, kept = 0, later = 0;
    for (int frame = 0; frame < 30; frame++) {
        frames(e, 1, NULL);
        p = tide_embed_view(e, &size);
        TIDE_REQUIRE(p != NULL);
        const uint32_t now = heard_of(p, size, ticked);
        if (!now) continue;
        heard += now;
        TIDE_CHECK(tide_embed_view_again(e));
        p = tide_embed_view(e, &size);
        TIDE_REQUIRE(p != NULL);
        kept += heard_of(p, size, ticked);
        frames(e, 1, NULL); // ...and never in the next frame's
        p = tide_embed_view(e, &size);
        TIDE_REQUIRE(p != NULL);
        later += heard_of(p, size, ticked);
        frame++;
    }
    TIDE_CHECK(heard >= 1u && kept == heard && later == 0u);

    // A request may end the match: its frame's packet isn't written again
    TIDE_CHECK(tide_embed_request(e, TIDE_REQUEST_LEAVE, NULL, 0));
    TIDE_CHECK(!tide_embed_view_again(e));

    // Everything again: with no bits, and for types past those said
    tide_embed_view_want(e, NULL, 0, NULL, NULL, 0);
    char *argv2[] = {program};
    tide_embed_destroy(e);
    e = start(1, argv2);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, shelf, &count, NULL) != NULL); // The next game starts with all
    uint64_t none[1] = {0};
    tide_embed_view_want(e, none, 1u, NULL, NULL, 0); // Only the first type is said, and not read: every other is
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, shelf, &count, NULL) != NULL || shelf == 0);
    TIDE_CHECK(section(p, size, TIDE_PACKET_COMPONENT, counter, &count, NULL) != NULL || counter == 0);
    tide_embed_destroy(e);
}

// A local singleton, which no match holds, is in the packet as any singleton once the other program reads it: a
// SINGLETON section of its own type, its list's handle the packet's (a data struct of com.tide.game's reads it so)
TIDE_TEST(embed_view_carries_local_singletons)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    const int32_t counter = type_named("Counter"), glance = type_named("Glance");
    const uint32_t types = tide_game_layout.type_count + 3u;
    TIDE_REQUIRE(counter >= 0 && glance >= 0 && types <= 256u);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, glance, &count, NULL) != NULL); // Everything, as nothing was said
    uint64_t bits[4] = {0};
    want(bits, counter);
    tide_embed_view_want(e, bits, types, NULL, NULL, 0);
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON, glance, &count, NULL) == NULL); // Not read: left out
    want(bits, glance);
    tide_embed_view_want(e, bits, types, NULL, NULL, 0);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    const uint8_t *value = section(p, size, TIDE_PACKET_SINGLETON, glance, &count, NULL);
    TIDE_REQUIRE(value != NULL && count == 1u);
    Glance read;
    memcpy(&read, value, sizeof read);
    TIDE_CHECK(read.frames >= 3);
    uint32_t length = 0;
    const uint8_t *first = strings_entry(p, size, read.first.at, &length);
    TIDE_REQUIRE(first != NULL && length == 3u * sizeof(int32_t));
    int32_t items[3];
    memcpy(items, first, sizeof items);
    TIDE_CHECK(items[0] == 1 && items[1] == 2 && items[2] == 3);
    TIDE_CHECK(section(p, size, TIDE_PACKET_SINGLETON_LOCAL, glance, &count, NULL) == NULL); // Not a match singleton's part
    tide_embed_destroy(e);
}

// What the views drew, for the other program to draw: the header says the parts, each from a multiple of 8, and
// Show's rect and text are among the commands, the text's words in the text part.
TIDE_TEST(embed_draw_packet)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL); // The counter is there, and Show draws for it
    uint32_t size = 0;
    const uint8_t *p = tide_embed_draw(e, &size);
    TIDE_REQUIRE(p != NULL && size >= sizeof(tide_embed_draw_header));
    tide_embed_draw_header h;
    memcpy(&h, p, sizeof h);
    TIDE_CHECK(h.magic == TIDE_EMBED_DRAW_MAGIC && h.version == TIDE_EMBED_DRAW_VERSION);
    TIDE_CHECK(h.command_size == sizeof(tide_draw_command) && h.shape_size == sizeof(tide_draw_shape_data));
    TIDE_CHECK(h.vertex_size == sizeof(tide_vertex));
    TIDE_CHECK(h.screen_width == 800.0f && h.screen_height == 600.0f && h.screen_scale == 2.0f);
    const size_t commands = (sizeof h + 7u) & ~(size_t)7u;
    size_t at = commands + (size_t)h.commands * sizeof(tide_draw_command);
    at = (at + 7u) & ~(size_t)7u; // shapes
    at += (size_t)h.shapes * sizeof(tide_draw_shape_data);
    at = (at + 7u) & ~(size_t)7u; // vertices
    at += (size_t)h.vertices * sizeof(tide_vertex);
    at = (at + 7u) & ~(size_t)7u; // indices
    at += (size_t)h.indices * sizeof(uint32_t);
    const size_t text = (at + 7u) & ~(size_t)7u;
    TIDE_REQUIRE(text + h.text <= size);
    const size_t shapes = (commands + (size_t)h.commands * sizeof(tide_draw_command) + 7u) & ~(size_t)7u;
    const size_t vertices = (shapes + (size_t)h.shapes * sizeof(tide_draw_shape_data) + 7u) & ~(size_t)7u;
    const size_t indices = (vertices + (size_t)h.vertices * sizeof(tide_vertex) + 7u) & ~(size_t)7u;
    bool rect = false, words = false, quad = false, quads = false;
    for (uint32_t i = 0; i < h.commands; i++) {
        tide_draw_command c;
        memcpy(&c, p + commands + i * sizeof c, sizeof c);
        if (c.kind == TIDE_DRAW_RECT && c.a.x == 10.0f && c.a.y == 20.0f && c.b.x == 30.0f && c.b.y == 40.0f && c.color.r == 1.0f) {
            rect = true;
        }
        if (c.kind == TIDE_DRAW_TEXT && c.text < h.text && strcmp((const char *)p + text + c.text, "drawn") == 0) words = true;
        quads |= c.kind == TIDE_DRAW_QUADS; // The list's quads are meshes in the packet, as they always were
        if (c.kind == TIDE_DRAW_MESH && c.mesh.count == 6u && c.mesh.first + 6u <= h.indices) {
            uint32_t at_index[6];
            memcpy(at_index, p + indices + (size_t)c.mesh.first * sizeof(uint32_t), sizeof at_index);
            bool blue = true;
            float right = 0.0f;
            for (uint32_t k = 0; k < 6u; k++) {
                tide_vertex v;
                if (at_index[k] >= h.vertices) { blue = false; break; }
                memcpy(&v, p + vertices + (size_t)at_index[k] * sizeof v, sizeof v);
                blue &= v.color.b == 1.0f && v.color.r == 0.0f && (v.position.x == 50.0f || v.position.x == 70.0f);
                if (v.position.x > right) right = v.position.x;
            }
            quad |= blue && right == 70.0f;
        }
    }
    TIDE_CHECK(rect);
    TIDE_CHECK(words);
    TIDE_CHECK(quad && !quads);
    tide_embed_destroy(e);
    TIDE_CHECK(tide_embed_draw(e, &size) == NULL && size == 0); // Nothing once it's ended
}

// Where Show's yellow circle is in the draw packet: the point it projected, in screen pixels.
static bool projected(tide_embed *e, tide_float2 *at)
{
    uint32_t size = 0;
    const uint8_t *p = tide_embed_draw(e, &size);
    if (!p || size < sizeof(tide_embed_draw_header)) return false;
    tide_embed_draw_header h;
    memcpy(&h, p, sizeof h);
    const size_t commands = (sizeof h + 7u) & ~(size_t)7u;
    for (uint32_t i = 0; i < h.commands; i++) {
        tide_draw_command c;
        memcpy(&c, p + commands + i * sizeof c, sizeof c);
        if (c.kind == TIDE_DRAW_CIRCLE && c.b.x == 3.0f && c.color.r == 1.0f && c.color.g == 1.0f && c.color.b == 0.0f) {
            *at = c.a;
            return true;
        }
    }
    return false;
}

// The other program's camera is the one views start with (tide_embed_camera): Draw.WorldToScreen goes through it,
// and a projection that sees nothing goes back to Tide's first camera.
TIDE_TEST(embed_camera)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    tide_float2 at = {0};
    TIDE_REQUIRE(projected(e, &at));
    TIDE_CHECK(at.x == 400.0f && at.y == 300.0f); // Straight ahead of a camera at the origin: the 800 by 600 screen's middle
    // A step to the right, a quarter turn wide, as Unity's camera gives its matrices: 5 ahead and 1 to the left is 0.2
    // of the half width the field of view sees there, times 600 / 800 for the screen's shape
    const tide_float4x4 transform = tide_translate_f4x4(tide_f3(1.0f, 0.0f, 0.0f));
    const tide_float4x4 projection = tide_perspectivefov_f4x4(TIDE_PI_F * 0.5f, 800.0f / 600.0f, 0.3f, 1000.0f);
    tide_embed_camera(e, &transform.c0.x, &projection.c0.x);
    frames(e, 1, NULL);
    TIDE_REQUIRE(projected(e, &at));
    TIDE_CHECK(at.x > 339.9f && at.x < 340.1f && at.y > 299.9f && at.y < 300.1f);
    const tide_float4x4 none = {0};
    tide_embed_camera(e, &transform.c0.x, &none.c0.x);
    frames(e, 1, NULL);
    TIDE_REQUIRE(projected(e, &at));
    TIDE_CHECK(at.x == 400.0f && at.y == 300.0f);
    tide_embed_destroy(e);
}

// Where the local fields `type` have their field `name`: its offset, or UINT32_MAX.
static uint32_t local_field(const int32_t type, const char *name)
{
    if (type < 0) return UINT32_MAX;
    const tide_layout_type *t = &tide_game_layout.types[type];
    for (uint32_t i = 0; i < t->field_count; i++) {
        if (strcmp(t->fields[i].name, name) == 0) return t->fields[i].offset;
    }
    return UINT32_MAX;
}

#if !defined(__wasm__)
// What a frame's render commands hold, read as the other program reads them (tide_embed_render).
typedef struct rendered {
    uint32_t ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW + 1];
    uint32_t drawn[2];      // The last EXTERNAL_DRAW's mesh and material...
    float drawn_matrix[16]; // ...and its matrix
    // The other program's images named (EXTERNAL), the first 4: each one's id, image, width, height and flags, whether
    // an IMAGE bound it after, and whether it was freed
    uint32_t externals[4][5];
    bool external_bound[4], external_freed[4];
    uint32_t external_count;
    uint32_t used[16]; // The pipelines USE named, the first 16
    uint32_t used_count;
    uint32_t pipelines[32]; // ...and those made, by `keys`' places
    float camera[16];       // The first uniforms' first 16 floats
    uint64_t keys[32];
    uint32_t key_count;
    uint32_t first_pipeline; // The first pipeline's number
    bool window_cleared;     // A pass on the other program's own target asked to clear it
    bool whole;              // Each command's bytes were inside the stream
} rendered;

static rendered read_commands(const uint8_t *p, const uint32_t size)
{
    rendered r = {0};
    r.whole = p != NULL;
    for (uint32_t at = 0; r.whole && at < size;) {
        uint32_t head[2];
        if (size - at < 8u) {
            r.whole = false;
            break;
        }
        memcpy(head, p + at, 8u);
        at += 8u;
        if (head[1] % 4u || head[1] > size - at || head[0] == 0 || head[0] > TIDE_EMBED_RENDER_EXTERNAL_DRAW) {
            r.whole = false;
            break;
        }
        r.ops[head[0]]++;
        uint32_t words[4] = {0};
        memcpy(words, p + at, head[1] < 16u ? head[1] : 16u);
        if (head[0] == TIDE_EMBED_RENDER_PIPELINE && r.key_count < 32u) {
            if (!r.first_pipeline) r.first_pipeline = words[0];
            r.pipelines[r.key_count] = words[0];
            r.keys[r.key_count++] = (uint64_t)words[1] | (uint64_t)words[2] << 32;
        }
        if (head[0] == TIDE_EMBED_RENDER_USE && r.used_count < 16u) r.used[r.used_count++] = words[0];
        if (head[0] == TIDE_EMBED_RENDER_UNIFORMS && r.ops[head[0]] == 1u && head[1] >= 68u) memcpy(r.camera, p + at + 4, 64);
        if (head[0] == TIDE_EMBED_RENDER_BEGIN && words[0] == 0 && words[1]) r.window_cleared = true;
        if (head[0] == TIDE_EMBED_RENDER_EXTERNAL_DRAW && head[1] == 72u) {
            memcpy(r.drawn, p + at, 8u);
            memcpy(r.drawn_matrix, p + at + 8u, 64u);
        }
        if (head[0] == TIDE_EMBED_RENDER_EXTERNAL && head[1] == 20u && r.external_count < 4u) {
            memcpy(r.externals[r.external_count++], p + at, 20u);
        }
        for (uint32_t i = 0; i < r.external_count; i++) {
            if (head[0] == TIDE_EMBED_RENDER_IMAGE && words[1] == r.externals[i][0]) r.external_bound[i] = true;
            if (head[0] == TIDE_EMBED_RENDER_TEXTURE_FREE && words[0] == r.externals[i][0]) r.external_freed[i] = true;
            // Nothing of the other program's image is written or made smaller images of
            if ((head[0] == TIDE_EMBED_RENDER_TEXTURE_WRITE || head[0] == TIDE_EMBED_RENDER_MIPMAPS) && words[0] == r.externals[i][0]) {
                r.whole = false;
            }
        }
        at += head[1];
    }
    return r;
}

TIDE_TEST(embed_render_pipeline_carries_actual_texture_reads)
{
    for (uint32_t textures = 0; textures <= TIDE_GPU_MAX_TEXTURES; textures++) {
        tide_gpu_pipeline_desc desc = {.name = "capacity", .texture_count = textures,
            .blend = TIDE_GPU_BLEND_ALPHA, .depth = TIDE_GPU_DEPTH_NONE};
        for (uint32_t i = 0; i < textures; i++) desc.reads[i] = (uint8_t)(i % 5u);
        tide_gpu_record_begin();
        const tide_gpu_id pipeline = tide_gpu_record.pipeline(&desc);
        uint32_t size;
        const uint8_t *packet = tide_gpu_record_end(&size);
        // Independent offsets: id/key (3), slots (7), attributes (49), uniform size/count (2).
        const uint32_t reads_at = 61;
        // Samplers said with none apart: texture i's own, a list's none (TIDE_GPU_READ_DATA), and each texture's mask
        const uint32_t samplers_at = reads_at + textures, after = samplers_at + 1u + 2u * textures;
        TIDE_REQUIRE(size >= 8u + (after + 9u) * 4u);
        TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_PIPELINE);
        TIDE_CHECK(u32_at(packet, 4) + 8u == size && u32_at(packet, 8) == pipeline);
        TIDE_CHECK(u32_at(packet, 8u + (reads_at - 1u) * 4u) == textures);
        for (uint32_t i = 0; i < textures; i++)
            TIDE_CHECK(u32_at(packet, 8u + (reads_at + i) * 4u) == i % 5u);
        TIDE_CHECK(u32_at(packet, 8u + samplers_at * 4u) == textures);
        for (uint32_t i = 0; i < textures; i++) {
            TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 1u + i) * 4u) == i % 5u);
            TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 1u + textures + i) * 4u) == (i % 5u == TIDE_GPU_READ_DATA ? 0u : 1u << i));
        }
        TIDE_CHECK(u32_at(packet, 8u + after * 4u) == TIDE_GPU_BLEND_ALPHA);
        TIDE_CHECK(u32_at(packet, 8u + (after + 7u) * 4u) == 0u); // alpha_to_coverage
        const uint32_t name_at = 8u + (after + 9u) * 4u;
        TIDE_CHECK(u32_at(packet, name_at - 4u) == 8 && memcmp(packet + name_at, "capacity", 8) == 0);
    }
}

// A texture read two ways and another read alike: two textures, three samplers apart from them, each texture's
// samplers by bits, and the draw's texture and sampler binds as ops of their own (IMAGE, SAMPLER).
TIDE_TEST(embed_render_pipeline_carries_samplers_apart)
{
    tide_gpu_pipeline_desc desc = {.name = "ways", .texture_count = 2, .sampler_count = 3,
        .blend = TIDE_GPU_BLEND_ALPHA, .depth = TIDE_GPU_DEPTH_NONE};
    desc.reads[0] = TIDE_GPU_READ_DEPTH, desc.reads[1] = TIDE_GPU_READ_COLOR;
    desc.sampler_reads[0] = TIDE_GPU_READ_DEPTH, desc.sampler_reads[1] = TIDE_GPU_READ_COMPARE;
    desc.sampler_reads[2] = TIDE_GPU_READ_COLOR;
    desc.texture_samplers[0] = 3, desc.texture_samplers[1] = 4;
    tide_gpu_record_begin();
    const tide_gpu_id pipeline = tide_gpu_record.pipeline(&desc);
    tide_gpu_record.image(1, 7);
    tide_gpu_record.sampler(2, TIDE_GPU_FILTER_MIPMAPS, TIDE_GPU_WRAP_MIRROR);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    const uint32_t samplers_at = 61u + 2u;
    TIDE_REQUIRE(size > 8u + (samplers_at + 6u) * 4u);
    TIDE_CHECK(u32_at(packet, 8) == pipeline);
    TIDE_CHECK(u32_at(packet, 8u + samplers_at * 4u) == 3u);
    TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 1u) * 4u) == TIDE_GPU_READ_DEPTH);
    TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 2u) * 4u) == TIDE_GPU_READ_COMPARE);
    TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 3u) * 4u) == TIDE_GPU_READ_COLOR);
    TIDE_CHECK(u32_at(packet, 8u + (samplers_at + 4u) * 4u) == 3u && u32_at(packet, 8u + (samplers_at + 5u) * 4u) == 4u);
    const uint32_t ops = 8u + u32_at(packet, 4);
    TIDE_REQUIRE(size == ops + 8u + 8u + 8u + 12u);
    TIDE_CHECK(u32_at(packet, ops) == TIDE_EMBED_RENDER_IMAGE && u32_at(packet, ops + 4u) == 8u);
    TIDE_CHECK(u32_at(packet, ops + 8u) == 1u && u32_at(packet, ops + 12u) == 7u);
    TIDE_CHECK(u32_at(packet, ops + 16u) == TIDE_EMBED_RENDER_SAMPLER && u32_at(packet, ops + 20u) == 12u);
    TIDE_CHECK(u32_at(packet, ops + 24u) == 2u && u32_at(packet, ops + 28u) == TIDE_GPU_FILTER_MIPMAPS
               && u32_at(packet, ops + 32u) == TIDE_GPU_WRAP_MIRROR);
}

// An array written a part at a time (a Grid3's): made of its format and layers, then a part of a layer, its rows
// one after another, read out of the layer's whole image.
TIDE_TEST(embed_render_array_written_in_parts)
{
    tide_gpu_record_begin();
    const tide_gpu_id array = tide_gpu_record.array_of(TIDE_GPU_R16F, 4, 3, 2);
    uint16_t layer[3][4];
    for (uint16_t y = 0; y < 3; y++) {
        for (uint16_t x = 0; x < 4; x++) layer[y][x] = (uint16_t)(y * 10u + x);
    }
    tide_gpu_record.array_write(array, 1, layer, 1, 1, 3, 2);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 8u + 20u + 8u + 24u + 12u);
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_ARRAY_OF && u32_at(packet, 4) == 20u);
    TIDE_CHECK(u32_at(packet, 8) == array && u32_at(packet, 12) == TIDE_GPU_R16F && u32_at(packet, 16) == 4u
               && u32_at(packet, 20) == 3u && u32_at(packet, 24) == 2u);
    TIDE_CHECK(u32_at(packet, 28) == TIDE_EMBED_RENDER_ARRAY_WRITE && u32_at(packet, 32) == 36u);
    TIDE_CHECK(u32_at(packet, 36) == array && u32_at(packet, 40) == 1u && u32_at(packet, 44) == 1u && u32_at(packet, 48) == 1u
               && u32_at(packet, 52) == 3u && u32_at(packet, 56) == 2u);
    uint16_t part[6];
    memcpy(part, packet + 60, sizeof part);
    TIDE_CHECK(part[0] == 11 && part[2] == 13 && part[3] == 21 && part[5] == 23);
}

// A volume's box is cut from all three dimensions' pitches, packed by row and then slice. Bad boxes emit nothing.
TIDE_TEST(embed_render_volume_written_in_parts)
{
    tide_gpu_record_begin();
    const tide_gpu_id volume = tide_gpu_record.volume(TIDE_GPU_R16F, 4, 3, 4);
    TIDE_REQUIRE(volume != 0);
    uint16_t cells[4][3][4];
    for (uint16_t z = 0; z < 4; z++)
        for (uint16_t y = 0; y < 3; y++)
            for (uint16_t x = 0; x < 4; x++) cells[z][y][x] = (uint16_t)(z * 100u + y * 10u + x);
    tide_gpu_record.volume_write(volume, cells, 1, 1, 1, 3, 2, 2);
    tide_gpu_record.volume_write(volume, cells, -1, 1, 1, 3, 2, 2);
    tide_gpu_record.volume_write(volume, cells, 1, 1, INT32_MAX, 3, 2, 2);
    tide_gpu_record.volume_write(volume, cells, 1, 1, 1, INT32_MAX, 2, 2);
    TIDE_CHECK(tide_gpu_record.volume(TIDE_GPU_RGBA8, -1, 3, 4) == 0);
    TIDE_CHECK(tide_gpu_record.volume(TIDE_GPU_RGBA8, INT32_MAX, 3, 4) == 0);
    TIDE_CHECK(tide_gpu_record.volume(TIDE_GPU_RGBA32F, 2048, 2048, 2048) == 0);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 28u + 8u + 28u + 24u);
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_VOLUME && u32_at(packet, 4) == 20u);
    TIDE_CHECK(u32_at(packet, 8) == volume && u32_at(packet, 12) == TIDE_GPU_R16F && u32_at(packet, 16) == 4u
               && u32_at(packet, 20) == 3u && u32_at(packet, 24) == 4u);
    TIDE_CHECK(u32_at(packet, 28) == TIDE_EMBED_RENDER_VOLUME_WRITE && u32_at(packet, 32) == 52u);
    const uint32_t box[] = {volume, 1, 1, 1, 3, 2, 2};
    TIDE_CHECK(memcmp(packet + 36, box, sizeof box) == 0);
    const uint16_t expected[] = {111, 112, 113, 121, 122, 123, 211, 212, 213, 221, 222, 223};
    TIDE_CHECK(memcmp(packet + 64, expected, sizeof expected) == 0);
    tide_gpu_record.texture_free(volume);
}

TIDE_TEST(embed_render_pipeline_writes_images)
{
    tide_gpu_pipeline_desc desc = {.name = "images", .compute = true, .texture_count = 2, .image_writes = 2};
    desc.reads[0] = TIDE_GPU_READ_COLOR;
    desc.reads[1] = TIDE_GPU_READ_VOLUME;
    desc.image_formats[1] = TIDE_GPU_RGBA16F;
    tide_gpu_record_begin();
    const tide_gpu_id pipeline = tide_gpu_record.pipeline(&desc);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    uint32_t at = 8u + u32_at(packet, 4);
    TIDE_REQUIRE(at + 24u <= size && u32_at(packet, at) == TIDE_EMBED_RENDER_PIPELINE_STORAGE);
    at += 8u + u32_at(packet, at + 4u);
    TIDE_REQUIRE(at + 28u == size);
    TIDE_CHECK(u32_at(packet, at) == TIDE_EMBED_RENDER_PIPELINE_IMAGES && u32_at(packet, at + 4u) == 20u);
    TIDE_CHECK(u32_at(packet, at + 8u) == pipeline && u32_at(packet, at + 12u) == 2u && u32_at(packet, at + 16u) == 2u);
    TIDE_CHECK(u32_at(packet, at + 24u) == TIDE_GPU_RGBA16F);
}

// A pack's blocks go to the other program as they are where it said it samples their format, else not (the renderer
// then sends them decoded, as RGBA8 chains, which it always takes), a texture's and an array's alike.
TIDE_TEST(embed_render_blocks_where_the_other_program_samples_them)
{
    uint8_t bc1[32 + 8 + 8 + 8]; // 8 by 8: a level of four blocks, then one block for each of 4, 2 and 1
    for (size_t i = 0; i < sizeof bc1; i++) bc1[i] = (uint8_t)i;
    const tide_texture_blocks blocks = {bc1, TIDE_BLOCKS_BC1, 4, 56};
    uint32_t levels, bytes;
    TIDE_REQUIRE(tide_texture_blocks_size(8, 8, TIDE_BLOCKS_BC1, &levels, &bytes) && levels == 4 && bytes == 56);
    uint8_t chains[2 * 56] = {0};
    memcpy(chains + 56, bc1, sizeof bc1);
    tide_gpu_record_block_formats(0);
    tide_gpu_record_begin();
    TIDE_CHECK(tide_gpu_record.texture_blocks(8, 8, blocks) == 0);
    TIDE_CHECK(tide_gpu_record.array_blocks(8, 8, 2, (tide_texture_blocks){chains, TIDE_BLOCKS_BC1, 4, 56}) == 0);
    uint32_t size;
    (void)tide_gpu_record_end(&size);
    TIDE_CHECK(size == 0);

    tide_gpu_record_block_formats(1u << TIDE_BLOCKS_BC1 | 1u << TIDE_BLOCKS_BC3);
    tide_gpu_record_begin();
    const tide_gpu_id texture = tide_gpu_record.texture_blocks(8, 8, blocks);
    const tide_gpu_id array = tide_gpu_record.array_blocks(8, 8, 2, (tide_texture_blocks){chains, TIDE_BLOCKS_BC1, 4, 56});
    TIDE_CHECK(tide_gpu_record.texture_blocks(8, 8, (tide_texture_blocks){bc1, TIDE_BLOCKS_BC1, 3, 56}) == 0); // Not whole
    const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(texture && array && size == (8u + 24u + 56u) + (8u + 28u + 112u));
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_TEXTURE_BLOCKS && u32_at(packet, 4) == 80u);
    TIDE_CHECK(u32_at(packet, 8) == texture && u32_at(packet, 12) == 8u && u32_at(packet, 16) == 8u
               && u32_at(packet, 20) == TIDE_BLOCKS_BC1 && u32_at(packet, 24) == 4u && u32_at(packet, 28) == 56u);
    TIDE_CHECK(memcmp(packet + 32, bc1, sizeof bc1) == 0);
    const uint32_t at = 88u;
    TIDE_CHECK(u32_at(packet, at) == TIDE_EMBED_RENDER_ARRAY_BLOCKS && u32_at(packet, at + 4u) == 140u);
    TIDE_CHECK(u32_at(packet, at + 8u) == array && u32_at(packet, at + 20u) == 2u && u32_at(packet, at + 24u) == TIDE_BLOCKS_BC1
               && u32_at(packet, at + 28u) == 4u && u32_at(packet, at + 32u) == 56u);
    TIDE_CHECK(memcmp(packet + at + 36u + 56u, bc1, sizeof bc1) == 0); // The second layer's

    // RGBA8 chains whatever it said
    tide_gpu_record_block_formats(0);
    uint8_t rgba[8 * 8 * 4 + 4 * 4 * 4 + 2 * 2 * 4 + 4] = {0};
    tide_gpu_record_begin();
    TIDE_CHECK(tide_gpu_record.texture_blocks(8, 8, (tide_texture_blocks){rgba, TIDE_BLOCKS_RGBA8, 4, sizeof rgba}) != 0);
    (void)tide_gpu_record_end(&size);
    tide_gpu_record_reset();
}

// sRGB is part of an image's format, while its stored bytes and packet layout stay intact.
TIDE_TEST(embed_render_srgb_images_retain_encoding_formats)
{
    const uint8_t pixels[8] = {128, 64, 32, 128, 255, 255, 255, 255};
    tide_gpu_record_begin();
    const tide_gpu_id texture = tide_gpu_record.texture(TIDE_GPU_SRGBA8, 2, 1, pixels);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(texture && size == 36u);
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_TEXTURE && u32_at(packet, 4) == 28u);
    TIDE_CHECK(u32_at(packet, 12) == TIDE_GPU_SRGBA8);
    TIDE_CHECK(memcmp(packet + 28u, pixels, sizeof pixels) == 0);

    uint8_t chain[24] = {0}; // A complete BC1 4x4, 2x2, 1x1 chain.
    const tide_texture_blocks blocks = {chain, TIDE_BLOCKS_BC1 | TIDE_BLOCKS_SRGB, 3, sizeof chain};
    tide_gpu_record_block_formats(0);
    tide_gpu_record_begin();
    TIDE_CHECK(tide_gpu_record.texture_blocks(4, 4, blocks) == 0);
    (void)tide_gpu_record_end(&size);
    TIDE_CHECK(size == 0u);
    tide_gpu_record_block_formats(1u << TIDE_BLOCKS_BC1);
    tide_gpu_record_begin();
    TIDE_CHECK(tide_gpu_record.texture_blocks(4, 4, blocks) != 0);
    packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 56u);
    TIDE_CHECK(u32_at(packet, 20) == (TIDE_BLOCKS_BC1 | TIDE_BLOCKS_SRGB));
    TIDE_CHECK(memcmp(packet + 32u, chain, sizeof chain) == 0);
    uint8_t rgba[84] = {0}; // The same complete chain in RGBA8; always supported.
    tide_gpu_record_block_formats(0);
    tide_gpu_record_begin();
    TIDE_CHECK(tide_gpu_record.array_blocks(4, 4, 1,
        (tide_texture_blocks){rgba, TIDE_BLOCKS_RGBA8 | TIDE_BLOCKS_SRGB, 3, sizeof rgba}) != 0);
    packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 120u);
    TIDE_CHECK(u32_at(packet, 24) == (TIDE_BLOCKS_RGBA8 | TIDE_BLOCKS_SRGB));
    tide_gpu_record_reset();
}

// A grid of numbers' textures, as the replay makes them (TideRender.cs TextureFormat, PixelBytes): Rg16f (format 9, two
// halves a pixel), Rgba16f and R32i, each pixel's bytes as given, and a part of one written with its own width's rows.
TIDE_TEST(embed_render_number_grid_textures)
{
    const uint16_t pairs[4] = {0x3E00u, 0xC000u, 0x3400u, 0x7BFFu}; // (1.5, -2), (0.25, 65504)
    const int32_t ids[2] = {-2147483647, 16777217};
    const uint16_t fours[4] = {0x3C00u, 0x4000u, 0x4200u, 0x3800u};
    tide_gpu_record_begin();
    const tide_gpu_id rg = tide_gpu_record.texture(TIDE_GPU_RG16F, 2, 1, pairs);
    const tide_gpu_id r32i = tide_gpu_record.texture(TIDE_GPU_R32I, 2, 1, ids);
    const tide_gpu_id rgba = tide_gpu_record.texture(TIDE_GPU_RGBA16F, 1, 1, fours);
    tide_gpu_record.texture_write_part(rg, pairs, 1, 0, 1, 1);
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    // Three textures of 28 bytes and 8 of pixels each, then a write of 28 bytes and one pixel of 4
    TIDE_REQUIRE(rg && r32i && rgba && size == 3u * 36u + 32u);
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_TEXTURE && u32_at(packet, 12) == 9u && u32_at(packet, 16) == 2u);
    TIDE_CHECK(memcmp(packet + 28u, pairs, sizeof pairs) == 0);
    TIDE_CHECK(u32_at(packet, 36 + 12) == TIDE_GPU_R32I && memcmp(packet + 36u + 28u, ids, sizeof ids) == 0);
    TIDE_CHECK(u32_at(packet, 72 + 12) == TIDE_GPU_RGBA16F && memcmp(packet + 72u + 28u, fours, sizeof fours) == 0);
    // The part: the second pixel alone, at x 1, its four bytes from the texture's own row
    TIDE_CHECK(u32_at(packet, 108) == TIDE_EMBED_RENDER_TEXTURE_WRITE && u32_at(packet, 108 + 12) == 1u);
    TIDE_CHECK(memcmp(packet + 108u + 28u, pairs + 2, 4u) == 0);
    tide_gpu_record_reset();
}

// A target's packet as the replay reads it (TideRender.cs MakeTarget, AttachmentFormat): its format word verbatim, a
// color's number 4 bits each from the lowest and its samples from bit 16, which are written here as the numbers the
// C# switch takes (2 RGBA16F, 5 R16F, 6 RG16F, 7 R32F, 8 RGBA32F, 9 R32I, 10 sRGB) so a renumbered tide_gpu_color
// fails here and not only in Unity; then its four color ids (0 past the last) and its depth's, 0 where it's
// multisampled (the depth is read through resolve_depth). The samples a target gets: none for 32-bit numbers.
TIDE_TEST(embed_render_target_packets_name_formats_by_number)
{
    TIDE_CHECK(TIDE_GPU_COLOR_FLOAT == 2 && TIDE_GPU_COLOR_R16F == 5 && TIDE_GPU_COLOR_RG16F == 6 && TIDE_GPU_COLOR_R32F == 7
               && TIDE_GPU_COLOR_RGBA32F == 8 && TIDE_GPU_COLOR_R32I == 9 && TIDE_GPU_COLOR_SRGB == 10);
    const tide_gpu_target_format four = 0x9671u; // Bytes, R32f, Rg16f, R32i
    const tide_gpu_target_format halves = 0x40005u, wide = 0x40007u, ids = 0x40009u, srgb = 10u;
    TIDE_CHECK(tide_gpu_target_with(tide_gpu_target_with(tide_gpu_target_with(TIDE_GPU_TARGET_COLOR, TIDE_GPU_COLOR_R32F),
                                                         TIDE_GPU_COLOR_RG16F), TIDE_GPU_COLOR_R32I) == four);
    TIDE_CHECK(tide_gpu_target_sampled(TIDE_GPU_COLOR_R16F, 4) == halves);
    TIDE_CHECK(tide_gpu_record.target_samples(halves) == 4u && tide_gpu_record.target_samples(0x40001u) == 4u);
    TIDE_CHECK(tide_gpu_record.target_samples(wide) == 1u && tide_gpu_record.target_samples(ids) == 1u);
    TIDE_CHECK(tide_gpu_record.target_samples(0x40008u) == 1u && tide_gpu_record.target_samples(0x40071u) == 1u);
    TIDE_CHECK(tide_gpu_record.target_samples(0x80001u) == 8u && tide_gpu_record.target_samples(0x30001u) == 2u);
    tide_gpu_record_begin();
    const tide_gpu_id targets[] = {tide_gpu_record.target(four, 3, 2), tide_gpu_record.target(halves, 5, 7),
                                   tide_gpu_record.target(srgb, 4, 4), tide_gpu_record.target(TIDE_GPU_TARGET_DEPTH, 2, 2)};
    const uint32_t formats[] = {0x9671u, 0x40005u, 10u, 0u}, widths[] = {3, 5, 4, 2}, heights[] = {2, 7, 4, 2};
    const uint32_t colors[] = {4, 1, 1, 0};
    uint32_t size;
    const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 4u * 44u);
    for (uint32_t t = 0; t < 4; t++) {
        const uint8_t *p = packet + 44u * t;
        TIDE_CHECK(u32_at(p, 0) == TIDE_EMBED_RENDER_TARGET && u32_at(p, 4) == 36u);
        TIDE_CHECK(u32_at(p, 8) == targets[t] && u32_at(p, 12) == formats[t]);
        TIDE_CHECK(u32_at(p, 16) == widths[t] && u32_at(p, 20) == heights[t]);
        for (uint32_t c = 0; c < TIDE_GPU_MAX_COLORS; c++) {
            const uint32_t id = u32_at(p, 24 + 4 * c);
            TIDE_CHECK(c < colors[t] ? id != 0u && id == tide_gpu_record.target_texture(targets[t], c) : id == 0u);
        }
        const uint32_t depth = u32_at(p, 40);
        TIDE_CHECK(depth == tide_gpu_record.target_depth(targets[t]) && (t == 1 ? depth == 0u : depth != 0u));
    }
    for (uint32_t t = 0; t < 4; t++) tide_gpu_record.target_free(targets[t]);
    tide_gpu_record_reset();
}

// gpu.h's compute calls, written down as the replay reads them (TideRender.cs): a kernel's pipeline and what it binds
// of storage, a compute pass, direct and indirect dispatches and draws, a draw of records as many as a count says, a
// copy, and a read back the other program answers (tide_embed_render_read) for buffer_read_done to give, once. The
// other program draws records' first instances as 0.
TIDE_TEST(embed_render_compute)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    tide_gpu_record_begin();
    const tide_gpu tide = tide_gpu_record;
    const tide_gpu_id storage = tide.buffer(TIDE_GPU_STORAGE, 64, NULL);
    tide_gpu_pipeline_desc desc = {.name = "kernel", .compute = true, .storage_count = 3};
    desc.storage_writes[1] = true;
    const tide_gpu_id kernel = tide.pipeline(&desc);
    tide.compute_begin();
    tide.use(kernel);
    tide.storage(1, storage);
    tide.dispatch(2, 3, 4);
    tide.dispatch_indirect(storage, 16);
    tide.compute_end();
    tide.draw_indexed_indirect_count(storage, 20, 3, storage, 8);
    TIDE_CHECK(tide.indirect() == 0u);
    tide.buffer_copy(storage, 4, storage, 32, 8);
    const uint32_t token = tide.buffer_read(storage, 8, 12);
    TIDE_REQUIRE(token != 0);
    uint32_t size = 0;
    const uint8_t *p = tide_gpu_record_end(&size);
    // Each command, in order: its op and words
    const uint32_t expected[][7] = {
        {TIDE_EMBED_RENDER_BUFFER, 4, storage, TIDE_GPU_STORAGE, 64, 0},
        {TIDE_EMBED_RENDER_PIPELINE, 1, kernel},
        {TIDE_EMBED_RENDER_PIPELINE_STORAGE, 4, kernel, 1, 3, 2},
        {TIDE_EMBED_RENDER_COMPUTE_BEGIN, 0},
        {TIDE_EMBED_RENDER_USE, 1, kernel},
        {TIDE_EMBED_RENDER_STORAGE, 2, 1, storage},
        {TIDE_EMBED_RENDER_DISPATCH, 3, 2, 3, 4},
        {TIDE_EMBED_RENDER_DISPATCH_INDIRECT, 2, storage, 16},
        {TIDE_EMBED_RENDER_COMPUTE_END, 0},
        {TIDE_EMBED_RENDER_DRAW_INDEXED_INDIRECT_COUNT, 5, storage, 20, 3, storage, 8},
        {TIDE_EMBED_RENDER_BUFFER_COPY, 5, storage, 4, storage, 32, 8},
        {TIDE_EMBED_RENDER_BUFFER_READ, 4, token, storage, 8, 12},
    };
    uint32_t at = 0;
    for (size_t c = 0; c < sizeof expected / sizeof expected[0]; c++) {
        TIDE_REQUIRE(at + 8u <= size);
        TIDE_CHECK(u32_at(p, at) == expected[c][0]);
        const uint32_t length = u32_at(p, at + 4u);
        TIDE_REQUIRE(at + 8u + length <= size);
        for (uint32_t w = 0; w < expected[c][1]; w++) TIDE_CHECK(u32_at(p, at + 8u + 4u * w) == expected[c][2 + w]);
        if (expected[c][0] != TIDE_EMBED_RENDER_PIPELINE) TIDE_CHECK(length == 4u * expected[c][1]);
        at += 8u + length;
    }
    TIDE_CHECK(at == size);
    // Not here yet; then here, once
    uint8_t got[12] = {0};
    TIDE_CHECK(tide.buffer_read_done(token, got) == 0);
    const uint8_t bytes[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    tide_embed_render_read(e, token, bytes, 11); // Another size: let go of, as a failed read
    TIDE_CHECK(tide.buffer_read_done(token, got) == -1);
    TIDE_CHECK(tide.buffer_read_done(token, got) == -1); // ...and forgotten
    tide_gpu_record_begin();
    const uint32_t second = tide.buffer_read(storage, 0, 12);
    TIDE_REQUIRE(second != 0 && second != token);
    tide_embed_render_read(e, second, bytes, 12);
    tide_embed_render_read(e, second, NULL, 0); // Answered already: nothing changes
    TIDE_CHECK(tide.buffer_read_done(second, got) == 1);
    TIDE_CHECK(memcmp(got, bytes, sizeof bytes) == 0);
    TIDE_CHECK(tide.buffer_read_done(second, got) == -1);
    // One the other program couldn't make fails; one a reset made old is gone
    const uint32_t failed = tide.buffer_read(storage, 0, 4);
    tide_embed_render_read(e, failed, NULL, 0);
    TIDE_CHECK(tide.buffer_read_done(failed, got) == -1);
    const uint32_t old = tide.buffer_read(storage, 0, 4);
    tide_embed_render_reset(e);
    tide_embed_render_read(e, old, bytes, 4);
    TIDE_CHECK(tide.buffer_read_done(old, got) == -1);
    tide_gpu_record_end(&size);
    tide_embed_destroy(e);
}

static rendered render(tide_embed *e)
{
    uint32_t size = 0;
    const uint8_t *p = tide_embed_render(e, &size);
    return read_commands(p, size);
}

static uint64_t fnv(const uint32_t *words, const uint32_t count)
{
    uint64_t h = UINT64_C(14695981039346656037);
    const uint8_t *b = (const uint8_t *)words;
    for (size_t i = 0; i < (size_t)count * 4u; i++) h = (h ^ b[i]) * UINT64_C(1099511628211);
    return h;
}

// The renderer draws the views' frame through the backend that writes it down: a pass on the other program's
// target, which asks to be cleared as a window's first pass does, pipelines named by their SPIR-V's hash (what
// tide unity names the shaders it writes by), the text's atlas, buffers and draws. The next frame makes nothing
// again, and after a reset everything is made again, numbered from 1.
TIDE_TEST(embed_render_target_revision_sees_reset_before_render)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 1, NULL);
    const tide_render_target target = tide_render_target_make(12, 9);
    const tide_target_content_scope previous = tide_render_target_content_resolver(
        (tide_target_content_scope){.resolve = tide_platform_target_content});
    const tide_target_content metadata = tide_platform_target_content(target.size);
    TIDE_CHECK(metadata.device != 0 && metadata.pixels.x == 24 && metadata.pixels.y == 18);
    const int64_t before = tide_render_target_content_revision(target);
    tide_draw_list draw = {0};
    tide_draw_render_target(&draw, target);
    tide_draw_clear(&draw, TIDE_COLOR_RED);
    uint32_t size = 0;
    tide_platform_embed_render(&draw, &size);
    TIDE_CHECK(size > 0 && tide_render_target_content_revision(target) == before);
    tide_embed_render_reset(e);
    const int64_t reset = tide_render_target_content_revision(target);
    TIDE_CHECK(reset != before);
    tide_platform_embed_render(&draw, &size);
    TIDE_CHECK(tide_render_target_content_revision(target) == reset);
    tide_render_target_content_resolver(previous);
    tide_draw_free(&draw);
    tide_render_target_dispose(target);
    tide_embed_destroy(e);
}

// A multisampled target read between its smaller images: the renderer asks the other program for the mipmaps of the
// target's resolved color, an id the TARGET packet that made the target names, with the format that says its samples.
// That's all the other program needs to make a chain of its own (Unity's multisampled textures have none), which is
// its replay's to do. An R32f image read so has none asked for, as no sampler blends it; nor has a target's again
// before more was drawn into it.
TIDE_TEST(embed_render_multisampled_target_mipmaps)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 1, NULL);
    const tide_target_format rgba = TIDE_TARGET_RGBA8, r32 = TIDE_TARGET_R32F;
    const tide_render_target smooth = tide_render_target_make_sampled(8.0f, 8.0f, &rgba, 1, 4);
    const tide_render_target exact = tide_render_target_make_sampled(8.0f, 8.0f, &r32, 1, 1);
    tide_draw_list draw = {0};
    for (int frame = 0; frame < 2; frame++) {
        tide_draw_reset(&draw);
        if (frame == 0) {
            tide_draw_render_target(&draw, smooth);
            tide_draw_clear(&draw, TIDE_COLOR_RED);
        }
        tide_draw_render_target(&draw, (tide_render_target){.id = TIDE_RENDER_WINDOW});
        const tide_texture_ref a = tide_texture_filtered(tide_render_target_color(smooth), TIDE_FILTER_TRILINEAR);
        const tide_texture_ref b = tide_texture_filtered(tide_render_target_color(exact), TIDE_FILTER_TRILINEAR);
        tide_draw_sprite_placed(&draw, &a, tide_f2(4.0f, 4.0f), tide_f2(2.0f, 2.0f), (tide_rect){0, 0, 1, 1}, 0.0f, TIDE_COLOR_WHITE);
        tide_draw_sprite_placed(&draw, &b, tide_f2(8.0f, 4.0f), tide_f2(2.0f, 2.0f), (tide_rect){0, 0, 1, 1}, 0.0f, TIDE_COLOR_WHITE);
        uint32_t size = 0;
        const uint8_t *p = tide_platform_embed_render(&draw, &size);
        TIDE_REQUIRE(p != NULL || size == 0);
        static uint32_t sampled_color, exact_color; // Made in the first frame, kept after
        uint32_t sampled_mips = 0, exact_mips = 0, sampled_format = 0;
        for (uint32_t at = 0; at + 8u <= size;) {
            const uint32_t kind = u32_at(p, at), length = u32_at(p, at + 4u);
            TIDE_REQUIRE(length <= size - at - 8u);
            if (kind == TIDE_EMBED_RENDER_TARGET && length >= 4u * (4u + TIDE_GPU_MAX_COLORS + 1u)) {
                const uint32_t format = u32_at(p, at + 12u), color = u32_at(p, at + 24u);
                if (tide_gpu_target_samples((tide_gpu_target_format)format) > 1u) sampled_color = color, sampled_format = format;
                else if (tide_gpu_target_color((tide_gpu_target_format)format, 0) == TIDE_GPU_COLOR_R32F) exact_color = color;
            }
            if (kind == TIDE_EMBED_RENDER_MIPMAPS && length >= 4u) {
                sampled_mips += sampled_color && u32_at(p, at + 8u) == sampled_color;
                exact_mips += exact_color && u32_at(p, at + 8u) == exact_color;
            }
            at += 8u + length;
        }
        TIDE_CHECK(sampled_color != 0 && exact_color != 0);
        if (frame == 0) TIDE_CHECK(tide_gpu_target_samples((tide_gpu_target_format)sampled_format) == 4u);
        TIDE_CHECK(sampled_mips == (frame == 0 ? 1u : 0u)); // Drawn into once: its chain is made once
        TIDE_CHECK(exact_mips == 0u);
    }
    tide_draw_free(&draw);
    tide_render_target_dispose(smooth);
    tide_render_target_dispose(exact);
    tide_embed_destroy(e);
}

// A typed array's or a 32-bit cube's layers loaded where no image is given (TIDE_SHADER_READ_NUMBER_LAYERS,
// _INT_LAYERS): what's bound for none is an array of a format, which the other program makes of zeros it writes
// (ARRAY_OF, as a Grid3's), one layer of RGBA32F or R32I; never an array to draw into (ARRAY with no pixels), which
// Unity makes as a render texture whose pixels nothing has cleared, and which a clear would make black, not zeros.
static const tide_shader number_layers_shader = {
    .name = "number layers",
    .wgsl = "@group(0) @binding(1) var pixels0: texture_2d_array<f32>;\n"
            "@vertex fn vertex(@location(0) p: vec2f) -> @builtin(position) vec4f { return vec4f(p, 0.0, 1.0); }\n"
            "@fragment fn fragment() -> @location(0) vec4f { return textureLoad(pixels0, vec2i(0), 5, 0); }\n",
    .id = 0x7E57A11A,
    .dims = 2,
    .vertex_size = 2 * sizeof(float),
    .attribute_count = 1,
    .attributes = {{TIDE_SHADER_FLOAT2, 0}},
    .texture_count = 1,
    .texture_reads = {TIDE_SHADER_READ_NUMBER_LAYERS},
};
static const tide_shader int_layers_shader = {
    .name = "int layers",
    .wgsl = "@group(0) @binding(1) var pixels0: texture_2d_array<i32>;\n"
            "@vertex fn vertex(@location(0) p: vec2f) -> @builtin(position) vec4f { return vec4f(p, 0.0, 1.0); }\n"
            "@fragment fn fragment() -> @location(0) vec4f { return vec4f(textureLoad(pixels0, vec2i(0), 5, 0)); }\n",
    .id = 0x7E57A11B,
    .dims = 2,
    .vertex_size = 2 * sizeof(float),
    .attribute_count = 1,
    .attributes = {{TIDE_SHADER_FLOAT2, 0}},
    .texture_count = 1,
    .texture_reads = {TIDE_SHADER_READ_INT_LAYERS},
};

TIDE_TEST(embed_render_number_layers_fallback_is_zeros)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 1, NULL);
    tide_draw_list draw = {0};
    tide_draw_reset(&draw);
    tide_draw_render_target(&draw, (tide_render_target){.id = TIDE_RENDER_WINDOW});
    static const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    bool fill;
    const uint32_t mesh = tide_draw_mesh_slot(&draw, TIDE_MESH_BYTES, 0x7E57A11C, 0, 1, &fill);
    if (fill) tide_draw_mesh_fill_bytes(&draw, mesh, corners, sizeof corners[0], 4, indices, 6);
    const uint32_t none[TIDE_SHADER_TEXTURES] = {0};
    tide_draw_shaded(&draw, &number_layers_shader, mesh, NULL, NULL, none, 0);
    tide_draw_shaded(&draw, &int_layers_shader, mesh, NULL, NULL, none, 0);
    uint32_t size = 0;
    const uint8_t *p = tide_platform_embed_render(&draw, &size);
    TIDE_REQUIRE(p != NULL && size > 0);
    uint32_t floats = 0, ints = 0, drawn_into = 0, bound[2] = {0}, bound_count = 0;
    for (uint32_t at = 0; at + 8u <= size;) {
        const uint32_t kind = u32_at(p, at), length = u32_at(p, at + 4u);
        TIDE_REQUIRE(length <= size - at - 8u);
        if (kind == TIDE_EMBED_RENDER_ARRAY_OF && length >= 20u && u32_at(p, at + 16u) == 1u && u32_at(p, at + 20u) == 1u
            && u32_at(p, at + 24u) == 1u) {
            if (u32_at(p, at + 12u) == TIDE_GPU_RGBA32F) floats = u32_at(p, at + 8u);
            if (u32_at(p, at + 12u) == TIDE_GPU_R32I) ints = u32_at(p, at + 8u);
        }
        if (kind == TIDE_EMBED_RENDER_ARRAY && length >= 28u) {
            const tide_gpu_target_format format = (tide_gpu_target_format)u32_at(p, at + 12u);
            const tide_gpu_color color = tide_gpu_target_color(format, 0);
            const bool numbers = color == TIDE_GPU_COLOR_RGBA32F || color == TIDE_GPU_COLOR_R32I;
            drawn_into += numbers && u32_at(p, at + 28u) == 0u; // Made with no pixels: to be drawn into
        }
        if (kind == TIDE_EMBED_RENDER_IMAGE && length >= 8u && bound_count < 2u) bound[bound_count++] = u32_at(p, at + 12u);
        at += 8u + length;
    }
    TIDE_CHECK(floats != 0 && ints != 0 && drawn_into == 0u);
    TIDE_CHECK(bound_count == 2u && bound[0] == floats && bound[1] == ints);
    tide_draw_free(&draw);
    tide_embed_destroy(e);
}

TIDE_TEST(embed_render)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 10, NULL);
    const rendered first = render(e);
    TIDE_REQUIRE(first.whole);
    TIDE_CHECK(first.ops[TIDE_EMBED_RENDER_BEGIN] >= 1u && first.ops[TIDE_EMBED_RENDER_END] == first.ops[TIDE_EMBED_RENDER_BEGIN]);
    TIDE_CHECK(first.window_cleared);
    TIDE_CHECK(first.ops[TIDE_EMBED_RENDER_TEXTURE] >= 1u); // The text's atlas, and the white pixel
    TIDE_CHECK(first.ops[TIDE_EMBED_RENDER_BUFFER] >= 1u);
    TIDE_CHECK(first.ops[TIDE_EMBED_RENDER_DRAW] + first.ops[TIDE_EMBED_RENDER_DRAW_INDEXED] >= 3u);
    TIDE_REQUIRE(first.key_count >= 3u);
    const uint64_t known[] = {
#define KEY(name) fnv(tide_spirv_##name, tide_spirv_##name##_words),
        TIDE_BUILTIN_SPIRV(KEY)
#undef KEY
    };
    for (uint32_t i = 0; i < first.key_count; i++) {
        bool found = false;
        for (size_t k = 0; k < sizeof known / sizeof known[0]; k++) found = found || first.keys[i] == known[k];
        TIDE_CHECK(found);
    }
    frames(e, 1, NULL);
    const rendered second = render(e);
    TIDE_REQUIRE(second.whole);
    TIDE_CHECK(second.ops[TIDE_EMBED_RENDER_PIPELINE] == 0u);
    TIDE_CHECK(second.ops[TIDE_EMBED_RENDER_DRAW] + second.ops[TIDE_EMBED_RENDER_DRAW_INDEXED] >= 3u);
    // The frame's 3D again through another camera: the cube alone, through the 3D meshes' pipeline, with that
    // camera's matrix as its uniforms say, and none of the 2D
    uint64_t cube_key = 0, used_key = 0;
    for (uint32_t i = 0; i < first.key_count; i++) {
        if (first.keys[i] == fnv(tide_spirv_mesh_3d, tide_spirv_mesh_3d_words)) cube_key = first.keys[i];
    }
    TIDE_REQUIRE(cube_key != 0);
    const tide_float4x4 place = tide_translate_f4x4(tide_f3(0.0f, 2.0f, 0.0f));
    const tide_float4x4 projection = tide_perspectivefov_f4x4(1.0f, 2.0f, 0.5f, 100.0f);
    uint32_t view_size = 0;
    const uint8_t *view_commands = tide_embed_render_view(e, &place.c0.x, &projection.c0.x, 400, 200, &view_size);
    const rendered view = read_commands(view_commands, view_size);
    TIDE_REQUIRE(view.whole);
    TIDE_CHECK(view.ops[TIDE_EMBED_RENDER_DRAW_INDEXED] == 1u && view.ops[TIDE_EMBED_RENDER_DRAW] == 0u);
    TIDE_REQUIRE(view.used_count == 1u);
    for (uint32_t i = 0; i < first.key_count; i++) {
        if (first.pipelines[i] == view.used[0]) used_key = first.keys[i];
    }
    TIDE_CHECK(used_key == cube_key);
    tide_float4x4 seeing = tide_inverse_f4x4(place);
    seeing.c0.z = -seeing.c0.z, seeing.c1.z = -seeing.c1.z, seeing.c2.z = -seeing.c2.z, seeing.c3.z = -seeing.c3.z;
    const tide_float4x4 expected = tide_mul_f4x4(projection, seeing);
    TIDE_CHECK(memcmp(view.camera, &expected, sizeof expected) == 0);
    TIDE_CHECK(tide_embed_render_view(e, &place.c0.x, &projection.c0.x, 0, 200, &view_size) == NULL);
    tide_embed_render_reset(e);
    frames(e, 1, NULL);
    const rendered again = render(e);
    TIDE_REQUIRE(again.whole);
    TIDE_CHECK(again.ops[TIDE_EMBED_RENDER_PIPELINE] == first.ops[TIDE_EMBED_RENDER_PIPELINE]);
    TIDE_CHECK(again.ops[TIDE_EMBED_RENDER_TEXTURE] >= 1u);
    TIDE_CHECK(again.first_pipeline > 0u && again.first_pipeline <= first.first_pipeline);
    tide_embed_destroy(e);
}

// An image of the other program's own (Unity's imported texture) in a local Texture field: the game reads the size
// it was told and draws with it, and what's recorded names the image by the other program's number, with nothing of
// it uploaded, written or made smaller images of. A [Raw] field's read says so, a singleton's field takes one with
// no entity, the field keeps it from frame to frame and across a reset of the other program's GPU, and an image of
// 0 leaves the field with no texture. No other field takes one, and the match's hash is as it was.
TIDE_TEST(embed_local_textures_are_the_other_programs)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    const uint8_t *rows = NULL;
    TIDE_REQUIRE(p && section(p, size, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows) && count == 1u);
    uint64_t key[2];
    memcpy(key, p + TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY, sizeof key);
    const int32_t locals = type_named("Counter local"), tally = type_named("Tally local");
    const uint32_t face = local_field(locals, "face"), bumps = local_field(locals, "bumps"), logo = local_field(tally, "logo");
    TIDE_REQUIRE(locals >= 0 && tally >= 0 && face != UINT32_MAX && bumps != UINT32_MAX && logo != UINT32_MAX);
    TIDE_CHECK(faced_face.x == 0 && faced_bumps.x == 0 && faced_logo.x == 0 && faced_note == 4);
    const rendered before = render(e);
    TIDE_REQUIRE(before.whole && before.ops[TIDE_EMBED_RENDER_EXTERNAL] == 0u);

    // What takes none: a field that's no Texture, another type, no entity for a component's, a size that's none
    const uint32_t point = (uint32_t)TIDE_FILTER_POINT, repeat = (uint32_t)TIDE_WRAP_REPEAT;
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, local_field(locals, "drawn"), key[0], key[1], 7, 64, 32, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, face + 4u, key[0], key[1], 7, 64, 32, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)type_named("Counter"), 0, key[0], key[1], 7, 64, 32, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, face, 0, 0, 7, 64, 32, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 7, 0, 32, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 7, 64, 65536, point, repeat));
    TIDE_CHECK(!tide_embed_local_texture(e, 1000000u, face, key[0], key[1], 7, 64, 32, point, repeat));
    frames(e, 1, NULL);
    TIDE_CHECK(faced_face.x == 0 && render(e).ops[TIDE_EMBED_RENDER_EXTERNAL] == 0u);

    const uint64_t hash = tide_game_api.hash;
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 7, 64, 32, point, repeat));
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)locals, bumps, key[0], key[1], 8, 16, 16, 1, 0));
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)tally, logo, 0, 0, 9, 256, 128, 2, 0));
    frames(e, 1, NULL);
    TIDE_CHECK(faced_face.x == 64 && faced_face.y == 32);
    TIDE_CHECK(faced_bumps.x == 16 && faced_bumps.y == 16);
    TIDE_CHECK(faced_logo.x == 256 && faced_logo.y == 128);
    TIDE_CHECK(faced_note == 4); // The row the write made has the other fields' declared defaults
    TIDE_CHECK(tide_game_api.hash == hash);
    const rendered given = render(e);
    TIDE_REQUIRE(given.whole && given.external_count == 3u);
    bool found[3] = {false, false, false};
    for (uint32_t i = 0; i < given.external_count; i++) {
        const uint32_t *x = given.externals[i];
        TIDE_CHECK(x[0] != 0u && given.external_bound[i] && !given.external_freed[i]);
        if (x[1] == 7u) found[0] = x[2] == 64u && x[3] == 32u && x[4] == 0u;
        if (x[1] == 8u) found[1] = x[2] == 16u && x[3] == 16u && x[4] == 2u; // [Raw]: its channels as they are
        if (x[1] == 9u) found[2] = x[2] == 256u && x[3] == 128u && x[4] == 0u;
    }
    TIDE_CHECK(found[0] && found[1] && found[2]);

    // The fields keep them: drawn again with nothing named again, and named again once the other program's GPU
    // starts over
    frames(e, 1, NULL);
    const rendered kept = render(e);
    TIDE_REQUIRE(kept.whole);
    TIDE_CHECK(kept.ops[TIDE_EMBED_RENDER_EXTERNAL] == 0u && faced_face.x == 64);
    tide_embed_render_reset(e);
    frames(e, 1, NULL);
    const rendered again = render(e);
    TIDE_REQUIRE(again.whole);
    TIDE_CHECK(again.external_count == 3u && again.external_bound[0] && again.external_bound[1] && again.external_bound[2]);

    // None again: the field has no texture, and its name is let go of, which frees nothing of the other program's
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 0, 0, 0, 0, 0));
    frames(e, 1, NULL);
    TIDE_CHECK(faced_face.x == 0 && faced_face.y == 0 && faced_bumps.x == 16);
    const rendered taken = render(e);
    TIDE_REQUIRE(taken.whole);
    TIDE_CHECK(taken.ops[TIDE_EMBED_RENDER_EXTERNAL] == 0u && taken.ops[TIDE_EMBED_RENDER_TEXTURE_FREE] >= 1u);
    tide_embed_destroy(e);
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 7, 64, 32, point, repeat)); // No embed
}

// A tick shown again (time travel: a pause, then an earlier tick) runs the views on a local state of its own, which
// is given what the other program gave the match's: the game reads the image's size and the frame names it there
// too, for what was given before the pause and for what's given while an earlier tick shows.
TIDE_TEST(embed_shown_ticks_have_what_was_given)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    tide_embed_travel_keep(e, 10.0f);
    frames(e, 20, NULL);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    const uint8_t *rows = NULL;
    TIDE_REQUIRE(p && section(p, size, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows) && count == 1u);
    uint64_t key[2];
    memcpy(key, p + TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY, sizeof key);
    const int32_t locals = type_named("Counter local");
    const uint32_t face = local_field(locals, "face"), shape = local_field(locals, "shape"), look = local_field(locals, "look");
    TIDE_REQUIRE(face != UINT32_MAX && shape != UINT32_MAX && look != UINT32_MAX);
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)locals, face, key[0], key[1], 7, 64, 32, 0, 0));
    frames(e, 20, NULL);
    tide_embed_travel travel;
    tide_embed_travel_of(e, &travel);
    TIDE_REQUIRE(travel.state == TIDE_TRAVEL_LIVE && travel.last > travel.first + 4u);
    TIDE_REQUIRE(tide_embed_pause(e, true));
    TIDE_REQUIRE(tide_embed_show(e, travel.last - 3u));
    faced_face = tide_i2(0, 0);
    frames(e, 1, NULL);
    TIDE_CHECK(faced_face.x == 64 && faced_face.y == 32); // The shown tick's own local state has it
    TIDE_CHECK(render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 0u);
    // Given while it shows: there the next frame
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, shape, key[0], key[1], 11));
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, look, key[0], key[1], 12));
    frames(e, 1, NULL);
    TIDE_CHECK(render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 1u);
    // ...and the match's own has both as it goes on
    TIDE_REQUIRE(tide_embed_pause(e, false));
    frames(e, 2, NULL);
    TIDE_CHECK(faced_face.x == 64 && render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 1u);
    tide_embed_destroy(e);
}

// The other program's own mesh, material and sound in local fields of those types: the game reads nothing of them
// and hands their numbers back, the mesh and material in a draw recorded where the view made it, with its matrix,
// for that program to draw itself, and the sound among the frame's sounds for it to play, once. With either of a
// draw's two unset nothing is recorded; a field takes only what's its size, so an object is no texture's and the
// other way round.
TIDE_TEST(embed_local_objects_are_handed_back)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    const uint8_t *rows = NULL;
    TIDE_REQUIRE(p && section(p, size, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows) && count == 1u);
    uint64_t key[2];
    memcpy(key, p + TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY, sizeof key);
    const int32_t locals = type_named("Counter local");
    const uint32_t shape = local_field(locals, "shape"), look = local_field(locals, "look"), ding = local_field(locals, "ding");
    const uint32_t face = local_field(locals, "face");
    TIDE_REQUIRE(locals >= 0 && shape != UINT32_MAX && look != UINT32_MAX && ding != UINT32_MAX && face != UINT32_MAX);
    TIDE_CHECK(render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 0u);
    TIDE_CHECK(tide_embed_sounds(e, &count) == NULL && count == 0u);

    // Each field takes its own size alone, and a component's wants its entity
    TIDE_CHECK(!tide_embed_local_object(e, (uint32_t)locals, face, key[0], key[1], 11));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)locals, shape, key[0], key[1], 7, 64, 32, 0, 0));
    TIDE_CHECK(!tide_embed_local_object(e, (uint32_t)locals, shape + 4u, key[0], key[1], 11));
    TIDE_CHECK(!tide_embed_local_object(e, (uint32_t)locals, shape, 0, 0, 11));

    // A mesh with no material draws nothing
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, shape, key[0], key[1], 11));
    frames(e, 1, NULL);
    TIDE_CHECK(render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 0u);
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, look, key[0], key[1], 12));
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, ding, key[0], key[1], 13));
    frames(e, 1, NULL);
    const rendered drawn = render(e);
    TIDE_REQUIRE(drawn.whole && drawn.ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 1u);
    TIDE_CHECK(drawn.drawn[0] == 11u && drawn.drawn[1] == 12u);
    // Where the view placed it: the identity moved by (1, 2, 3), column by column
    TIDE_CHECK(drawn.drawn_matrix[0] == 1.0f && drawn.drawn_matrix[5] == 1.0f && drawn.drawn_matrix[10] == 1.0f
               && drawn.drawn_matrix[15] == 1.0f && drawn.drawn_matrix[1] == 0.0f);
    TIDE_CHECK(drawn.drawn_matrix[12] == 1.0f && drawn.drawn_matrix[13] == 2.0f && drawn.drawn_matrix[14] == 3.0f);
    const tide_embed_sound *sounds = tide_embed_sounds(e, &count);
    TIDE_REQUIRE(sounds != NULL && count == 1u);
    TIDE_CHECK(sounds[0].clip == 13u && sounds[0].volume == 0.5f && sounds[0].pitch == 1.0f);
    TIDE_CHECK(tide_embed_sounds(e, &count) == NULL && count == 0u); // Said once
    frames(e, 1, NULL);
    TIDE_CHECK(tide_embed_sounds(e, &count) != NULL && count == 1u); // ...and again for the next frame's play

    // None again: nothing drawn, nothing played
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, look, key[0], key[1], 0));
    TIDE_CHECK(tide_embed_local_object(e, (uint32_t)locals, ding, key[0], key[1], 0));
    frames(e, 1, NULL);
    TIDE_CHECK(render(e).ops[TIDE_EMBED_RENDER_EXTERNAL_DRAW] == 0u);
    TIDE_CHECK(tide_embed_sounds(e, &count) == NULL && count == 0u);
    tide_embed_destroy(e);
    TIDE_CHECK(!tide_embed_local_object(e, (uint32_t)locals, shape, key[0], key[1], 11)); // No embed
}
#endif

// --stats shows the stats' drawer, open, in the draw packet the other program draws: the frame rate and the
// frame's work, and no draw calls, which are the other program's.
TIDE_TEST(embed_stats)
{
    char *argv[] = {program, "--stats"};
    tide_embed *e = start(2, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 30, NULL);
    uint32_t size = 0;
    const uint8_t *p = tide_embed_draw(e, &size);
    TIDE_REQUIRE(p != NULL && size >= sizeof(tide_embed_draw_header));
    tide_embed_draw_header h;
    memcpy(&h, p, sizeof h);
    const size_t commands = (sizeof h + 7u) & ~(size_t)7u;
    size_t at = commands + (size_t)h.commands * sizeof(tide_draw_command);
    at = ((at + 7u) & ~(size_t)7u) + (size_t)h.shapes * sizeof(tide_draw_shape_data);
    at = ((at + 7u) & ~(size_t)7u) + (size_t)h.vertices * sizeof(tide_vertex);
    at = ((at + 7u) & ~(size_t)7u) + (size_t)h.indices * sizeof(uint32_t);
    const size_t text = (at + 7u) & ~(size_t)7u;
    TIDE_REQUIRE(text + h.text <= size);
    bool fps = false, cpu = false, draw_calls = false;
    for (uint32_t i = 0; i < h.commands; i++) {
        tide_draw_command c;
        memcpy(&c, p + commands + i * sizeof c, sizeof c);
        if (c.kind != TIDE_DRAW_TEXT || c.text >= h.text) continue;
        const char *words = (const char *)p + text + c.text;
        const size_t n = strlen(words);
        fps |= n > 4 && strcmp(words + n - 4, " fps") == 0;
        cpu |= strcmp(words, "cpu") == 0;
        draw_calls |= strcmp(words, "draw calls") == 0;
    }
    TIDE_CHECK(fps && cpu && !draw_calls);
    tide_embed_destroy(e);
}

// The schema names the packet's types, what they are, and the game's commands and scenes.
TIDE_TEST(embed_schema)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    uint32_t size = 0;
    const char *schema = tide_embed_schema(e, &size);
    TIDE_CHECK(schema != NULL && size == strlen(schema));
    char counter[96];
    snprintf(counter, sizeof counter, "{\"name\":\"Counter\",\"kind\":\"component\",\"size\":%u", (unsigned)sizeof(Counter));
    TIDE_CHECK(strstr(schema, counter) != NULL);
    // A component's declared defaults, as its bytes: its text and lists empty
    Counter defaults;
    memset(&defaults, 0, sizeof defaults);
    defaults.rate = 2.5f;
    char hex[sizeof defaults * 2 + 16] = "\"defaults\":\"";
    for (size_t i = 0; i < sizeof defaults; i++) {
        snprintf(hex + strlen(hex), 3, "%02x", (unsigned)((const uint8_t *)&defaults)[i]);
    }
    TIDE_CHECK(strstr(schema, hex) != NULL);
    TIDE_CHECK(strstr(schema, "{\"name\":\"label\",\"type\":\"string\",\"kind\":\"text\"") != NULL);
    TIDE_CHECK(strstr(schema, "\"name\":\"marks\",\"type\":\"List<int>\",\"kind\":\"list\"") != NULL);
    TIDE_CHECK(strstr(schema, "{\"name\":\"Tally\",\"kind\":\"singleton\"") != NULL);
    // A component no entity has yet is a component still, with its defaults (69.0f's bytes)
    const char *unplaced = strstr(schema, "{\"name\":\"Unplaced\",\"kind\":\"component\"");
    TIDE_CHECK(unplaced != NULL && strstr(unplaced, "\"defaults\":\"00008a42\"") != NULL);
    TIDE_CHECK(strstr(schema, "{\"name\":\"Bump\",\"kind\":\"command\"") != NULL);
    // An event another program hears is after the commands, and listed
    TIDE_CHECK(strstr(schema, "{\"name\":\"Ticked\",\"kind\":\"event\"") != NULL);
    char events[64];
    snprintf(events, sizeof events, "\"events\":[{\"name\":\"Ticked\",\"type\":%u}]", (unsigned)tide_game_layout.type_count + 2u);
    TIDE_CHECK(strstr(schema, events) != NULL);
    TIDE_CHECK(strstr(schema, "\"scenes\":[\"Main\",\"Arena\"]") != NULL || strstr(schema, "\"Arena\"") != NULL);
    // A scene's tag says it's a scene, an ordinary component doesn't (before its fields)
    const char *main_tag = strstr(schema, "{\"name\":\"Main\",\"kind\":\"component\"");
    TIDE_CHECK(main_tag != NULL);
    const char *main_fields = main_tag ? strstr(main_tag, "\"fields\"") : NULL;
    const char *main_scene = main_tag ? strstr(main_tag, "\"scene\":true") : NULL;
    TIDE_CHECK(main_scene != NULL && main_scene < main_fields);
    const char *counter_tag = strstr(schema, counter);
    const char *counter_fields = counter_tag ? strstr(counter_tag, "\"fields\"") : NULL;
    const char *counter_scene = counter_tag ? strstr(counter_tag, "\"scene\":true") : NULL;
    TIDE_CHECK(counter_fields != NULL && (counter_scene == NULL || counter_scene > counter_fields));
    tide_embed_destroy(e);
}

// The match's events, as this machine's local handlers hear them: each frame's packet has those heard since the last
// one, once as predicted and once confirmed, with their text and the entity they were sent to.
TIDE_TEST(embed_heard_events)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    const uint32_t ticked = tide_game_layout.type_count + 2u; // After the commands, Bump and Rename
    int predicted = 0, verified = 0, last_tick = 0;
    bool targets = true, labels = true, ordered = true;
    for (int frame = 0; frame < 75; frame++) {
        frames(e, 1, NULL);
        uint32_t size = 0, count = 0;
        const uint8_t *p = tide_embed_view(e, &size);
        TIDE_REQUIRE(p != NULL);
        const uint8_t *records = section(p, size, TIDE_PACKET_EVENTS, 0, &count, NULL);
        if (!records) continue;
        uint32_t at = 0;
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t record = u32_at(records, at), type = u32_at(records, at + 4), flags = u32_at(records, at + 8);
            const uint32_t tick = u32_at(records, at + 12), place = u32_at(records, at + 32);
            TIDE_REQUIRE(record >= TIDE_PACKET_EVENT && record % 8u == 0u);
            if (type == ticked) {
                Ticked heard;
                memcpy(&heard, records + at + TIDE_PACKET_EVENT, sizeof heard);
                if (flags == 1u) {
                    predicted++;
                    ordered &= (int)tick > last_tick;
                    last_tick = (int)tick;
                } else if (flags == 2u) {
                    verified++;
                }
                // Sent to the counter, which is among the packet's entities, at its handle
                targets &= place < u32_at(p, 36)
                           && memcmp(p + TIDE_PACKET_HEADER + place * TIDE_PACKET_ENTITY, records + at + 16, sizeof(tide_entity)) == 0;
                uint32_t length = 0;
                const uint8_t *label = strings_entry(p, size, heard.label.at, &length);
                labels &= label && length == 7u && memcmp(label, "counted", 7) == 0 && heard.ticks % 10 == 0;
                // A list of text: its elements the packet's handles too
                const uint8_t *words = strings_entry(p, size, heard.words.at, &length);
                labels &= words && length == 2u * sizeof(tide_text);
                if (words) {
                    tide_text second;
                    memcpy(&second, words + sizeof second, sizeof second);
                    const uint8_t *b = strings_entry(p, size, second.at, &length);
                    labels &= b && length == 1u && b[0] == 'b';
                }
            }
            at += record;
        }
    }
    TIDE_CHECK(predicted >= 3 && predicted <= 4); // 75 frames are 37 ticks: the counter's 10th, 20th and 30th
    TIDE_CHECK(verified >= predicted - 1 && verified <= predicted);
    TIDE_CHECK(targets);
    TIDE_CHECK(labels);
    TIDE_CHECK(ordered); // Each once, as heard
    tide_embed_destroy(e);
}

// Lists, maps, sets and grids, what they hold the packet's too: a singleton's, as STRINGS lays them out.
TIDE_TEST(embed_containers)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 10, NULL);
    uint32_t size = 0, count = 0, length = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    const uint8_t *at = section(p, size, TIDE_PACKET_SINGLETON, type_named("Shelf"), &count, NULL);
    TIDE_REQUIRE(at != NULL);
    Shelf shelf;
    memcpy(&shelf, at, sizeof shelf);
    // List<string>: handles of text
    const uint8_t *words = strings_entry(p, size, shelf.words.at, &length);
    TIDE_REQUIRE(words && length == 2u * sizeof(tide_text));
    tide_text word;
    memcpy(&word, words + sizeof word, sizeof word);
    const uint8_t *unity = strings_entry(p, size, word.at, &length);
    TIDE_CHECK(unity && length == 5u && memcmp(unity, "unity", 5) == 0);
    // List<Note>: structs whose text is a handle
    const uint8_t *notes = strings_entry(p, size, shelf.notes.at, &length);
    TIDE_REQUIRE(notes && length == sizeof(Note));
    Note note;
    memcpy(&note, notes, sizeof note);
    const uint8_t *first = strings_entry(p, size, note.text.at, &length);
    TIDE_CHECK(note.at == 3 && first && length == 5u && memcmp(first, "first", 5) == 0);
    // Map<string, int>: count, 0, keys (to 8 bytes), values, as they were added
    uint32_t handle;
    memcpy(&handle, &shelf.counts, sizeof handle);
    const uint8_t *counts = strings_entry(p, size, handle, &length);
    TIDE_REQUIRE(counts && length == 8u + 2u * sizeof(tide_text) + 2u * 4u && u32_at(counts, 0) == 2u);
    tide_text key;
    memcpy(&key, counts + 8u + sizeof key, sizeof key);
    const uint8_t *pears = strings_entry(p, size, key.at, &length);
    TIDE_CHECK(pears && length == 5u && memcmp(pears, "pears", 5) == 0);
    const uint32_t values = 8u + 2u * (uint32_t)sizeof(tide_text);
    TIDE_CHECK(u32_at(counts, values) == 2u && u32_at(counts, values + 4u) == 5u);
    // Set<int>: count, 0, keys
    memcpy(&handle, &shelf.ids, sizeof handle);
    const uint8_t *ids = strings_entry(p, size, handle, &length);
    TIDE_CHECK(ids && length == 16u && u32_at(ids, 0) == 2u && u32_at(ids, 8) == 7u && u32_at(ids, 12) == 9u);
    // Grid2<byte>: its shape and size, then the one chunk it has, holding the cell set
    const uint8_t *cells = strings_entry(p, size, shelf.cells.at, &length);
    TIDE_REQUIRE(cells && length >= 48u + 16u);
    TIDE_CHECK(u32_at(cells, 0) == 2u && u32_at(cells, 4) == 1u && u32_at(cells, 20) == 100u && u32_at(cells, 24) == 50u);
    TIDE_CHECK(u32_at(cells, 32) == 1u); // One chunk
    const uint32_t sx = u32_at(cells, 8), sy = u32_at(cells, 12);
    TIDE_CHECK((int32_t)u32_at(cells, 48) == 70 >> sx && (int32_t)u32_at(cells, 52) == 40 >> sy);
    const uint32_t place = (70u & ((1u << sx) - 1u)) | (40u & ((1u << sy) - 1u)) << sx;
    TIDE_CHECK(cells[48u + 16u + place] == 6u);
    tide_embed_destroy(e);
}

// A value for tide_embed_local_value as the other program writes one: its bytes, then what follows them (a count, its
// {offset, length} entries, their bytes), each entry's handle its place + 1
typedef struct given_value {
    uint8_t held[8192];
    uint32_t held_size;
    uint32_t entries[64][2];
    uint32_t count;
} given_value;

static uint32_t given_entry(given_value *g, const void *bytes, const uint32_t size)
{
    TIDE_CHECK(g->count < 64u && g->held_size + size <= sizeof g->held);
    if (g->count >= 64u || g->held_size + size > sizeof g->held) return 0u;
    memcpy(g->held + g->held_size, bytes, size);
    g->entries[g->count][0] = g->held_size;
    g->entries[g->count][1] = size;
    g->held_size += size;
    return ++g->count;
}

static uint32_t given_text(given_value *g, const char *text)
{
    return given_entry(g, text, (uint32_t)strlen(text));
}

// `value` (`size` bytes) and what follows it into `out`: the whole size
static uint32_t given_bytes(const given_value *g, const void *value, const uint32_t size, uint8_t *out)
{
    memcpy(out, value, size);
    memcpy(out + size, &g->count, 4);
    memcpy(out + size + 4u, g->entries, (size_t)g->count * 8u);
    memcpy(out + size + 4u + g->count * 8u, g->held, g->held_size);
    return size + 4u + g->count * 8u + g->held_size;
}

// The text a packet's handle names, compared with `text`
static bool packet_text(const uint8_t *p, const uint32_t size, const tide_handle handle, const char *text)
{
    uint32_t length = 0;
    const uint8_t *at = strings_entry(p, size, handle, &length);
    return at && length == strlen(text) && memcmp(at, text, length) == 0;
}

// The other program writes local state as local code would (tide_embed_local_value): a local singleton of the game's
// whole, its text, lists of text and of structs, a map, a set, a grid in chunks of another size and of its own, T?
// fields, a nested struct and an array, which the next frame's views see (Desking doubles the count) and the packet
// has; text it leaves (TIDE_EMBED_KEEP) as it was, a Texture as it was whatever it's given, a bool or a char that's
// no value its zero; a component's local fields by its entity; and everything refused leaves everything as it was.
TIDE_TEST(embed_local_values_are_written)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    const int32_t desk_type = type_named("Desk");
    TIDE_REQUIRE(desk_type >= 0);
    const uint64_t hash = tide_game_api.hash;

    given_value g = {0};
    Desk d;
    memset(&d, 0, sizeof d);
    d.count = 21;
    d.title.at = 0xFFFFFFFFu; // Left as it is: "desk"
    tide_text words[2] = {{given_text(&g, "alpha")}, {given_text(&g, "beta")}};
    d.words.at = given_entry(&g, words, sizeof words);
    Note note;
    memset(&note, 0, sizeof note);
    note.text.at = given_text(&g, "a note");
    note.at = 4;
    d.notes.at = given_entry(&g, &note, sizeof note);
    uint8_t scores[8u + 2u * sizeof(tide_text) + 8u] = {0};
    const uint32_t two = 2u;
    memcpy(scores, &two, 4);
    tide_text keys[2] = {{given_text(&g, "a")}, {given_text(&g, "bb")}};
    memcpy(scores + 8u, keys, sizeof keys);
    const int32_t score_values[2] = {1, 2};
    memcpy(scores + 8u + sizeof keys, score_values, sizeof score_values);
    const uint32_t scores_handle = given_entry(&g, scores, sizeof scores);
    memcpy(&d.scores, &scores_handle, 4);
    uint8_t ids[16] = {0};
    const int32_t id_values[2] = {3, 5};
    memcpy(ids, &two, 4);
    memcpy(ids + 8u, id_values, sizeof id_values);
    const uint32_t ids_handle = given_entry(&g, ids, sizeof ids);
    memcpy(&d.ids, &ids_handle, 4);
    // A grid in chunks of 2 by 2, which isn't the game's: its one chunk at (2, 3) has cells (4, 6) and (5, 7)
    uint8_t cells[48 + 16 + 8] = {0};
    const int32_t head[12] = {2, 1, 1, 1, 0, 10, 10, 0, 1, 0, 0, 0};
    memcpy(cells, head, sizeof head);
    const int32_t place[3] = {2, 3, 0};
    memcpy(cells + 48, place, sizeof place);
    cells[48 + 16 + 0] = 1;
    cells[48 + 16 + 3] = 9;
    d.cells.at = given_entry(&g, cells, sizeof cells);
    const uint8_t seven = 7;
    memcpy(&d.on, &seven, 1); // No bool's: false
    d.letter = 0xD800;        // Half a UTF-16 pair: no character
    d.best.ok = true;
    d.best.value = 5;
    d.maybe.ok = true;
    d.maybe.value.at = given_text(&g, "maybe");
    d.pinned.text.at = given_text(&g, "pin");
    d.pinned.at = 8;
    d.row.at[0] = 1;
    d.row.at[1] = 2;
    d.row.at[2] = 3;
    memset(&d.face, 0xAB, sizeof d.face); // Whatever it's given, a Texture keeps what it has
    static uint8_t bytes[16384];
    const uint32_t size = given_bytes(&g, &d, sizeof d, bytes);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, size));
    frames(e, 1, NULL);

    uint32_t psize = 0, count = 0, length = 0;
    const uint8_t *p = tide_embed_view(e, &psize);
    const uint8_t *at = section(p, psize, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(at != NULL && count == 1u);
    Desk read;
    memcpy(&read, at, sizeof read);
    TIDE_CHECK(read.count == 21 && read.copied == 42); // The view saw it, the frame after
    TIDE_CHECK(packet_text(p, psize, read.title.at, "desk"));
    const uint8_t *list = strings_entry(p, psize, read.words.at, &length);
    TIDE_REQUIRE(list && length == 2u * sizeof(tide_text));
    tide_text word[2];
    memcpy(word, list, sizeof word);
    TIDE_CHECK(packet_text(p, psize, word[0].at, "alpha") && packet_text(p, psize, word[1].at, "beta"));
    list = strings_entry(p, psize, read.notes.at, &length);
    TIDE_REQUIRE(list && length == sizeof(Note));
    Note note_read;
    memcpy(&note_read, list, sizeof note_read);
    TIDE_CHECK(note_read.at == 4 && packet_text(p, psize, note_read.text.at, "a note"));
    uint32_t handle;
    memcpy(&handle, &read.scores, sizeof handle);
    const uint8_t *map = strings_entry(p, psize, handle, &length);
    TIDE_REQUIRE(map && length == sizeof scores && u32_at(map, 0) == 2u);
    tide_text key[2];
    memcpy(key, map + 8u, sizeof key);
    TIDE_CHECK(packet_text(p, psize, key[0].at, "a") && packet_text(p, psize, key[1].at, "bb"));
    TIDE_CHECK(u32_at(map, 8u + sizeof key) == 1u && u32_at(map, 12u + sizeof key) == 2u);
    memcpy(&handle, &read.ids, sizeof handle);
    const uint8_t *set = strings_entry(p, psize, handle, &length);
    TIDE_CHECK(set && length == 16u && u32_at(set, 0) == 2u && u32_at(set, 8) == 3u && u32_at(set, 12) == 5u);
    // The grid, as the game keeps it: its size, and the two cells in the one chunk of its own they're in
    const uint8_t *grid = strings_entry(p, psize, read.cells.at, &length);
    TIDE_REQUIRE(grid && length >= 48u + 16u);
    TIDE_CHECK(u32_at(grid, 20) == 10u && u32_at(grid, 24) == 10u && u32_at(grid, 32) == 1u);
    const uint32_t sx = u32_at(grid, 8), sy = u32_at(grid, 12);
    TIDE_CHECK(sx >= 3u && sy >= 3u); // Chunks of the game's own, which hold both cells
    TIDE_CHECK(grid[48u + 16u + (4u | 6u << sx)] == 1u && grid[48u + 16u + (5u | 7u << sx)] == 9u);
    uint8_t on;
    memcpy(&on, &read.on, 1);
    TIDE_CHECK(on == 0u && read.letter == 0);
    TIDE_CHECK(read.best.ok && read.best.value == 5);
    TIDE_CHECK(read.maybe.ok && packet_text(p, psize, read.maybe.value.at, "maybe"));
    TIDE_CHECK(read.pinned.at == 8 && packet_text(p, psize, read.pinned.text.at, "pin"));
    TIDE_CHECK(read.row.at[0] == 1 && read.row.at[1] == 2 && read.row.at[2] == 3);
    tide_texture_ref none;
    memset(&none, 0, sizeof none);
    TIDE_CHECK(memcmp(&read.face, &none, sizeof none) == 0);
    TIDE_CHECK(tide_game_api.hash == hash);
    // The local singleton's Texture takes the other program's image as a local part's does, and a write of the rest
    // after it leaves it
    const uint32_t face_at = (uint32_t)offsetof(Desk, face);
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)desk_type, face_at, 1, 1, 7, 64, 32, 0, 0)); // A singleton's: no entity
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)desk_type, (uint32_t)offsetof(Desk, count), 0, 0, 7, 64, 32, 0, 0));
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)desk_type, face_at, 0, 0, 7, 64, 32, 0, 0));
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, size));
    frames(e, 2, NULL);
    p = tide_embed_view(e, &psize);
    at = section(p, psize, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(at != NULL);
    memcpy(&read, at, sizeof read);
    TIDE_CHECK(read.seen.x == 64 && read.seen.y == 32 && read.count == 21);

    // Refused, each leaving all of it as it was: text that isn't UTF-8, a handle past what follows, too few bytes, a
    // type that's no local state, a grid that isn't one, and a component's local fields with no entity
    given_value bad = {0};
    Desk wrong = d;
    wrong.count = 99;
    wrong.title.at = given_text(&bad, "\xC3");
    wrong.words.at = 0;
    wrong.notes.at = 0;
    memset(&wrong.scores, 0, sizeof wrong.scores);
    memset(&wrong.ids, 0, sizeof wrong.ids);
    wrong.cells.at = 0;
    wrong.maybe.ok = false;
    wrong.maybe.value.at = 0;
    wrong.pinned.text.at = 0;
    uint32_t n = given_bytes(&bad, &wrong, sizeof wrong, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, n));
    wrong.title.at = 7u;
    n = given_bytes(&bad, &wrong, sizeof wrong, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, n));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, (uint32_t)sizeof wrong - 1u));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)type_named("Counter"), 0, 0, bytes, n));
    TIDE_CHECK(!tide_embed_local_value(e, 1000000u, 0, 0, bytes, n));
    wrong.title.at = 0;
    const int32_t bad_head[12] = {3, 1, 1, 1, 0, 10, 10, 0, 1, 0, 0, 0}; // A Grid3's, for a Grid2
    uint8_t bad_cells[48 + 16 + 8] = {0};
    memcpy(bad_cells, bad_head, sizeof bad_head);
    given_value bad_grid = {0};
    wrong.cells.at = given_entry(&bad_grid, bad_cells, sizeof bad_cells);
    n = given_bytes(&bad_grid, &wrong, sizeof wrong, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, n));
    frames(e, 1, NULL);
    p = tide_embed_view(e, &psize);
    at = section(p, psize, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(at != NULL);
    memcpy(&read, at, sizeof read);
    TIDE_CHECK(read.count == 21 && packet_text(p, psize, read.title.at, "desk") && read.pinned.at == 8);

    // A grid in the game's own chunks, copied whole: the cell (1, 2) of the chunk at the start
    const uint32_t chunk_bytes = 1u << (sx + sy);
    static uint8_t own[48 + 16 + 8192];
    memset(own, 0, sizeof own);
    const int32_t own_head[12] = {2, 1, (int32_t)sx, (int32_t)sy, 0, 0, 0, 0, 1, 0, 0, 0};
    memcpy(own, own_head, sizeof own_head);
    own[48 + 16 + (1u | 2u << sx)] = 7;
    given_value whole = {0};
    Desk again = d;
    memset(&again, 0, sizeof again);
    again.count = 3;
    again.title.at = given_text(&whole, "titled");
    again.cells.at = given_entry(&whole, own, 48u + 16u + chunk_bytes);
    n = given_bytes(&whole, &again, sizeof again, bytes);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, n));
    frames(e, 1, NULL);
    p = tide_embed_view(e, &psize);
    at = section(p, psize, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(at != NULL);
    memcpy(&read, at, sizeof read);
    TIDE_CHECK(read.count == 3 && read.copied == 6 && packet_text(p, psize, read.title.at, "titled"));
    TIDE_CHECK(read.words.at == 0 && !read.best.ok && !read.maybe.ok); // Empty, as given
    grid = strings_entry(p, psize, read.cells.at, &length);
    TIDE_REQUIRE(grid && length >= 48u + 16u + chunk_bytes);
    TIDE_CHECK(u32_at(grid, 20) == 0u && u32_at(grid, 32) == 1u && grid[48u + 16u + (1u | 2u << sx)] == 7u);

    // A component's local fields, by its entity: text and a number, the Textures and the other program's objects
    // in it left (Faces reads the text's length)
    const uint8_t *rows = NULL;
    TIDE_REQUIRE(section(p, psize, TIDE_PACKET_COMPONENT, type_named("Counter"), &count, &rows) && count == 1u);
    uint64_t entity[2];
    memcpy(entity, p + TIDE_PACKET_HEADER + u32_at(rows, 0) * TIDE_PACKET_ENTITY, sizeof entity);
    const int32_t locals = type_named("Counter local");
    TIDE_REQUIRE(locals >= 0);
    const uint32_t local_size = tide_game_layout.types[locals].size;
    static uint8_t local_value[1024];
    TIDE_REQUIRE(local_size <= sizeof local_value);
    memset(local_value, 0, sizeof local_value);
    given_value counter_given = {0};
    const int32_t drawn = 41;
    memcpy(local_value + local_field(locals, "drawn"), &drawn, sizeof drawn);
    const uint64_t given_note = given_text(&counter_given, "given");
    memcpy(local_value + local_field(locals, "note"), &given_note, sizeof given_note);
    memset(local_value + local_field(locals, "face"), 0xCD, sizeof(tide_texture_ref));
    n = given_bytes(&counter_given, local_value, local_size, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)locals, 0, 0, bytes, n)); // No entity
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)locals, entity[0], entity[1], bytes, n));
    frames(e, 1, NULL);
#if !defined(__wasm__)
    TIDE_CHECK(faced_note == 5 && faced_face.x == 0);
#endif
    TIDE_CHECK(tide_game_api.hash == hash);
    tide_embed_destroy(e);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, size)); // No embed
}

// Whether what tide_embed_log gives now has a record of `kind` whose text holds `part`: its records are walked
// as the other program walks them.
static bool said(const uint32_t kind, const char *part)
{
    uint32_t size = 0;
    const uint8_t *records = tide_embed_log(NULL, &size);
    bool found = false;
    for (uint32_t at = 0; records && at + 8u <= size;) {
        uint32_t head[2];
        memcpy(head, records + at, sizeof head);
        TIDE_CHECK(head[1] <= size - at - 8u);
        if (head[1] > size - at - 8u) break;
        const char *text = (const char *)records + at + 8u;
        const size_t length = strlen(part);
        for (uint32_t i = 0; head[0] == kind && i + length <= head[1]; i++) found = found || memcmp(text + i, part, length) == 0;
        at += 8u + ((head[1] + 3u) & ~3u);
        TIDE_CHECK(at <= size);
    }
    return found;
}

// Outside a match a local singleton is in the packet too, as the local state is there before a match and after one:
// the other program reads it, and writes it from what it holds. L leaves the match (Leaving).
TIDE_TEST(embed_local_singletons_outside_a_match)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    tide_embed_input input;
    memset(&input, 0, sizeof input);
    hold_key(&input, 11, true); // l
    frames(e, 1, &input);
    hold_key(&input, 11, false);
    frames(e, 5, &input);
    const int32_t glance = type_named("Glance"), desk_type = type_named("Desk");
    TIDE_REQUIRE(glance >= 0 && desk_type >= 0);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && size >= 24u);
    TIDE_CHECK((u32_at(p, 20) & 1u) == 0u); // Not in a match
    const uint8_t *value = section(p, size, TIDE_PACKET_SINGLETON, glance, &count, NULL);
    TIDE_REQUIRE(value != NULL && count == 1u);
    Glance glanced;
    memcpy(&glanced, value, sizeof glanced);
    TIDE_CHECK(glanced.frames >= 16); // Glancing ran in and out of the match
    uint32_t length = 0;
    const uint8_t *first = strings_entry(p, size, glanced.first.at, &length);
    TIDE_CHECK(first != NULL && length == 3u * sizeof(int32_t));

    // Written there, its text left as it is: read back at once, and Desking sees it the next frame
    given_value g = {0};
    Desk d;
    memset(&d, 0, sizeof d);
    d.count = 5;
    d.title.at = 0xFFFFFFFFu;
    static uint8_t bytes[4096];
    const uint32_t n = given_bytes(&g, &d, sizeof d, bytes);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)desk_type, 0, 0, bytes, n));
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    value = section(p, size, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(value != NULL && count == 1u);
    Desk read;
    memcpy(&read, value, sizeof read);
    TIDE_CHECK(read.count == 5 && packet_text(p, size, read.title.at, "desk"));
    frames(e, 1, &input);
    p = tide_embed_view(e, &size);
    value = section(p, size, TIDE_PACKET_SINGLETON, desk_type, &count, NULL);
    TIDE_REQUIRE(value != NULL);
    memcpy(&read, value, sizeof read);
    TIDE_CHECK(read.copied == 10);
    tide_embed_destroy(e);
}

// The layout's second type named `name`: a component's local placement, after the component itself, or -1
static int32_t placement_named(const char *name)
{
    bool first = false;
    for (uint32_t i = 0; i < tide_game_layout.type_count; i++) {
        if (strcmp(tide_game_layout.types[i].name, name) != 0) continue;
        if (first) return (int32_t)i;
        first = true;
    }
    return -1;
}

// What the packet says of its entity `place`: its handle, flags and parent
static void entity_of(const uint8_t *p, const uint32_t place, uint64_t key[2], uint32_t *flags, uint32_t *parent)
{
    const uint32_t at = TIDE_PACKET_HEADER + place * TIDE_PACKET_ENTITY;
    memcpy(key, p + at, 2u * sizeof *key);
    *flags = u32_at(p, at + 16);
    *parent = u32_at(p, at + 24);
}

static void press(tide_embed *e, const unsigned key)
{
    tide_embed_input input;
    memset(&input, 0, sizeof input);
    hold_key(&input, key, true);
    frames(e, 1, &input);
    hold_key(&input, key, false);
    frames(e, 1, &input);
}

// This machine's local entities (S lights a spark and its child, Lighting), which the packet carries once the other
// program shows them (tide_embed_view_want's `local`, by a component they have): after the match's entities, flagged
// local, a local parent's place theirs, in the sections of their components beside the match's rows (Mark), with
// their text and lists; written whole by the component's own type (tide_embed_local_value), which the next frame's
// views see (Sparking), a texture of the other program's given them too; refusals leave everything; D puts them out,
// and they're shown outside a match too. The match's own state is as it was.
TIDE_TEST(embed_local_entities_are_shown_and_written)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    const int32_t spark = type_named("Spark"), mark = type_named("Mark"), counter = type_named("Counter");
    const int32_t placed = placement_named("Spark");
    const uint32_t types = tide_game_layout.type_count + 3u;
    TIDE_REQUIRE(spark >= 0 && mark >= 0 && counter >= 0 && placed > spark && types <= 256u);
    const uint64_t hash = tide_game_api.hash;

    // The schema says which is the component and which its local placement, which the packet never names
    uint32_t size = 0, count = 0;
    const char *schema = tide_embed_schema(e, &size);
    TIDE_REQUIRE(schema != NULL);
    char said[160];
    snprintf(said, sizeof said, "{\"name\":\"Spark\",\"kind\":\"component\",\"size\":%u", (unsigned)sizeof(Spark));
    TIDE_CHECK(strstr(schema, said) != NULL);
    snprintf(said, sizeof said, "{\"name\":\"Spark\",\"kind\":\"placement\",\"size\":%u,\"local\":-1,\"of\":%d", (unsigned)sizeof(Spark),
             (int)spark);
    TIDE_CHECK(strstr(schema, said) != NULL);

    press(e, 18); // s
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(u32_at(p, 36) == 2u); // None shown: Main's scene and the counter alone

    // Shown by Spark: the spark (its child has none), after the match's entities, its key the local world's
    uint64_t bits[4] = {0}, local[4] = {0};
    want(bits, spark);
    want(bits, mark);
    want(bits, counter);
    want(local, spark);
    tide_embed_view_want(e, bits, types, local, NULL, 0);
    TIDE_CHECK(tide_embed_view_again(e)); // The same frame's packet, with it
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 3u);
    uint64_t key[2], child[2], match_key[2];
    uint32_t flags = 0, parent = 0;
    entity_of(p, 2u, key, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY && key[0] == 0u && key[1] != 0u && parent == TIDE_PACKET_NONE);
    const uint8_t *rows = NULL;
    const uint8_t *values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u && u32_at(rows, 0) == 2u);
    Spark read;
    memcpy(&read, values, sizeof read);
    uint32_t length = 0;
    const uint8_t *marks = strings_entry(p, size, read.marks.at, &length);
    int32_t two[2] = {0, 0};
    TIDE_REQUIRE(marks != NULL && length == sizeof two);
    memcpy(two, marks, sizeof two);
    TIDE_CHECK(read.heat == 2.0f && packet_text(p, size, read.name.at, "spark") && two[0] == 1 && two[1] == 2);
    TIDE_CHECK(read.copied == 7); // Sparking: "spark" and two marks
    values = section(p, size, TIDE_PACKET_COMPONENT, mark, &count, &rows); // The match's row, then the spark's
    TIDE_REQUIRE(values != NULL && count == 2u);
    Mark marked[2];
    memcpy(marked, values, sizeof marked);
    TIDE_CHECK(u32_at(rows, 0) < 2u && marked[0].at == 1 && u32_at(rows, 4) == 2u && marked[1].at == 9);
    entity_of(p, u32_at(rows, 0), match_key, &flags, &parent);
    TIDE_CHECK(flags == 3u); // The counter, this machine's player's

    // Shown by Mark too: the child, its parent the spark's place
    want(local, mark);
    tide_embed_view_want(e, bits, types, local, NULL, 0);
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 4u);
    entity_of(p, 3u, child, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY && parent == 2u && child[1] != key[1]);
    TIDE_CHECK(section(p, size, TIDE_PACKET_COMPONENT, mark, &count, NULL) != NULL && count == 3u);

    // Written whole by its own type: text and a list from what follows it, the Texture left as it is whatever it's
    // given; the packet written again has it, and the next frame's views see it
    given_value g = {0};
    Spark s;
    memset(&s, 0, sizeof s);
    s.heat = 5.0f;
    s.name.at = given_text(&g, "lit");
    const int32_t seven = 7;
    s.marks.at = given_entry(&g, &seven, sizeof seven);
    memset(&s.glow, 0xCD, sizeof s.glow);
    static uint8_t bytes[4096];
    uint32_t n = given_bytes(&g, &s, sizeof s, bytes);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, n));
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.heat == 5.0f && packet_text(p, size, read.name.at, "lit") && read.copied == 0); // As written, whole
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.copied == 4 && read.seen.x == 0); // "lit" and one mark; no texture, as the garbage given was kept

    // The child's Mark, whole: a component the match's entities have too is written on a local entity alone
    Mark m = {.at = 42};
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)mark, match_key[0], match_key[1], &m, sizeof m)); // The match's
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)mark, child[0], child[1], &m, sizeof m));

    // Refused, each leaving it: no entity, one that isn't there, the match's, too few bytes, text that isn't UTF-8,
    // a handle past what follows, the placement's own type
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, 0, 0, bytes, n));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, 0, 999999u, bytes, n));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, match_key[0], match_key[1], bytes, n));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, (uint32_t)sizeof s - 1u));
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)placed, key[0], key[1], bytes, n));
    given_value bad = {0};
    Spark refused = s;
    refused.heat = 9.0f;
    refused.name.at = given_text(&bad, "\xFF\xFE");
    refused.marks.at = 0;
    n = given_bytes(&bad, &refused, sizeof refused, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, n));
    refused.name.at = 5u;
    n = given_bytes(&bad, &refused, sizeof refused, bytes);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, n));

    // Its own texture, by its own type and entity, which Sparking reads the size of; no other field or entity takes one
    const uint32_t glow = (uint32_t)offsetof(Spark, glow);
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)spark, (uint32_t)offsetof(Spark, heat), key[0], key[1], 3, 4, 2, 0, 0));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)spark, glow, 0, 0, 3, 4, 2, 0, 0));
    TIDE_CHECK(!tide_embed_local_texture(e, (uint32_t)spark, glow, match_key[0], match_key[1], 3, 4, 2, 0, 0));
    TIDE_CHECK(tide_embed_local_texture(e, (uint32_t)spark, glow, key[0], key[1], 3, 4, 2, 0, 0));
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.heat == 5.0f && packet_text(p, size, read.name.at, "lit") && read.seen.x == 4 && read.seen.y == 2);
    values = section(p, size, TIDE_PACKET_COMPONENT, mark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 3u);
    memcpy(marked, values, sizeof marked);
    TIDE_CHECK(marked[0].at == 1); // The match's, as it was
    bool child_written = false;
    for (uint32_t i = 0; i < count; i++) {
        Mark one;
        memcpy(&one, values + i * sizeof one, sizeof one);
        child_written |= u32_at(rows, i * 4u) == 3u && one.at == 42;
    }
    TIDE_CHECK(child_written);
    TIDE_CHECK(tide_game_api.hash == hash);

    // D puts it out, its child with it: neither is in the next packet, and a write to it is refused
    press(e, 3); // d
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(u32_at(p, 36) == 2u);
    TIDE_CHECK(section(p, size, TIDE_PACKET_COMPONENT, spark, &count, NULL) != NULL && count == 0u);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)mark, child[0], child[1], &m, sizeof m));

    // Outside a match: L leaves it, and S lights another, shown as before
    press(e, 11); // l
    press(e, 18);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK((u32_at(p, 20) & 1u) == 0u && u32_at(p, 36) == 2u);
    entity_of(p, 0u, key, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY);
    values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u && u32_at(rows, 0) == 0u);
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.heat == 2.0f && packet_text(p, size, read.name.at, "spark"));
    s.heat = 6.0f;
    g = (given_value){0};
    s.name.at = given_text(&g, "out");
    s.marks.at = 0;
    n = given_bytes(&g, &s, sizeof s, bytes);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, n));
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    values = section(p, size, TIDE_PACKET_COMPONENT, spark, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    memcpy(&read, values, sizeof read);
    TIDE_CHECK(read.heat == 6.0f && packet_text(p, size, read.name.at, "out") && read.copied == 3);
    tide_embed_destroy(e);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)spark, key[0], key[1], bytes, n)); // No embed
}

// A tick time travel shows again runs its views on a local state of its own, whose local entities are its own: the
// packet carries those (none, as nothing lit one there), a write to the match's frames' spark is refused rather than
// landing on another entity of the same handle, and going on shows the spark as it was.
TIDE_TEST(embed_shown_ticks_have_their_own_local_entities)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    tide_embed_travel_keep(e, 10.0f);
    frames(e, 20, NULL);
    const int32_t spark = type_named("Spark");
    const uint32_t types = tide_game_layout.type_count + 3u;
    TIDE_REQUIRE(spark >= 0 && types <= 256u);
    uint64_t bits[4] = {0}, local[4] = {0};
    want(bits, spark);
    want(local, spark);
    tide_embed_view_want(e, bits, types, local, NULL, 0);
    press(e, 18); // s
    frames(e, 20, NULL);
    uint32_t size = 0, count = 0, flags = 0, parent = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 3u);
    uint64_t key[2];
    entity_of(p, 2u, key, &flags, &parent);
    TIDE_REQUIRE(flags == TIDE_PACKET_LOCAL_ENTITY);
    Mark m = {.at = 8};
    tide_embed_travel travel;
    tide_embed_travel_of(e, &travel);
    TIDE_REQUIRE(travel.state == TIDE_TRAVEL_LIVE && travel.last > travel.first + 4u);
    TIDE_REQUIRE(tide_embed_pause(e, true));
    TIDE_REQUIRE(tide_embed_show(e, travel.last - 3u));
    frames(e, 1, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(u32_at(p, 36) == 2u); // The shown tick's local state lit none
    TIDE_CHECK(section(p, size, TIDE_PACKET_COMPONENT, spark, &count, NULL) != NULL && count == 0u);
    TIDE_CHECK(!tide_embed_local_value(e, (uint32_t)type_named("Mark"), key[0], key[1], &m, sizeof m));
    TIDE_REQUIRE(tide_embed_pause(e, false));
    frames(e, 2, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 3u);
    uint64_t again[2];
    entity_of(p, 2u, again, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY && again[0] == key[0] && again[1] == key[1]);
    TIDE_CHECK(tide_embed_local_value(e, (uint32_t)type_named("Mark"), key[0], key[1], &m, sizeof m)); // The match's frames' again
    // A recording carried over by name to a build laid out as this one is (its layout's hash flipped): a layout whose
    // components local entities have too names each twice (Mark, and its local placement), and the match's world
    // takes the match's
    uint32_t recorded = 0;
    const uint8_t *saved = tide_embed_recording(e, &recorded);
    TIDE_REQUIRE(saved != NULL && recorded > 16u);
    uint8_t *copy = malloc(recorded);
    TIDE_REQUIRE(copy != NULL);
    memcpy(copy, saved, recorded);
    copy[8 + 4] ^= 1u;
    TIDE_CHECK(tide_embed_replay(e, copy, recorded));
    tide_embed_travel_of(e, &travel);
    TIDE_CHECK(travel.refused[0] == '\0');
    if (travel.refused[0]) printf("    %s\n", travel.refused);
    tide_embed_replay_end(e);
    free(copy);
    tide_embed_destroy(e);
}

// The prefab the packet's entity `place` says it's the root of (UINT32_MAX: none)
static uint32_t prefab_at(const uint8_t *p, const uint32_t place)
{
    return u32_at(p, TIDE_PACKET_HEADER + place * TIDE_PACKET_ENTITY + 20u);
}

// Local entities of a prefab (P loads embed.tprefab's Lamp and spawns another, Lamping), which the other program shows
// by the prefab (tide_embed_view_want's `prefabs`, by its number among the schema's): their roots, each saying the
// prefab, after the match's entities; a child shown by a component of its own says none, its parent the root's place;
// no prefab bit, or a count that leaves it out, shows none; an unloaded one goes; a hundred spawned and put out at once,
// twice, leave the one still there saying its prefab. The match's own state is as it was.
TIDE_TEST(embed_local_prefabs_are_shown_by_name)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_REQUIRE(e != NULL);
    frames(e, 10, NULL);
    const int32_t flame = type_named("Flame");
    const uint32_t types = tide_game_layout.type_count + 3u;
    TIDE_REQUIRE(flame >= 0 && types <= 256u);
    const uint64_t hash = tide_game_api.hash;
    uint32_t size = 0, count = 0, flags = 0, parent = 0;
    const char *schema = tide_embed_schema(e, &size);
    TIDE_REQUIRE(schema != NULL);
    TIDE_CHECK(strstr(schema, "\"prefabs\":[\"Lamp\"]") != NULL); // Lamp is prefab 0
    // A local singleton's declared defaults, which another program's component of it is authored from
    char said[128];
    snprintf(said, sizeof said, "{\"name\":\"Desk\",\"kind\":\"struct\",\"size\":%u,\"local\":-1,\"defaults\":\"", (unsigned)sizeof(Desk));
    TIDE_CHECK(strstr(schema, said) != NULL);

    press(e, 15); // p
    const uint8_t *p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL);
    TIDE_CHECK(u32_at(p, 36) == 2u); // None shown: Main's scene and the counter

    uint64_t bits[4] = {0}, local[4] = {0}, prefabs[1] = {1u};
    want(bits, flame);
    tide_embed_view_want(e, bits, types, NULL, prefabs, 1u);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 4u);
    uint64_t first[2], second[2];
    entity_of(p, 2u, first, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY && parent == TIDE_PACKET_NONE && prefab_at(p, 2u) == 0u);
    entity_of(p, 3u, second, &flags, &parent);
    TIDE_CHECK(flags == TIDE_PACKET_LOCAL_ENTITY && parent == TIDE_PACKET_NONE && prefab_at(p, 3u) == 0u);
    TIDE_CHECK(first[1] != second[1]);
    TIDE_CHECK(prefab_at(p, 0u) == TIDE_PACKET_NONE && prefab_at(p, 1u) == TIDE_PACKET_NONE); // The match's say none
    const uint8_t *rows = NULL;
    const uint8_t *values = section(p, size, TIDE_PACKET_COMPONENT, flame, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 2u);
    Flame levels[2];
    memcpy(levels, values, sizeof levels);
    TIDE_CHECK(u32_at(rows, 0) >= 2u && u32_at(rows, 4) >= 2u && levels[0].level + levels[1].level == 11); // 4, and 7 spawned

    // Their wicks too, by a component of their own: no prefab, their parents the roots
    want(local, flame);
    tide_embed_view_want(e, bits, types, local, prefabs, 1u);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 6u);
    uint32_t roots = 0, wicks = 0;
    for (uint32_t k = 2; k < 6u; k++) {
        uint64_t key[2];
        entity_of(p, k, key, &flags, &parent);
        if (prefab_at(p, k) == 0u && parent == TIDE_PACKET_NONE) roots++;
        if (prefab_at(p, k) == TIDE_PACKET_NONE && parent >= 2u && parent < 6u && prefab_at(p, parent) == 0u) wicks++;
    }
    TIDE_CHECK(roots == 2u && wicks == 2u);

    // No prefab bit, or a count short of it: none by their prefab
    tide_embed_view_want(e, bits, types, NULL, prefabs, 0u);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_CHECK(p != NULL && u32_at(p, 36) == 2u);
    tide_embed_view_want(e, bits, types, NULL, NULL, 1u);
    TIDE_CHECK(tide_embed_view_again(e));
    p = tide_embed_view(e, &size);
    TIDE_CHECK(p != NULL && u32_at(p, 36) == 2u);

    // U unloads the loaded one: the spawned one's left
    tide_embed_view_want(e, bits, types, NULL, prefabs, 1u);
    press(e, 20); // u
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 3u);
    values = section(p, size, TIDE_PACKET_COMPONENT, flame, &count, &rows);
    TIDE_REQUIRE(values != NULL && count == 1u);
    memcpy(levels, values, sizeof levels[0]);
    TIDE_CHECK(levels[0].level == 7 && prefab_at(p, 2u) == 0u);

    // A hundred at once, put out the next frame, twice: what's kept of them goes, and the one left still says its prefab
    press(e, 10); // k
    press(e, 10);
    frames(e, 2, NULL);
    p = tide_embed_view(e, &size);
    TIDE_REQUIRE(p != NULL && u32_at(p, 36) == 3u);
    TIDE_CHECK(prefab_at(p, 2u) == 0u);
    TIDE_CHECK(tide_game_api.hash == hash);
    tide_embed_destroy(e);
}

// What the game logs and what the host can't do are the other program's to show: Debug.Log as it's said, a bad
// argument and a folder with no build as problems, asked for with or without an embed, each once.
TIDE_TEST(embed_log_is_the_other_programs)
{
    uint32_t size = 0;
    (void)tide_embed_log(NULL, &size); // What the tests before this said
    char seed[] = "--seed", bad[] = "many";
    char *argv[] = {program, seed, bad};
    tide_embed *e = start(3, argv);
    TIDE_REQUIRE(e != NULL);
    TIDE_CHECK(said(TIDE_EMBED_LOG_PROBLEM, "--seed takes a whole number"));
    frames(e, 5, NULL);
    const Bump value = {.by = 7};
    TIDE_CHECK(tide_embed_command(e, tide_game_layout.type_count, 0, 0, &value, sizeof value));
    frames(e, 10, NULL);
    TIDE_CHECK(said(TIDE_EMBED_LOG_GAME, "bumped by 7"));
    TIDE_CHECK(tide_embed_log(e, &size) == NULL && size == 0); // Said once
    frames(e, 3, NULL);
    TIDE_CHECK(!said(TIDE_EMBED_LOG_GAME, "bumped by 7"));
    tide_embed_destroy(e);
#if !defined(__wasm__)
    // No embed, and why not: a folder tide built nothing in
    TIDE_CHECK(tide_embed_create(&(tide_embed_desc){.library_dir = "no-such-folder-of-builds", .argc = 1, .argv = argv}) == NULL);
    TIDE_CHECK(said(TIDE_EMBED_LOG_PROBLEM, "no build of the game in no-such-folder-of-builds yet"));
#endif
}

// A command from the other program reaches its handler as local code's would; a scene starts by its name.
TIDE_TEST(embed_commands_and_scenes)
{
    char *argv[] = {program};
    tide_embed *e = start(1, argv);
    TIDE_CHECK(e != NULL);
    frames(e, 5, NULL);
    const uint32_t bump = tide_game_layout.type_count; // The first type after the layout's: the game's one command
    const Bump value = {.by = 7};
    TIDE_CHECK(tide_embed_command(e, bump, 0, 0, &value, sizeof value));
    TIDE_CHECK(!tide_embed_command(e, bump, 0, 0, &value, sizeof value - 1u)); // Not its size
    TIDE_CHECK(!tide_embed_command(e, bump + 2u, 0, 0, &value, sizeof value)); // An event, no command
    frames(e, 10, NULL);
    uint32_t size = 0, count = 0;
    const uint8_t *p = tide_embed_view(e, &size);
    const uint8_t *tally = section(p, size, TIDE_PACKET_SINGLETON, type_named("Tally"), &count, NULL);
    TIDE_CHECK(tally != NULL);
    int32_t bumps;
    memcpy(&bumps, tally + offsetof(Tally, bumps), sizeof bumps);
    TIDE_CHECK(bumps == 7);
    // A command's text and list after its value: a count, the entries, their bytes
    const uint32_t rename = bump + 1u;
    uint8_t bytes[sizeof(Rename) + 4 + 16 + 16] = {0};
    Rename named = {0};
    named.name.at = 1;
    named.marks.at = 2;
    memcpy(bytes, &named, sizeof named);
    const uint8_t marks[3] = {7, 8, 9};
    const uint32_t tail[5] = {2, 0, 4, 4, sizeof marks};
    memcpy(bytes + sizeof named, tail, sizeof tail);
    memcpy(bytes + sizeof named + sizeof tail, "tidy", 4);
    memcpy(bytes + sizeof named + sizeof tail + 4, marks, sizeof marks);
    const uint32_t whole = (uint32_t)(sizeof named + sizeof tail + 4 + sizeof marks);
    TIDE_CHECK(!tide_embed_command(e, rename, 0, 0, bytes, whole - 1u)); // The list's bytes cut short
    named.name.at = 3; // No such entry
    memcpy(bytes, &named, sizeof named);
    TIDE_CHECK(!tide_embed_command(e, rename, 0, 0, bytes, whole));
    named.name.at = 1;
    memcpy(bytes, &named, sizeof named);
    bytes[sizeof named + sizeof tail] = 0xFF; // Not UTF-8
    TIDE_CHECK(!tide_embed_command(e, rename, 0, 0, bytes, whole));
    bytes[sizeof named + sizeof tail] = 't';
    TIDE_CHECK(tide_embed_command(e, rename, 0, 0, bytes, whole));
    frames(e, 10, NULL);
    p = tide_embed_view(e, &size);
    tally = section(p, size, TIDE_PACKET_SINGLETON, type_named("Tally"), &count, NULL);
    TIDE_REQUIRE(tally != NULL);
    Tally renamed;
    memcpy(&renamed, tally, sizeof renamed);
    uint32_t length = 0;
    const uint8_t *name = strings_entry(p, size, renamed.name.at, &length);
    TIDE_CHECK(name && length == 4u && memcmp(name, "tidy", 4) == 0);
    const uint8_t *kept = strings_entry(p, size, renamed.marks.at, &length);
    TIDE_CHECK(kept && length == sizeof marks && memcmp(kept, marks, sizeof marks) == 0);
    TIDE_CHECK(!tide_embed_request(e, TIDE_REQUEST_START, "Nowhere", 0));
    TIDE_CHECK(tide_embed_request(e, TIDE_REQUEST_START, "Arena", 0));
    frames(e, 10, NULL);
    tide_embed_status status;
    tide_embed_status_of(e, &status);
    TIDE_CHECK(status.state == TIDE_SESSION_CONNECTED);
    tide_embed_destroy(e);
}

TIDE_TEST(embed_render_depth_bias)
{
    tide_gpu_record_begin();
    tide_gpu_record.depth_bias(-8.0f, 1.5f);
    uint32_t size; const uint8_t *packet = tide_gpu_record_end(&size);
    TIDE_REQUIRE(size == 16u);
    TIDE_CHECK(u32_at(packet, 0) == TIDE_EMBED_RENDER_DEPTH_BIAS && u32_at(packet, 4) == 8u);
    float values[2]; memcpy(values, packet + 8, sizeof values);
    TIDE_CHECK(values[0] == -8.0f && values[1] == 1.5f);
}
