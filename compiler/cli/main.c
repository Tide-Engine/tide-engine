// tide: builds and runs Tide games, and keeps itself up to date.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asset_sizes.h"
#include "build.h"
#include "deploy.h"
#include "editors.h"
#include "install.h"
#include "help.h"
#include "lexer.h"
#include "packages.h"
#include "packages_cmd.h"
#include "publish.h"
#include "sys.h"
#include "telemetry.h"
#include "toolchain.h"
#include "graph.h"
#include "upgrade.h"
#include "versions.h"

#ifdef TIDE_EMBEDDED_CLANG
#include "cc.h"
#endif

#ifndef TIDE_VERSION
#define TIDE_VERSION "0.0.0-dev"
#endif

// The installation: tide is in <root>/bin.
static char *install_root(void)
{
    char *bin = sys_exe_dir();
    char *root = path_dir(bin);
    free(bin);
    return root;
}

// `tide graph <file.tide>... [--replace]`, `tide graph <file.tide> -o <file.tidegraph>` and
// `tide graph --text <file.tidegraph>...`: .tide files made graphs, and graphs' Tide (notes/visual-scripting.md)
static int graph_command(const int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[2], "--schema") == 0) { // What graph editors read of every kind of node (graph_schema.json)
        size_t len;
        const char *schema = graph_schema_text(&len);
        graph_binary_stdout();
        fwrite(schema, 1, len, stdout);
        return 0;
    }
    bool text = false, replace = false;
    const char *out = NULL;
    int files = 0;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--text") == 0) text = true;
        else if (strcmp(argv[i], "--replace") == 0) replace = true;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out = argv[++i];
        else if (argv[i][0] == '-') {
            fprintf(stderr, "tide: graph doesn't take '%s'; see `tide help graph`\n", argv[i]);
            return 2;
        } else files++;
    }
    if (!files || (out && (files != 1 || text || replace))) {
        fprintf(stderr, "tide: graph takes .tide files to make graphs of (or one, with -o and where to write it), or "
                        "--text and .tidegraph files to print as Tide; see `tide help graph`\n");
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        if (argv[i][0] == '-') {
            if (strcmp(argv[i], "-o") == 0) i++;
            continue;
        }
        const char *path = argv[i];
        diag_reset();
        sb result = {0};
        if (text) {
            if (!graph_is_path(path)) {
                fprintf(stderr, "tide: '%s' isn't a graph: --text prints a .tidegraph file as Tide\n", path);
                return 2;
            }
            if (!graph_text_of(path, &result)) return 1;
            graph_binary_stdout();
            if (result.data) fputs(result.data, stdout);
            continue;
        }
        const size_t n = strlen(path);
        if (n < 5 || strcmp(path + n - 5, ".tide") != 0) {
            fprintf(stderr, "tide: '%s' isn't a .tide file; graph makes a .tidegraph of one\n", path);
            return 2;
        }
        const char *why = NULL;
        if (!graph_from_tide(path, &result, &why)) {
            fprintf(stderr, "tide: %s can't be made a graph: %s\n", path, why ? why : "see above");
            return 1;
        }
        sb target = {0};
        if (out) sb_put(&target, out);
        else sb_printf(&target, "%.*s.tidegraph", (int)(n - 5), path);
        FILE *f = fopen(target.data, "wb");
        if (!f || fwrite(result.data, 1, result.len, f) != result.len || fclose(f) != 0) {
            fprintf(stderr, "tide: can't write %s; check the folder exists and can be written\n", target.data);
            return 1;
        }
        if (replace && remove(path) != 0) {
            fprintf(stderr, "tide: wrote %s, and can't remove %s: remove it, or the game has both\n", target.data, path);
            return 1;
        }
        if (replace) printf("tide: %s is now %s\n", path, target.data);
        else printf("tide: wrote %s; the game now has both it and %s, so remove one\n", target.data, path);
    }
    return 0;
}

static int version(const char *root)
{
    printf("tide %s (%s)\ninstalled in %s\n", TIDE_VERSION, tide_channel(root), root);
    if (!tide_installation_whole(root, TIDE_VERSION)) {
        printf("the installation isn't whole (an upgrade of it stopped partway): run `tide upgrade`\n");
    }
#ifdef TIDE_EMBEDDED_CLANG
    printf("clang:   built in (LLVM %s)\n", TIDE_LLVM_VERSION);
#else
    char *clang = find_clang();
    char *web_clang = find_web_clang();
    char *wasm_ld = web_clang ? find_wasm_ld(web_clang) : NULL;
    printf("clang:   %s\n", clang ? clang : "not found (tide needs it to build games)");
    if (web_clang && clang && strcmp(web_clang, clang) != 0) printf("web:     %s\n", web_clang);
    printf("wasm-ld: %s\n", wasm_ld ? wasm_ld : "not found (needed for --web)");
#endif
    return 0;
}

