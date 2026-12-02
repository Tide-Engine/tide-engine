# A small 2D duel to play in a window or in the docs site.
# The match is game.tide and physics.tide. The rest is what a machine shows of it.
set(DUEL_SOURCES effects.tide game.tide heard.tide hud.tide paint.tide physics.tide play.tide shapes.tide)
tide_add_game(duel SOURCES ${DUEL_SOURCES} TITLE "Tide duel")

tide_add_game(duel_tests SOURCES ${DUEL_SOURCES}
    HOST "${PROJECT_SOURCE_DIR}/tests/test_main.c" duel_test.c NAME game)
target_include_directories(duel_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
add_test(NAME duel_tests COMMAND duel_tests)

# A match of two players recorded as it runs, then shown again with no window from each player's side, with the side
# that player's machine kept and without it (replay_test.cmake). Nothing shows, but such a run needs a desktop session
# with Vulkan.
if(TARGET tide_platform AND NOT TIDE_WEB AND NOT TIDE_ANDROID)
    add_test(NAME duel_replay
        COMMAND "${CMAKE_COMMAND}" -DPROGRAM=$<TARGET_FILE:duel> "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/duel_replay"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/replay_test.cmake")
    set_tests_properties(duel_replay PROPERTIES TIMEOUT 300)
    tide_gpu_test(duel_replay)
endif()
