# Benchmarks: games that stress the engine, played by bots on one machine.
# `bench_<name> --help` lists a run's options.
# Tests run each one --quick, and fail when a world goes wrong, a bot can't
# join, or the match ends with another hash than every platform agrees on.
add_library(tide_bench STATIC bench.c)
target_include_directories(tide_bench PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(tide_bench PUBLIC tide tide_platform) # tide_platform_jobs
# --save adds a run's results to results/<name>.jsonl, in the repo, to compare
# with later (node bench/compare.mjs).
target_compile_definitions(tide_bench PRIVATE TIDE_BENCH_RESULTS="${CMAKE_CURRENT_SOURCE_DIR}/results")

tide_add_game(bench_sand SOURCES sand/sand.tide NAME sand HOST sand/main.c)
target_link_libraries(bench_sand PRIVATE tide_bench)
add_test(NAME bench_sand COMMAND bench_sand --quick --expect 0x8ea2658e690fbdc9)
# Sand to play, with its views and the mouse: `sand` in a window, sand.html on
# the web, which the docs site shows (docs/guide/sand.md).
tide_add_game(sand SOURCES sand/sand.tide sand/play.tide TITLE "Tide sand" STATS)

tide_add_game(bench_gallery SOURCES gallery/gallery.tide NAME gallery HOST gallery/main.c)
target_link_libraries(bench_gallery PRIVATE tide_bench)
add_test(NAME bench_gallery COMMAND bench_gallery --quick --expect 0xd0304007a99fed1b)

# An endless world of blocks in dimensions: chunks made around players, each
# machine sent its own, and gone once nobody's near, and far regions of what
# players built farther off (notes/voxels.md). A quick run checks the far
# regions against the chunks, and each chunk's audience against the players'
# boxes, every second (--audit) and fails on what's wrong. It spawns 8 chunks
# a dimension a tick, and has 64 that are there take or lose a player, so its
# boxes are asked for, joined and left over several ticks.
tide_add_game(bench_voxels SOURCES voxels/voxels.tide NAME voxels HOST voxels/main.c)
target_link_libraries(bench_voxels PRIVATE tide_bench)
add_test(NAME bench_voxels COMMAND bench_voxels --quick --expect 0x91b6ad70bc0e38a8)
# The store keeping the far regions' saves and none of the chunks', as a server that stopped before it saved them:
# a region that comes back with columns its chunks no longer have puts them right as those chunks are made
add_test(NAME bench_voxels_forgets COMMAND bench_voxels --quick --forget 1 --expect 0x9e4be6e5d1ba4b79)
# Chunks a player has 9 each way, more than their one far region each way holds: they have the regions that do.
# Its boxes (1,083 chunks) are asked for at the full run's 1,024 a tick, so each is whole between hops
add_test(NAME bench_voxels_wide COMMAND bench_voxels --quick --near 9 --far 1 --ask 1024 --expect 0xe5a6263d6f3f5834)
# A whole view arriving: one player who stands and hops every three seconds into a dimension whose chunks have gone,
# for a minute, with a datagram in a hundred lost. The box of 845 chunks is on the player's machine 21 ticks after
# its input at the median (--fill fails past 23): it was 36 with the store answering 64 chunks a tick, the first
# repair of a tick alone and a lost chunk asked for again (notes/voxels.md, A whole view arriving)
add_test(NAME bench_voxels_arrives COMMAND bench_voxels --players 1 --still 100 --hop 3 --builders 0 --seconds 60
                                           --fill 23 --expect 0x8568de5396f1829e)
# Whole views at three times the radius (6,845 chunks): four players joining where the first has made them, each
# view a repair of megabytes, read in one update and packed and sent in the next (the session's REPAIR_HEAVY), on the
# pool's own threads where it has them. One world whichever packs it (the same with --threads 1 and 12)
add_test(NAME bench_voxels_views COMMAND bench_voxels --near 18 --lag 1200 --players 4 --seconds 4
                                         --expect 0x8efe0e110d3ee6d1 --expect-taken 0x2ca98e5b0c0035b5)
# Sixteen players joining together and hopping together every second at twice the view: an update's repairs are read
# on the pool's threads at once, then started in the connections' order until the update has read its allowance
# (the session's REPAIR_UPDATE_MOST, met several times here), the rest read for nothing and read again later. What
# the bots' machines took of what they were sent, and when, is the same on 1, 4 and 12 threads (--expect-taken), as
# is the world (notes/netcode.md, Repairs read on every thread)
foreach(threads 1 4 12)
    add_test(NAME bench_voxels_reads_${threads} COMMAND bench_voxels --players 16 --join-every 0 --hop 1 --near 12
                                                        --far 1 --seconds 5 --lag 1200 --threads ${threads}
                                                        --expect 0xec783e57193243bb --expect-taken 0x0d86b57d28825956)
endforeach()
# An outage longer than the server keeps ticks: sixteen players cut off for 4.5 s are each sent their world again as
# they come back, a megabyte of projection each, more than an update prepares before the rest wait their turn (the
# session's WHOLE_UPDATE_MOST). Every one of them is back (a run where one never is fails), and what they took, and
# when, is the same on 1 and 12 threads (notes/netcode.md, top section)
foreach(threads 1 12)
    add_test(NAME bench_voxels_outage_${threads} COMMAND bench_voxels --players 16 --join-every 0 --seconds 9
                                                         --outage 4.5 --threads ${threads}
                                                         --expect 0xc6c1fce51bbb56b6 --expect-taken 0x209fdc0618c73f95)
endforeach()
# The same with every projection hash worked out twice, from what's kept of the rows that didn't change and from
# the rows themselves: the run stops where the two differ (TIDE_CLIENT_SPANS_CHECK)
tide_add_game(bench_voxels_checked SOURCES voxels/voxels.tide NAME voxels HOST voxels/main.c)
target_link_libraries(bench_voxels_checked PRIVATE tide_bench)
target_compile_definitions(bench_voxels_checked PRIVATE TIDE_CLIENT_SPANS_CHECK)
add_test(NAME bench_voxels_checked COMMAND bench_voxels_checked --quick --expect 0x91b6ad70bc0e38a8)
tide_add_game(bench_voxels_counts SOURCES voxels/voxels.tide NAME voxels HOST voxels/main.c)
target_link_libraries(bench_voxels_counts PRIVATE tide_bench)
target_compile_definitions(bench_voxels_counts PRIVATE TIDE_CLIENT_COUNTS)
# ...and with what the server's checks read again counted and printed at the end (notes/benchmarks.md): the counting
# changes no hash
add_test(NAME bench_voxels_counts COMMAND bench_voxels_counts --quick --expect 0x91b6ad70bc0e38a8)
# Voxels to play: `voxels` in a window, with its views, the mouse and the keys
if(TIDE_PLATFORM)
    tide_add_game(voxels SOURCES voxels/voxels.tide voxels/play.tide TITLE "Tide voxels" STATS)
    # The same with a wider view, and logging each frame what chunks it has and how many still have no faces
    # (play.tide's Measure): -DTIDE_VOXELS_VIEWS="4;8;12" makes voxels_near4, voxels_near8 and voxels_near12.
    # None by default (notes/voxels.md, At scale)
    set(TIDE_VOXELS_VIEWS "" CACHE STRING "Chunks each way of the voxels_near<n> builds that measure a wider view")
    foreach(near IN LISTS TIDE_VOXELS_VIEWS)
        tide_add_game(voxels_near${near} SOURCES voxels/voxels.tide voxels/play.tide NAME voxels TITLE "Tide voxels" STATS
                      DEFINES VOXELS_NEAR=${near} VOXELS_MEASURE=1)
    endforeach()
    # Two players walking apart for 45 s, in a run with no window: chunks go from both machines as they walk, and
    # the faces beside them are made again (play.tide's Leaving), and the second digs through chunks' sides. No
    # chunk's faces stay made from a neighbour's side that has changed since (play.tide's own check logs it). Its
    # saves go in the build's folder, emptied first. A desktop's run: it takes the host's options and files, which a
    # page's and a phone's runners give another way
    if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    set(voxels_walk_data "${CMAKE_CURRENT_BINARY_DIR}/voxels_walk")
    add_test(NAME voxels_walk_clean COMMAND "${CMAKE_COMMAND}" -E rm -rf "${voxels_walk_data}")
    set_tests_properties(voxels_walk_clean PROPERTIES FIXTURES_SETUP voxels_walk)
    add_test(NAME voxels_walk COMMAND voxels --players 2 --script "${CMAKE_CURRENT_SOURCE_DIR}/voxels/walk.txt"
             --size 320 180 --data-dir "${voxels_walk_data}")
    set_tests_properties(voxels_walk PROPERTIES FIXTURES_REQUIRED voxels_walk TIMEOUT 300
        FAIL_REGULAR_EXPRESSION "changed since")
    tide_gpu_test(voxels_walk)
    endif()
endif()

# The home page's planet (examples/earth), its match as it is but for taking
# up to 256 players rather than the page's 64, to see how far it goes. Its
# views come too, as the input's Sample reads one of their singletons; bots
# draw nothing.
set(earth_dir "${PROJECT_SOURCE_DIR}/examples/earth")
file(READ "${earth_dir}/game.tide" earth_game)
string(REPLACE "maxPlayers = 64;" "maxPlayers = 256;" bench_earth_game "${earth_game}")
if(bench_earth_game STREQUAL earth_game)
    message(FATAL_ERROR "bench/CMakeLists.txt: examples/earth/game.tide no longer says `maxPlayers = 64;`; say what to change here")
endif()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/earth/game.tide" CONTENT "${bench_earth_game}" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${earth_dir}/game.tide")
tide_add_game(bench_earth NAME game HOST earth/main.c
    SOURCES "${CMAKE_CURRENT_BINARY_DIR}/earth/game.tide" "${earth_dir}/city.tide" "${earth_dir}/layout.tide"
            "${earth_dir}/globe.tide" "${earth_dir}/shapes.tide" "${earth_dir}/show.tide" "${earth_dir}/terrain.tide" "${earth_dir}/plants.tide")