// The folder a package command works on, from `folder` (absolute, malloc'd): it, or in a Unity project the Assets
// folder it's in, which is the game there (packages.h).
static char *command_folder(char *folder)
{
    char *unity = packages_unity_game(folder);
    if (!unity) return folder;
    free(folder);
    const size_t n = strlen(unity);
    if (n > 1 && unity[n - 1] == '/') unity[n - 1] = '\0'; // As path_absolute gives a folder
    return unity;
}

// A delegated command records its own usage data with its selected version.
static bool selected_pin;
static int use_pinned(const char *folder, int argc, char **argv)
{
    const int code = tide_use_pinned(folder, argc, argv, TIDE_VERSION);
    if (code >= 0) selected_pin = true;
    return code;
}

// Discover the folder without interpreting version-specific option values.
// After an unknown option its arity is unknowable: keep the folder already
// found (or "."). Put an explicit folder before newer options.
static const char *dispatch_folder(int argc, char **argv)
{
    const char *folder = ".";
    const char *one[] = {
        "--port", "--max-matches", "--max-connections", "--shards", "--shard-width",
        "--shard-most", "--shard-journal", "--join", "--connect", "--data-dir",
        "--profile", "--profile-warmup", "--capture", "--capture-audio", "--record",
        "--script", "--microphone", "--interactive", "--frames", "--scale", "--frame-rate",
        "--latency", "--jitter", "--loss", "--players", "--seed", "--define",
        "--scene", "--title", "-o", "--assets", "--report", "--measured", "--from",
        "--record-match", "--replay-match", "--record-matches", "--replay-side", "--replay-player"
    };
    const char *zero[] = {
        "--server", "--strip-server-assets", "--strip-assets", "--asset-sizes", "--anonymous", "--udp-only",
        "--shard-verify", "--shard-seal", "--shard-upgrade",
        "--no-open", "--release", "--distribution", "--dev", "--no-dev", "--web", "--single-file",
        "--android", "--ios", "--stats", "--debug-views", "--ticks-alongside", "--paced", "--force"
    };
    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-') { folder = a; continue; }
        int values = -1;
        for (size_t j = 0; j < sizeof one / sizeof *one; j++)
            if (strcmp(a, one[j]) == 0) values = 1;
        for (size_t j = 0; j < sizeof zero / sizeof *zero; j++)
            if (strcmp(a, zero[j]) == 0) values = 0;
        if (strcmp(a, "--size") == 0) values = 2;
        if (strcmp(a, "--insets") == 0) values = 4;
        if (strncmp(a, "-O", 2) == 0) values = 0;
        if (strcmp(a, "--host") == 0)
            values = i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9' ? 1 : 0;
        if (values < 0 || values > argc - i - 1) break;
        i += values;
    }
    return folder;
}

