# End-to-end tests: e2e/<name>.tide (or the SOURCES given) is transpiled and
# compiled together with e2e/<name>_test.c and the shared test harness, then run.
# WARNINGS are the ones tidec has to give, and PACKAGES the files of packages
# the game builds with, each after its package's name, as for tide_add_game.
function(tide_e2e_test name)
    cmake_parse_arguments(ARG "LAYOUT" "" "SOURCES;WARNINGS;PACKAGES;DEFINES" ${ARGN})
    set(sources "e2e/${name}.tide")
    if(ARG_SOURCES)
        set(sources ${ARG_SOURCES})
    endif()
    set(target tidec_e2e_${name})
    set(layout)
    if(ARG_LAYOUT)
        set(layout LAYOUT)
    endif()
    tide_add_game(${target} ${layout} SOURCES ${sources} NAME game WARNINGS ${ARG_WARNINGS} PACKAGES ${ARG_PACKAGES} DEFINES ${ARG_DEFINES}
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}_test.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME ${target} COMMAND ${target})
endfunction()

tide_e2e_test(asset_sharing SOURCES e2e/asset_sharing.tide e2e/asset_sharing_c.c)
tide_e2e_test(hosting)
tide_e2e_test(scene_preparation)
tide_e2e_test(scene_preparation_visibility)
tide_e2e_test(scene_preparation_empty)
tide_e2e_test(scene_preparation_assets)
tide_add_game(tidec_e2e_scene_readiness SOURCES e2e/scene_preparation_empty.tide NAME game DEFINES READINESS_ONLY
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/scene_preparation_empty_test.c")
target_include_directories(tidec_e2e_scene_readiness PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_scene_readiness COMMAND tidec_e2e_scene_readiness)
tide_e2e_test(move_clamp)
tide_e2e_test(map_iteration)
tide_e2e_test(structural)
tide_e2e_test(reach)
tide_e2e_test(sparse)
tide_e2e_test(tag_moves) # Toggled tags move entities between archetypes; [Sparse] ones stay presence bits
tide_e2e_test(tag_fallback) # Tags that would pass the archetype limit become presence bits
tide_e2e_test(rows) # A system's loop over a chunk's rows: pages shared with a snapshot or not, rows left out, chunks in pieces
tide_e2e_test(sparse_rows) # Mixed sparse/scene filters preserve row order, block bounds and snapshot writes
tide_e2e_test(sparse_masks) # Rare sparse intersections preserve short allocations, mask/chunk/piece tails and snapshots
add_test(NAME tidec_sparse_masks_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_sparse_masks/game.c"
        "-DSCENE_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_sparse_rows/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/sparse_masks_codegen.cmake")
tide_e2e_test(sparse_cache) # Cached sparse selections invalidate after deferred structural changes and world restores
set(TIDE_SPARSE_CACHE_DIR "${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_sparse_cache")
# The private tests include generated game.c in their one test translation
# unit so they can inspect cache keys without adding a generated/public API.
add_executable(tidec_sparse_cache_private e2e/sparse_cache_private.c
    "${TIDE_SPARSE_CACHE_DIR}/game_pack.c" "${PROJECT_SOURCE_DIR}/tests/test_main.c")
add_dependencies(tidec_sparse_cache_private tidec_e2e_sparse_cache)
target_include_directories(tidec_sparse_cache_private PRIVATE "${TIDE_SPARSE_CACHE_DIR}" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(tidec_sparse_cache_private PRIVATE tide tide_font_bold)
add_test(NAME tidec_sparse_cache_private COMMAND tidec_sparse_cache_private)
add_test(NAME tidec_sparse_cache_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${TIDE_SPARSE_CACHE_DIR}/game.c" "-DGAME_H=${TIDE_SPARSE_CACHE_DIR}/game.h"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/sparse_cache_codegen.cmake")
tide_e2e_test(wide_lanes) # Lanes a system can't write past 64; text passed whole to a helper that changes none of it
add_test(NAME tidec_wide_lanes_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_wide_lanes/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/wide_lanes_codegen.cmake")
tide_e2e_test(kept_lanes) # Systems in entity order find a chunk's lanes once for the chunk, over two archetypes and several chunks
tide_e2e_test(row_lanes) # Rows copy the lanes their system reads or writes, after its leading tests; views make their rows when named
add_test(NAME tidec_row_lanes_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_row_lanes/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/row_lanes_codegen.cmake")
# ...and as a debugger's build has them (tide's debug builds, SPLIT_PLUMBING): rows copied whole, a wide component's
# columns from a loop, and its lanes handed to the rows functions as arrays
foreach(wide kept_lanes wide_lanes row_lanes)
    tide_add_game(tidec_e2e_${wide}_debug SPLIT_PLUMBING SOURCES e2e/${wide}.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/${wide}_test.c)
    target_include_directories(tidec_e2e_${wide}_debug PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_${wide}_debug COMMAND tidec_e2e_${wide}_debug)
endforeach()
tide_e2e_test(view_reads) # Views copy and blend only the lanes they read; helpers read other singletons' lists uncopied
tide_e2e_test(shared_bindings)
tide_e2e_test(shared_bindings_fallback)
set(TIDE_SHARED_BINDINGS_DIR "${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_shared_bindings")
add_executable(tidec_shared_bindings_private e2e/shared_bindings_private.c
    "${TIDE_SHARED_BINDINGS_DIR}/game_pack.c" "${PROJECT_SOURCE_DIR}/tests/test_main.c")
add_dependencies(tidec_shared_bindings_private tidec_e2e_shared_bindings)
target_include_directories(tidec_shared_bindings_private PRIVATE "${TIDE_SHARED_BINDINGS_DIR}" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(tidec_shared_bindings_private PRIVATE tide tide_font_bold)
add_test(NAME tidec_shared_bindings_private COMMAND tidec_shared_bindings_private)
add_test(NAME tidec_view_reads_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_view_reads/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/view_reads_codegen.cmake")
tide_e2e_test(view_guard) # A per-entity view's tests of local state run before its rows are copied
add_test(NAME tidec_view_guard_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_view_guard/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/view_guard_codegen.cmake")
tide_e2e_test(destroy_rows) # Pure updates and deferred self-destroys preserve math, order, handles and snapshots
add_test(NAME tidec_destroy_rows_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_destroy_rows/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/destroy_rows_codegen.cmake")
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_rows PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_rows PRIVATE TIDE_ROWS_THREADS=1)
endif()
tide_e2e_test(world) # Other entities' components through the World
tide_e2e_test(component_loads) # Fixed-size entity loads preserve full layouts, current pages and absence on both worlds
add_test(NAME tidec_component_loads_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_component_loads/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/component_loads_codegen.cmake")
tide_e2e_test(world_set_own) # ...and this entity's own, beside a parameter that reads it

tide_e2e_test(world_set_read) # Read parameters follow preceding cross-entity Set writes and snapshot page replacement
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_world_set_read PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_world_set_read PRIVATE TIDE_SET_READ_THREADS=1)
endif()
tide_e2e_test(world_set_mut) # Self Set replaces active mutable bindings through helper chains and task resumes
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_world_set_mut PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_world_set_mut PRIVATE TIDE_SET_MUT_THREADS=1)
endif()
tide_e2e_test(world_edit) # world.Edit<T>(e, name) { ... }: in place, put back however the block is left; Get/Set's results
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_world_edit PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_world_edit PRIVATE TIDE_EDIT_THREADS=1)
endif()
tide_e2e_test(world_functions) # ...and through functions and methods the World is passed on to
tide_e2e_test(properties)
tide_e2e_test(transforms) # Shared component placement, checked parenting and hierarchy state
tide_e2e_test(visibility_groups) # Shared audiences, whole-component restrictions and scene inheritance
tide_e2e_test(visibility_projection SOURCES e2e/visibility_projection.tide e2e/visibility_projection_c.c)
# A game with transform hierarchies hashes its rows as any does, and its links and anchors as one section: the same
# hashes with every one worked out twice (from what's kept and from the rows), and with nothing kept between them
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_projection_${variant} SOURCES e2e/visibility_projection.tide e2e/visibility_projection_c.c
        NAME game HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_projection_test.c")
    target_include_directories(tidec_e2e_visibility_projection_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_projection_${variant} COMMAND tidec_e2e_visibility_projection_${variant})
endforeach()
target_compile_definitions(tidec_e2e_visibility_projection_checked PRIVATE TIDE_CLIENT_SPANS_CHECK)
target_compile_definitions(tidec_e2e_visibility_projection_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
tide_e2e_test(visibility_lists) # A projection's lists read back in runs, the heap as element by element left it
tide_e2e_test(stable_main)

tide_e2e_test(stable_async)

tide_e2e_test(canonical_rows SOURCES e2e/canonical_rows.tide e2e/canonical_rows_c.c)

tide_e2e_test(stable_entities) # Stable causal IDs, canonical cross-archetype queries and private spawn omission

tide_e2e_test(visibility_predicted) # A client's tick of its projection: its hidden spawns, groups and [Native] fields as the server's projection has them
tide_e2e_test(visibility_hash_memo) # Projection hashes kept for what didn't change: every change shows
# The same game and test with nothing kept from one projection hash to the next: the same hashes
tide_add_game(tidec_e2e_visibility_hash_memo_off SOURCES e2e/visibility_hash_memo.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_hash_memo_test.c")
target_include_directories(tidec_e2e_visibility_hash_memo_off PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_visibility_hash_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
add_test(NAME tidec_e2e_visibility_hash_memo_off COMMAND tidec_e2e_visibility_hash_memo_off)
# Heaps of their own and runs on threads in a game that hides state: one thread's world, projections the same
# wherever values are; again with every projection hash worked out twice, and with nothing kept between hashes
tide_e2e_test(visibility_runs)
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_visibility_runs PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_visibility_runs PRIVATE TIDE_VISIBILITY_RUNS_THREADS=1)
endif()
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_runs_${variant} SOURCES e2e/visibility_runs.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_runs_test.c")
    target_include_directories(tidec_e2e_visibility_runs_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_runs_${variant} COMMAND tidec_e2e_visibility_runs_${variant})
endforeach()
target_compile_definitions(tidec_e2e_visibility_runs_checked PRIVATE TIDE_CLIENT_SPANS_CHECK)
target_compile_definitions(tidec_e2e_visibility_runs_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
# Projection hashes kept 64 rows at a time: what could change a piece's rows while it's passed over, one change at a
# time, each tick's hashes against a copy's with nothing kept, and repairs from what's kept against the rows'
tide_e2e_test(visibility_pieces)
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_pieces_${variant} SOURCES e2e/visibility_pieces.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_pieces_test.c")
    target_include_directories(tidec_e2e_visibility_pieces_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_pieces_${variant} COMMAND tidec_e2e_visibility_pieces_${variant})
endforeach()
# (and every piece's pages made once each by a sort, as a piece's past 512 of them are)
target_compile_definitions(tidec_e2e_visibility_pieces_checked PRIVATE TIDE_CLIENT_SPANS_CHECK TIDE_CLIENT_ONCE_MOST=4u)
target_compile_definitions(tidec_e2e_visibility_pieces_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
# ...and by blocks smaller than a page: a block changed where it is beside a neighbour's in its page, a block let go
# and another made where it was, the directory of groups packed, an entity's slot made again and its snaps
tide_e2e_test(visibility_blocks)
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_blocks_${variant} SOURCES e2e/visibility_blocks.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_blocks_test.c")
    target_include_directories(tidec_e2e_visibility_blocks_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_blocks_${variant} COMMAND tidec_e2e_visibility_blocks_${variant})
endforeach()
target_compile_definitions(tidec_e2e_visibility_blocks_checked PRIVATE TIDE_CLIENT_SPANS_CHECK TIDE_CLIENT_ONCE_MOST=4u)
target_compile_definitions(tidec_e2e_visibility_blocks_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
# ...and by the pages written since the check before: blocks and slots beside others in their pages, changed in one
# tick and the next, ticks not checked between, a world taken back
tide_e2e_test(visibility_walks)
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_walks_${variant} SOURCES e2e/visibility_walks.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_walks_test.c")
    target_include_directories(tidec_e2e_visibility_walks_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_walks_${variant} COMMAND tidec_e2e_visibility_walks_${variant})
endforeach()
target_compile_definitions(tidec_e2e_visibility_walks_checked PRIVATE TIDE_CLIENT_SPANS_CHECK)
target_compile_definitions(tidec_e2e_visibility_walks_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
# ...and containers too big for one chunk of their list, hashed as trees of their chunks, and the rows of a piece read
# again looked at one by one: each tick's hashes also against the player's own world's, loaded from what it's sent
tide_e2e_test(visibility_trees)
foreach(variant checked memo_off)
    tide_add_game(tidec_e2e_visibility_trees_${variant} SOURCES e2e/visibility_trees.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_trees_test.c")
    target_include_directories(tidec_e2e_visibility_trees_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_trees_${variant} COMMAND tidec_e2e_visibility_trees_${variant})
endforeach()
target_compile_definitions(tidec_e2e_visibility_trees_checked PRIVATE TIDE_CLIENT_SPANS_CHECK TIDE_CLIENT_ONCE_MOST=4u)
target_compile_definitions(tidec_e2e_visibility_trees_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
# Repairs from the rows the ticks' checks wrote down: a change a tick at random, every player's repair from worlds 1
# to 36 ticks old against the one from every row of both, and which way each went (a journal of 32 checks here, so
# worlds older than it are reached); with 4 players, and with 160
tide_e2e_test(visibility_repairs SOURCES e2e/visibility_repairs.tide e2e/visibility_repairs_few.tide)
foreach(variant checked memo_off wide)
    set(players few)
    if(variant STREQUAL "wide") # 160 players: an Audience too big to keep with each row written down
        set(players wide)
    endif()
    tide_add_game(tidec_e2e_visibility_repairs_${variant} SOURCES e2e/visibility_repairs.tide e2e/visibility_repairs_${players}.tide
        NAME game HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_repairs_test.c")
    target_include_directories(tidec_e2e_visibility_repairs_${variant} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_visibility_repairs_${variant} COMMAND tidec_e2e_visibility_repairs_${variant})
endforeach()
foreach(variant "" _checked _memo_off _wide)
    target_compile_definitions(tidec_e2e_visibility_repairs${variant} PRIVATE TIDE_CLIENT_CHANGES_STATS TIDE_CLIENT_NODES=32u)
endforeach()
target_compile_definitions(tidec_e2e_visibility_repairs_checked PRIVATE TIDE_CLIENT_SPANS_CHECK)
target_compile_definitions(tidec_e2e_visibility_repairs_memo_off PRIVATE TIDE_CLIENT_MEMO_OFF)
target_compile_definitions(tidec_e2e_visibility_repairs_wide PRIVATE TIDE_CLIENT_SPANS_CHECK VISIBILITY_REPAIRS_WIDE)
# The _checked variants read every check's rows in parts, a piece a part, here in order (client_spans_codegen.inc,
# tide_client_part): what the parts keep and merge is worked out again from the rows each check, with the same pins
foreach(fixture runs pieces blocks walks trees repairs)
    target_compile_definitions(tidec_e2e_visibility_${fixture}_checked PRIVATE TIDE_CLIENT_SPLIT_ROWS=1u TIDE_CLIENT_PART_PIECES=1u
        TIDE_CLIENT_PARTS_ALWAYS)
endforeach()
# ...and on the platform's pool, against one thread's: the hashes, repairs and all the checks keep the same
if(TIDE_PLATFORM)
    tide_add_game(tidec_e2e_visibility_walks_pool SOURCES e2e/visibility_walks.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/visibility_walks_test.c")
    target_include_directories(tidec_e2e_visibility_walks_pool PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_e2e_visibility_walks_pool PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_visibility_walks_pool PRIVATE TIDE_CLIENT_SPANS_CHECK TIDE_CLIENT_SPLIT_ROWS=1u
        TIDE_CLIENT_PART_PIECES=1u TIDE_CLIENT_CHECK_DIGEST TIDE_VISIBILITY_WALKS_POOL)
    add_test(NAME tidec_e2e_visibility_walks_pool COMMAND tidec_e2e_visibility_walks_pool)
endif()
tide_e2e_test(shards) # One world split across shards: moving, ghosts, waiting on borders, checkpoints and splits
tide_e2e_test(shards_players SOURCES e2e/shards_players.tide e2e/shards_players_walk.tide) # A player's machine following their avatar from shard to shard
tide_e2e_test(shards_visibility) # A visibility group the root keeps, read on every shard and changed from a region
tide_e2e_test(prefabs SOURCES e2e/prefabs.tide e2e/prefabs.tprefab)
tide_e2e_test(scene_startup SOURCES e2e/scene_startup.tide e2e/scene_startup.tprefab)
tide_e2e_test(asset_references SOURCES e2e/asset_references.tide e2e/asset_references.tprefab)
tide_e2e_test(asset_reference_empty)
tide_e2e_test(skinned_asset_references) # Typed current-pack identities preserve skinned palette and LOD provenance
tide_e2e_test(function_acts) # Functions and methods that send, spawn and change entities, as their callers would
tide_e2e_test(component_values SOURCES e2e/component_values.tide e2e/component_values.tprefab) # Copied component and payload values
tide_e2e_test(texture_size) # Metadata-only CPU/GPU image dimensions, aliases and resource lifetime
tide_e2e_test(depth_size) # Physical depth dimensions reuse target metadata, including device limits
tide_e2e_test(texture_capacity SOURCES shaders/texture_capacity.tide) # Sixteen bindings sharing samplers, twelve, high sampling banks and ten-binding skinning.
tide_e2e_test(raw_texture_fields LAYOUT) # Raw texture references, captures, pack lifetime and role migration
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_raw_texture_fields PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_raw_texture_fields PRIVATE TIDE_RAW_TEXTURE_MIGRATION=1)
endif()
tide_e2e_test(function_tasks) # ...and start tasks, in their callers' worlds and for their callers' entities
tide_e2e_test(queries) # Read-only iteration over a separate entity set
tide_e2e_test(query_narrow WARNINGS "'value' is never used") # Zero-demand binding intentionally exercises an entity-only row
tide_e2e_test(query_read_paths) # Properties and composed swizzles do not masquerade as direct storage paths
tide_e2e_test(handler_queries) # Current-world queries at match event/command turns, with ordinary deferred changes
# A handler takes for writing only the lanes it changed: each page another exactly when its bytes are, beside a snapshot
tide_e2e_test(handler_lanes SOURCES e2e/handler_lanes.tide e2e/handler_lanes_c.c)
add_test(NAME tidec_handler_lanes_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_handler_lanes/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/handler_lanes_codegen.cmake")
tide_e2e_test(handler_lanes_net) # ...and a client that predicts them, guesses wrong and runs them again has the server's world
tide_e2e_test(query_borrows) # Borrowed helper queries retain selection, row projection, order and caller capabilities
tide_e2e_test(query_local_fields) # Current attached local fields through read-only and mutable query bindings
tide_e2e_test(event_containers) # Selectively retained container values in local event journals
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_queries PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_queries PRIVATE TIDE_QUERY_THREADS=1)
endif()
set_tests_properties(tidec_e2e_queries PROPERTIES TIMEOUT 120)
tide_e2e_test(query_blocks) # ...beside a comparison block and a parallel loop, which capture the code's other parameters
# Indexed loops: one game with its loops' indexes and without (NO_LOOP_INDEXES), which print the same, tick by tick
tide_e2e_test(indexed_loops)
target_compile_definitions(tidec_e2e_indexed_loops PRIVATE IXTEST_INDEXED=1)
tide_add_game(tidec_e2e_indexed_loops_plain NO_LOOP_INDEXES SOURCES e2e/indexed_loops.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/indexed_loops_test.c")
target_include_directories(tidec_e2e_indexed_loops_plain PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_indexed_loops_plain COMMAND tidec_e2e_indexed_loops_plain)
foreach(target tidec_e2e_indexed_loops tidec_e2e_indexed_loops_plain)
    set_tests_properties(${target} PROPERTIES TIMEOUT 300)
    if(TIDE_PLATFORM)
        target_link_libraries(${target} PRIVATE tide_platform)
        target_compile_definitions(${target} PRIVATE TIDE_IX_THREADS=1)
    endif()
endforeach()
# Copies of a world that keep its loops' indexes, and how they came to be right, which the game counts for the test
tide_e2e_test(index_follow)
target_compile_definitions(tidec_e2e_index_follow PRIVATE TIDE_INDEX_STATS)
set_tests_properties(tidec_e2e_index_follow PROPERTIES TIMEOUT 300)
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_index_follow PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_index_follow PRIVATE TIDE_IX_THREADS=1)
endif()
string(REPLACE ";" "|" TIDE_IX_EMULATOR "${CMAKE_CROSSCOMPILING_EMULATOR}")
add_test(NAME tidec_indexed_loops_same
    COMMAND "${CMAKE_COMMAND}" "-DINDEXED=$<TARGET_FILE:tidec_e2e_indexed_loops>"
        "-DPLAIN=$<TARGET_FILE:tidec_e2e_indexed_loops_plain>" "-DEMULATOR=${TIDE_IX_EMULATOR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/indexed_loops_same.cmake")
set_tests_properties(tidec_indexed_loops_same PROPERTIES TIMEOUT 600)
# Pure functions: one game with its repeated pure calls merged and its cached functions remembering, and with
# neither (NO_CALL_MERGING NO_CACHED), which print the same, tick by tick; and the calls tidec made one of
tide_e2e_test(pure_calls)
target_compile_definitions(tidec_e2e_pure_calls PRIVATE PURETEST_MERGED=1)
tide_add_game(tidec_e2e_pure_calls_plain NO_CALL_MERGING NO_CACHED SOURCES e2e/pure_calls.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/pure_calls_test.c")
target_include_directories(tidec_e2e_pure_calls_plain PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_pure_calls_plain COMMAND tidec_e2e_pure_calls_plain)
foreach(target tidec_e2e_pure_calls tidec_e2e_pure_calls_plain)
    set_tests_properties(${target} PROPERTIES TIMEOUT 300)
    if(TIDE_PLATFORM)
        target_link_libraries(${target} PRIVATE tide_platform)
        target_compile_definitions(${target} PRIVATE TIDE_PURE_THREADS=1)
    endif()
endforeach()
add_test(NAME tidec_pure_calls_same
    COMMAND "${CMAKE_COMMAND}" "-DMERGED=$<TARGET_FILE:tidec_e2e_pure_calls>"
        "-DPLAIN=$<TARGET_FILE:tidec_e2e_pure_calls_plain>" "-DEMULATOR=${TIDE_IX_EMULATOR}"
        "-DMERGED_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_pure_calls/game.c"
        "-DPLAIN_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_pure_calls_plain/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/pure_calls_same.cmake")
set_tests_properties(tidec_pure_calls_same PROPERTIES TIMEOUT 600)
tide_e2e_test(world_local) # ...in views and local handlers
tide_e2e_test(debug)
tide_e2e_test(long)
tide_e2e_test(double)
tide_e2e_test(io)
tide_e2e_test(byte)
tide_e2e_test(maps)
tide_e2e_test(nested) # Lists of lists, maps of lists, lists of maps and sets, structs with lists as elements
target_compile_definitions(tidec_e2e_nested PRIVATE NESTED_HASH=9570809068599555149ull)
tide_e2e_test(foreach_borrow) # A read-only foreach borrows elements that hold lists; one whose body could change them copies
tide_e2e_test(arrays) # T[N]: fixed-length arrays in components, structs, lists, maps, events, inputs and locals
target_compile_definitions(tidec_e2e_arrays PRIVATE ARRAYS_HASH=6542313589199366106ull)
tide_e2e_test(arrays_plain_input) # Bounds and padding inside integer-only array input
tide_e2e_test(arrays_forward) # Arrays of structs whose fields and types are declared later
tide_e2e_test(sort)
tide_e2e_test(edge_cases WARNINGS "'settings' is never used" "system 'NeverRuns' never runs")
tide_e2e_test(empty_world WARNINGS "system 'PlayerMovement' never runs")
tide_e2e_test(unused_locals WARNINGS "local 'fwd' is never used" "local 'spark' is never used"
    "local 'bumped' is never used" "local 'total' is never used") # Locals nothing reads: warned about, and run as written
tide_e2e_test(defaults)
tide_e2e_test(default_value)
tide_e2e_test(math)
tide_e2e_test(vector_equality) # == and != on vectors and colors, as one bool; lists finding them; an indexed vector guard
tide_e2e_test(float_bits)
tide_e2e_test(readonly_aggregates)
add_test(NAME tidec_readonly_aggregates_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_readonly_aggregates/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/readonly_aggregates_codegen.cmake")
tide_e2e_test(screen_scale)
tide_e2e_test(input)
tide_e2e_test(input_borrows)
tide_e2e_test(crossplatform)
if(TIDE_NODE)
    add_test(NAME tidec_split_code_stable
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/split_code_test.mjs" "${TIDEC_PATH}")
endif()
# Real multi-object ThinLTO links, including pinned deterministic math, container ownership and tasks.
foreach(fixture crossplatform nested tasks compute)
    tide_add_game(tidec_e2e_${fixture}_split SPLIT_CODE SOURCES e2e/${fixture}.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/${fixture}_test.c)
    target_include_directories(tidec_e2e_${fixture}_split PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    if(fixture STREQUAL "nested")
        target_compile_definitions(tidec_e2e_${fixture}_split PRIVATE NESTED_HASH=9570809068599555149ull)
    endif()
    add_test(NAME tidec_e2e_${fixture}_split COMMAND tidec_e2e_${fixture}_split)
endforeach()

tide_e2e_test(evaluation_order SOURCES e2e/evaluation_order.tide e2e/evaluation_order_c.c) # Left to right, whatever order C would pick
tide_e2e_test(prototype_codegen) # Nested foreach receivers, stored vector writes and captured numeric literals
tide_e2e_test(increments) # ++i and i++ as values, in their turn
tide_e2e_test(random) # Random's state in the world, and the match's seed: the same bits on every platform
tide_e2e_test(random_local_order)
tide_add_game(tidec_e2e_random_local_first SOURCES e2e/random_local_order.tide NAME game DEFINES LOCAL_FIRST
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/random_local_order_test.c")
target_include_directories(tidec_e2e_random_local_first PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_random_local_first COMMAND tidec_e2e_random_local_first)
tide_e2e_test(rolls) # Random.NextInt and the like on the type, and Random.seed: a system's rolls for its entity, with no state
tide_e2e_test(gpu_rolls) # ...and in frags and verts: the frame's number and the seed their draws send, alike for a frame's draws
tide_e2e_test(views)
tide_e2e_test(shapes) # The shapes with smooth edges: each Draw call, the general Shape, and target receivers
tide_e2e_test(gpu_functions) # Owned callable captures, named stage bindings and heterogeneous SDF instances.
tide_e2e_test(mut_callables) # Mutable callable arguments forward storage through dispatch and captured helpers.
tide_e2e_test(draw_settings) # Blend, tint, transform, clip and cameras: around blocks, listed with commas, and set
tide_e2e_test(draw_depth) # ...and what 3D meshes do with depth: the setting that's in a game's C only when it names it
tide_e2e_test(draw_cull) # ...and which side of their triangles draws, with the instances a transform mirrors told apart
tide_e2e_test(draw_frustum) # Conservative per-instance frustum culling, explicit bounds and operand effects
tide_e2e_test(draw_stencil) # ...and stencil: Draw's, for 2D and 3D draws alike, said to a renderer once before the draws it's for
tide_e2e_test(wrap) # What a uv past a texture's edges reads: a mesh draw's wrap after its filter, and a frag's at Sample
tide_e2e_test(mipmaps) # Filter.Trilinear, wherever a filter is said: what a draw records, and how a frag reads between a texture's smaller images
tide_e2e_test(anisotropic) # Filter.Anisotropic, wherever a filter is said: what a draw records, and each run's samplers
tide_e2e_test(assets) # Files a game is built with, read by name: each type, globs, a grid drawn and sampled, match code
tide_e2e_test(assets_plain) # ...and the same game with none: its world is the same bytes
tide_e2e_test(asset_textures) # Texture assets, and [Filter] and [Wrap] on a texture's declaration
tide_e2e_test(sprites) # Draw.Sprite: a texture upright over a box in one call, each of its forms
tide_e2e_test(asset_borrows) # Synchronous helpers borrow resource asset lists/maps without retaining the pack
tide_e2e_test(asset_borrows_unused) # Collection signatures alone need their C types, without enabling asset loading/audio
tide_e2e_test(resource_collections)
tide_e2e_test(clip_values) # Scalar Clip values need their C type without assets or playback.
tide_e2e_test(audio_listener_only) # Audio.SetListener with nothing to play still has the frame's audio list's C type
tide_e2e_test(asset_psds) # Photoshop's saved composite images, packed as Texture and Grid2<Color> assets
tide_e2e_test(asset_images) # JPEG, TGA and BMP imports through the same pixel/texture assets
tide_e2e_test(asset_audio_formats) # MP3/FLAC imports as PCM clips, preserving raw byte assets
tide_e2e_test(fonts) # Font assets alone and of globs, Font.Decode and the GUI theme's font, as registry fonts
tide_e2e_test(asset_defaults) # A field's default that names an asset: the match's text and bytes, this machine's images and clips
tide_e2e_test(mesh_values)
tide_e2e_test(mesh_decode) # Mesh<V>.Decode: a file's bytes in match code, the vertices its asset has
tide_e2e_test(mesh_runtime) # Mesh(vertices, indices): static meshes a game makes, values beside assets', drawn by their key
tide_e2e_test(build_code SOURCES e2e/build_code.tide e2e/build_code_c.c) # Assets and constants build code makes, read by match code and the pack
add_test(NAME tidec_build_code_strip # An asset only build code reads is left out of a stripped game
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/e2e/build_code.tide"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/build_code_strip" "-DBUILD_CC=${TIDE_BUILD_CC}"
        "-DBUILD_INCLUDE=${PROJECT_SOURCE_DIR}/engine/include" "-DBUILD_ENGINE=${PROJECT_SOURCE_DIR}/engine/src"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/build_code_strip.cmake")
tide_e2e_test(asset_meshes) # Mesh assets: glTF and OBJ files as a vertex struct of the game's, drawn and read by the match
tide_e2e_test(lod) # Levels of detail: [LOD] mesh assets, what each draw picks, Draw.LOD and Draw.LODCamera
tide_e2e_test(lod_generated) # Levels of detail for meshes a game makes (`lod:`), made in the background and kept by contents
tide_e2e_test(mesh_bones) # A Mesh with joints and weights: the model at rest, with its skeleton's bones
tide_e2e_test(baked_poses) # Baked poses: clips baked into rows, frames, linear blends, fades, heaviest bones and sockets
tide_e2e_test(skinned) # Checked catalogs, contracts, CPU pose edits, GLB decoding and match snapshots
tide_e2e_test(value_fresh) # Fresh pose constructors/conditional values skip copies while borrowed branches retain isolation
tide_e2e_test(retargeting) # Automatic humanoid characterization, calibrated pose transfer and manual corrections
tide_e2e_test(retargeting_baked) # Reusable rig profiles and retargeted clips use ordinary animation playback
tide_e2e_test(retargeting_dynamic) # Bake runtime-loaded clips/catalogs once, then retain ordinary owned animations
if(TIDE_NODE)
    add_test(NAME tidec_retarget_assets
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/retarget_assets.mjs"
            "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/retarget-assets" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(tidec_retarget_assets PROPERTIES TIMEOUT 120)
endif()
# Run the same asset/snapshot checks through the shipping loader, including
# prehashed raw-pack fingerprint requests. This host needs no window or GPU.
set(private_names_dir "${CMAKE_CURRENT_BINARY_DIR}/release_names")
file(GLOB_RECURSE private_names_assets CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/e2e/skinned/*")
add_custom_command(
    OUTPUT "${private_names_dir}/game.c" "${private_names_dir}/game.h" "${private_names_dir}/game_pack.c"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${private_names_dir}"
    COMMAND "${TIDEC_PATH}" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/skinned.tide"
        -o "${private_names_dir}" --name game --pack-c --strip-names
    DEPENDS ${TIDEC_DEPENDS} e2e/skinned.tide ${private_names_assets} VERBATIM)
add_executable(tidec_release_names_tests e2e/skinned_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c"
    "${private_names_dir}/game.c" "${private_names_dir}/game_pack.c")
target_include_directories(tidec_release_names_tests PRIVATE "${private_names_dir}" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_release_names_tests PRIVATE "$<TARGET_PROPERTY:tidec_e2e_skinned,COMPILE_DEFINITIONS>")
target_link_libraries(tidec_release_names_tests PRIVATE tide)
add_test(NAME tidec_release_names COMMAND tidec_release_names_tests)
tide_e2e_test(animation_imports) # Cleaned exporter names, selected clips and combined source catalogs
tide_e2e_test(animation_lookup) # Bool/out catalogs, failure defaults, evaluation order and owned outputs
tide_e2e_test(skinned_rest) # Zero-clip models, default-pose values and omitted-pose draw forms
tide_e2e_test(skinned_instanced) # Per-item poses, rest instances, shader fields, capture and batching
tide_e2e_test(skinned_scratch) # Owned model structs reclaim temporary lists after each entity and frame
tide_e2e_test(skinned_draw_borrow) # Draw-only borrows avoid owned copies, preserving operand snapshots and captured palettes
tide_e2e_test(skinned_attribute_limit SOURCES shaders/skinned_attribute_limit.tide) # Atlas bases reuse a spare int lane; full layouts keep individual palettes
tide_e2e_test(fbx_assets) # ASCII/binary FBX assets, checked catalogs, CPU poses and match snapshots
tide_e2e_test(blend_shapes) # FBX blend channels and GLB morph targets: lookup, Shaped in the match and views, snapshots
target_compile_definitions(tidec_e2e_fbx_assets PRIVATE FBX_HASH=6391972349523428612ull)
tide_e2e_test(skinned_defaults) # Model defaults retain dependency identity while unrelated visual assets reload
tide_e2e_test(animations) # Animation-only assets, inferred members, dynamic catalogs and persistent ownership
if(TIDE_NODE)
    add_test(NAME tidec_animations_identity
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/animations_identity.mjs"
            "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/animations-identity" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(tidec_animations_identity PROPERTIES TIMEOUT 120)
    add_test(NAME tidec_skinned_default_identity
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/skinned_default_identity.mjs"
            "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/skinned-default-identity" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(tidec_skinned_default_identity PROPERTIES TIMEOUT 120)
endif()
# Stored decoded Animation bytes now use immutable model descriptors. Native
# ASan and WASM agree on this intentional ownership/hash change; pose bits stay
# unchanged and the fixture checks snapshot and serialized-value equivalence.
target_compile_definitions(tidec_e2e_skinned PRIVATE SKINNED_HASH=4300293782162255305ull)
tide_e2e_test(audio) # Clip assets, and Audio.Play from views, local handlers and the functions they call
tide_e2e_test(sound) # Sound fields the frame names to the mixer while they play, and the listener
tide_e2e_test(buses) # A game's [Bus] enum, a Sound's bus and Audio.SetVolume
tide_e2e_test(effects) # Audio declarations: code the audio thread runs, with state and knobs, on a Sound and a bus
# Its echo keeps a delay line of 384 KB, which nothing may copy: a function of the generated C that had one on
# its stack, on the audio thread's, doesn't build
target_compile_options(tidec_e2e_effects PRIVATE -Wframe-larger-than=65536)
tide_e2e_test(number_grids) # Grids of float2s, float4s, ints and bytes as textures through typed [Raw(T)] roles, and what changed of them
tide_e2e_test(textures) # Texture as the one type a draw and a Sample take: grids of colors and of floats as textures, and the sampling a Texture carries
tide_e2e_test(texture_compression)
tide_e2e_test(linear_textures LAYOUT)
tide_e2e_test(marked_globs) # [Raw] and [Linear] on globs, elements, locals, choices, parameters and frag sources
tide_e2e_test(stages) # Enum phases, local offsets and whole-phase ordering in every schedule
tide_e2e_test(render_targets) # Target receivers, explicit Texture sources and distributed rendering phases
tide_e2e_test(render_lifecycle) # Shared target copies, resizing and explicit disposal from local code
tide_e2e_test(render_depth) # What a target holds, said when it's made, and a target's depth as frags and verts read it
tide_e2e_test(image_clears) # Typed image clear values and argument ordering
tide_e2e_test(target_reads) # await target.Read<T>(image) and ReadDepth(): what each asks for, and the typed grid it owns
tide_e2e_test(task_grids) # Grids a task keeps across its waits, local and match tasks', a read's and the pack's among them
# Grids an async function takes: copies of its own made at the call, kept across waits, packed, migrated; and a view
# that hands its chunk to a local task as mut, indexing its chunks by place
tide_e2e_test(task_grid_params LAYOUT)
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_task_grid_params PRIVATE tide_platform) # tide_migrate_world, as a hot reload does
    target_compile_definitions(tidec_e2e_task_grid_params PRIVATE TASK_GRID_MIGRATION=1)
endif()
tide_e2e_test(number_images SOURCES shaders/number_images.tide) # Numeric shader metadata and generated-C paths
tide_e2e_test(render_colors) # Targets of several color images, a format each, and frags that write them all
tide_e2e_test(render_samples) # A target's samples, said by name where it's made and kept in its id through a reload
tide_e2e_test(cubemaps) # Cubemaps: an asset's six files and a cube a view draws into a face at a time, read by a direction
tide_e2e_test(texture_arrays) # Texture arrays: an asset's glob or list of files, and one a view draws into a layer at a time
  tide_e2e_test(texture3d) # Resized volume references, nested holders and lists retain their size across a full reload
tide_e2e_test(ownership) # Views `with ownership` and `without ownership`: this machine's player's entities, and the others
tide_e2e_test(ownership_events) # Event-time ownership, lifecycle/availability, replay and recipient privacy
tide_e2e_test(conditional)
tide_e2e_test(switch_values)
tide_e2e_test(input_bounds)
tide_e2e_test(structs)
tide_e2e_test(methods)
tide_e2e_test(overloads) # Default values, named arguments, and functions, methods and systems that share a name
tide_e2e_test(overloads_extern SOURCES e2e/overloads_extern.tide e2e/overloads_extern_c.c) # ...and C functions, which have neither
# virtual and override: a package's overrides of the game's code, and the game's of the package's. What only
# replaced code spawned is in no archetype, so the system that needs it matches nothing
tide_e2e_test(overrides SOURCES e2e/overrides/game.tide PACKAGES Expansion e2e/overrides/Expansion/expansion.tide
    WARNINGS "system 'Haunt' never runs")
tide_e2e_test(singleton_params) # Explicit singleton values, caller capabilities and local-field sidecars
tide_e2e_test(operators)
tide_e2e_test(events)
tide_e2e_test(events_lookup) # Verified event target rows and fallback after structural changes
tide_e2e_test(events_batch) # Queue-page runs preserve recording order, filters, defaults and C observers
tide_e2e_test(events_runs) # Runs of events taken in their own loop: found, moved, other and gone targets, against C
tide_e2e_test(commands)
# `with ownership` and `without ownership` on command handlers: by the sender, from two players, with and without its name
tide_e2e_test(command_ownership)
# Commands in channels, unordered ones, and a command of a file's bytes, in chunks: on a slow network too
tide_e2e_test(commands_channels)
set_tests_properties(tidec_e2e_commands_channels PROPERTIES TIMEOUT 300)
# Commands holding lists of ints, floats, enums, entities and structs: packed, repaired, bounded, refused, and in chunks
tide_e2e_test(command_lists)
add_test(NAME tidec_command_schema
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/command_schema"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/command_schema.cmake")
# The C# front end's API of Tide's built-ins, checked in, is what tidec writes now
add_test(NAME tidec_csharp_api
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/csharp_api/Tide.Builtins.g.cs"
        "-DCHECKED_IN=${PROJECT_SOURCE_DIR}/unity/com.tide.unity/Runtime/Api/Tide.Builtins.g.cs"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/csharp_api.cmake")
add_test(NAME tidec_map_layout
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/map_layout"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/map_layout.cmake")
add_test(NAME tidec_raw_texture_layout
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/raw_texture_layout"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/raw_texture_layout.cmake")
add_test(NAME tidec_task_layout
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/task_layout"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/task_layout.cmake")
tide_e2e_test(local)
# `local` fields of the match's components and singletons: this machine's, outside the match
tide_e2e_test(local_fields WARNINGS "'box' is declared mut but never written")
tide_e2e_test(local_fields_plain) # ...whose match is the same without them
tide_e2e_test(local_fields_net) # ...and what a client's wrong predictions do to them, on a network
tide_e2e_test(local_events) # Local handlers of the match's events: heard once, whatever a client predicted
tide_e2e_test(changed_events) # Changed<Health.value>: a field that changed over a tick, heard by local handlers
tide_e2e_test(dev_build) # `dev` declarations left out of a build without dev...
tide_add_game(tidec_e2e_dev_build_dev DEV SOURCES e2e/dev_build.tide NAME game # ...and in one with them
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/dev_build_test.c")
target_include_directories(tidec_e2e_dev_build_dev PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_dev_build_dev PRIVATE DEV_BUILD)
add_test(NAME tidec_e2e_dev_build_dev COMMAND tidec_e2e_dev_build_dev)
# A dev scene as a scenario, which --scene starts in with its fields or by its name alone
tide_add_game(tidec_e2e_dev_scene DEV SCENE "Battle { side = 100, alone = true }" SOURCES e2e/dev_scene.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/dev_scene_test.c")
target_include_directories(tidec_e2e_dev_scene PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_dev_scene COMMAND tidec_e2e_dev_scene)
tide_add_game(tidec_e2e_dev_scene_named DEV SCENE Battle SOURCES e2e/dev_scene.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/dev_scene_test.c")
target_include_directories(tidec_e2e_dev_scene_named PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_dev_scene_named PRIVATE NAMED_ONLY)
add_test(NAME tidec_e2e_dev_scene_named COMMAND tidec_e2e_dev_scene_named)
# Tweaks with their tweaks.json, read as constants without dev and from the match with it
tide_e2e_test(tweaks SOURCES e2e/tweaks/game.tide WARNINGS "'Gone' isn't a tweak of the game's")
tide_add_game(tidec_e2e_tweaks_dev DEV SOURCES e2e/tweaks/game.tide NAME game WARNINGS "'Gone' isn't a tweak of the game's"
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/tweaks_test.c")
target_include_directories(tidec_e2e_tweaks_dev PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_tweaks_dev PRIVATE TWEAKS_LIVE)
add_test(NAME tidec_e2e_tweaks_dev COMMAND tidec_e2e_tweaks_dev)
# A dev build's inspector: its packets, and changes to the match through the server and to the local world here
tide_add_game(tidec_e2e_inspect DEV SOURCES e2e/inspect.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/inspect_test.c")
target_include_directories(tidec_e2e_inspect PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_inspect COMMAND tidec_e2e_inspect)
tide_e2e_test(changed_match) # ...and taken by match handlers, in rounds while their own changes go on
# ...whose handlers changing what they watch without end stop the program
tide_add_game(tidec_e2e_changed_endless SOURCES e2e/changed_match.tide NAME game DEFINES ENDLESS
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/changed_match_test.c")
target_include_directories(tidec_e2e_changed_endless PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_changed_endless PRIVATE ENDLESS) # (DEFINES is the Tide code's: the host stops by an exit code)
add_test(NAME tidec_e2e_changed_endless COMMAND tidec_e2e_changed_endless changed_match_plain_host)
set_tests_properties(tidec_e2e_changed_endless PROPERTIES PASS_REGULAR_EXPRESSION "an endless chain of events: .*Changed<Unit.hp>")
tide_e2e_test(visibility_lifecycle) # Local availability differs from genuine match lifecycle
tide_e2e_test(visibility_host_lifecycle) # ...and what a host and a guest each hear of pieces destroyed and hidden
tide_e2e_test(local_events_same) # Events only local code handles: the match they cost nothing,
tide_e2e_test(local_events_plain) # ...which is the same without them
tide_e2e_test(verified_views) # `verified` parameters: what views read of the world the server confirmed
tide_e2e_test(verified_heap) # ...its text, lists, maps, sets and grids, from its own heap
tide_e2e_test(view_queries) # Queries in views and local handlers: blended, `verified`, or as an event's tick left them
tide_e2e_test(view_lookup_size) # Partial-field interpolation across many archetypes stays within WASM function limits
tide_e2e_test(task_clock_bounds) # Negative deadlines, saturating waits and signed tick wrap have defined C arithmetic
tide_e2e_test(view_bound_query) # ...and a view whose frag reads what it doesn't take, its parameters grown after its query was bound
tide_e2e_test(enums)
tide_e2e_test(scenes)
tide_e2e_test(scenes_local)
tide_e2e_test(scenes_fallback)
tide_e2e_test(scenes_switch) # Scene.Switch, and functions that load, switch and unload
tide_e2e_test(scenes_switch_local) # ...in local code, where the startup scene only comes back offline
tide_e2e_test(scene_filters) # with scene, without scene: systems, views and handlers by an entity's scene
tide_e2e_test(gui)
tide_e2e_test(gui_custom)
tide_e2e_test(text_arrays) # Arrays of text, lists and structs that hold them, each element its holder's own
tide_e2e_test(gui_animate) # GUI.Animate and a control's eased hover, press and focus
tide_e2e_test(fills) # Draw.Rect and Draw.Shape with a function that colors them, and Gradient's
tide_e2e_test(gui_entered) # TextField, IntField and FloatField with `out entered`: whether Enter ended the typing
tide_e2e_test(actions)
tide_e2e_test(tasks)
tide_e2e_test(tasks_local)
tide_e2e_test(tasks_local_fields) # Local tasks that read and write their entity's local fields, after a worker
tide_e2e_test(local_workers)
tide_e2e_test(task_handles LAYOUT)
tide_e2e_test(task_visibility)
tide_e2e_test(worker_handles)
tide_e2e_test(worker_priorities) # `priority:` on a local worker's call: order by priority, each level in turn, aging, cancelling, room
tide_e2e_test(comparisons_settled) # Comparisons that are always true or false: valid Tide, which builds under -Werror and gives its answer
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_task_handles PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_task_handles PRIVATE TIDE_TASK_MIGRATION=1)
endif()
tide_e2e_test(worker_values)
if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
    # Worker snapshots must preserve the debugger's typed local-list wrappers.
    tide_add_game(tidec_e2e_worker_values_visualizers VISUALIZERS
        SOURCES e2e/worker_values.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/worker_values_test.c")
    # VISUALIZERS needs debug info even in the MinGW Release preset.
    target_compile_options(tidec_e2e_worker_values_visualizers PRIVATE -g)
    target_include_directories(tidec_e2e_worker_values_visualizers PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    if(TIDE_PLATFORM)
        target_link_libraries(tidec_e2e_worker_values_visualizers PRIVATE tide_platform)
        target_compile_definitions(tidec_e2e_worker_values_visualizers PRIVATE TIDE_WORKER_THREADS=1)
    endif()
    add_test(NAME tidec_e2e_worker_values_visualizers COMMAND tidec_e2e_worker_values_visualizers)
endif()
tide_e2e_test(worker_grids)
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_scene_preparation PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_scene_preparation PRIVATE TIDE_WORKER_THREADS=1)
    target_link_libraries(tidec_e2e_scene_preparation_assets PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_scene_preparation_assets PRIVATE TIDE_WORKER_THREADS=1)
    target_link_libraries(tidec_e2e_local_workers PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_local_workers PRIVATE TIDE_WORKER_THREADS=1)
    target_link_libraries(tidec_e2e_worker_values PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_worker_values PRIVATE TIDE_WORKER_THREADS=1)
    target_link_libraries(tidec_e2e_worker_grids PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_worker_grids PRIVATE TIDE_WORKER_THREADS=1)
endif()
tide_e2e_test(tasks_flow)
tide_e2e_test(loops)
tide_e2e_test(constant_flow) # Known bool conditions agree for returns, switch exits, loops and out assignment
tide_e2e_test(strings)
# char: literals, a text's characters by index and by foreach, switch, keys, where they're kept, inputs and commands
tide_e2e_test(chars)
target_compile_definitions(tidec_e2e_chars PRIVATE CHARS_HASH=1185612214163706362ull)
tide_e2e_test(show_values)
tide_e2e_test(text_fields)
tide_e2e_test(lists)
tide_e2e_test(lists_held) # Lists in structs, and what stands in for lists inside lists
tide_e2e_test(lists_big SOURCES e2e/lists_big.tide e2e/lists_big_c.c) # Lists in chunks, and C reading them
tide_e2e_test(lists_resize) # Resize: a list sized in one call, a few elements or chunks of them
tide_e2e_test(lists_out SOURCES e2e/lists_out.tide e2e/lists_out_c.c) # `out List<T>`: lists C makes
tide_e2e_test(resident SOURCES e2e/resident.tide e2e/resident_c.c) # A match singleton's Resident field: a C library's state as the world's pages
tide_e2e_test(out_params SOURCES e2e/out_params.tide e2e/out_params_c.c) # `out` parameters and arguments, as C#'s
tide_e2e_test(generics) # Generic functions: inference, <> at calls, `has`, instantiations, a plain overload winning
tide_e2e_test(generic_structs) # Generic structs and methods: instantiations, methods with types of their own, `where`, inference through them
tide_e2e_test(loop_views) # Loops that keep a list's shape index it through a view: chunks, side by side, scratch, assets, snapshots
tide_e2e_test(json) # Json.Read<T> and Json.Write, and text as bytes, pieces and numbers
target_compile_definitions(tidec_e2e_json PRIVATE JSON_HASH=9747776051619718582ull)
tide_e2e_test(json_vectors) # ...vectors, quaternions and colors as arrays, sets as arrays, and maps by a number or an enum
target_compile_definitions(tidec_e2e_json_vectors PRIVATE JSON_VECTORS_CHECKS=46 JSON_VECTORS_HASH=3213805059950208566ull)
tide_e2e_test(optional_fields) # T? fields: in structs, components, singletons, scenes, events, commands and the input
target_compile_definitions(tidec_e2e_optional_fields PRIVATE OPTIONAL_FIELDS_HASH=3188615634171522954ull)
tide_e2e_test(grids SOURCES e2e/grids.tide e2e/grids_c.c) # Grids
tide_e2e_test(grid_values) # Grids code owns: locals, mut parameters, returns and Copy
tide_e2e_test(grid_bytes) # cells.ToBytes() and Grid3<T>.FromBytes(bytes): round trips, repairs, refusals, the bytes pinned
target_compile_definitions(tidec_e2e_grid_bytes PRIVATE GRID_BYTES_HASH=0xF9EAD962E215CDB8ull GRID_BYTES_SPOILED=3361)
tide_e2e_test(parallel) # Parallel loops over grids and lists
tide_e2e_test(parallel_list_batch) # Independent output lanes preserve exact reductions, calls and snapshots
tide_e2e_test(window_indices) # Task-local windows with global positions, offsets and partial writes
tide_e2e_test(parallel_work) # Unknown nested loop work must still select the worker pool
# These share the same behavioral check, with a different nested-loop form.
foreach(variant IN ITEMS condition step block constant)
    set(target tidec_e2e_parallel_work_${variant})
    tide_add_game(${target} SOURCES e2e/parallel_work_${variant}.tide NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/parallel_work_test.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    if(variant STREQUAL "constant")
        target_compile_definitions(${target} PRIVATE EXPECTED_ROUNDS=0u EXPECTED_TOTAL=45)
    endif()
    add_test(NAME ${target} COMMAND ${target})
endforeach()
tide_e2e_test(parallel_fill) # A singleton's lists filled in their tick, and short lists of costly steps, still use the pool
if(TIDE_PLATFORM) # ...the platform layer's threads, where there are some
    target_link_libraries(tidec_e2e_parallel_fill PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_parallel_fill PRIVATE TIDE_PARALLEL_FILL_THREADS=1)
endif()
tide_e2e_test(parallel_query) # Parallel loops over a query's rows send in their foreach's order, on any threads
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_parallel_query PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_parallel_query PRIVATE TIDE_PARALLEL_QUERY_THREADS=1)
endif()
tide_e2e_test(ordered_split) # A per-entity system that spawns and sends, its entities' order in runs on threads
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_ordered_split PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_ordered_split PRIVATE TIDE_ORDERED_SPLIT_THREADS=1)
endif()
tide_e2e_test(heaps) # Each owner's text and lists in a heap of its own: on threads, as bytes and in a delta, one thread's world
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_heaps PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_heaps PRIVATE TIDE_HEAPS_THREADS=1)
endif()
tide_e2e_test(row_heaps) # A per-entity system that changes its rows' text and lists, in runs on threads: one thread's world
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_row_heaps PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_row_heaps PRIVATE TIDE_ROW_HEAPS_THREADS=1)
endif()
tide_e2e_test(row_grids) # ...and its rows' grids: new chunks, cells set and zeroed, grids replaced and copied, a parallel loop, one thread's world
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_row_grids PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_row_grids PRIVATE TIDE_ROW_GRIDS_THREADS=1)
endif()
tide_e2e_test(guarded_rows) # ...and one whose guard lets few rows through shares those out, not its entities: every run and task has some, one thread's world
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_guarded_rows PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_guarded_rows PRIVATE TIDE_GUARDED_ROWS_THREADS=1)
endif()
tide_e2e_test(previous) # `previous` query bindings: the tick's start whatever ran since, on threads one thread's world, no part of the world
# ...and the same game with every loop gone through plainly (NO_LOOP_INDEXES), which prints the same tick by tick
tide_add_game(tidec_e2e_previous_plain NO_LOOP_INDEXES SOURCES e2e/previous.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/previous_test.c")
target_include_directories(tidec_e2e_previous_plain PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_previous_plain PRIVATE TIDE_PREVIOUS_PLAIN=1)
add_test(NAME tidec_e2e_previous_plain COMMAND tidec_e2e_previous_plain)
foreach(target tidec_e2e_previous tidec_e2e_previous_plain)
    set_tests_properties(${target} PROPERTIES TIMEOUT 300)
    if(TIDE_PLATFORM)
        target_link_libraries(${target} PRIVATE tide_platform)
        target_compile_definitions(${target} PRIVATE TIDE_PREVIOUS_THREADS=1)
    endif()
endforeach()
string(REPLACE ";" "|" TIDE_PREVIOUS_EMULATOR "${CMAKE_CROSSCOMPILING_EMULATOR}")
add_test(NAME tidec_previous_same
    COMMAND "${CMAKE_COMMAND}" "-DINDEXED=$<TARGET_FILE:tidec_e2e_previous>"
        "-DPLAIN=$<TARGET_FILE:tidec_e2e_previous_plain>" "-DEMULATOR=${TIDE_PREVIOUS_EMULATOR}"
        -DWORD=previousloops -DLEAST=6 -P "${CMAKE_CURRENT_SOURCE_DIR}/indexed_loops_same.cmake")
set_tests_properties(tidec_previous_same PROPERTIES TIMEOUT 600)
tide_e2e_test(fields) # Systems on different fields of one component or singleton at once: one thread's world, in place and beside a snapshot
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_fields PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_fields PRIVATE TIDE_FIELDS_THREADS=1)
endif()
tide_e2e_test(gather) # A per-entity system that only adds to its singletons: its rows on threads, their changes from a log in order
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_gather PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_gather PRIVATE TIDE_GATHER_THREADS=1)
endif()
tide_e2e_test(parallel_views) # A frame's parallel loops take the pool's threads, and a row's steps write its local fields
if(TIDE_PLATFORM)
    target_link_libraries(tidec_e2e_parallel_views PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_parallel_views PRIVATE TIDE_PARALLEL_VIEWS_THREADS=1)
endif()
tide_e2e_test(mesh SOURCES e2e/mesh.tide e2e/mesh_c.c) # Meshes, grids as textures, and C that draws
tide_e2e_test(mesh3d) # 3D meshes, their cameras, and instances
tide_e2e_test(draw_apis SOURCES e2e/draw_apis.tide e2e/draw_apis_c.c) # Separate drawing APIs and coordinates
tide_e2e_test(measure_text) # Draw.MeasureText: on the screen, under a camera and in a render target
tide_e2e_test(text) # Draw.Text at an anchor and in a weight, and measuring in one
tide_e2e_test(shaders) # frag and vert: what a mesh draw through them records
tide_e2e_test(compute) # GPU.Run, GPU lists' operations and indirect draws: what they record, in frame order
tide_e2e_test(instancing) # Instanced: lists of transforms and ordinary instance structs
tide_e2e_test(draw_values) # A draw's values: a struct after its vert and frag, sent once for the draw
tide_e2e_test(given_textures) # Several textures a draw gives, in order with their filters; a singleton's a function samples
tide_e2e_test(draw_helpers) # Shaded helpers bind only explicit parameters, forwarding attached local fields
tide_add_game(tidec_e2e_nested_split_debug SPLIT_CODE SPLIT_PLUMBING SOURCES e2e/nested.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/nested_test.c)
set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_nested_split_debug/game.c" APPEND PROPERTY COMPILE_OPTIONS -O0)
target_include_directories(tidec_e2e_nested_split_debug PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_nested_split_debug PRIVATE NESTED_HASH=9570809068599555149ull)
add_test(NAME tidec_e2e_nested_split_debug COMMAND tidec_e2e_nested_split_debug)

tide_e2e_test(crossplatform_text)
tide_e2e_test(devices)
tide_e2e_test(pause)
tide_e2e_test(claims) # Widgets a view draws itself: what's typed, and claiming the pointer and the keyboard
tide_e2e_test(cursor) # Cursor.Lock, asked each frame, and Cursor.locked, which the window says
tide_e2e_test(frame_time) # Frame.dt: the frame's length a host gives, read by local code with a match and with none
tide_e2e_test(session_main) # Session.Start() with no scene is Main, and Application.title the title setting
tide_e2e_test(net)
tide_e2e_test(view_time)
tide_e2e_test(net_no_input)
tide_e2e_test(net_ended)
tide_e2e_test(net_alone_seen) # Played alone, seeing part of the world: the server's ticks, taken rather than run again
tide_e2e_test(net_join_big) # A world that takes longer to send than the ticks kept
tide_e2e_test(guess) # Other players' inputs, guessed: their last ones for a while, then let go, but for [Absolute] fields
tide_e2e_test(predict) # Per-tick custom guesses and immediate action resets
tide_e2e_test(predict_near SOURCES e2e/predict_near.tide e2e/predict_near_c.c) # predictionRange: predicted ticks leave out what's far from the player, which ticks once confirmed
tide_add_game(tidec_e2e_predict_near_split SPLIT_CODE SOURCES e2e/predict_near.tide e2e/predict_near_c.c NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/predict_near_test.c)
target_include_directories(tidec_e2e_predict_near_split PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_predict_near_split COMMAND tidec_e2e_predict_near_split)
tide_e2e_test(predict_kept) # ...and a confirmed tick that leaves what's near as predicted keeps the predicted ticks after it
tide_e2e_test(predict_owned)
tide_e2e_test(owned_dependencies)
# A dense cyclic producer graph must stay data, rather than thousands of C
# branches that exhaust embedded Clang's stack under release optimization.
set(owned_dense_source "settings { prediction = Prediction.Owned; }\ncomponent Controlled { int value; }\nsingleton Shared { int value; }\nsingleton Unrelated { int calls; }\nscene Main;\nevent(PlayerJoined joined) Join() { Spawn(Controlled { }, Owner { player = joined.player }); }\n")
foreach(index RANGE 1 80)
    string(APPEND owned_dense_source "system Producer${index}(mut Shared value) { value.value++; }\n")
endforeach()
string(APPEND owned_dense_source "system Control(Shared shared, mut Controlled controlled) { controlled.value = shared.value; }\nsystem Waste(mut Unrelated value) { value.calls++; }\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/owned_dense.tide" "${owned_dense_source}")
tide_add_game(tidec_e2e_owned_dense SPLIT_CODE SOURCES "${CMAKE_CURRENT_BINARY_DIR}/owned_dense.tide" NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/owned_dense_test.c)
target_include_directories(tidec_e2e_owned_dense PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_owned_dense COMMAND tidec_e2e_owned_dense)
add_test(NAME tidec_owned_dense_codegen
    COMMAND "${CMAKE_COMMAND}" "-DGAME_C=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_e2e_owned_dense/game.c"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/owned_dense_codegen.cmake")
tide_add_game(tidec_e2e_owned_dependencies_split SPLIT_CODE SOURCES e2e/owned_dependencies.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/owned_dependencies_test.c)
target_include_directories(tidec_e2e_owned_dependencies_split PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_owned_dependencies_split COMMAND tidec_e2e_owned_dependencies_split)
tide_add_game(tidec_e2e_predict_owned_split SPLIT_CODE SOURCES e2e/predict_owned.tide NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/predict_owned_test.c)
target_include_directories(tidec_e2e_predict_owned_split PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_predict_owned_split COMMAND tidec_e2e_predict_owned_split)
tide_add_game(tidec_e2e_predict_range_control SOURCES e2e/predict_owned.tide NAME game DEFINES RANGE
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" e2e/predict_owned_test.c)
target_include_directories(tidec_e2e_predict_range_control PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(tidec_e2e_predict_range_control PRIVATE TIDE_TEST_RANGE=1)
add_test(NAME tidec_e2e_predict_range_control COMMAND tidec_e2e_predict_range_control)
tide_e2e_test(predict_fields) # Attribute-only input: no custom method or repair path
tide_e2e_test(predict_method) # Method-only input: no attribute defaults
tide_e2e_test(seen) # How late other players see what one does: from a key read to another's view
tide_e2e_test(random_net) # Generators through prediction and rollback, and the seed a server picks for its match
tide_e2e_test(blend)
tide_e2e_test(field_snap) # One field that jumped, `since.Snap()`, drawn as it is while the rest blends
tide_e2e_test(view_corrections) # Tagged presentation fields: correction accumulation, rotation and private lifetime
tide_e2e_test(big_world)
tide_e2e_test(crlf) # Windows line endings, kept by .gitattributes
tide_e2e_test(directives) # #if and the rest: what other versions of tide read is left out
# #define and #undef, and the build's symbols: --define's, DEBUG, and PACKAGE_<NAME> for each of its packages
tide_e2e_test(defines SOURCES e2e/defines/game.tide PACKAGES Extra e2e/defines/Extra/extra.tide DEFINES FAST WIDE SIDE=50
    BIG=-9223372036854775808 SMALL=255 SCALE=-2.5 FAR=0.1 "TITLE=Two \"words\", a \\ and a tab:\t." EMPTY= SLOW=false ARMY=Huge
    MANY=5000000000 SPOT_X=0.5 RED=0.25)
target_compile_definitions(tidec_e2e_defines PRIVATE DEFINES_DEBUG=$<IF:$<CONFIG:Debug>,1,0>)
tide_e2e_test(multi_file SOURCES e2e/multi_file/a_physics.tide e2e/multi_file/b_main.tide
    e2e/multi_file/c_combat.tide e2e/multi_file/d_items.tide)
tide_e2e_test(namespace_blocks SOURCES e2e/namespace_blocks/a_game.tide e2e/namespace_blocks/b_more.tide
    e2e/namespace_blocks/c_tools.tide) # `namespace Name { ... }`: several in a file, one opened twice, blocks in blocks
# What a game declares itself comes before what a namespace it imports has by that name
tide_e2e_test(using_own SOURCES e2e/using_own/a_lib.tide e2e/using_own/a_other.tide e2e/using_own/b_game.tide
    e2e/using_own/c_inner.tide)
# A package's code means its own names and its imports' (an enum Side(i), another package's Box), whatever
# the game declares globally; the game's code finds a package's function and frag past its own handler and function
tide_e2e_test(package_own SOURCES e2e/package_own/game.tide
    PACKAGES Shapes e2e/package_own/Shapes/shapes.tide Combat e2e/package_own/Combat/combat.tide)
tide_e2e_test(type_aliases SOURCES e2e/type_aliases/a_aliases.tide e2e/type_aliases/b_game.tide
    e2e/type_aliases/c_consumer.tide e2e/type_aliases/z_types.tide) # Closed aliases retain canonical values and declaration-site name binding
tide_e2e_test(alias_assets SOURCES e2e/alias_assets.tide
    PACKAGES AliasKit e2e/alias_assets/AliasKit/kit.tide) # Mesh assets and checked references through closed aliases
add_test(NAME tidec_alias_canonical_array
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/alias_canonical_array"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/alias_canonical_array.cmake")
tide_e2e_test(extern SOURCES e2e/extern.tide e2e/extern_noise.tide e2e/extern_c.c) # C functions, from the game's C file
tide_e2e_test(extern_system SOURCES e2e/extern_system.tide e2e/extern_system_c.c) # Systems written in C, and their rows
if(TIDE_PLATFORM) # ...on the platform layer's threads, where there are some
    target_link_libraries(tidec_e2e_extern_system PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_extern_system PRIVATE TIDE_EXTERN_SYSTEM_THREADS=1)
endif()
tide_e2e_test(cpp SOURCES e2e/cpp.tide e2e/cpp_code.cpp) # ...and from its C++ file, with no C++ runtime
tide_e2e_test(fails SOURCES e2e/fails.tide e2e/fails_c.c) # Errors as values, and T?
if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
    # The names `is` gives must be the debugger's typed list wrappers, as other list locals are.
    tide_add_game(tidec_e2e_fails_visualizers VISUALIZERS
        SOURCES e2e/fails.tide e2e/fails_c.c NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/fails_test.c")
    target_compile_options(tidec_e2e_fails_visualizers PRIVATE -g) # VISUALIZERS needs debug info in every preset
    target_include_directories(tidec_e2e_fails_visualizers PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME tidec_e2e_fails_visualizers COMMAND tidec_e2e_fails_visualizers)
endif()
tide_e2e_test(constants SOURCES e2e/constants/a_tuning.tide e2e/constants/b_main.tide)
tide_e2e_test(constant_tables) # Array and list constants written out, read by index, count and foreach in match code, views and workers
tide_e2e_test(settings SOURCES e2e/settings.tide e2e/settings_more.tide) # Several blocks, in two files, are one list
tide_e2e_test(profile SOURCES e2e/profile.tide e2e/profile_combat.tide) # What ticks and frames say to a host's profiler
tide_e2e_test(handover)
tide_e2e_test(players) # 270 loopback players, including indices beyond a byte
tide_e2e_test(players_ceiling) # Exact shared ceiling, sparse highest-slot connection and recovery
tide_e2e_test(delta)
if(TIDE_PLATFORM)
    # grid.Decode: the engine's PNG reader against the platform's writer, and a PNG decoded in the match
    tide_e2e_test(decode)
    target_include_directories(tidec_e2e_decode PRIVATE "${PROJECT_SOURCE_DIR}/platform/src")
    target_link_libraries(tidec_e2e_decode PRIVATE tide_platform)
    # await Web.Fetch, against a server on this machine (platform/tests/fetch_routes.mjs): natively through
    # the platform's HTTP client, and in a page through the page's fetch, served by the test's own server
    if(TIDE_WEB)
        tide_add_game(tidec_e2e_fetch_web SOURCES e2e/fetch.tide NAME game HOST "${CMAKE_CURRENT_SOURCE_DIR}/e2e/fetch_web.c" WINDOW)
        target_include_directories(tidec_e2e_fetch_web PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(tidec_e2e_fetch_web PRIVATE tide_platform)
        tide_web_page(tidec_e2e_fetch_web SHELL "${PROJECT_SOURCE_DIR}/platform/web/test_shell.html")
        add_test(NAME tidec_e2e_fetch_web
            COMMAND "${TIDE_NODE}" "${PROJECT_SOURCE_DIR}/cmake/run_web_served_test.mjs" "${TIDE_BROWSER}"
                "$<TARGET_FILE_DIR:tidec_e2e_fetch_web>/tidec_e2e_fetch_web.html"
                "${CMAKE_CURRENT_BINARY_DIR}/tidec_e2e_fetch_web-browser"
                --routes "${PROJECT_SOURCE_DIR}/platform/tests/fetch_routes.mjs")
        # The guard around the runner's own 100 seconds and what it asks the page after them (cmake/WebTest.cmake)
        set_tests_properties(tidec_e2e_fetch_web PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 150)
    elseif(NOT TIDE_ANDROID AND NOT TIDE_IOS AND TIDE_NODE)
        tide_add_game(tidec_e2e_fetch SOURCES e2e/fetch.tide NAME game
            HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/fetch_test.c")
        target_include_directories(tidec_e2e_fetch PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(tidec_e2e_fetch PRIVATE tide_platform)
        add_test(NAME tidec_e2e_fetch
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/fetch.mjs" "$<TARGET_FILE:tidec_e2e_fetch>")
        set_tests_properties(tidec_e2e_fetch PROPERTIES TIMEOUT 120)
    endif()
endif()

# An endless chain of events stops the program, naming the event: here past
# 1000 deep, so it stops quickly.
tide_add_game(tidec_e2e_chain_endless SOURCES e2e/chain_endless.tide NAME game
    HOST "${CMAKE_CURRENT_SOURCE_DIR}/e2e/chain_endless_main.c")
target_compile_definitions(tidec_e2e_chain_endless PRIVATE TIDE_MAX_CHAIN=1000u)
add_test(NAME tidec_e2e_chain_endless COMMAND tidec_e2e_chain_endless)
set_tests_properties(tidec_e2e_chain_endless PROPERTIES TIMEOUT 30
    PASS_REGULAR_EXPRESSION "an endless chain of events: P[io]ng is 1000 deep in one tick")

# Safety tests: each safety/<name>.tide is a game of Tide alone that tries to
# make the generated C or the engine do something undefined: an index anywhere,
# a handle to nothing, numbers at their limits, a comparison that lies. No Tide
# code can corrupt memory, so each ends in a defined
# way: it runs to the end having said what its first lines expect, or stops
# with the engine's own message (safety/expect_safety.cmake). They mean the
# most under sanitizers (-DTIDE_SANITIZE=ON), where a read or write out of
# bounds or an undefined operation is a report, and a report fails the test;
# without them they still pin what each case gives, the same on every platform.
# safety/host.c runs them as a session would: snapshots that share the world's
# pages, views between ticks, the world as bytes and back; on the platform
# layer's threads where there's one.
file(GLOB TIDE_SAFETY_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/safety/*.tide")
string(REPLACE ";" "|" TIDE_SAFETY_EMULATOR "${CMAKE_CROSSCOMPILING_EMULATOR}")
foreach(source IN LISTS TIDE_SAFETY_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    set(target tidec_safety_${name})
    tide_add_game(${target} SOURCES safety/${name}.tide NAME game
        HOST "${CMAKE_CURRENT_SOURCE_DIR}/safety/host.c")
    if(TIDE_PLATFORM)
        target_link_libraries(${target} PRIVATE tide_platform)
        target_compile_definitions(${target} PRIVATE TIDE_SAFETY_THREADS=1)
        if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
            target_compile_definitions(${target} PRIVATE TIDE_SAFETY_RENDERER=1)
        endif()
    endif()
    add_test(NAME ${target}
        COMMAND "${CMAKE_COMMAND}"
            "-DRUN=$<TARGET_FILE:${target}>"
            "-DEMULATOR=${TIDE_SAFETY_EMULATOR}"
            "-DSOURCE=${source}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/safety/expect_safety.cmake")
    set_tests_properties(${target} PROPERTIES TIMEOUT 300 LABELS safety)
    # One that draws (`// draws` among its first lines) goes through the
    # renderer too, where tests have a window and a GPU for it (label `gpu`)
    file(STRINGS "${source}" draws LIMIT_COUNT 1 REGEX "^// draws")
    if(draws AND TIDE_PLATFORM AND NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
        add_test(NAME ${target}_gpu
            COMMAND "${CMAKE_COMMAND}"
                "-DRUN=$<TARGET_FILE:${target}>"
                "-DEMULATOR=${TIDE_SAFETY_EMULATOR}"
                "-DSOURCE=${source}"
                -DGPU=gpu
                -P "${CMAKE_CURRENT_SOURCE_DIR}/safety/expect_safety.cmake")
        set_tests_properties(${target}_gpu PROPERTIES TIMEOUT 300 LABELS "safety;gpu")
    endif()
endforeach()

# Error tests: each errors/<name>.tide must fail to compile, and tidec's output
# must contain the text on the file's first line, written as `// expect: <text>`.
# A folder errors/<name>/ is one program of several files.
add_test(NAME tidec_diagnostics_frontend_cli
    COMMAND "${CMAKE_COMMAND}"
        "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/diagnostics_frontend_cli"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/diagnostics_frontend_cli.cmake")

file(GLOB TIDE_ERROR_TESTS CONFIGURE_DEPENDS LIST_DIRECTORIES true "${CMAKE_CURRENT_SOURCE_DIR}/errors/*")
foreach(source IN LISTS TIDE_ERROR_TESTS)
    if(NOT IS_DIRECTORY "${source}" AND NOT source MATCHES "\\.tide$")
        continue()
    endif()
    get_filename_component(name "${source}" NAME_WE)
    add_test(NAME tidec_error_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/errors"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_error.cmake")
endforeach()
# A recursive helper's image parameter, followed once a place: following every path through it never ended
set_tests_properties(tidec_error_image_recursive_helper_paths PROPERTIES TIMEOUT 60)

# Build code's errors that only running it finds (docs/spec.md, Build code): as the error tests, with the compiler and
# the engine's sources it's built with. Each has a folder of its own, where its program is kept.
file(GLOB TIDE_BUILD_ERROR_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/build_errors/*.tide")
foreach(source IN LISTS TIDE_BUILD_ERROR_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    add_test(NAME tidec_build_error_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/build_errors/${name}"
            "-DBUILD_CC=${TIDE_BUILD_CC}"
            "-DBUILD_INCLUDE=${PROJECT_SOURCE_DIR}/engine/include"
            "-DBUILD_ENGINE=${PROJECT_SOURCE_DIR}/engine/src"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_error.cmake")
endforeach()

# Warning tests: each warnings/<name>.tide must compile, with as many warnings
# as its first line says, `// warnings: <count>`, and each text on its
# `// expect: <text>` lines somewhere in what tidec says: warnings and notes.
file(GLOB TIDE_WARNING_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/warnings/*.tide")
foreach(source IN LISTS TIDE_WARNING_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    add_test(NAME tidec_warning_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/warnings"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_warnings.cmake")
endforeach()

# Scale test: a big game of many namespaces, made up at test time, which tidec
# has to compile within a generous time (see scale/scale.cmake): codegen's
# time must not grow with the game's size squared.
add_test(NAME tidec_scale
    COMMAND "${CMAKE_COMMAND}"
        "-DTIDEC=${TIDEC_PATH}"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/scale"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/scale/scale.cmake")
set_tests_properties(tidec_scale PROPERTIES TIMEOUT 600)

# tide_add_game packs again when a file an asset glob matched is deleted or
# added (asset_deletion.cmake): a project of its own, built with Ninja.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS AND CMAKE_GENERATOR MATCHES "Ninja")
    add_test(NAME tide_add_game_asset_deletion
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DENGINE=${PROJECT_SOURCE_DIR}"
            "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/asset_deletion"
            "-DTOOLCHAIN=${CMAKE_TOOLCHAIN_FILE}"
            "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/asset_deletion.cmake")
    set_tests_properties(tide_add_game_asset_deletion PROPERTIES TIMEOUT 600)
    if(TIDE_NODE)
        add_test(NAME tide_add_game_retarget_dependencies
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/retarget_dependencies.mjs"
                "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/retarget-dependencies" "${PROJECT_SOURCE_DIR}"
                "${CMAKE_COMMAND}" "${CMAKE_TOOLCHAIN_FILE}" "${CMAKE_MAKE_PROGRAM}")
        set_tests_properties(tide_add_game_retarget_dependencies PROPERTIES TIMEOUT 120)
    endif()
endif()

# Restrict lane parameters and sparse presence/fallback columns together must
# fit WebAssembly's declaration limit, even for a game at the component limit.
if(TIDE_NODE)
    set(TIDE_ROWS_PARAMETER_ARGS "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/rows-parameters" "${PROJECT_SOURCE_DIR}")
    if(TIDE_WEB)
        list(APPEND TIDE_ROWS_PARAMETER_ARGS "${TIDE_CLANG}" "${CMAKE_C_COMPILER_TARGET}" "${CMAKE_SYSROOT}")
    endif()
    add_test(NAME tidec_rows_parameters
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/rows/parameters.mjs" ${TIDE_ROWS_PARAMETER_ARGS})
    set_tests_properties(tidec_rows_parameters PROPERTIES TIMEOUT 120)
endif()

# Schedule tests: `tidec --schedule` on schedule/<name>.tide must print
# schedule/<name>.txt exactly.
file(GLOB TIDE_SCHEDULE_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/schedule/*.tide")
foreach(source IN LISTS TIDE_SCHEDULE_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(dir "${source}" DIRECTORY)
    add_test(NAME tidec_schedule_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DEXPECTED=${dir}/${name}.txt"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_schedule.cmake")
endforeach()

# The schedule against a run's measured times (tidec --schedule --measured): the longest chain of waits.
add_test(NAME tidec_schedule_measured
    COMMAND "${CMAKE_COMMAND}"
        "-DTIDEC=${TIDEC_PATH}"
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/measured/measured.tide"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/measured/measured.txt"
        -DMEASURED=measured.json -DRELATIVE=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_schedule.cmake")

add_test(NAME tidec_unity_folder_names
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/unity_folder_names"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/unity_folder_names.cmake")

add_test(NAME tidec_declarations_only
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/declarations_only"
            "-DCC=${TIDE_CLANG}" "-DTARGET=${CMAKE_C_COMPILER_TARGET}" "-DSYSROOT=${CMAKE_SYSROOT}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/declarations_only.cmake")
add_test(NAME tidec_prefab_error_once
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/prefab_error_once"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/prefab_error_once.cmake")
add_test(NAME tidec_scene_startup
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/scene_startup"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/scene_startup.cmake")
add_test(NAME tidec_edit_errors_alone
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/edit_errors_alone"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/edit_errors_alone.cmake")

# Outline tests: `tidec --outline` on outline/<name>.tide, run in its folder so the paths it prints are the
# file's name, must print outline/<name>.json exactly.
file(GLOB TIDE_OUTLINE_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/outline/*.tide")
foreach(source IN LISTS TIDE_OUTLINE_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(dir "${source}" DIRECTORY)
    add_test(NAME tidec_outline_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DEXPECTED=${dir}/${name}.json"
            "-DOPTION=--outline"
            "-DRELATIVE=ON"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_schedule.cmake")
endforeach()

# Shader tests: `tidec --shaders` on shaders/<name>.tide must print
# shaders/<name>.txt exactly: the WGSL of each shader its mesh draw calls draw
# through and its GPU runs run.
file(GLOB TIDE_SHADER_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.tide")
if(TIDE_NODE)
    add_test(NAME tidec_shader_names_all
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/shader_names.mjs" "${TIDEC_PATH}"
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "${CMAKE_CURRENT_BINARY_DIR}/shader_names")
    set_tests_properties(tidec_shader_names_all PROPERTIES TIMEOUT 180)
    get_filename_component(compiler_bin "${TIDE_CLANG}" DIRECTORY)
    find_program(TIDE_LLVM_READOBJ NAMES llvm-readobj llvm-readobj-23 llvm-readobj-22 llvm-readobj-21
        llvm-readobj-20 llvm-readobj-19 llvm-readobj-18 HINTS "${compiler_bin}")
    find_program(TIDE_LD64 NAMES ld64.lld HINTS "${compiler_bin}")
    if(TIDE_LLVM_READOBJ)
        set(macho_test)
        if(TIDE_LD64)
            set(macho_test macho)
        endif()
        add_test(NAME tide_cli_shipping_exports
            COMMAND "${TIDE_NODE}" "${PROJECT_SOURCE_DIR}/compiler/cli/tests/exports_test.mjs"
                "${TIDE_CLANG}" "${TIDE_LLVM_READOBJ}" "${PROJECT_SOURCE_DIR}/platform/android/game.exports"
                "${CMAKE_CURRENT_BINARY_DIR}/shipping_exports" ${macho_test})
    endif()
endif()
foreach(source IN LISTS TIDE_SHADER_TESTS)
    get_filename_component(name "${source}" NAME_WE)
    get_filename_component(dir "${source}" DIRECTORY)
    add_test(NAME tidec_shaders_${name}
        COMMAND "${CMAKE_COMMAND}"
            "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${source}"
            "-DEXPECTED=${dir}/${name}.txt"
            "-DOPTION=--shaders"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_schedule.cmake")
endforeach()

# ...and their SPIR-V, Vulkan's, which spirv-val takes, where there's one
# (cmake/VulkanTests.cmake).
if(TIDE_SPIRV_VAL)
    foreach(source IN LISTS TIDE_SHADER_TESTS)
        get_filename_component(name "${source}" NAME_WE)
        add_test(NAME tidec_spirv_${name}
            COMMAND "${CMAKE_COMMAND}"
                "-DTIDEC=${TIDEC_PATH}"
                "-DSOURCE=${source}"
                "-DSPIRV_VAL=${TIDE_SPIRV_VAL}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/spirv/${name}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_spirv.cmake")
    endforeach()
endif()

# ...and their HLSL, Unity's, which fxc compiles, where there's one
# (cmake/HlslTests.cmake).
if(TIDE_FXC)
    foreach(source IN LISTS TIDE_SHADER_TESTS)
        get_filename_component(name "${source}" NAME_WE)
        add_test(NAME tidec_hlsl_${name}
            COMMAND "${CMAKE_COMMAND}"
                "-DTIDEC=${TIDEC_PATH}"
                "-DSOURCE=${source}"
                "-DFXC=${TIDE_FXC}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/hlsl/${name}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_hlsl.cmake")
    endforeach()
endif()

# WGSL as the translators take it beyond what tidec's frags and verts write:
# compute kernels, storage buffers, workgroup memory, barriers and atomics
# (notes/compute.md), each wgsl/*.wgsl through SPIR-V and spirv-val, and
# through HLSL and fxc, where there are those; wgsl/refused/*.wgsl refused by both.
if(TARGET tide_spirv_shaders)
    add_executable(tide_wgsl_translate wgsl_translate.c "${PROJECT_SOURCE_DIR}/compiler/src/spirv.c"
        "${PROJECT_SOURCE_DIR}/compiler/src/hlsl.c")
    target_include_directories(tide_wgsl_translate PRIVATE "${PROJECT_SOURCE_DIR}/compiler/src")
    target_link_libraries(tide_wgsl_translate PRIVATE tide_flags)
    file(GLOB TIDE_WGSL_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/wgsl/*.wgsl")
    foreach(source IN LISTS TIDE_WGSL_TESTS)
        get_filename_component(name "${source}" NAME_WE)
        if(TIDE_SPIRV_VAL)
            add_test(NAME wgsl_spirv_${name}
                COMMAND "${CMAKE_COMMAND}" "-DTOOL=$<TARGET_FILE:tide_wgsl_translate>" "-DSOURCE=${source}" -DMODE=spv
                    "-DSPIRV_VAL=${TIDE_SPIRV_VAL}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/wgsl"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_wgsl.cmake")
        endif()
        if(TIDE_FXC)
            add_test(NAME wgsl_hlsl_${name}
                COMMAND "${CMAKE_COMMAND}" "-DTOOL=$<TARGET_FILE:tide_wgsl_translate>" "-DSOURCE=${source}" -DMODE=hlsl
                    "-DFXC=${TIDE_FXC}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/wgsl"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_wgsl.cmake")
        endif()
    endforeach()
    file(GLOB TIDE_WGSL_REFUSED CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/wgsl/refused/*.wgsl")
    foreach(source IN LISTS TIDE_WGSL_REFUSED)
        get_filename_component(name "${source}" NAME_WE)
        add_test(NAME wgsl_refused_${name}
            COMMAND "${CMAKE_COMMAND}" "-DTOOL=$<TARGET_FILE:tide_wgsl_translate>" "-DSOURCE=${source}" -DMODE=refuse
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/wgsl" -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_wgsl.cmake")
    endforeach()
endif()

# The mesh files' reader on its own (src/mesh_files.c): the numbers it reads,
# what it refuses, and that a file cut or wrong anywhere is never read past
# its bytes. The language server reads a game's files at every keystroke.
if(TARGET tidec_core)
    add_executable(tidec_recompile_tests recompile_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_recompile_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_recompile_tests PRIVATE RECOMPILE_WORK="${CMAKE_CURRENT_BINARY_DIR}/recompile")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/recompile")
    target_link_libraries(tidec_recompile_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_recompile COMMAND tidec_recompile_tests)
    add_executable(tidec_shader_names_tests shader_names_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_shader_names_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_shader_names_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_shader_names COMMAND tidec_shader_names_tests)
    add_executable(tidec_asset_usage_tests asset_usage_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_asset_usage_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_asset_usage_tests PRIVATE ASSET_USAGE_ROOT="${PROJECT_SOURCE_DIR}"
        ASSET_USAGE_WORK="${CMAKE_CURRENT_BINARY_DIR}/asset_usage")
    target_link_libraries(tidec_asset_usage_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_asset_usage COMMAND tidec_asset_usage_tests)
    add_executable(tidec_lexer_tests lexer_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_lexer_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_lexer_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_lexer COMMAND tidec_lexer_tests)
    add_executable(tidec_fbx_files_tests fbx_files_test.c fbx_parity_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_fbx_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_fbx_files_tests PRIVATE FBX_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/e2e/fbx"
        FBX_WORK="${CMAKE_CURRENT_BINARY_DIR}/fbx_cache")
    target_link_libraries(tidec_fbx_files_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_fbx_files COMMAND tidec_fbx_files_tests)
    set_tests_properties(tidec_fbx_files PROPERTIES TIMEOUT 180)
    add_executable(tidec_asset_cache_tests asset_cache_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_asset_cache_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_asset_cache_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_asset_cache COMMAND tidec_asset_cache_tests)
    add_executable(tidec_mesh_files_tests mesh_files_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_mesh_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_mesh_files_tests PRIVATE tide tidec_core) # The engine for the harness's clock
    add_test(NAME tidec_mesh_files COMMAND tidec_mesh_files_tests)
    # A mesh's levels of detail on their own (src/mesh_lod.c)
    add_executable(tidec_mesh_lod_tests mesh_lod_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_mesh_lod_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_mesh_lod_tests PRIVATE MESH_LOD_WORK="${CMAKE_CURRENT_BINARY_DIR}/mesh_lod")
    target_link_libraries(tidec_mesh_lod_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_mesh_lod COMMAND tidec_mesh_lod_tests)
    add_executable(tidec_model_metadata_tests test_model_metadata.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_model_metadata_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_model_metadata_tests PRIVATE MODEL_METADATA_WORK="${CMAKE_CURRENT_BINARY_DIR}/model_metadata")
    target_link_libraries(tidec_model_metadata_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_model_metadata COMMAND tidec_model_metadata_tests)
    add_executable(tidec_asset_files_tests asset_files_test.c asset_disk_cache_test.c mesh_variants_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_asset_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_asset_files_tests PRIVATE ASSET_FILES_WORK="${CMAKE_CURRENT_BINARY_DIR}/asset_files")
    target_link_libraries(tidec_asset_files_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_asset_files COMMAND tidec_asset_files_tests)
    if(TIDE_NODE)
        add_test(NAME tidec_asset_disk_cache
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/asset_cache_test.mjs"
                "$<TARGET_FILE:tidec>" "${CMAKE_CURRENT_BINARY_DIR}/asset-cache-processes")
    endif()
    add_executable(tidec_pack_fingerprint_tests pack_fingerprint_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_pack_fingerprint_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_pack_fingerprint_tests PRIVATE
        PACK_FINGERPRINT_MODEL="${CMAKE_CURRENT_SOURCE_DIR}/e2e/skinned/model.glb")
    target_link_libraries(tidec_pack_fingerprint_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_pack_fingerprint COMMAND tidec_pack_fingerprint_tests)
    add_executable(tidec_psd_files_tests psd_files_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_psd_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_psd_files_tests PRIVATE PSD_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/e2e/assets/psds")
    target_link_libraries(tidec_psd_files_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_psd_files COMMAND tidec_psd_files_tests)
    add_executable(tidec_image_files_tests image_files_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_image_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_image_files_tests PRIVATE IMAGE_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/e2e/assets/images")
    target_link_libraries(tidec_image_files_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_image_files COMMAND tidec_image_files_tests)
    add_executable(tidec_texture_compress_tests texture_compress_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_texture_compress_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tidec_texture_compress_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_texture_compress COMMAND tidec_texture_compress_tests)
    add_executable(tidec_audio_files_tests audio_files_test.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tidec_audio_files_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(tidec_audio_files_tests PRIVATE AUDIO_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/e2e/audio_import"
        AUDIO_WORK="${CMAKE_CURRENT_BINARY_DIR}/audio_files")
    target_link_libraries(tidec_audio_files_tests PRIVATE tide tidec_core)
    add_test(NAME tidec_audio_files COMMAND tidec_audio_files_tests)
endif()

# Debuggers stopping in Tide code (debugger/): a game built as tide's debug builds are, with its natvis in its
# .pdb, under Windows' own debugger engine on Windows, and LLDB with the game's LLDB views where there's an LLDB.
# The game's code unoptimized whatever the build type, and its generated plumbing optimized, as tide builds a game
# to debug it.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
    tide_add_game(tidec_debugger_fixture VISUALIZERS SPLIT_PLUMBING SOURCES debugger/fixture.tide NAME game
        HOST "${CMAKE_CURRENT_SOURCE_DIR}/debugger/fixture_main.c")
    target_compile_options(tidec_debugger_fixture PRIVATE -O0 -g)
    if(WIN32 AND NOT MINGW)
        add_executable(tide_dbgeng_drive debugger/dbgeng_drive.c)
        target_link_libraries(tide_dbgeng_drive PRIVATE tide_flags)
        add_test(NAME tidec_debugger_natvis
            COMMAND "${CMAKE_COMMAND}" "-DDRIVE=$<TARGET_FILE:tide_dbgeng_drive>"
                "-DPROGRAM=$<TARGET_FILE:tidec_debugger_fixture>" "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/debugger/fixture.tide"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/debugger_natvis" -P "${CMAKE_CURRENT_SOURCE_DIR}/debugger/natvis_test.cmake")
    endif()
    # LLDB on Linux, where CI installs it beside clang; elsewhere with -DTIDE_LLDB=<lldb>. Windows' LLDB can't
    # read the heaps' thread-locals, which the natvis test covers there.
    if(NOT WIN32 AND NOT APPLE AND NOT DEFINED TIDE_LLDB)
        string(REGEX MATCH "^[0-9]+" clang_major "${CMAKE_C_COMPILER_VERSION}")
        find_program(TIDE_LLDB NAMES lldb lldb-${clang_major} HINTS "$ENV{LLVM_ROOT}/bin")
    endif()
    if(TIDE_LLDB)
        add_test(NAME tidec_debugger_lldb
            COMMAND "${CMAKE_COMMAND}" "-DLLDB=${TIDE_LLDB}" "-DPROGRAM=$<TARGET_FILE:tidec_debugger_fixture>"
                "-DVIEWS=${CMAKE_CURRENT_BINARY_DIR}/tide/tidec_debugger_fixture/game_lldb.py"
                "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/debugger/fixture.tide"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/debugger_lldb" -P "${CMAKE_CURRENT_SOURCE_DIR}/debugger/lldb_test.cmake")
    endif()
endif()

if(TIDE_NODE)
    add_test(NAME tidec_read_target_builtin COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/read_target_builtin.mjs" "${TIDEC_PATH}" "${PROJECT_SOURCE_DIR}")
endif()
tide_e2e_test(storage) # The server's store from match code: saves, loads, deletes and listings, the same on every machine
if(TIDE_PLATFORM AND NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
    # ...and a desktop's own files, in a folder of the test's, with requests on the provider's own thread. (A page's
    # files have no thread, and are the browser's to keep: none in the page tests' runner)
    target_link_libraries(tidec_e2e_storage PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_storage PRIVATE STORAGE_PLATFORM=1)
endif()
tide_e2e_test(storage_await LAYOUT) # Match tasks that await the store's loads and listings: in the same tick on every machine
if(TIDE_PLATFORM)
    # A hot reload's migration carries the waiting tasks over (tide_migrate_world)
    target_link_libraries(tidec_e2e_storage_await PRIVATE tide_platform)
    target_compile_definitions(tidec_e2e_storage_await PRIVATE STORAGE_MIGRATION=1)
endif()
tide_e2e_test(storage_await_shards) # ...and ask again on the shard their entity crosses to while they wait
tide_e2e_test(storage_shards_rerun) # A shard's tick run again keeps only what the run that stands asked of the store
tide_e2e_test(storage_await_hidden) # ...in a game that hides state, where the server's run of a task alone has its answer
tide_e2e_test(managed_store) # A hosted match's store (tide/managed_run.h, built natively) against a fake service
tide_e2e_test(managed_store_shards) # ...and a sharded world's shard: its start, and going on from its journal
# The header alone: none of the platform layer it's beside, as a managed reactor has none
target_include_directories(tidec_e2e_managed_store PRIVATE "${PROJECT_SOURCE_DIR}/platform/include")
target_include_directories(tidec_e2e_managed_store_shards PRIVATE "${PROJECT_SOURCE_DIR}/platform/include")

# Visual scripting (notes/visual-scripting.md). Every .tide file of the repository made a graph and read back: the
# same syntax tree
add_test(NAME tidec_graph_roundtrip
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DROOT=${PROJECT_SOURCE_DIR}"
        "-DLIST=${CMAKE_CURRENT_BINARY_DIR}/graph_roundtrip.txt" -P "${CMAKE_CURRENT_SOURCE_DIR}/graph_roundtrip.cmake")
# A graph's errors name its nodes: inputs with no wire at their nodes, and around them the rest is still checked: a
# call of what nothing declares at the call's node, a wrong type after a hole. A hole itself is said once.
add_test(NAME tidec_graph_errors
    COMMAND "${CMAKE_COMMAND}" "-DTIDEC=${TIDEC_PATH}" "-DGRAPH=${CMAKE_CURRENT_SOURCE_DIR}/graph/graph_errors.tidegraph"
        "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/graph-errors"
        "-DEXPECT=graph_errors[.]tidegraph:@22: error: node 22's 'target' isn't connected.*:@23: error: node 23's argument 2 isn't connected.*:@26: error: node 26's 'cond' isn't connected.*:@15: error: unknown function 'Bonus'.*:@29: error: can't assign bool to int"
        -DERRORS=5
        -P "${CMAKE_CURRENT_SOURCE_DIR}/graph/graph_errors.cmake")
# A game written as a graph, with what converted files don't have
tide_add_game(tidec_e2e_graph_nodes SOURCES graph/graph_nodes.tidegraph NAME game
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/graph/graph_nodes_test.c")
target_include_directories(tidec_e2e_graph_nodes PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME tidec_e2e_graph_nodes COMMAND tidec_e2e_graph_nodes)
# End-to-end tests built from their .tide files made graphs, beside them in the build tree, and run with the same
# tests: the game a graph is behaves as its Tide does (crossplatform's pinned bits too)
function(tide_e2e_graph_test name)
    set(graph "${CMAKE_CURRENT_BINARY_DIR}/graph/${name}.tidegraph")
    add_custom_command(OUTPUT "${graph}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/graph"
        COMMAND "${TIDEC_PATH}" --to-graph "${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}.tide" -o "${graph}"
        DEPENDS ${TIDEC_DEPENDS} "${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}.tide" VERBATIM)
    set(target tidec_e2e_graph_${name})
    tide_add_game(${target} SOURCES "${graph}" NAME game
        HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/${name}_test.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    add_test(NAME ${target} COMMAND ${target})
endfunction()
foreach(name IN ITEMS conditional structs methods overloads operators events commands enums switch_values loops strings
        lists maps generics generic_structs tasks actions sort defaults properties queries
        local_events increments crossplatform random world_functions)
    tide_e2e_graph_test(${name})
endforeach()

# The C# front end (compiler/csharp, notes/csharp-front-end.md): game C# lowered to Tide, which this tidec must then
# compile with no warning, and its errors' and quick fixes' expectations. It needs .NET 8's SDK, which tide's own
# build doesn't: without one there's no such test.
find_program(TIDE_DOTNET NAMES dotnet)
if(TIDE_DOTNET)
    add_test(NAME tide_csharp
        COMMAND "${CMAKE_COMMAND}" "-DDOTNET=${TIDE_DOTNET}" "-DTIDEC=${TIDEC_PATH}"
            "-DSOURCE=${PROJECT_SOURCE_DIR}/compiler/csharp" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/csharp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/csharp_test.cmake")
endif()