target_link_libraries(bench_earth PRIVATE tide_bench)
add_test(NAME bench_earth COMMAND bench_earth --quick --expect 0x8b1ac38f4c2e65c8)
# A town hop changes shard and what the machine sees at once: corrections put it up to two seconds behind, as
# the engine's visibility tests allow
add_test(NAME bench_earth_split COMMAND bench_earth --quick --split 2 --lag 120 --expect 0x1347c3f374fda50b)
# Comparing one bot's world with what the server says it is, tick by tick
add_test(NAME bench_earth_diverge COMMAND bench_earth --quick --diverge 1 --expect 0x8b1ac38f4c2e65c8)

# Page hashes: the engine's beside candidates for its place, timed on the
# shapes a world's hash reads (`bench_hash`, natively and under Node); the test
# checks each SIMD way gives its plain definition's bits.
add_executable(bench_hash hash/hash.c)
target_link_libraries(bench_hash PRIVATE tide)
add_test(NAME bench_hash COMMAND bench_hash --quick)

# Indexes for indexed loops (tide/index.h): building one, and searching it for
# about 10 entries near a point, or for a chunk by its place (an exact key),
# against the plain loop over every entry; the test checks both loops find the
# same entries.
add_executable(bench_index index/index.c)
target_link_libraries(bench_index PRIVATE tide)
add_test(NAME bench_index COMMAND bench_index --quick)

