#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "tide/shards.h"
#include "tide/storage.h"
#include "tide_test.h"

// e2e/storage_shards_rerun.tide on the engine's orchestrator: two regions split at x = 0 sharing one store. The
// left's bank saves, then pays the right's through the World; the left doesn't own that bank, so the tick runs again
// without the payment and the run that saved is thrown away. The store must have only the saves of the runs that
// stand: one for each payment the world made, never one of a tick whose payment waited.

typedef struct kept_file {
    char *path;
    uint8_t *data;
    uint32_t size;
} kept_file;

static kept_file *files;
static uint32_t file_count, file_room;

static kept_file *find_file(const char *path)
{
    for (uint32_t i = 0; i < file_count; i++) {
        if (strcmp(files[i].path, path) == 0) return &files[i];
    }
    return NULL;
}

static bool io_exists(void *user, const char *path, const bool directory)
{
    (void)user;
    (void)directory;
    return find_file(path) != NULL;
}

static tide_io_error io_create(void *user, const char *path, const bool directory)
{
    (void)user;
    (void)path;
    (void)directory;
    return TIDE_IO_NONE;
}

static tide_io_error io_read(void *user, const char *path, uint8_t **data, uint32_t *size)
{
    (void)user;
    const kept_file *f = find_file(path);
    if (!f) return TIDE_IO_NOT_FOUND;
    *data = malloc(f->size ? f->size : 1u);
    memcpy(*data, f->data, f->size);
    *size = f->size;
    return TIDE_IO_NONE;
}

static void put_file(const char *path, const uint8_t *data, const uint32_t size)
{
    kept_file *f = find_file(path);
    if (!f) {
        if (file_count == file_room) {
            file_room = file_room ? file_room * 2u : 64u;
            files = realloc(files, file_room * sizeof *files);
        }
        f = &files[file_count++];
        f->path = malloc(strlen(path) + 1u);
        strcpy(f->path, path);
        f->data = NULL;
    }
    free(f->data);
    f->data = malloc(size ? size : 1u);
    if (size) memcpy(f->data, data, size);
    f->size = size;
}

static tide_io_error io_write(void *user, const char *path, const uint8_t *data, const uint32_t size, const bool append)
{
    (void)user;
    (void)append;
    put_file(path, data, size);
    return TIDE_IO_NONE;
}

static void drop_file(kept_file *f)
{
    free(f->data);
    free(f->path);
    *f = files[--file_count];
}

static tide_io_error io_remove(void *user, const char *path, const bool directory, const bool recursive)
{
    (void)user;
    (void)directory;
    (void)recursive;
    kept_file *f = find_file(path);
    if (!f) return TIDE_IO_NOT_FOUND;
    drop_file(f);
    return TIDE_IO_NONE;
}

static tide_io_error io_move(void *user, const char *source, const char *destination, const bool overwrite, const bool directory)
{
    (void)user;
    (void)directory;
    kept_file *from = find_file(source);
    if (!from) return TIDE_IO_NOT_FOUND;
    if (find_file(destination) && !overwrite) return TIDE_IO_ALREADY_EXISTS;
    put_file(destination, from->data, from->size);
    drop_file(find_file(source));
    return TIDE_IO_NONE;
}

static const tide_io store = {.exists = io_exists, .create = io_create, .read = io_read, .write = io_write,
                              .move = io_move, .remove = io_remove};

static void forget_files(void)
{
    for (uint32_t i = 0; i < file_count; i++) {
        free(files[i].data);
        free(files[i].path);
    }
    free(files);
    files = NULL;
    file_count = file_room = 0;
    tide_storage_forget_files(NULL);
}

#define PAID "Tide/store/paid/"

static uint32_t paid_files(void)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < file_count; i++) count += strncmp(files[i].path, PAID, sizeof PAID - 1u) == 0;
    return count;
}

static void drop_paid_files(void)
{
    for (uint32_t i = 0; i < file_count;) {
        if (strncmp(files[i].path, PAID, sizeof PAID - 1u) == 0) drop_file(&files[i]);
        else i++;
    }
    tide_storage_forget_files(NULL);
}

static tide_shards *shards;
static double now;

typedef struct payer {
    int found, saves, first, paid, received;
} payer;

// The payer as the shard that owns it has it, and what the right's bank received
static payer find_payer(void)
{
    payer p;
    memset(&p, 0, sizeof p);
    for (uint32_t s = 0; s < tide_shards_count(shards); s++) {
        const tide_world *w = tide_shards_world(shards, s);
        if (!w) continue;
        for (uint32_t i = 0; i < w->entities.next_unused; i++) {
            const tide_entity e = tide_entity_in_slot(&w->entities, i);
            if (!tide_entity_alive(&w->entities, e) || tide_has_tide_ghost(w, e) || !tide_has_Bank(w, e)) continue;
            const Bank bank = tide_get_Bank(w, e);
            if (tide_has_Payer(w, e)) {
                const Payer payer = tide_get_Payer(w, e);
                p.found++;
                p.saves = payer.saves;
                p.first = payer.first;
                p.paid = 100 - bank.coins;
            } else p.received = bank.coins - 100;
        }
    }
    return p;
}

