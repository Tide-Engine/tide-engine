#pragma once

#include "tide/session.h"

// One game build, many independent authoritative matches. Call from one host
// thread; ticks may use the shared jobs pool. No window, local player or views.
// The supplied transport is owned until destroy. Credentials require an
// encrypted, authenticated transport; plain UDP is for anonymous testing only.
#define TIDE_HOSTING_CREDENTIAL_BYTES 512u
#define TIDE_HOSTING_PARAMETER_BYTES 512u
#define TIDE_HOSTING_IDENTITY_BYTES 32u

typedef struct tide_hosting tide_hosting;
typedef struct tide_hosting_client tide_hosting_client;

typedef enum tide_hosting_result {
    TIDE_HOSTING_PENDING,
    TIDE_HOSTING_ACCEPTED,
    TIDE_HOSTING_DENIED,
    TIDE_HOSTING_FULL,
    TIDE_HOSTING_NOT_FOUND,
    TIDE_HOSTING_TIMED_OUT,
    TIDE_HOSTING_INVALID,
    TIDE_HOSTING_WRONG_VERSION,
} tide_hosting_result;

typedef struct tide_hosting_request {
    uint64_t request; // Host-assigned handle, for asynchronous authorization.
    uint64_t match;   // 0 requests a new match; otherwise join this match.
    tide_address peer;
    const uint8_t *credential;
    uint32_t credential_size;
    const uint8_t *parameters; // Application-defined create parameters, copied.
    uint32_t parameter_size;
} tide_hosting_request;

typedef struct tide_hosting_grant {
    // Stable opaque identity supplied by the verifier, never by the client.
    // Zero means anonymous. Identity and credentials never enter world bytes.
    uint8_t identity[TIDE_HOSTING_IDENTITY_BYTES];
} tide_hosting_grant;

typedef struct tide_hosting_desc {
    const tide_game *game;
    tide_transport transport;
    const tide_jobs *jobs;
    // Where its matches keep their store (Storage.Save and Load in match code:
    // tide_server_desc.io), unless a match's description names its own. Every
    // match shares it, so a game that hosts several worlds says which in its
    // keys. NULL: nowhere.
    const struct tide_io *io;
    uint32_t max_matches; // 0: 64; at most 4096.
    uint32_t max_connections; // 0: 256; at most TIDE_PLAYERS_MOST (shared with matches).
    double idle_seconds; // Empty matches expire after this; 0: 60 seconds.
    bool allow_anonymous_create;
    bool allow_anonymous_join;
    uint64_t (*entropy)(void); // Required: IDs and admission attempts are not reused.
    void *user;
    // True only where the transport protects credentials, e.g. WebRTC/DTLS.
    bool (*secure_peer)(void *user, tide_address peer);
    // Called once per request, outside ticks. PENDING is completed with resolve.
    // With no verifier, the explicit anonymous policies above decide admission.
    tide_hosting_result (*authorize)(void *user, const tide_hosting_request *request,
                                    tide_hosting_grant *grant);
    // Builds a normal server description for a newly authorized match. The
    // host supplies game/transports/jobs/entropy; select start/seed/rate here.
    // start must remain valid after return until immediate server creation;
    // use host-owned/static storage, not a callback-local stack value.
    bool (*start)(void *user, const tide_hosting_request *request, tide_server_desc *match);
    // Standard service lifecycle, outside ticks. ready runs once; poll can
    // complete external auth work or create/stop matches through the host API.
    void (*ready)(void *user, tide_hosting *host);
    void (*poll)(void *user, tide_hosting *host, double now);
    // Keeps what its matches are made of, to run them again (tide_replay): for
    // each match, `record_begin` as it starts, with its world before its first
    // tick, the ticks it has run and its ticks a second, which gives what the
    // host keeps of it (NULL: this match isn't recorded); `record_tick` after
    // each tick, with that and the tick's journal record
    // (tide_server_desc.journal: the bytes are the server's until the call
    // returns); `record_end` as the match stops, or its host does. On the
    // thread that updates the host. A match whose description has a journal
    // of its own (a sharded world's shards) isn't told. NULL `record_begin`:
    // nothing is recorded. A recording says nothing of who played: players are
    // their indexes in it.
    void *record_user;
    void *(*record_begin)(void *user, uint64_t match, const void *world, uint32_t tick, uint32_t tick_rate);
    void (*record_tick)(void *user, void *recording, uint32_t tick, const uint8_t *record, uint32_t size);
    void (*record_end)(void *user, void *recording);
} tide_hosting_desc;