# Indexed loops: boids looking at their neighbours through a query, agents at
# obstacles in a list, lookers finding chunks by their place (--chunks), with
# the loops' indexes and without (NO_LOOP_INDEXES): `bench_loops --n 10000`
# against `bench_loops_plain --n 10000`.
if(TIDE_PLATFORM)
    foreach(variant "" _plain)
        set(no_indexes "")
        if(variant STREQUAL "_plain")
            set(no_indexes NO_LOOP_INDEXES)
        endif()
        tide_add_game(bench_loops${variant} ${no_indexes} SOURCES loops/loops.tide NAME loops HOST loops/main.c)
        target_link_libraries(bench_loops${variant} PRIVATE tide_platform)
        add_test(NAME bench_loops${variant} COMMAND bench_loops${variant} --quick)
    endforeach()
endif()

# Cached functions: what a call costs when its result is kept, against the function itself (NO_CACHED):
# `bench_cached` against `bench_cached_plain`, and `--spread <n>` for calls that never find theirs.
if(TIDE_PLATFORM)
    foreach(variant "" _plain)
        set(no_cached "")
        if(variant STREQUAL "_plain")
            set(no_cached NO_CACHED)
        endif()
        tide_add_game(bench_cached${variant} ${no_cached} SOURCES cached/cached.tide NAME cached HOST cached/main.c)
        target_link_libraries(bench_cached${variant} PRIVATE tide_platform)
        add_test(NAME bench_cached${variant} COMMAND bench_cached${variant} --quick)
    endforeach()
endif()