static void run(const int frames)
{
    for (int frame = 0; frame < frames; frame++) {
        now += 1.0 / 120.0;
        tide_shards_update(shards, now);
    }
}

// Each payment's save, and no save of a tick whose payment waited
static void check_saves(const payer p)
{
    TIDE_CHECK(p.found == 1);
    TIDE_CHECK(p.saves == 6 && p.paid == 6 && p.received == 6);
    TIDE_CHECK(p.first > 30); // Its first payment waited for the right's bank: tick 30's run of it was thrown away
    TIDE_CHECK(find_file(PAID "30.bin") == NULL);
    char path[64];
    snprintf(path, sizeof path, PAID "%d.bin", p.first);
    const kept_file *first = find_file(path);
    TIDE_CHECK(first != NULL && first->size == 4u);
    if (first && first->size == 4u) {
        const int tick = first->data[0] | first->data[1] << 8 | first->data[2] << 16 | first->data[3] << 24;
        TIDE_CHECK(tick == p.first);
    }
    TIDE_CHECK(paid_files() == (uint32_t)p.saves);
}

static const tide_shards_desc split_desc = {
    .game = &tide_game_api,
    .tick_rate = 60,
    .io = &store,
    .world = {{-40.0, -10.0, 0.0}, {40.0, 10.0, 0.0}},
    .split = {2, 1, 1},
};

TIDE_TEST(storage_shards_keep_only_the_saves_of_runs_that_stand)
{
    now = 0;
    shards = tide_shards_create(&split_desc, now);
    TIDE_REQUIRE(shards != NULL);
    run(600);
    const payer p = find_payer();
    tide_shards_destroy(shards); // Everything handed over is carried out
    shards = NULL;
    check_saves(p);
    forget_files();
}

// The same through a journal's replay: its runs again of the ticks keep only what the runs that stood saved
static uint8_t **records[8];
static uint32_t *sizes[8];
static uint32_t record_counts[8], record_rooms[8];

static void keep_record(void *user, const uint32_t shard, const uint32_t tick, const uint8_t *record, const uint32_t size)
{
    (void)user;
    (void)tick;
    if (shard >= 8u) return;
    if (record_counts[shard] == record_rooms[shard]) {
        record_rooms[shard] = record_rooms[shard] ? record_rooms[shard] * 2u : 256u;
        records[shard] = realloc(records[shard], record_rooms[shard] * sizeof *records[shard]);
        sizes[shard] = realloc(sizes[shard], record_rooms[shard] * sizeof *sizes[shard]);
        TIDE_REQUIRE(records[shard] && sizes[shard]);
    }
    uint8_t *copy = malloc(size ? size : 1u);
    TIDE_REQUIRE(copy != NULL);
    memcpy(copy, record, size);
    records[shard][record_counts[shard]] = copy;
    sizes[shard][record_counts[shard]++] = size;
}

static bool give_record(void *user, const uint32_t shard, const uint32_t index, const uint8_t **record, uint32_t *size)
{
    (void)user;
    if (shard >= 8u || index >= record_counts[shard]) return false;
    *record = records[shard][index];
    *size = sizes[shard][index];
    return true;
}

static void forget_records(void)
{
    for (uint32_t s = 0; s < 8u; s++) {
        for (uint32_t i = 0; i < record_counts[s]; i++) free(records[s][i]);
        free(records[s]);
        free(sizes[s]);
        records[s] = NULL;
        sizes[s] = NULL;
        record_counts[s] = record_rooms[s] = 0;
    }
}

TIDE_TEST(storage_shards_recovered_from_a_journal_keep_only_the_saves_of_runs_that_stood)
{
    now = 0;
    forget_records();
    tide_shards_desc d = split_desc;
    d.journal = keep_record;
    shards = tide_shards_create(&d, now);
    TIDE_REQUIRE(shards != NULL);
    uint32_t size = 0;
    uint8_t *saved = tide_shards_save(shards, &size); // Before any tick: every payment is in the journal
    TIDE_REQUIRE(saved != NULL && size > 0);
    run(600);
    const payer before = find_payer();
    tide_shards_destroy(shards);
    shards = NULL;
    check_saves(before);
    drop_paid_files(); // As a crash before the provider wrote them
    TIDE_CHECK(paid_files() == 0u);
    shards = tide_shards_recover(&d, saved, size, give_record, NULL, now);
    free(saved);
    TIDE_REQUIRE(shards != NULL);
    const payer after = find_payer();
    TIDE_CHECK(after.saves == before.saves && after.first == before.first);
    check_saves(after); // Saved again as the recovery returns, and only those
    tide_shards_destroy(shards);
    shards = NULL;
    forget_records();
    forget_files();
}