tide_hosting *tide_hosting_create(const tide_hosting_desc *desc, double now);
void tide_hosting_destroy(tide_hosting *host);
void tide_hosting_update(tide_hosting *host, double now);
bool tide_hosting_resolve(tide_hosting *host, uint64_t request, tide_hosting_result result,
                          const tide_hosting_grant *grant);
// Trusted in-process entry points; never exposed as unauthenticated requests.
uint64_t tide_hosting_start(tide_hosting *host, const tide_server_desc *desc);
bool tide_hosting_stop(tide_hosting *host, uint64_t match);
uint32_t tide_hosting_match_count(const tide_hosting *host);
const void *tide_hosting_world(const tide_hosting *host, uint64_t match);
// A sharded world's shards are matches the host keeps (tide/shards.h): the
// server of one, and keeping it running though no player is in it. The
// front match is the one a request for match 0 joins, instead of creating
// one: a sharded world's root, where its players join it (0: none).
tide_server *tide_hosting_server(tide_hosting *host, uint64_t match);
bool tide_hosting_keep(tide_hosting *host, uint64_t match);
void tide_hosting_front(tide_hosting *host, uint64_t match);
// Requests to join a match are accepted without a credential or authorize:
// its server takes only players it admitted (tide_server_admit), as a sharded
// world's regions do.
bool tide_hosting_open(tide_hosting *host, uint64_t match);
bool tide_hosting_player_identity(const tide_hosting *host, uint64_t match, tide_player_id player, uint8_t identity[32]);

typedef struct tide_hosting_client_desc {
    tide_transport transport;
    tide_address server;
    uint64_t match; // 0 creates; nonzero joins.
    uint64_t nonce; // Fresh nonzero unpredictable value per attempt.
    uint8_t simulation[32]; // Generated game's compatibility identity.
    const uint8_t *credential;
    uint32_t credential_size;
    const uint8_t *parameters;
    uint32_t parameter_size;
    bool secure; // The caller guarantees the transport's protection.
} tide_hosting_client_desc;

// Owns the supplied transport on success only. Requests retry idempotently.
tide_hosting_client *tide_hosting_client_create(const tide_hosting_client_desc *desc, double now);
// Another admission to the same server over `first`'s transport, to join
// `match` with no credential (a sharded world's other shards: see
// tide_hosting_open). Each datagram goes to the admission it's for, whichever
// is updated; the transport closes with the last of them.
tide_hosting_client *tide_hosting_client_beside(tide_hosting_client *first, uint64_t match, uint64_t nonce, double now);
// The admission a transport from tide_hosting_client_transport is of, or NULL.
tide_hosting_client *tide_hosting_client_of(tide_transport transport);
void tide_hosting_client_destroy(tide_hosting_client *client);
void tide_hosting_client_update(tide_hosting_client *client, double now);
tide_hosting_result tide_hosting_client_result(const tide_hosting_client *client);
uint64_t tide_hosting_client_match(const tide_hosting_client *client);
tide_address tide_hosting_client_address(const tide_hosting_client *client);
// Once accepted, this endpoint is handed to tide_client/tide_session. Closing
// it detaches the endpoint; destroy the hosting client after the session.
tide_transport tide_hosting_client_transport(tide_hosting_client *client);