# A flock in one component and one system: each bird steers by the birds near it and moves. bench_flock reads the
# others as the tick started (`previous`: across threads, an index once a tick); bench_flock_now is the same
# without the word (one thread, every bird against every bird). notes/schedule-and-threads.md has the numbers.
if(TIDE_PLATFORM)
    tide_add_game(bench_flock SOURCES flock/flock.tide NAME flock HOST flock/main.c)
    tide_add_game(bench_flock_now SOURCES flock/flock_now.tide NAME flock HOST flock/main.c)
    foreach(target bench_flock bench_flock_now)
        target_link_libraries(${target} PRIVATE tide_platform)
    endforeach()
    # The same world on every platform and thread count
    add_test(NAME bench_flock COMMAND bench_flock --quick --expect 46fdc130dc7e51fb)
    add_test(NAME bench_flock_now COMMAND bench_flock_now --quick --expect af54b9df77ab6422)
endif()

# Presentation correction costs, without changing Transform's defaults.
add_subdirectory(corrections)

# Occlusion culling at street level: 256 lists of props among houses, frames with Draw.Occlusion off and on in
# turn, GPU time and what it hid (notes/drawing.md, Occlusion culling from a depth pyramid). The test checks the
# same frame both ways is the same pixels.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    tide_add_game(bench_occlusion SOURCES occlusion/game.tide NAME game HOST occlusion/main.c)
    target_link_libraries(bench_occlusion PRIVATE tide_platform)
    add_test(NAME bench_occlusion COMMAND bench_occlusion --quick)
    tide_gpu_test(bench_occlusion)
endif()

tide_add_game(bench_workers SOURCES workers/game.tide NAME game HOST workers/main.c)
target_link_libraries(bench_workers PRIVATE tide_platform)
add_test(NAME bench_workers COMMAND bench_workers --quick)
add_test(NAME bench_workers_fallback COMMAND bench_workers --quick --fallback --pending 1)
add_test(NAME bench_workers_simulation COMMAND bench_workers --quick --simulate)

# C against Tide: concepts written both ways, as fast as each language allows,
# timed on the same work (see versus/versus.h).
add_subdirectory(versus)

# A generated Tide view exercising CPU pose preparation and GPU deformation.
# Timings are measured explicitly; CTest checks that the workloads draw.
if(NOT TIDE_ANDROID)
    tide_add_game(bench_skinned SOURCES skinned/game.tide NAME game HOST skinned/main.c)
    target_link_libraries(bench_skinned PRIVATE tide_platform)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/skinned/model.gltf")
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/skinned/model.gltf" skinned_model_sha256)
    target_compile_definitions(bench_skinned PRIVATE
        TIDE_BENCH_RESULTS="${CMAKE_CURRENT_SOURCE_DIR}/results"
        TIDE_SKINNED_VERTICES=3072 TIDE_SKINNED_TRIANGLES=6048
        TIDE_SKINNED_BONES=64 TIDE_SKINNED_INFLUENCES=4
        TIDE_SKINNED_MODEL_SHA256="${skinned_model_sha256}")
    if(TIDE_WEB)
        tide_web_page(bench_skinned SHELL "${PROJECT_SOURCE_DIR}/platform/web/test_shell.html")
        tide_add_web_test(bench_skinned TARGET bench_skinned
            QUERY "counts=1,10&frames=2&warmup=1&repeat=1" PIXELS EXPECT "renderer: WebGPU")
        tide_add_web_test(bench_skinned_gpu_clip TARGET bench_skinned
            QUERY "counts=10&frames=2&warmup=1&repeat=1&modes=gpu&verify-gpu&subframe=0.5" PIXELS EXPECT "GPU clip reference:")
        tide_add_web_test(bench_skinned_baked TARGET bench_skinned
            QUERY "counts=10&frames=2&warmup=1&repeat=1&modes=baked" PIXELS EXPECT "baked_clip")
    else()
        add_test(NAME bench_skinned COMMAND bench_skinned --counts 1,10 --frames 2 --warmup 1 --repeat 1)
        tide_gpu_test(bench_skinned)
        add_test(NAME bench_skinned_gpu_clip COMMAND bench_skinned --counts 10 --modes gpu --frames 2 --warmup 1 --repeat 1 --verify-gpu --subframe 0.5)
        tide_gpu_test(bench_skinned_gpu_clip)
        # Baked poses: kept on the GPU (no upload once warm) and drawn in one instanced call
        add_test(NAME bench_skinned_baked COMMAND bench_skinned --counts 10 --modes baked --frames 2 --warmup 1 --repeat 1)
        tide_gpu_test(bench_skinned_baked)
    endif()
endif()