static int command_main(const int argc, char **argv)
{
    if (argc < 2) {
        tide_help(0, NULL, TIDE_VERSION);
        return 2;
    }
    const char *command = argv[1];
    if (strcmp(command, "help") == 0 || strcmp(command, "--help") == 0 || strcmp(command, "-h") == 0)
        return tide_help(argc - 2, (const char *const *)argv + 2, TIDE_VERSION);
    if (argc == 3 && (strcmp(argv[2], "--help") == 0 || strcmp(argv[2], "-h") == 0))
        return tide_help(1, &command, TIDE_VERSION);
    char *root = install_root();
    if (strcmp(command, "ide") == 0) {
        const int result = tide_ide(root, argc - 2, (const char *const *)argv + 2);
        free(root);
        return result;
    }
    if (strcmp(command, "telemetry") == 0) {
        const int result = tide_telemetry(root, argc - 2, (const char *const *)argv + 2, TIDE_VERSION);
        free(root);
        return result;
    }
    // The packages that come with tide are sources of the installation, like the engine's
    char *builtin = path_join(root, "src/packages");
    packages_set_builtin_folder(builtin);
    free(builtin);
    tide_cleanup(root);

    if (strcmp(command, "version") == 0 || strcmp(command, "--version") == 0) return version(root);

    if (strcmp(command, "editors") == 0) {
        bool only_updates = false;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--update") == 0) only_updates = true; // Used by tide upgrade
            else {
                fprintf(stderr, "tide: editors doesn't take '%s'; see `tide help editors`\n", argv[i]);
                return 2;
            }
        }
        return tide_editors(root, only_updates);
    }

    if (strcmp(command, "add") == 0) {
        if (argc != 3 || argv[2][0] == '-') {
            fprintf(stderr, "tide: add takes a package: `tide add github.com/owner/repo`, a folder, or the name of one that "
                            "comes with tide\n");
            return 2;
        }
        char *folder = command_folder(path_absolute("."));
        const int selected = use_pinned(folder, argc, argv);
        if (selected >= 0) return selected;
        return tide_add(folder, argv[2]);
    }

    if (strcmp(command, "update") == 0) {
        for (int i = 2; i < argc; i++) {
            if (argv[i][0] != '-') continue;
            fprintf(stderr, "tide: update doesn't take '%s'; it takes the names of packages, or none for all\n", argv[i]);
            return 2;
        }
        char *folder = command_folder(path_absolute("."));
        const int selected = use_pinned(folder, argc, argv);
        if (selected >= 0) return selected;
        return tide_update(folder, (const char *const *)argv + 2, argc - 2);
    }

    if (strcmp(command, "pin") == 0) {
        if (argc > 3 || (argc == 3 && argv[2][0] == '-')) {
            fprintf(stderr, "tide: pin takes the version to pin, or none for this tide's, like `tide pin 0.5.0`\n");
            return 2;
        }
        char *folder = command_folder(path_absolute("."));
        return tide_pin(folder, argc == 3 ? argv[2] : NULL);
    }

    if (strcmp(command, "eject") == 0) {
        if (argc != 3 || argv[2][0] == '-') {
            fprintf(stderr, "tide: eject takes the name of one of the game's packages, like `tide eject rooms`\n");
            return 2;
        }
        char *folder = command_folder(path_absolute("."));
        const int selected = use_pinned(folder, argc, argv);
        if (selected >= 0) return selected;
        return tide_eject(folder, argv[2]);
    }

    if (strcmp(command, "fetch") == 0 || strcmp(command, "publish") == 0) {
        if (argc > 3 || (argc == 3 && argv[2][0] == '-')) {
            fprintf(stderr, "tide: %s takes the game's folder, or none for this one\n", command);
            return 2;
        }
        char *folder = command_folder(path_absolute(argc == 3 ? argv[2] : "."));
        const int selected = use_pinned(folder, argc, argv);
        if (selected >= 0) return selected;
        return command[0] == 'f' ? tide_fetch(folder) : tide_publish(folder);
    }

    if (strcmp(command, "graph") == 0) return graph_command(argc, argv);

    if (strcmp(command, "upgrade") == 0) {
        const char *channel = NULL;
        const char *exact = NULL;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--nightly") == 0) channel = "nightly";
            else if (strcmp(argv[i], "--stable") == 0) channel = "stable";
            else if (strcmp(argv[i], "--version") == 0 && i + 1 < argc) exact = argv[++i];
            else {
                if (strcmp(argv[i], "--version") == 0)
                    fputs("tide: --version takes the release to install, like `tide upgrade --version 0.5.0`\n", stderr);
                else fprintf(stderr, "tide: upgrade doesn't take '%s'; see `tide help upgrade`\n", argv[i]);
                return 2;
            }
        }
        return tide_upgrade(root, channel, exact);
    }

    if (strcmp(command, "deploy") == 0 || strcmp(command, "login") == 0 || strcmp(command, "logout") == 0)
        return tide_hosting_command(root, argc, argv);
    const bool run = strcmp(command, "run") == 0;
    const bool build = strcmp(command, "build") == 0;
    const bool unity = strcmp(command, "unity") == 0;
    const bool shaders = strcmp(command, "shaders") == 0;
    const bool schedule = strcmp(command, "schedule") == 0 || shaders;
    bool once = false; // unity --once
    if (!run && !build && !unity && !schedule) {
        fprintf(stderr, "tide: unknown command '%s'\n", command);
        fprintf(stderr, "  = note: see `tide help` for commands\n");
        return 2;
    }

    if (!unity) {
        const int selected = use_pinned(dispatch_folder(argc, argv), argc, argv);
        if (selected >= 0) return selected;
    }

    // There can be no more symbols than arguments, with room for DEBUG too.
    // Keep these outside the compiler's arena: a watched run resets it at every build.
    const char **defines = malloc((size_t)argc * sizeof *defines);
    if (!defines) abort();
    build_options opts = {.folder = ".", .defines = defines};
    int dev = -1; // --dev (1) or --no-dev (0); the default is the command's (opts.dev)
    asset_sizes sizes = {0}; // --asset-sizes'
    // What the game's own command line takes (tide/run.h), which run passes on: --host [port], --join <code> or
    // --connect <address>, the window's size, its matches' seed, its data directory, a sharded game's regions, a
    // network made worse, profiling, and a run with no window. There is room for every option once, and
    // --latency, --jitter and --loss can say several players' too
    const char *game_args[128] = {NULL};
    int game_arg_count = 0;
    bool open_page = true; // run --web opens the page in a browser
    bool headless = false; // --capture, --capture-audio, --record, --frames, --microphone, --script or --interactive: no window
    bool players = false;  // --players: several players, which only such a run has
    bool sized = false;
    bool data_directory = false;
    bool server_args = false;
    bool profile = false, profile_warmup = false, profile_bounded = false;
    bool from = false; // --from: the match starts from a checkpoint
    // --record-match or --record-matches, the first of them, and --replay-match: a match kept in a file, and run again
    bool records = false, record_one = false, replays = false, replays_shown = false;
    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        const int left = argc - i - 1; // Arguments after this one
        if (run && game_arg_count > 124) { // Room for the longest of them yet, --size's 3, and the NULL after them
            fprintf(stderr, "tide: run takes each of its options once\n");
            free(defines);
            return 2;
        }
        if (strcmp(a, "--server") == 0) {
            opts.server = true;
        } else if (strcmp(a, "--strip-server-assets") == 0) {
            opts.server = opts.server_strip_assets = true;
        } else if (build && strcmp(a, "--strip-assets") == 0) {
            opts.strip_assets = true;
        } else if (build && strcmp(a, "--asset-sizes") == 0) {
            opts.asset_sizes = &sizes;
        } else if (run && (strcmp(a, "--anonymous") == 0 || strcmp(a, "--udp-only") == 0 || strcmp(a, "--shard-verify") == 0
                          || strcmp(a, "--shard-seal") == 0 || strcmp(a, "--shard-upgrade") == 0)) {
            server_args = true;
            game_args[game_arg_count++] = a;
        } else if (run && (strcmp(a, "--port") == 0 || strcmp(a, "--max-matches") == 0
                          || strcmp(a, "--max-connections") == 0) && left >= 1) {
            server_args = true;
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && (strcmp(a, "--shards") == 0 || strcmp(a, "--shard-width") == 0 || strcmp(a, "--shard-most") == 0)
                   && left >= 1) {
            // A sharded game's regions, for the game's own command line or its server; --shard-most splits a server's
            server_args |= strcmp(a, "--shard-most") == 0;
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && strcmp(a, "--shard-journal") == 0) {
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-') {
                fprintf(stderr, "tide: --shard-journal takes the folder a sharded server keeps its world in, like "
                                "`--shard-journal world`\n");
                free(defines);
                return 2;
            }
            server_args = true; // The server runs in its own folder: the folder is where the command says, from here
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = path_absolute(argv[++i]);
        } else if (run && (strcmp(a, "--record-match") == 0 || strcmp(a, "--replay-match") == 0 || strcmp(a, "--record-matches") == 0)) {
            const bool folder = a[14] != 0, replay = a[4] == 'p';
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-' || (replay ? replays : records)) {
                fprintf(stderr, folder ? "tide: --record-matches takes the folder a server keeps its matches' recordings in, like "
                                         "`--server --record-matches recordings`\n"
                                : replay ? "tide: --replay-match takes one recording to run again, like `--replay-match match.recording`\n"
                                         : "tide: --record-match takes one file to keep the match in as it runs, like "
                                           "`--record-match match.recording`\n");
                free(defines);
                return 2;
            }
            // The game runs in its own folder: the file is where the command says, from here
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = path_absolute(argv[++i]);
            if (replay) replays = headless = true; // No window, and it ends by itself
            else records = true;
            server_args |= folder;
            record_one |= !folder && !replay;
        } else if (run && (strcmp(a, "--replay-side") == 0 || strcmp(a, "--replay-player") == 0)) {
            // Whose side --replay-match shows a recording from: a player's number, or the file their machine kept
            const bool side = a[9] == 's';
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-') {
                fputs(side ? "tide: --replay-side takes a player's side of the match, the file kept beside its recording, like "
                             "`--replay-side match-2.side`\n"
                           : "tide: --replay-player takes the player whose side the recording is shown from, like "
                             "`--replay-player 2`\n", stderr);
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count] = side ? path_absolute(argv[i + 1]) : argv[i + 1];
            game_arg_count++;
            i++;
            replays_shown = true;
        } else if (run && strcmp(a, "--from") == 0) {
            // The game says what's wrong with a name
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-' || from) {
                fputs("tide: --from takes one checkpoint's name, from the project's checkpoints folder, like `--from boss-fight`\n", stderr);
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
            from = true;
        } else if (run && strcmp(a, "--force") == 0) {
            game_args[game_arg_count++] = a;
        } else if (run && strcmp(a, "--host") == 0) {
            game_args[game_arg_count++] = a;
            if (left >= 1 && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') game_args[game_arg_count++] = argv[++i];
        } else if (run && (strcmp(a, "--join") == 0 || strcmp(a, "--connect") == 0) && left >= 1) {
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && strcmp(a, "--data-dir") == 0) {
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-') {
                fprintf(stderr, "tide: --data-dir takes a nonempty save directory, like `--data-dir test-saves`; use ./-name for a folder starting with '-'\n");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = path_absolute(argv[++i]);
            data_directory = true;
        } else if (run && strcmp(a, "--profile") == 0) {
            if (left < 1 || !argv[i + 1][0] || argv[i + 1][0] == '-' || profile) {
                fputs("tide: --profile takes one nonempty report path, like `--profile profile.json`\n", stderr);
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = path_absolute(argv[++i]);
            profile = true;
        } else if (run && strcmp(a, "--profile-warmup") == 0) {
            const char *number = left >= 1 ? argv[i + 1] : "";
            const char *c = number;
            uint64_t value = 0;
            for (; *c >= '0' && *c <= '9' && value <= 1000000000u; c++) value = value * 10u + (uint64_t)(*c - '0');
            if (profile_warmup || c == number || *c || value > 1000000000u) {
                fputs("tide: --profile-warmup takes one whole number from 0 to 1000000000, like `--profile-warmup 60`\n", stderr);
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
            profile_warmup = true;
        } else if (run && (strcmp(a, "--capture") == 0 || strcmp(a, "--capture-audio") == 0 || strcmp(a, "--record") == 0 ||
                           strcmp(a, "--script") == 0 || strcmp(a, "--microphone") == 0 || strcmp(a, "--interactive") == 0)) {
            if (left < 1) {
                const char *like = "--capture menu.png";
                if (a[2] == 'r') like = "--record run.gif";
                else if (a[2] == 's') like = "--script play.txt";
                else if (a[2] == 'm') like = "--microphone voice.wav";
                else if (a[2] == 'i') like = "--interactive play.txt";
                else if (a[9]) like = "--capture-audio run.wav"; // What's after --capture
                fprintf(stderr, "tide: %s takes a file, like `%s`\n", a, like);
                free(defines);
                return 2;
            }
            // The game runs in its own folder: the file is where the command says, from here
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = path_absolute(argv[++i]);
            headless = true;
            if (strcmp(a, "--script") == 0 || strcmp(a, "--interactive") == 0) profile_bounded = true;
        } else if (run && (strcmp(a, "--frames") == 0 || strcmp(a, "--scale") == 0)) {
            if (left < 1) {
                fprintf(stderr, "tide: %s takes a number, like `%s`\n", a, a[2] == 'f' ? "--frames 300" : "--scale 2");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
            if (a[2] == 'f') headless = profile_bounded = true;
        } else if (run && strcmp(a, "--frame-rate") == 0) {
            // The game says what's wrong with a value
            if (left < 1) {
                fputs("tide: --frame-rate takes how many frames a second a run with no window makes up, like `--frame-rate 144`\n", stderr);
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && (strcmp(a, "--ticks-alongside") == 0 || strcmp(a, "--paced") == 0)) {
            game_args[game_arg_count++] = a;
        } else if (run && (strcmp(a, "--latency") == 0 || strcmp(a, "--jitter") == 0 || strcmp(a, "--loss") == 0)) {
            // The game says what's wrong with a value: a player's (2:120) needs its --players
            if (left < 1) {
                fprintf(stderr, "tide: %s takes %s\n", a,
                        a[3] == 'a' ? "how many milliseconds a datagram takes each way, like `--latency 80`"
                        : a[2] == 'j' ? "up to how many milliseconds more a datagram takes, like `--jitter 20`"
                                      : "the share of datagrams lost, in percent, like `--loss 5`");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && strcmp(a, "--players") == 0) {
            if (left < 1) {
                fprintf(stderr, "tide: --players takes how many players the run has, like `--players 2`\n");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
            players = true;
        } else if (run && strcmp(a, "--insets") == 0) {
            // The game says what's wrong with a value
            if (left < 4) {
                fprintf(stderr, "tide: --insets takes how far in a phone's notch and corners reach from the left, top, "
                                "right and bottom, like `--insets 44 0 44 21`\n");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            for (int edge = 0; edge < 4; edge++) game_args[game_arg_count++] = argv[++i];
        } else if (run && strcmp(a, "--size") == 0) {
            if (left < 2) {
                fprintf(stderr, "tide: --size takes the window's width and height, like `--size 1280 720`\n");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
            game_args[game_arg_count++] = argv[++i];
            sized = true;
        } else if (run && strcmp(a, "--seed") == 0) {
            // Said before anything is built: the game would refuse it too
            const char *seed = left >= 1 ? argv[i + 1] : "";
            uint64_t value = 0;
            const char *c = seed;
            for (; *c >= '0' && *c <= '9' && value <= 2147483647u; c++) value = value * 10u + (uint64_t)(*c - '0');
            if (c == seed || *c || value > 2147483647u) {
                fprintf(stderr, "tide: --seed takes the seed of the matches the game starts, a whole number from 0 to 2147483647, "
                                "like `--seed 7`\n");
                free(defines);
                return 2;
            }
            game_args[game_arg_count++] = a;
            game_args[game_arg_count++] = argv[++i];
        } else if (run && strcmp(a, "--no-open") == 0) open_page = false;
        else if (strcmp(a, "--release") == 0) opts.release = true;
        else if (strcmp(a, "--dev") == 0) dev = 1;
        else if (run && strcmp(a, "--no-dev") == 0) dev = 0;
        else if (strcmp(a, "--distribution") == 0) opts.distribution = opts.release = true;
        else if (strncmp(a, "-O", 2) == 0) {
            if (strlen(a) != 3 || a[2] < '0' || a[2] > '3' || opts.optimization) {
                fputs("tide: choose one optimization level: -O0, -O1, -O2 or -O3; deterministic math stays enabled\n", stderr);
                free(defines);
                return 2;
            }
            opts.optimization = a;
        } else if (strcmp(a, "--web") == 0) opts.web = true;
        else if (build && strcmp(a, "--single-file") == 0) opts.single_file = true;
        else if (strcmp(a, "--android") == 0) opts.android = true;
        else if (unity && strcmp(a, "--ios") == 0) opts.ios = true;
        else if (strcmp(a, "--stats") == 0) opts.stats = true;
        else if (strcmp(a, "--debug-views") == 0) opts.debug_views = true;
        else if (strcmp(a, "--define") == 0) {
            const char *name = left >= 1 ? argv[++i] : "";
            if (!lex_define_ok(name)) {
                fprintf(stderr, "tide: --define takes a symbol for the game's #if lines, like `--define FAST`, or one with a value "
                                "its code reads with define(NAME, default), like `--define ARMY_SIDE=500`%s\n",
                        strncmp(name, "TIDE_", 5) == 0 || strncmp(name, "PACKAGE_", 8) == 0
                            ? ": TIDE_ and PACKAGE_ prefixes are reserved by Tide; choose a different symbol"
                            : "");
                free(defines);
                return 2;
            }
            // A name said again says its value again: the later one, once, so C's -D says it once too
            const int length = lex_define_name_length(name);
            int same = 0;
            while (same < opts.define_count && !(lex_define_name_length(defines[same]) == length && strncmp(defines[same], name, (size_t)length) == 0)) same++;
            if (same < opts.define_count) defines[same] = name;
            else defines[opts.define_count++] = name;
        } else if ((build || run) && strcmp(a, "--scene") == 0) {
            if (!left || !argv[i + 1][0] || argv[i + 1][0] == '-' || opts.scene) {
                fputs("tide: --scene takes one qualified prefab or scene name, like --scene Levels.Start\n", stderr);
                free(defines);
                return 2;
            }
            opts.scene = argv[++i];
        } else if (strcmp(a, "--title") == 0 && i + 1 < argc) opts.title = argv[++i];
        else if (strcmp(a, "-o") == 0 && i + 1 < argc && (build || unity)) opts.output = argv[++i];
        else if (build && strcmp(a, "--report") == 0) {
            if (!left || !argv[i + 1][0] || argv[i + 1][0] == '-' || opts.report) {
                fputs("tide: --report takes one file for the build's report, like `--report build.json` or `--report build.txt`\n", stderr);
                free(defines);
                return 2;
            }
            opts.report = path_absolute(argv[++i]);
        }
        else if (unity && strcmp(a, "--once") == 0) once = true;
        else if (unity && strcmp(a, "--notified") == 0) opts.notified = true;
        else if (unity && strcmp(a, "--declarations") == 0) opts.declarations = once = true;
        else if ((unity || build || run || schedule) && strcmp(a, "--assets") == 0 && i + 1 < argc) opts.unity_assets = argv[++i];
        else if (schedule && !shaders && strcmp(a, "--measured") == 0 && i + 1 < argc) opts.measured = path_absolute(argv[++i]);
        else if (a[0] != '-') opts.folder = a;
        else {
            // Recognized options with no value used to look like unknown options.
            const char *example = NULL;
            if (!left) {
                if (strcmp(a, "--title") == 0) example = "--title \"My Game\"";
                else if (strcmp(a, "--assets") == 0) example = "--assets Assets";
                else if ((build || unity) && strcmp(a, "-o") == 0) example = "-o output/game";
                else if (run && strcmp(a, "--join") == 0) example = "--join K7QF2M";
                else if (run && strcmp(a, "--connect") == 0) example = "--connect 127.0.0.1:7777";
                else if (run && strcmp(a, "--port") == 0) example = "--port 7777";
                else if (run && strcmp(a, "--max-matches") == 0) example = "--max-matches 64";
                else if (run && strcmp(a, "--max-connections") == 0) example = "--max-connections 256";
                else if (run && strcmp(a, "--shards") == 0) example = "--shards 4";
                else if (run && strcmp(a, "--shard-width") == 0) example = "--shard-width 100";
                else if (run && strcmp(a, "--shard-most") == 0) example = "--shard-most 1000";
            }
            if (example) fprintf(stderr, "tide: %s needs a value, like `%s`; see `tide help %s`\n", a, example, a);
            else fprintf(stderr, "tide: %s doesn't take '%s'; see `tide help %s`\n", command, a, command);
            free(defines);
            return 2;
        }
    }

    // Whoever runs a game with --stats wants to read them: they start open. What a build shows its players
    // starts as one line.
    opts.stats_open = run && opts.stats;
    // `dev` declarations: in what tide run builds, as a game is worked on, unless it says otherwise
    opts.dev = dev >= 0 ? dev == 1 : run && !opts.distribution;
    // Interactive runs reload as files change. Runs with no window end once.
    opts.watch = (run && !headless && !opts.server) || (unity && !once && !opts.web && !opts.android && !opts.ios); // A player's build: once
    opts.unity = unity;
    if (unity && (!opts.output || opts.server)) {
        fprintf(stderr, opts.output ? "tide: unity builds for the Unity editor on this machine, a WebGL player with --web, an Android one with --android or an iOS one with --ios: not with --server\n"
                                    : "tide: unity takes where to build, like `tide unity -o Library/Tide`\n");
        free(defines);
        return 2;
    }
    // DEBUG is every build's but --release's, unless the command line said it already: --define DEBUG=3 keeps its value
    bool debug_said = false;
    for (int i = 0; i < opts.define_count; i++) {
        debug_said |= lex_define_name_length(defines[i]) == 5 && strncmp(defines[i], "DEBUG", 5) == 0;
    }
    if (!opts.release && !debug_said) defines[opts.define_count++] = "DEBUG";
    // The game's tide.packages reads them too: its #if lines say which packages this build has
    packages_set_symbols(defines, opts.define_count);
    if (server_args && !opts.server) {
        fputs("tide: --anonymous, --udp-only, --port, --record-matches, --shard-most, --shard-journal (with --shard-verify, "
              "--shard-seal and --shard-upgrade) and server capacity options require --server\n", stderr);
        free(defines);
        return 2;
    }
    if (opts.server && record_one) {
        fputs("tide: a server keeps each of its matches in a file of a folder: `--server --record-matches <folder>`, not "
              "--record-match <file>\n", stderr);
        free(defines);
        return 2;
    }
    if (replays_shown && !replays) {
        fputs("tide: --replay-player and --replay-side say whose side a recording is shown from: they go with "
              "`--replay-match <file>`\n", stderr);
        free(defines);
        return 2;
    }
    if ((records || replays) && (opts.web || opts.android)) {
        fputs("tide: --record-match, --record-matches and --replay-match keep and read files on this machine: not with --web "
              "or --android\n", stderr);
        free(defines);
        return 2;
    }
    if (opts.server) {
        for (int i = 0; i < game_arg_count; i++) {
            const char *a = game_args[i];
            if (a[0] != '-') continue;
            if (strcmp(a, "--anonymous") == 0 || strcmp(a, "--udp-only") == 0 || strcmp(a, "--shard-verify") == 0
                || strcmp(a, "--shard-seal") == 0 || strcmp(a, "--shard-upgrade") == 0) continue;
            if (strcmp(a, "--port") == 0 || strcmp(a, "--max-matches") == 0
                || strcmp(a, "--max-connections") == 0 || strcmp(a, "--frames") == 0 || strcmp(a, "--shards") == 0
                || strcmp(a, "--shard-width") == 0 || strcmp(a, "--shard-most") == 0 || strcmp(a, "--shard-journal") == 0
                || strcmp(a, "--record-matches") == 0 || strcmp(a, "--replay-match") == 0) { i++; continue; }
            fprintf(stderr, "tide: --server does not take %s; remove it or omit --server to run a player\n", a);
            free(defines);
            return 2;
        }
    }
    if (opts.server && (opts.web || opts.android || opts.stats || opts.debug_views || sized || players)) {
        fputs("tide: --server is a native headless build; omit --web, --android, --stats, --debug-views, --size and --players\n", stderr);
        free(defines);
        return 2;
    }
    if (opts.single_file && !opts.web) {
        fputs("tide: --single-file is for a web page: add --web\n", stderr);
        free(defines);
        return 2;
    }
    if (opts.ios && (opts.web || opts.android)) {
        fputs("tide: a Unity player's build is for one system; use only one of --web, --android and --ios\n", stderr);
        free(defines);
        return 2;
    }
    if (opts.web && opts.android) {
        fprintf(stderr, "tide: a build is for the web or for Android, not both at once; use only --web or --android\n");
        free(defines);
        return 2;
    }
    if (profile_warmup && !profile) {
        fputs("tide: --profile-warmup requires --profile <report.json>\n", stderr);
        free(defines);
        return 2;
    }
    if (profile && (opts.web || opts.android)) {
        fputs("tide: --profile captures a native desktop run, not --web or --android\n", stderr);
        free(defines);
        return 2;
    }
    if (profile && !profile_bounded) {
        fputs("tide: --profile needs --frames <n>, --script <file> or --interactive <replay.txt> to end the capture\n", stderr);
        free(defines);
        return 2;
    }
    if (players && !headless) {
        // Said before anything is built: the game would refuse it too
        fprintf(stderr, "tide: --players is for a run with no window: with --capture, --frames or --script\n");
        free(defines);
        return 2;
    }
    if ((headless || sized) && (opts.web || opts.android)) {
        fprintf(stderr, "tide: %s on this machine: not with --web or --android\n",
                headless ? "--capture, --frames and --script run the game with no window," : "--size is for a window");
        free(defines);
        return 2;
    }
    if (data_directory && (opts.web || opts.android)) {
        fprintf(stderr, "tide: --data-dir overrides native desktop saves, not web or Android storage\n");
        free(defines);
        return 2;
    }
    if (run && sys_hidden()) {
        // Nobody watches: the game shows no window, so its run has to end by itself, and no browser opens
        if (!headless && !opts.web && !opts.android) {
            fprintf(stderr, "tide: TIDE_HIDDEN is set, so the game shows no window, and nothing else would end its run: give run "
                            "--frames <n> (and --capture <file.png> for a picture of the last one), or --script <file>\n");
            free(defines);
            return 2;
        }
        open_page = false;
    }
    if (from && (dev == 0 || opts.distribution || opts.server)) {
        fputs("tide: --from starts a dev build's match from a checkpoint: leave out --no-dev, --distribution and --server\n", stderr);
        free(defines);
        return 2;
    }
    // A player's run keeps its checkpoints in the project's `checkpoints` folder, where they can be shared
    char *checkpoints = NULL;
    if (run && !opts.server && !opts.android && !opts.web) { // A page's go through tide run --web (answer_checkpoint)
        if (game_arg_count > 125) {
            fputs("tide: run takes each of its options once\n", stderr);
            free(defines);
            return 2;
        }
        char *project = path_absolute(opts.folder);
        checkpoints = path_join(project, "checkpoints");
        free(project);
        game_args[game_arg_count++] = "--checkpoints";
        game_args[game_arg_count++] = checkpoints;
    }
    // A run ends with its game. Do the occasional update check before it
    // starts, so the network can't keep tide alive after the window closes.
    if (run) tide_check_for_update(root);
    int code = 0;
    if (schedule) {
        code = tide_schedule(&opts, shaders) ? 0 : 1;
    } else if (run && opts.android) {
        code = tide_run_android(root, &opts, game_args);
    } else if (run && !opts.web) {
        code = opts.watch ? tide_run_reloading(root, &opts, game_args) : tide_run_native(root, &opts, game_args);
    } else if (run) {
        code = tide_run_web(root, &opts, open_page, game_args);
    } else if (unity) {
        code = tide_unity(root, &opts);
    } else {
        char *program = tide_build(root, &opts);
        if (!program) code = 1;
        else {
            asset_sizes_print(stdout, &sizes);
            printf("Built %s\n", program);
        }
        asset_sizes_free(&sizes);
    }
    if (!run && !unity) tide_check_for_update(root);
    free(checkpoints);
    free(defines);
    return code;
}

int main(const int argc, char **argv)
{
#ifdef TIDE_EMBEDDED_CLANG
    // tide is its own C compiler: `tide cc` is clang, which runs itself again
    // as `tide -cc1` when it compiles in another process.
    if (argc > 1 && (strcmp(argv[1], "cc") == 0 || strcmp(argv[1], "-cc1") == 0)) {
        return tide_cc(argc, (const char **)argv);
    }
#endif
    // Usage data waiting to be sent, by a tide started for it alone (telemetry.c)
    if (argc == 2 && strcmp(argv[1], "_telemetry-send") == 0) {
        char *root = install_root();
        const int result = tide_telemetry_send(root, TIDE_VERSION);
        free(root);
        return result;
    }
    const int64_t start = sys_now_ms();
    const int code = command_main(argc, argv);
    char *root = install_root();
    if (!selected_pin) tide_telemetry_record(root, argc, (const char *const *)argv, code, sys_now_ms() - start, TIDE_VERSION);
    free(root);
    return code;
}