# Pose.Sample of a separate animation export, a call at a time (pose/main.c);
# the test checks that kept sample plans give the bits of one-call plans.
tide_add_game(bench_pose SOURCES pose/game.tide NAME game HOST pose/main.c)
add_test(NAME bench_pose COMMAND bench_pose --quick)

# Static Render3D PBR and equivalent cached public-C direct submission.
# All referenced sources exist before this registration is added; no common
# compiler/runtime/platform build settings change for this benchmark.
if(NOT TIDE_ANDROID)
    tide_add_game(bench_render3d NAME game SOURCES render3d/game.tide
        PACKAGES Render3D "${PROJECT_SOURCE_DIR}/packages/render3d/pbr.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/materials.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/vertex.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/wind.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/fog.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/impostor.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/post.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/render3d.tide"
        HOST render3d/main.c render3d/direct.c)
    target_link_libraries(bench_render3d PRIVATE tide_platform tide_render3d)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/render3d/mesh.obj")
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/render3d/mesh.obj" render3d_mesh_sha256)
    target_compile_definitions(bench_render3d PRIVATE
        TIDE_BENCH_RESULTS="${CMAKE_CURRENT_SOURCE_DIR}/results"
        TIDE_RENDER3D_MESH_SHA256="${render3d_mesh_sha256}")
    if(TIDE_WEB)
        tide_web_page(bench_render3d SHELL "${PROJECT_SOURCE_DIR}/platform/web/test_shell.html")
        # Its four light setups take CI's software WebGPU about a minute, and
        # twice that beside other tests
        tide_add_web_test(bench_render3d TARGET bench_render3d QUERY "quick" PIXELS EXPECT "Render3D benchmark correctness passed"
            SECONDS 240)
    else()
        add_test(NAME bench_render3d COMMAND bench_render3d --quick)
        tide_gpu_test(bench_render3d)
    endif()
endif()

# Production foliage path across a kilometre-scale forest.
if(NOT TIDE_ANDROID)
    tide_add_game(bench_forest NAME game SOURCES forest/game.tide forest/impostor-settings.tide
        PACKAGES Render3D "${PROJECT_SOURCE_DIR}/packages/render3d/pbr.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/materials.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/vertex.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/wind.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/fog.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/impostor.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/post.tide"
                          "${PROJECT_SOURCE_DIR}/packages/render3d/render3d.tide"
        HOST forest/main.c)
    target_link_libraries(bench_forest PRIVATE tide_platform tide_render3d)
    if(TIDE_WEB)
        tide_web_page(bench_forest SHELL "${PROJECT_SOURCE_DIR}/platform/web/test_shell.html")
        tide_add_web_test(bench_forest TARGET bench_forest QUERY "quick"
            PIXELS EXPECT "Forest stress correctness passed" SECONDS 240)
        tide_add_web_test(bench_forest_motion TARGET bench_forest QUERY "motion-smoke"
            PIXELS EXPECT "Forest stress correctness passed" SECONDS 240)
    else()
        add_test(NAME bench_forest COMMAND bench_forest --quick)
        tide_gpu_test(bench_forest)
        add_test(NAME bench_forest_motion COMMAND bench_forest --motion-smoke)
        tide_gpu_test(bench_forest_motion)
    endif()
endif()

# A depth pre-pass (Depth.Only, then Depth.Equal) against cut-outs lit in one
# pass: GPU time and the same picture. Its test is the picture alone.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    tide_add_game(bench_prepass NAME game SOURCES prepass/game.tide HOST prepass/main.c)
    target_link_libraries(bench_prepass PRIVATE tide_platform)
    add_test(NAME bench_prepass COMMAND bench_prepass --quick)
    tide_gpu_test(bench_prepass)
endif()

# Tide's drawing benchmark's workloads by hand in Vulkan, timed the same way
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    add_subdirectory(draw)
endif()

# Sumo's real-time native delay measurement; invoked explicitly, never a
# timing assertion in CTest. Its machines share a pool capped at four threads.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    set(lag_sumo_sources "")
    foreach(file arena effects game hud light play)
        list(APPEND lag_sumo_sources "${PROJECT_SOURCE_DIR}/examples/sumo/${file}.tide")
    endforeach()
    tide_add_game(bench_lag_native SOURCES ${lag_sumo_sources} "${PROJECT_SOURCE_DIR}/packages/box3d/bridge.c" NAME game
        PACKAGES Box3D "${PROJECT_SOURCE_DIR}/packages/box3d/box3d.tide" Rooms "${PROJECT_SOURCE_DIR}/packages/rooms/rooms.tide"
        HOST lag_native.c lag_wait.c)
    target_sources(bench_lag_native PRIVATE "${PROJECT_SOURCE_DIR}/platform/src/jobs.c")
    target_compile_definitions(bench_lag_native PRIVATE MOST_THREADS=4)
    target_link_libraries(bench_lag_native PRIVATE tide_platform tide_box3d)
endif()

if(TIDE_NODE)
    add_test(NAME bench_forest_assets COMMAND "${TIDE_NODE}" --test
        "${CMAKE_CURRENT_SOURCE_DIR}/forest/alpha-mips.test.mjs"
        "${CMAKE_CURRENT_SOURCE_DIR}/forest/foliage-assets.test.mjs"
        "${CMAKE_CURRENT_SOURCE_DIR}/forest/impostor-bake.test.mjs")
    add_test(NAME bench_compile_validation COMMAND "${TIDE_NODE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/compile.test.mjs")
    if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
        add_test(NAME bench_harness COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/harness.mjs"
            $<TARGET_FILE:bench_sand> $<TARGET_FILE:versus_events>)
    endif()
endif()

# A sampling profiler for Windows that needs no administrator rights:
# `tide_sample -- build/release/bin/versus_life.exe --threads 1` prints where a
# program's own code spent its samples, by function and line (through
# llvm-symbolizer and the program's PDB: profile release builds).
if(WIN32 AND NOT TIDE_WEB AND NOT TIDE_ANDROID)
    add_executable(tide_sample EXCLUDE_FROM_ALL profile/sample.c)
    target_link_libraries(tide_sample PRIVATE psapi dbghelp)
    target_compile_definitions(tide_sample PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

tide_add_game(bench_views SOURCES views/game.tide NAME game HOST views/main.c)
if(TIDE_PLATFORM) # The frame's parallel loops on the platform's pool
    target_link_libraries(bench_views PRIVATE tide_platform)
    target_compile_definitions(bench_views PRIVATE TIDE_BENCH_VIEWS_THREADS=1)
endif()

# A match recorded in a file as it runs and run again from it (tide/recording.h), measured: Duel's and Sumo's, played
# by bots at machines of their own (notes/recording.md has the numbers). A quick run records twelve seconds, runs
# them again from the file, and fails unless every tick's world is the recording's and the last is the one every
# platform ends with. `record <file>` and `replay <file>` are what a desktop build and a web one (under Node's WASI)
# exchange: a file either made replays on the other.
# Sumo's is on one thread: on the pool's, its world's hash isn't the same from one run to the next today
# (notes/recording.md, Open: a heap's places on threads), which `bench_recording_sumo threads <file>` shows.
if(NOT TIDE_ANDROID)
    set(recording_duel "${PROJECT_SOURCE_DIR}/examples/duel")
    tide_add_game(bench_recording_duel NAME game HOST recording/main.c
        SOURCES "${recording_duel}/effects.tide" "${recording_duel}/game.tide" "${recording_duel}/heard.tide"
            "${recording_duel}/hud.tide" "${recording_duel}/paint.tide" "${recording_duel}/physics.tide"
            "${recording_duel}/play.tide" "${recording_duel}/shapes.tide")
    target_link_libraries(bench_recording_duel PRIVATE tide_platform)
    set(recording_sumo "${PROJECT_SOURCE_DIR}/examples/sumo")
    tide_add_game(bench_recording_sumo NAME game HOST recording/main.c
        SOURCES "${recording_sumo}/arena.tide" "${recording_sumo}/effects.tide" "${recording_sumo}/game.tide"
            "${recording_sumo}/hud.tide" "${recording_sumo}/light.tide" "${recording_sumo}/play.tide"
            "${PROJECT_SOURCE_DIR}/packages/box3d/bridge.c"
        PACKAGES Box3D "${PROJECT_SOURCE_DIR}/packages/box3d/box3d.tide" Rooms "${PROJECT_SOURCE_DIR}/packages/rooms/rooms.tide")
    target_compile_definitions(bench_recording_sumo PRIVATE RECORDING_SUMO)
    target_link_libraries(bench_recording_sumo PRIVATE tide_box3d tide_platform)
    add_test(NAME bench_recording_duel COMMAND bench_recording_duel --quick --expect 0x8beddf1dd662754c
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME bench_recording_sumo COMMAND bench_recording_sumo --quick --threads 1 --expect 0x5b7257f93ec2d31d
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(bench_recording_duel bench_recording_sumo PROPERTIES TIMEOUT 300)
endif()
