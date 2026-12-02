# The platform layer: a window, the frame loop, input devices and the renderer,
# written against src/gpu.h, with Vulkan (src/gpu_vk.c, on desktop and Android) and
# WebGPU (web/gpu_web.c) under it. Hosts and views link it;
# the simulation never does.
file(GLOB TIDE_PLATFORM_SOURCES CONFIGURE_DEPENDS src/*.c)
if(TIDE_WEB)
    list(REMOVE_ITEM TIDE_PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu_vk.c") # The web has WebGPU
endif()
if(TIDE_IOS)
    # Inside another program, which draws what the recorder wrote down (src/gpu_record.c): no Vulkan of Tide's own
    list(REMOVE_ITEM TIDE_PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu_vk.c")
endif()
if(NOT TIDE_WEB)
    # Vulkan's SPIR-V of the renderer's own shaders, from their WGSL (tools/spirv_shaders.c)
    set(TIDE_SPIRV_C "${CMAKE_CURRENT_BINARY_DIR}/shaders_spirv.c")
    add_custom_command(OUTPUT "${TIDE_SPIRV_C}"
        COMMAND "${TIDE_SPIRV_SHADERS_PATH}" "${TIDE_SPIRV_C}"
        DEPENDS ${TIDE_SPIRV_SHADERS_DEPENDS} src/shaders.h src/linear_wgsl.h
        COMMENT "The renderer's shaders as SPIR-V"
        VERBATIM)
    list(APPEND TIDE_PLATFORM_SOURCES "${TIDE_SPIRV_C}")
    # The renderer's shaders' SPIR-V passes spirv-val, where there's one (cmake/VulkanTests.cmake)
    if(TIDE_SPIRV_VAL)
        add_test(NAME tide_spirv_shaders_valid
            COMMAND "${CMAKE_COMMAND}" "-DTOOL=${TIDE_SPIRV_SHADERS_PATH}" "-DSPIRV_VAL=${TIDE_SPIRV_VAL}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/spirv_shaders" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/spirv_shaders.cmake")
    endif()
    # ...and their HLSL, Unity's, compiles with fxc, where there's one (cmake/HlslTests.cmake)
    if(TIDE_FXC)
        add_test(NAME tide_hlsl_shaders_valid
            COMMAND "${CMAKE_COMMAND}" "-DTOOL=${TIDE_SPIRV_SHADERS_PATH}" "-DFXC=${TIDE_FXC}"
                "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/hlsl_shaders" -P "${PROJECT_SOURCE_DIR}/compiler/tests/expect_hlsl.cmake")
    endif()
    # The prebuilt library is compiled with Khronos's headers (third_party/vulkan), under Apache 2.0
    install(FILES third_party/vulkan/LICENSE.md third_party/vulkan/Apache-2.0.txt DESTINATION licenses/vulkan-headers
        COMPONENT tide)
endif()


if(NOT TIDE_WEB)
    # WebRTC for rooms on desktop (src/rtc/rtc.h); the web has the browser's.
    file(GLOB TIDE_RTC_SOURCES CONFIGURE_DEPENDS src/rtc/*.c)
    list(APPEND TIDE_PLATFORM_SOURCES ${TIDE_RTC_SOURCES})
endif()
# The window (src/window.h): the page's canvas, Android's activity, or GLFW's.
# ...and the audio device (src/audio_out.h): the page's worklet, AAudio, or WASAPI, CoreAudio and ALSA.
if(TIDE_WEB)
    list(APPEND TIDE_PLATFORM_SOURCES web/canvas.c web/gpu_web.c web/audio.c src/gpu_none.c)
elseif(TIDE_ANDROID)
    list(APPEND TIDE_PLATFORM_SOURCES android/activity.c android/audio.c)
elseif(TIDE_IOS)
    # None of its own: the other program's (embedded/, tide/embed.h)
    list(APPEND TIDE_PLATFORM_SOURCES embedded/window.c embedded/audio.c)
else()
    include("${PROJECT_SOURCE_DIR}/cmake/GLFW.cmake")
    if(APPLE)
        include("${PROJECT_SOURCE_DIR}/cmake/MoltenVK.cmake") # Vulkan on Metal, beside the programs
    endif()
    list(APPEND TIDE_PLATFORM_SOURCES desktop/glfw.c desktop/audio.c)
endif()

# The font text is drawn in (src/font.c), inside the library, as arrays: a
# file a weight, each an object of its own with nothing else in it. The
# regular one, src/font.c names. The bold one, nothing in the library does:
# the linker only takes its object out of the library for a program whose own
# code names tide_font_bold (TIDE_FONT_BOLD, tide/draw.h), which is in that
# object (font/tide_font_bold.inc), and a game's code does when it says
# Font.Bold. So the library stays a static one, of objects linkers pick
# from, and no source file of it may name the bold's array or tide_font_bold.
set(TIDE_FONT_C "${CMAKE_CURRENT_BINARY_DIR}/tide_font.c")
set(TIDE_FONT_BOLD_C "${CMAKE_CURRENT_BINARY_DIR}/tide_font_bold.c")
add_custom_command(OUTPUT "${TIDE_FONT_C}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/font/Tuffy.ttf" "-DOUTPUT=${TIDE_FONT_C}"
        -DNAME=tide_font_ttf -P "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
    DEPENDS font/Tuffy.ttf "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
    COMMENT "The platform's font as C"
    VERBATIM)
add_custom_command(OUTPUT "${TIDE_FONT_BOLD_C}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/font/Tuffy_Bold.ttf" "-DOUTPUT=${TIDE_FONT_BOLD_C}"
        -DNAME=tide_font_bold_ttf "-DAPPEND=${CMAKE_CURRENT_SOURCE_DIR}/font/tide_font_bold.inc"
        -P "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
    DEPENDS font/Tuffy_Bold.ttf font/tide_font_bold.inc "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
    COMMENT "The platform's bold font as C"
    VERBATIM)

# The renderer's own kernels, written in Tide (src/cull.tide): tidec makes them a header of C, each one's WGSL,
# SPIR-V and tide_shader, which compute.inc includes (notes/drawing.md, Listed runs culled on the GPU).
set(TIDE_KERNELS_H "${CMAKE_CURRENT_BINARY_DIR}/kernels/cull_kernels.h")
add_custom_command(OUTPUT "${TIDE_KERNELS_H}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/kernels"
    COMMAND ${TIDEC_COMMAND} "${CMAKE_CURRENT_SOURCE_DIR}/src/cull.tide" "${CMAKE_CURRENT_SOURCE_DIR}/src/occlusion.tide"
            --kernels "${TIDE_KERNELS_H}"
    DEPENDS ${TIDEC_DEPENDS} src/cull.tide src/occlusion.tide
    COMMENT "The renderer's kernels as C"
    VERBATIM)
add_custom_target(tide_renderer_kernels DEPENDS "${TIDE_KERNELS_H}")

add_library(tide_platform STATIC ${TIDE_PLATFORM_SOURCES} "${TIDE_FONT_C}" "${TIDE_FONT_BOLD_C}" "${TIDE_KERNELS_H}")
add_dependencies(tide_platform tide_renderer_kernels)
# The log names the version a crash was in (src/log.c): that file alone, so a new version rebuilds no other
set_source_files_properties(src/log.c PROPERTIES COMPILE_DEFINITIONS "TIDE_VERSION=\"${TIDE_VERSION}\"")
# Hosts go through include/ only; third_party/ is stb_truetype, for the font.
target_include_directories(tide_platform PUBLIC include PRIVATE src third_party "${CMAKE_CURRENT_BINARY_DIR}/kernels")
target_link_libraries(tide_platform PUBLIC tide)
if(TIDE_ANDROID)
    target_link_libraries(tide_platform PUBLIC android log aaudio) # ...and the audio device
elseif(NOT TIDE_WEB AND NOT TIDE_IOS)
    target_link_libraries(tide_platform PRIVATE glfw)
endif()
if(WIN32)
    target_link_libraries(tide_platform PUBLIC ws2_32 secur32 ole32) # UDP, for sessions; TLS, for the relay; COM, for WASAPI
elseif(TIDE_IOS)
    target_link_libraries(tide_platform PUBLIC "-framework Security" "-framework CoreFoundation") # TLS, for the relay
elseif(APPLE)
    target_link_libraries(tide_platform PUBLIC "-framework Security" "-framework AudioToolbox" "-framework CoreAudio") # TLS, for the relay; the audio device, and whether there's one
endif()
if(NOT WIN32 AND NOT TIDE_WEB AND NOT TIDE_ANDROID) # Android's are in its C library
    # Threads for ticks (src/jobs.c)
    find_package(Threads REQUIRED)
    target_link_libraries(tide_platform PUBLIC Threads::Threads)
endif()
# Hot reloading loads the game's library (src/reload.c).
target_link_libraries(tide_platform PUBLIC ${CMAKE_DL_LIBS})

if(TIDE_WEB)
    # The page's JavaScript (web/tide.js) provides the canvas, input and frames
    # (web/tide_web.h) and WebGPU (web/gpu_web.c), each an import of its own.
    target_include_directories(tide_platform PUBLIC web)
    target_link_options(tide_platform INTERFACE -Wl,--allow-undefined)
endif()

# tide_android_app(<target> [LABEL <name>])
#
# Android builds: makes the shared library <target> an app, <target>.apk next
# to it, which runs the program's main() in Android's NativeActivity
# (platform/android/activity.c). Its ID is dev.tide.<target>,
# and it's signed with a key every build of this repo shares
# (build/android-debug.pem, made the first time), so a new build installs
# over the last. Does nothing in other builds, so it can be called
# unconditionally.
set(TIDE_ANDROID_KEY "${PROJECT_SOURCE_DIR}/build/android-debug.pem" CACHE INTERNAL "") # For every folder's apps
if(TIDE_ANDROID)
    # Made once, before any app, so apps built at once share it.
    add_custom_target(tide_android_key COMMAND "${TIDE_APK_PATH}" --key "${TIDE_ANDROID_KEY}" VERBATIM)
    add_dependencies(tide_android_key tidec_host)
endif()
function(tide_android_app target)
    if(NOT TIDE_ANDROID)
        return()
    endif()
    # PACK: the game's pack of assets (tide_add_game), which goes in the app when there is one
    cmake_parse_arguments(ARG "" "LABEL;PACK" "" ${ARGN})
    set(label "${target}")
    if(ARG_LABEL)
        set(label "${ARG_LABEL}")
    endif()
    set(pack "")
    if(ARG_PACK)
        set(pack "--pack-if-any" "${ARG_PACK}")
    endif()
    # The activity's way in is in the platform layer, which nothing in the
    # program calls; and an app's exit() is the activity's, which ends it the
    # way Android's processes end (__wrap_exit in android/activity.c).
    target_link_options(${target} PRIVATE -Wl,-u,ANativeActivity_onCreate -Wl,--wrap=exit)
    string(REPLACE "-" "_" id "${target}")
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${TIDE_APK_PATH}" "$<TARGET_FILE_DIR:${target}>/${target}.apk" --package "dev.tide.${id}"
            --label "${label}" --lib "${target}" --key "${TIDE_ANDROID_KEY}" --min ${TIDE_ANDROID_API} --debuggable
            --icon "${PROJECT_SOURCE_DIR}/tools/tide-vscode/icon.png" ${pack}
            "${TIDE_ANDROID_ABI}=$<TARGET_FILE:${target}>"
        COMMENT "Android app ${target}.apk"
        VERBATIM)
    add_dependencies(${target} tide_android_key)
endfunction()

# tide_android_app_test(<target> [BACK] [GPU] [STEPS] [NAME <test>] [ARGS <argument>...]
#                       [ENVIRONMENT <TIDE_NAME=value>...] [RUNS <arguments>...])
#
# Android builds: a test of the app <target> (tide_android_app) on the device
# (cmake/run_android.mjs --app), which passes when the app ends with 0 and
# nothing in its process crashed, Android's own threads too. BACK presses the
# back button once it drew. GPU: it draws, so it needs Vulkan 1.3 (the
# emulator booted with -gpu lavapipe or -gpu host, or a phone), and is
# labelled gpu. STEPS: the runner does what the app asks with a line of its
# output, `step: <what>` (turn the screen and back, send it home and to the
# front: run_android.mjs --steps). NAME: the test's, for another test of the
# same app (the target's by default). ARGS: what the app starts with, as main's arguments.
# ENVIRONMENT: Tide's settings, in the app's environment as in a desktop
# test's (the intent's tide.env, which a debuggable app sets, saying each it
# set: the test fails where the app didn't say each of them). RUNS: the app
# started once for each, in order, with its arguments (words apart, in one
# string), keeping its cache folder between them, as a script runs a desktop
# test's program again. Apps take the screen, so they run one at a time.
function(tide_android_app_test target)
    if(NOT TIDE_ANDROID OR NOT TIDE_NODE)
        return()
    endif()
    cmake_parse_arguments(ARG "BACK;GPU;STEPS" "NAME" "ARGS;ENVIRONMENT;RUNS" ${ARGN})
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "tide_android_app_test(${target}): unknown arguments ${ARG_UNPARSED_ARGUMENTS}")
    endif()
    string(REPLACE "-" "_" id "${target}")
    set(name "${target}")
    if(ARG_NAME)
        set(name "${ARG_NAME}")
    endif()
    set(options "")
    if(ARG_BACK)
        list(APPEND options --back)
    endif()
    if(ARG_GPU)
        list(APPEND options --vulkan)
    endif()
    if(ARG_STEPS)
        list(APPEND options --steps)
    endif()
    foreach(setting IN LISTS ARG_ENVIRONMENT)
        list(APPEND options --env "${setting}")
    endforeach()
    foreach(words IN LISTS ARG_RUNS)
        list(APPEND options --run "${words}")
    endforeach()
    add_test(NAME ${name} COMMAND "${TIDE_NODE}" --no-warnings "${PROJECT_SOURCE_DIR}/cmake/run_android.mjs"
        --app "dev.tide.${id}" ${options} "$<TARGET_FILE_DIR:${target}>/${target}.apk" ${ARG_ARGS})
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
    if(ARG_GPU)
        set_property(TEST ${name} APPEND PROPERTY LABELS gpu)
    endif()
endfunction()

# In the package, the platform layer is prebuilt: tide links games with it,
# native, web or Android. It's one library, GLFW inside on desktop
# (cmake/GLFW.cmake).
install(DIRECTORY include/tide DESTINATION include COMPONENT tide)
install(FILES web/shell.html DESTINATION web COMPONENT tide)
if(TIDE_NODE)
    add_test(NAME tide_web_runtime COMMAND "${TIDE_NODE}" --test "${PROJECT_SOURCE_DIR}/cmake/web_runtime.test.mjs")
    add_test(NAME tide_web_test_shell COMMAND "${TIDE_NODE}" --test "${PROJECT_SOURCE_DIR}/cmake/web_test_shell.test.mjs")
endif()
if(TIDE_WEB)
    set(TIDE_PACKAGE_LIBS lib/web)
    install(FILES web/tide.js web/tide.release.js DESTINATION web COMPONENT tide)
    install(FILES third_party/fflate/LICENSE DESTINATION licenses/fflate COMPONENT tide)
    # The C library tide links web games with, from cmake/wasi-toolchain.cmake:
    # only what its target's C programs use (threads are in libc.a). Games are
    # C, so not the C++ headers.
    install(DIRECTORY "${TIDE_WASI_SYSROOT}/include/${TIDE_WASI_TARGET}" DESTINATION wasi/sysroot/include COMPONENT tide
        PATTERN c++ EXCLUDE)
    install(FILES "${TIDE_WASI_SYSROOT}/lib/${TIDE_WASI_TARGET}/crt1-command.o"
        "${TIDE_WASI_SYSROOT}/lib/${TIDE_WASI_TARGET}/libc.a" "${TIDE_WASI_SYSROOT}/lib/${TIDE_WASI_TARGET}/libm.a"
        DESTINATION wasi/sysroot/lib/${TIDE_WASI_TARGET} COMPONENT tide)
    install(FILES "${TIDE_WASI_BUILTINS}" DESTINATION wasi RENAME libclang_rt.builtins.a COMPONENT tide)
    install(DIRECTORY "${TIDE_WASI_LICENSES}/" DESTINATION licenses COMPONENT tide)
    # Managed matches are reactors with isolated, non-shared memory, rather
    # than browser programs using wasi-threads.
    install(DIRECTORY "${TIDE_WASI_SYSROOT}/include/wasm32-wasip1" DESTINATION wasi/sysroot/include COMPONENT tide
        PATTERN c++ EXCLUDE)
    install(FILES "${TIDE_WASI_SYSROOT}/lib/wasm32-wasip1/crt1-reactor.o"
        "${TIDE_WASI_SYSROOT}/lib/wasm32-wasip1/libc.a" "${TIDE_WASI_SYSROOT}/lib/wasm32-wasip1/libm.a"
        DESTINATION wasi/sysroot/lib/wasm32-wasip1 COMPONENT tide)
elseif(MINGW)
    # tide builds Windows games for MinGW, with this C runtime (see
    # cmake/mingw-toolchain.cmake): every C header, since a game's C can include
    # any of Windows', and only the libraries games link (compiler/cli/build.c).
    # Not the C++ headers (the Windows Runtime's C++ library's too), nor the
    # interface definitions and type libraries, which only MIDL and C++ read.
    set(TIDE_PACKAGE_LIBS lib/native)
    set(mingw_target "${TIDE_MINGW_SYSROOT}/x86_64-w64-mingw32")
    install(DIRECTORY "${mingw_target}/include" DESTINATION mingw/sysroot/x86_64-w64-mingw32 COMPONENT tide
        PATTERN c++ EXCLUDE PATTERN wrl EXCLUDE PATTERN wrl.h EXCLUDE PATTERN "*.hxx" EXCLUDE PATTERN "*.idl" EXCLUDE
        PATTERN "*.tlb" EXCLUDE)
    set(mingw_libs crt2.o dllcrt2.o crtbegin.o crtend.o)
    foreach(lib IN ITEMS mingw32 mingwex moldname msvcrt kernel32 user32 gdi32 shell32 advapi32 ws2_32 secur32 ole32)
        list(APPEND mingw_libs lib${lib}.a)
    endforeach()
    list(TRANSFORM mingw_libs PREPEND "${mingw_target}/lib/")
    install(FILES ${mingw_libs} DESTINATION mingw/sysroot/x86_64-w64-mingw32/lib COMPONENT tide)
    install(FILES "${TIDE_MINGW_BUILTINS}" DESTINATION mingw COMPONENT tide)
    install(DIRECTORY "${TIDE_MINGW_LICENSES}/" DESTINATION licenses COMPONENT tide)
elseif(TIDE_ANDROID)
    # tide builds Android games against the NDK the user has (see
    # compiler/cli/android.c), so only the platform layer for each CPU, and
    # the icon apps get when their game has none.
    set(TIDE_PACKAGE_LIBS lib/android/${TIDE_ANDROID_ABI})
    install(FILES "${PROJECT_SOURCE_DIR}/tools/tide-vscode/icon.png" DESTINATION lib/android COMPONENT tide)
    install(FILES android/game.exports DESTINATION lib/android COMPONENT tide)
elseif(NOT WIN32 AND NOT TIDE_IOS)
    set(TIDE_PACKAGE_LIBS lib/native)
endif()
# On Windows, only the MinGW build's platform layer goes in the package.
if(TIDE_PACKAGE_LIBS)
    install(FILES $<TARGET_FILE:tide_platform> DESTINATION ${TIDE_PACKAGE_LIBS} COMPONENT tide)
    # The library has the font in it (public domain), and stb_truetype, whose
    # license is the end of its header: that part, as the file's own text.
    install(FILES font/LICENSE.txt DESTINATION licenses/tuffy COMPONENT tide)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS third_party/stb_truetype.h)
    file(READ third_party/stb_truetype.h stbtt_text)
    string(FIND "${stbtt_text}" "This software is available under 2 licenses" stbtt_start)
    string(FIND "${stbtt_text}" "*/" stbtt_end REVERSE)
    if(stbtt_start EQUAL -1 OR stbtt_end LESS stbtt_start)
        message(FATAL_ERROR "No license at the end of platform/third_party/stb_truetype.h")
    endif()
    math(EXPR stbtt_length "${stbtt_end} - ${stbtt_start}")
    string(SUBSTRING "${stbtt_text}" ${stbtt_start} ${stbtt_length} stbtt_text)
    set(stbtt_license "${CMAKE_CURRENT_BINARY_DIR}/licenses/stb_truetype/LICENSE")
    set(stbtt_old "")
    if(EXISTS "${stbtt_license}")
        file(READ "${stbtt_license}" stbtt_old)
    endif()
    if(NOT stbtt_old STREQUAL stbtt_text)
        file(WRITE "${stbtt_license}" "${stbtt_text}")
    endif()
    install(FILES "${stbtt_license}" DESTINATION licenses/stb_truetype COMPONENT tide)
    unset(stbtt_text)
    unset(stbtt_old)
endif()

# tide-crash (crash/): what a player sees after a game crashed, a program of
# its own beside the game's, which src/log.c starts. tide build copies it from
# the package (lib/native) beside every desktop game; repository games find
# it in bin/, beside them.
# ...and its sources, for a player that's compiled where tide isn't: a Unity iOS player's Xcode project takes the
# platform layer with no window of its own as files (tide unity --ios, compiler/cli/build.c), with what this build
# generates for it (the font, the renderer's SPIR-V and kernels). From the desktop tree whose platform layer the package has (on Windows, MinGW's), which is the one built whole.
if(TIDE_PACKAGE_LIBS AND NOT TIDE_WEB AND NOT TIDE_ANDROID)
    install(DIRECTORY src/ DESTINATION src/platform/src COMPONENT tide
        FILES_MATCHING PATTERN "*.c" PATTERN "*.h" PATTERN "*.inc")
    install(DIRECTORY embedded/ DESTINATION src/platform/embedded COMPONENT tide FILES_MATCHING PATTERN "*.c")
    install(FILES third_party/stb_truetype.h DESTINATION src/platform/third_party COMPONENT tide)
    install(FILES "${TIDE_FONT_C}" "${TIDE_FONT_BOLD_C}" "${TIDE_SPIRV_C}" DESTINATION src/platform/gen COMPONENT tide)
    install(FILES "${TIDE_KERNELS_H}" DESTINATION src/platform/gen/kernels COMPONENT tide)
endif()

if(TIDE_IOS)
    # The tests of a build with no window of its own, and nothing else of this file: the rest open windows, or are
    # desktop hosts'
    include(tests/ios.cmake)
    return()
endif()
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    # It sends a report with the engine's HTTP (src/fetch.c) over the system's TLS (src/rtc/tls.c)
    set(TIDE_CRASH_SOURCES crash/crash.c crash/scrub.c src/fetch.c src/rtc/net.c src/rtc/tls.c)
    if(WIN32)
        add_executable(tide-crash WIN32 ${TIDE_CRASH_SOURCES} crash/ui_win32.c)
        target_link_libraries(tide-crash PRIVATE user32 gdi32 shell32 advapi32 ws2_32 secur32 crypt32)
    elseif(APPLE)
        add_executable(tide-crash ${TIDE_CRASH_SOURCES} crash/ui_mac.c)
        target_link_libraries(tide-crash PRIVATE "-framework AppKit" "-framework Security" objc)
    else()
        find_package(X11 REQUIRED)
        find_package(Threads REQUIRED)
        add_executable(tide-crash ${TIDE_CRASH_SOURCES} crash/ui_x11.c)
        target_link_libraries(tide-crash PRIVATE X11::X11 Threads::Threads ${CMAKE_DL_LIBS})
    endif()
    target_include_directories(tide-crash PRIVATE src include)
    target_link_libraries(tide-crash PRIVATE tide tide_flags)
    add_dependencies(tide_platform tide-crash) # Built with the platform, so every game beside it has it
    if(TIDE_PACKAGE_LIBS)
        install(TARGETS tide-crash RUNTIME DESTINATION ${TIDE_PACKAGE_LIBS} COMPONENT tide)
    endif()
endif()

# Carrying a world over to a build whose data layout changed, for hot
# reloading: on layouts written by hand, and on a game's, as tidec describes it.
tide_add_game(tide_platform_migrate SOURCES tests/migrate.tide NAME game LAYOUT
    HOST tests/migrate.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_migrate PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(tide_platform_migrate PRIVATE tide_platform)
add_test(NAME tide_platform_migrate COMMAND tide_platform_migrate)

# Timers must never wait for the GPU or reuse a query still in flight.
if(TIDE_NODE)
    add_test(NAME tide_platform_gpu_timing_web
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/gpu_timing_web.mjs")
    add_test(NAME tide_platform_reload_web
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/reload_web.mjs")
endif()
if(NOT TIDE_ANDROID)
    add_executable(tide_platform_gpu_time tests/gpu_time.c)
    target_link_libraries(tide_platform_gpu_time PRIVATE tide_platform)
    target_include_directories(tide_platform_gpu_time PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
    if(TIDE_WEB)
        tide_web_page(tide_platform_gpu_time SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_gpu_time TARGET tide_platform_gpu_time PIXELS)
    else()
        add_test(NAME tide_platform_gpu_time COMMAND tide_platform_gpu_time)
        tide_gpu_test(tide_platform_gpu_time)
    endif()
else()
    # On Android a window is an app's (tide_android_app), as the draw checks' is
    add_library(tide_platform_gpu_time_app SHARED tests/gpu_time.c)
    target_link_libraries(tide_platform_gpu_time_app PRIVATE tide_platform)
    target_include_directories(tide_platform_gpu_time_app PRIVATE third_party)
    tide_android_app(tide_platform_gpu_time_app LABEL "Tide GPU timing")
    tide_android_app_test(tide_platform_gpu_time_app GPU)
endif()

# Ticks on every core, against ticks on one thread
tide_add_game(tide_platform_jobs SOURCES tests/jobs.tide tests/jobs_tasks.c NAME game
    HOST tests/jobs.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_jobs PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(tide_platform_jobs PRIVATE tide_platform)
add_test(NAME tide_platform_jobs COMMAND tide_platform_jobs)
set_tests_properties(tide_platform_jobs PROPERTIES TIMEOUT 120)

# Tide inside another program's frame (tide/embed.h): no window, GPU or audio device.
tide_add_game(tide_platform_embed SOURCES tests/embed.tide tests/embed.tprefab NAME game EMBED
    HOST tests/embed.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_embed PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_embed PRIVATE tide_platform)
# Built on the web too, where it needs a page's imports (tide.js), which Node's WASI runner hasn't
if(NOT TIDE_WEB)
    add_test(NAME tide_platform_embed COMMAND tide_platform_embed)
    set_tests_properties(tide_platform_embed PROPERTIES TIMEOUT 60)
endif()

# The standard host services a match during a GPU wait without another view or input poll.
tide_add_game(tide_platform_host_wait SOURCES tests/host_wait.tide NAME game
    HOST tests/host_wait.c tests/host_wait_main.c)
target_include_directories(tide_platform_host_wait PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_host_wait PRIVATE tide_platform)
if(TIDE_WEB)
    tide_web_page(tide_platform_host_wait SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_host_wait TARGET tide_platform_host_wait EXPECT "3/3 passed")
else()
    add_test(NAME tide_platform_host_wait COMMAND tide_platform_host_wait)
    set_tests_properties(tide_platform_host_wait PROPERTIES TIMEOUT 60)
endif()

# A run with no window carries the server's store out as each tick ends, so it repeats. Desktop only, as runs with no
# window are: a page's files have no thread of their own anyway
if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    tide_add_game(tide_platform_store_headless SOURCES tests/store_headless.tide NAME game
        HOST tests/store_headless.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_store_headless PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
    target_link_libraries(tide_platform_store_headless PRIVATE tide_platform)
    add_test(NAME tide_platform_store_headless COMMAND tide_platform_store_headless)
    set_tests_properties(tide_platform_store_headless PROPERTIES TIMEOUT 60)
endif()

# Ticks beside the frame (tide_session_desc.alongside) through the standard host, on the pool's own leading
# thread: what frames show and hear against ticks in the update. Desktop: the web's pool has no leading thread yet.
if(NOT TIDE_WEB)
    tide_add_game(tide_platform_alongside SOURCES tests/jobs.tide tests/alongside_views.tide tests/jobs_tasks.c
        tests/alongside_shared.c NAME game
        HOST tests/alongside.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_alongside PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
    target_link_libraries(tide_platform_alongside PRIVATE tide_platform)
    add_test(NAME tide_platform_alongside COMMAND tide_platform_alongside)
    set_tests_properties(tide_platform_alongside PROPERTIES TIMEOUT 300)
endif()

# Time travel inside another program (tide/embed.h) and the timeline under it (tide/timeline.h): pausing,
# stepping, showing kept ticks again, recording and replaying bit for bit, and going on from a tick shown
tide_add_game(tide_platform_travel SOURCES tests/travel.tide NAME game EMBED
    HOST tests/travel.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_travel PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_travel PRIVATE tide_platform)
# ...and a recording replayed by a build laid out otherwise (tests/travel_layout.tide: the same game, its fields in
# another order with new ones among them): the first test's build leaves its recordings where the second's reads them
tide_add_game(tide_platform_travel_layout SOURCES tests/travel_layout.tide NAME game EMBED
    HOST tests/travel_layout.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_travel_layout PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_travel_layout PRIVATE tide_platform)
if(TIDE_ANDROID)
    # Each program runs in a device folder of its own: the recordings go through this folder (run_android.mjs)
    foreach(test tide_platform_travel tide_platform_travel_layout)
        add_test(NAME ${test} COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} --fixture travel-layout.tiderec
            --fixture travel-layout.tiderec.txt --fixture travel-layout.tiderec.plain "$<TARGET_FILE:${test}>"
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    endforeach()
    set_tests_properties(tide_platform_travel tide_platform_travel_layout PROPERTIES TIMEOUT 120
        ENVIRONMENT "TIDE_TRAVEL_RECORDING=travel-layout.tiderec")
elseif(NOT TIDE_WEB)
    add_test(NAME tide_platform_travel COMMAND tide_platform_travel)
    add_test(NAME tide_platform_travel_layout COMMAND tide_platform_travel_layout)
    set_tests_properties(tide_platform_travel tide_platform_travel_layout PROPERTIES TIMEOUT 120
        ENVIRONMENT "TIDE_TRAVEL_RECORDING=${CMAKE_CURRENT_BINARY_DIR}/travel-layout.tiderec")
endif()
if(NOT TIDE_WEB)
    set_tests_properties(tide_platform_travel PROPERTIES FIXTURES_SETUP tide_travel_recording)
    set_tests_properties(tide_platform_travel_layout PROPERTIES FIXTURES_REQUIRED tide_travel_recording)
endif()

# A match kept in a file as it runs and run again from it (tide/recording.h): whole, cut short where its host
# stopped, changed, and begun again in another file. Its files are in the folder it runs in.
tide_add_game(tide_platform_recording SOURCES "${PROJECT_SOURCE_DIR}/compiler/tests/e2e/hosting.tide" NAME game
    HOST tests/recording.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_recording PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(tide_platform_recording PRIVATE tide_platform)
if(NOT TIDE_ANDROID)
    add_test(NAME tide_platform_recording COMMAND tide_platform_recording WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(tide_platform_recording PROPERTIES TIMEOUT 60)
endif()

# A sharded game inside another program: its view packet has every shard it watches
tide_add_game(tide_platform_embed_shards SOURCES tests/embed_shards.tide NAME game EMBED
    HOST tests/embed_shards.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_embed_shards PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_embed_shards PRIVATE tide_platform)
if(NOT TIDE_WEB)
    add_test(NAME tide_platform_embed_shards COMMAND tide_platform_embed_shards)
    set_tests_properties(tide_platform_embed_shards PROPERTIES TIMEOUT 60)
endif()

# The font's glyphs, fitted to the pixels they're drawn on: no window or GPU.
add_executable(tide_platform_font tests/font.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_font PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_font PRIVATE tide_platform)
add_test(NAME tide_platform_font COMMAND tide_platform_font)

# The mixer and the WAV writer, with no device: the same bytes on every platform.
add_executable(tide_platform_audio tests/audio.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_audio PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_audio PRIVATE tide_platform tide_audio_refs) # tests/audio: the Vorbis reference files
add_test(NAME tide_platform_audio COMMAND tide_platform_audio)

# The forget completion barrier, with a deterministic callback interleaving.
add_executable(tide_platform_audio_forget tests/audio_forget.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_audio_forget PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_link_libraries(tide_platform_audio_forget PRIVATE tide)
add_test(NAME tide_platform_audio_forget COMMAND tide_platform_audio_forget)

# The desktop pool's cache groups on Linux and Android, from made-up sysfs trees.
add_executable(tide_platform_cpu_groups tests/cpu_groups.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
target_include_directories(tide_platform_cpu_groups PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
target_compile_definitions(tide_platform_cpu_groups PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(tide_platform_cpu_groups PRIVATE tide)
add_test(NAME tide_platform_cpu_groups COMMAND tide_platform_cpu_groups)

# The page's microphone lifecycle and worklet bridge, with a fake device:
# no browser permissions or physical microphone are needed.
if(TIDE_NODE)
    add_test(NAME tide_platform_web_audio
        COMMAND "${TIDE_NODE}" --test "${CMAKE_CURRENT_SOURCE_DIR}/tests/web_audio.mjs")
endif()

# The audio device, where the machine has one: opened, played through silently, forgotten and closed.
if(NOT TIDE_WEB)
    add_executable(tide_platform_audio_device tests/audio_device.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_audio_device PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
    target_link_libraries(tide_platform_audio_device PRIVATE tide_platform)
    add_test(NAME tide_platform_audio_device COMMAND tide_platform_audio_device)
    set_tests_properties(tide_platform_audio_device PROPERTIES TIMEOUT 60)
endif()

# A game carries the bold weight's file when it says Font.Bold, and only then:
# two games as tide_add_game builds them, read as the build left them. No
# window or GPU, so every platform's tests run it. tide_platform_text is also
# text to look at (tests/text.tide says how).
tide_add_game(tide_platform_text SOURCES tests/text.tide)
tide_add_game(tide_platform_text_plain SOURCES tests/text_plain.tide)
if(TIDE_NODE)
    add_test(NAME tide_platform_font_files
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/font_files.mjs" "${CMAKE_CURRENT_SOURCE_DIR}/font"
            $<TARGET_FILE:tide_platform_text> $<TARGET_FILE:tide_platform_text_plain>)
endif()

# The PNG writer (src/png.c), which captures are written with: pictures made
# up from numbers, read back with Node's zlib. No window or GPU, so every
# platform's tests run it.
add_executable(tide_platform_png tests/png.c)
target_include_directories(tide_platform_png PRIVATE src)
target_link_libraries(tide_platform_png PRIVATE tide_platform)
if(TIDE_NODE)
    add_test(NAME tide_platform_png
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/png.mjs" ${CMAKE_CROSSCOMPILING_EMULATOR}
            $<TARGET_FILE:tide_platform_png>)
endif()

# The GIF writer (src/gif.c), which recordings are written with: recordings
# made up from numbers, decoded by the test's own reader. No window or GPU,
# so every platform's tests run it.
add_executable(tide_platform_gif tests/gif.c)
target_include_directories(tide_platform_gif PRIVATE src)
target_link_libraries(tide_platform_gif PRIVATE tide_platform)
if(TIDE_NODE)
    add_test(NAME tide_platform_gif
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/gif.mjs" ${CMAKE_CROSSCOMPILING_EMULATOR}
            $<TARGET_FILE:tide_platform_gif>)
endif()

# The engine's PNG reader (engine/src/png_read.c, grid.Decode) against pictures
# Node's zlib writes: every kind of PNG, and files wrong in each way. No GPU.
add_executable(tide_platform_png_decode tests/png_decode.c)
target_link_libraries(tide_platform_png_decode PRIVATE tide)
if(TIDE_NODE)
    add_test(NAME tide_platform_png_decode
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/png_decode.mjs" ${CMAKE_CROSSCOMPILING_EMULATOR}
            $<TARGET_FILE:tide_platform_png_decode>)
endif()

if(NOT TIDE_WEB)
    # Files and directories, with no window or GPU, including Unicode names
    # and recursive operations that do not enter directory symlinks.
    add_executable(tide_platform_io tests/io.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_io PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tide_platform_io PRIVATE tide_platform)
    add_test(NAME tide_platform_io COMMAND tide_platform_io)

    # The WebRTC stack (src/rtc), piece by piece.
    add_executable(tide_platform_rtc tests/rtc.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_rtc PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
    target_link_libraries(tide_platform_rtc PRIVATE tide_platform)
    add_test(NAME tide_platform_rtc COMMAND tide_platform_rtc)
    set_tests_properties(tide_platform_rtc PROPERTIES ENVIRONMENT TIDE_RTC_LOCAL=1) # Sockets on loopback only

    # Everything in it that reads what other machines send, fed real messages
    # broken at random. With TIDE_SANITIZE, AddressSanitizer watches it too.
    add_executable(tide_platform_rtc_fuzz tests/rtc_fuzz.c)
    target_include_directories(tide_platform_rtc_fuzz PRIVATE src)
    target_link_libraries(tide_platform_rtc_fuzz PRIVATE tide_platform)
    add_test(NAME tide_platform_rtc_fuzz COMMAND tide_platform_rtc_fuzz 2000)
    set_tests_properties(tide_platform_rtc_fuzz PROPERTIES ENVIRONMENT TIDE_RTC_LOCAL=1)

    # Its crypto against Node's (OpenSSL's), on random inputs every run.
    # Node runs it on this machine, so not on Android.
    if(NOT TIDE_ANDROID)
        add_executable(tide_platform_rtc_vectors tests/rtc_vectors.c)
        target_include_directories(tide_platform_rtc_vectors PRIVATE src)
        target_link_libraries(tide_platform_rtc_vectors PRIVATE tide_platform)
        if(TIDE_NODE)
            add_test(NAME tide_platform_rtc_vectors
                COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rtc_vectors.mjs"
                    $<TARGET_FILE:tide_platform_rtc_vectors> "${CMAKE_CURRENT_BINARY_DIR}")
        endif()
    endif()

    # Rooms on desktop, through a relay on this machine: two desktop players,
    # and a browser's WebRTC against ours, both ways round (tests/rooms.mjs).
    add_executable(tide_platform_rooms tests/rooms_native.c)
    target_link_libraries(tide_platform_rooms PRIVATE tide_platform)
    if(TIDE_NODE AND NOT TIDE_ANDROID)
        add_test(NAME tide_platform_rooms
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rooms.mjs" "${TIDE_BROWSER}"
                $<TARGET_FILE:tide_platform_rooms> "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_rooms-browser"
                "${TIDE_FIREFOX}")
        # Alone: its browsers' first start on a fresh CI runner, beside a suite's
        # compiles on every core, stalled Chrome's page (notes/webrtc-and-rooms.md)
        set_tests_properties(tide_platform_rooms PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)
    endif()

    # On Android, rooms need an app around them: the relay's TLS is Java's,
    # which a program run from a shell has none of.
    if(TIDE_ANDROID)
        add_library(tide_platform_rooms_app SHARED tests/rooms_native.c)
        target_link_libraries(tide_platform_rooms_app PRIVATE tide_platform)
        tide_android_app(tide_platform_rooms_app LABEL "Tide rooms")
    endif()

    # Sessions over real UDP, on this machine.
    add_executable(tide_platform_udp tests/udp.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_udp PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(tide_platform_udp PRIVATE tide_platform)
    add_test(NAME tide_platform_udp COMMAND tide_platform_udp)
endif()

# A test whose shaders are written by hand, in WGSL alone: on desktop it
# brings tidec's translator, for Vulkan's SPIR-V (tide_gpu_spirv_of).
function(tide_platform_spirv_of target)
    if(NOT TIDE_WEB)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/compiler/src/spirv.c")
        target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/compiler/src")
    endif()
endfunction()

# The renderer: shapes, text and the GUI, read back from an offscreen render.
# `tide_platform_draw --bench` (`?bench` on the web) times frames of many shapes.
add_executable(tide_platform_draw tests/draw.c)
target_link_libraries(tide_platform_draw PRIVATE tide_platform)
tide_platform_spirv_of(tide_platform_draw)
target_compile_definitions(tide_platform_draw PRIVATE TIDE_BENCH_RESULTS="${PROJECT_SOURCE_DIR}/bench/results")
if(TIDE_WEB)
    tide_web_page(tide_platform_draw SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_draw TARGET tide_platform_draw PIXELS EXPECT "renderer: WebGPU")
    tide_add_web_test(tide_platform_draw_rgba_fallback TARGET tide_platform_draw QUERY "texture-compression=off"
        PIXELS EXPECT "BC3 fixture: 87380 upload bytes")
elseif(NOT TIDE_ANDROID)
    # A hidden window, so it needs a desktop session with a GPU, drawn with Vulkan
    target_include_directories(tide_platform_draw PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
    add_test(NAME tide_platform_draw COMMAND tide_platform_draw)
    tide_gpu_test(tide_platform_draw)
    # ...and with Vulkan's descriptor sets, as devices without push descriptors draw (Android's emulator, some phones)
    add_test(NAME tide_platform_draw_vulkan_sets COMMAND tide_platform_draw)
    tide_gpu_test(tide_platform_draw_vulkan_sets)
    set_property(TEST tide_platform_draw_vulkan_sets APPEND PROPERTY ENVIRONMENT TIDE_VULKAN_DESCRIPTOR_SETS=1)
    # ...and as a device with no anisotropic filtering draws: Filter.Anisotropic is Filter.Trilinear's pixels there
    add_test(NAME tide_platform_draw_no_anisotropy COMMAND tide_platform_draw)
    tide_gpu_test(tide_platform_draw_no_anisotropy)
    set_property(TEST tide_platform_draw_no_anisotropy APPEND PROPERTY ENVIRONMENT TIDE_VULKAN_ANISOTROPY=1)
else()
    # On Android a renderer needs an app's window: the test installs
    # tide_platform_draw_app.apk, starts it, and prints what it logs.
    add_library(tide_platform_draw_app SHARED tests/draw.c)
    target_link_libraries(tide_platform_draw_app PRIVATE tide_platform)
    target_include_directories(tide_platform_draw_app PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
    tide_platform_spirv_of(tide_platform_draw_app)
    target_compile_definitions(tide_platform_draw_app PRIVATE TIDE_BENCH_RESULTS="${PROJECT_SOURCE_DIR}/bench/results")
    tide_android_app(tide_platform_draw_app LABEL "Tide draw")
    tide_android_app_test(tide_platform_draw_app GPU)
    # ...and as a device with no anisotropic filtering draws. Descriptor sets need no test of their own here: the
    # emulator's Vulkan has no push descriptors, so every app writes sets
    tide_android_app_test(tide_platform_draw_app GPU NAME tide_platform_draw_app_no_anisotropy
        ENVIRONMENT TIDE_VULKAN_ANISOTROPY=1)

    # An app's end, on any device: with Vulkan 1.3 at once, and without it
    # after the screen saying so, which the back button leaves.
    add_library(tide_platform_app_exit SHARED tests/app_exit.c)
    target_include_directories(tide_platform_app_exit PRIVATE src)
    target_link_libraries(tide_platform_app_exit PRIVATE tide_platform)
    tide_android_app(tide_platform_app_exit LABEL "Tide exit")
    tide_android_app_test(tide_platform_app_exit BACK)
endif()

# Targets are sampleable images: multiple passes preserve their color/depth,
# and sampling keeps the same top-left UVs as uploaded images on every GPU.
if(NOT TIDE_ANDROID)
    add_executable(tide_platform_targets tests/targets.c)
    target_include_directories(tide_platform_targets PRIVATE src)
    target_link_libraries(tide_platform_targets PRIVATE tide_platform)
    tide_platform_spirv_of(tide_platform_targets)
    if(TIDE_WEB)
        tide_web_page(tide_platform_targets SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_targets TARGET tide_platform_targets PIXELS EXPECT "renderer: WebGPU")
    else()
        target_include_directories(tide_platform_targets PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
        add_test(NAME tide_platform_targets COMMAND tide_platform_targets)
        tide_gpu_test(tide_platform_targets)
    endif()
else()
    # As the draw checks, an app.
    add_library(tide_platform_targets_app SHARED tests/targets.c)
    target_include_directories(tide_platform_targets_app PRIVATE src third_party)
    target_link_libraries(tide_platform_targets_app PRIVATE tide_platform)
    tide_platform_spirv_of(tide_platform_targets_app)
    tide_android_app(tide_platform_targets_app LABEL "Tide targets")
    tide_android_app_test(tide_platform_targets_app GPU)
endif()

# Compute at gpu.h: storage buffers, compute passes, shared memory, atomics,
# indirect dispatches and draws, copies and reads back, on Vulkan and WebGPU.
if(NOT TIDE_ANDROID)
    add_executable(tide_platform_compute tests/compute.c)
    target_include_directories(tide_platform_compute PRIVATE src)
    target_link_libraries(tide_platform_compute PRIVATE tide_platform)
    tide_platform_spirv_of(tide_platform_compute)
    if(TIDE_WEB)
        tide_web_page(tide_platform_compute SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_compute TARGET tide_platform_compute PIXELS EXPECT "compute passed")
    else()
        target_include_directories(tide_platform_compute PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
        add_test(NAME tide_platform_compute COMMAND tide_platform_compute)
        tide_gpu_test(tide_platform_compute)
        # ...and with Vulkan's descriptor sets, as devices without push descriptors compute
        add_test(NAME tide_platform_compute_vulkan_sets COMMAND tide_platform_compute)
        tide_gpu_test(tide_platform_compute_vulkan_sets)
        set_property(TEST tide_platform_compute_vulkan_sets APPEND PROPERTY ENVIRONMENT TIDE_VULKAN_DESCRIPTOR_SETS=1)
    endif()
else()
    # As the draw checks, an app, on the device's descriptor sets
    add_library(tide_platform_compute_app SHARED tests/compute.c)
    target_include_directories(tide_platform_compute_app PRIVATE src third_party)
    target_link_libraries(tide_platform_compute_app PRIVATE tide_platform)
    tide_platform_spirv_of(tide_platform_compute_app)
    tide_android_app(tide_platform_compute_app LABEL "Tide compute")
    tide_android_app_test(tide_platform_compute_app GPU)
endif()

# Kernels written in Tide (tests/kernels.tide): what they work out against the
# CPU's, ordered Add, atomics, shared memory, chained and indirect runs, reads
# back and an indirect draw's pixels, on Vulkan and WebGPU (whose device is lost
# and found again).
if(NOT TIDE_ANDROID)
    tide_add_game(tide_platform_kernels SOURCES tests/kernels.tide NAME game HOST tests/kernels.c)
    tide_add_game(tide_platform_images SOURCES tests/images.tide NAME game HOST tests/images.c)
    target_link_libraries(tide_platform_images PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_images SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_images TARGET tide_platform_images PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_images COMMAND tide_platform_images)
        tide_gpu_test(tide_platform_images)
    endif()
    target_include_directories(tide_platform_kernels PRIVATE src)
    target_link_libraries(tide_platform_kernels PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_kernels SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_kernels TARGET tide_platform_kernels PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_kernels COMMAND tide_platform_kernels)
        tide_gpu_test(tide_platform_kernels)
    endif()
    # Kernels reading every kind of image a frag reads, with no frag reading a depth, a cube or an array: what each
    # reads where it's given none or a disposed one, an array of depth alone as colors, and smaller images for
    # SampleLevel; and with no GPU at all on the web (gpu=none), where every fallback is still taken
    tide_add_game(tide_platform_kernel_reads SOURCES tests/kernel_reads.tide NAME game HOST tests/kernel_reads.c)
    target_link_libraries(tide_platform_kernel_reads PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_kernel_reads SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_kernel_reads TARGET tide_platform_kernel_reads PIXELS EXPECT "renderer: WebGPU")
        tide_add_web_test(tide_platform_kernel_reads_none TARGET tide_platform_kernel_reads QUERY "gpu=none"
            EXPECT "ok: with no GPU")
    else()
        add_test(NAME tide_platform_kernel_reads COMMAND tide_platform_kernel_reads)
        tide_gpu_test(tide_platform_kernel_reads)
    endif()
else()
    # Apps there, as the shaders' checks are: the device's Vulkan, on descriptor sets
    tide_add_game(tide_platform_kernels_app SOURCES tests/kernels.tide NAME game HOST tests/kernels.c WINDOW)
    target_include_directories(tide_platform_kernels_app PRIVATE src)
    tide_android_app_test(tide_platform_kernels_app GPU)
    tide_add_game(tide_platform_images_app SOURCES tests/images.tide NAME game HOST tests/images.c WINDOW)
    tide_android_app_test(tide_platform_images_app GPU)
    tide_add_game(tide_platform_kernel_reads_app SOURCES tests/kernel_reads.tide NAME game HOST tests/kernel_reads.c WINDOW)
    tide_android_app_test(tide_platform_kernel_reads_app GPU)
endif()

# Occlusion culling (tests/occlusion.tide, src/occlusion.tide): HiZFind on the CPU and the GPU against the host's
# reckoning in doubles, and frames with occlusion on the same pixels as the CPU's path as walls move and the camera
# cuts, into the window, a target and a multisampled one; a lost device and the next.
if(NOT TIDE_ANDROID)
    tide_add_game(tide_platform_occlusion SOURCES tests/occlusion.tide src/occlusion.tide NAME game HOST tests/occlusion.c)
    target_include_directories(tide_platform_occlusion PRIVATE src)
    target_link_libraries(tide_platform_occlusion PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_occlusion SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_occlusion TARGET tide_platform_occlusion PIXELS EXPECT "renderer: WebGPU")
    else()
        target_include_directories(tide_platform_occlusion PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
        add_test(NAME tide_platform_occlusion COMMAND tide_platform_occlusion)
        tide_gpu_test(tide_platform_occlusion)
    endif()
else()
    tide_add_game(tide_platform_occlusion_app SOURCES tests/occlusion.tide src/occlusion.tide NAME game
        HOST tests/occlusion.c WINDOW)
    target_include_directories(tide_platform_occlusion_app PRIVATE src third_party)
    tide_android_app_test(tide_platform_occlusion_app GPU)
endif()

# Listed runs culled on the GPU (tests/cull.tide, src/cull.tide): the same pixels as the CPU's culling, and on
# Vulkan every instance the CPU draws kept, read back; a lost device and the next.
if(NOT TIDE_ANDROID)
    tide_add_game(tide_platform_cull SOURCES tests/cull.tide NAME game HOST tests/cull.c)
    target_include_directories(tide_platform_cull PRIVATE src)
    target_link_libraries(tide_platform_cull PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_cull SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_cull TARGET tide_platform_cull PIXELS EXPECT "renderer: WebGPU")
        # ...and where the browser can't make the culling's kernels (as Dawn's FXC on Direct3D 11 couldn't): the CPU's
        # culling, said once, the same pixels
        tide_add_web_test(tide_platform_cull_fallback TARGET tide_platform_cull QUERY "fail-pipeline=CullListed,pyramid" PIXELS
            EXPECT "ok: the culling's kernels and the pyramid's couldn't be made")
    else()
        target_include_directories(tide_platform_cull PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
        add_test(NAME tide_platform_cull COMMAND tide_platform_cull)
        # ...and on Vulkan with the renderer's own fallback: the CPU deciding recorded culled runs as it draws
        add_test(NAME tide_platform_cull_decided COMMAND tide_platform_cull)
        tide_gpu_test(tide_platform_cull tide_platform_cull_decided)
        set_property(TEST tide_platform_cull_decided APPEND PROPERTY ENVIRONMENT TIDE_GPU_CULLING=decide)
    endif()
else()
    tide_add_game(tide_platform_cull_app SOURCES tests/cull.tide NAME game HOST tests/cull.c WINDOW)
    target_include_directories(tide_platform_cull_app PRIVATE src third_party)
    tide_android_app_test(tide_platform_cull_app GPU)
    tide_android_app_test(tide_platform_cull_app GPU NAME tide_platform_cull_app_decided
        ENVIRONMENT TIDE_GPU_CULLING=decide)
endif()

# frag and vert, written in Tide: every shader tidec writes for
# tests/shaders.tide has to compile on the backend that draws, without a
# warning, and give the pixels tests/shaders.c expects.
if(NOT TIDE_ANDROID)
    tide_add_game(tide_platform_shaders SOURCES tests/shaders.tide NAME game HOST tests/shaders.c
                  WARNINGS "'source' may say Filter.Trilinear or Filter.Anisotropic, which this Sample can't read")
    target_include_directories(tide_platform_shaders PRIVATE src)
    target_link_libraries(tide_platform_shaders PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_shaders SHELL web/test_shell.html)
        # Software WebGPU took 65-90 seconds on CI's macOS runner, and past 100 now and then
        tide_add_web_test(tide_platform_shaders TARGET tide_platform_shaders PIXELS EXPECT "renderer: WebGPU"
            SECONDS 240)
        # Without BC: compressed layers of an array are decoded to pixels, and read as their files do as Textures
        tide_add_web_test(tide_platform_shaders_rgba_fallback TARGET tide_platform_shaders QUERY "texture-compression=off"
            PIXELS EXPECT "compressed array's opaque layer" SECONDS 240)
    else()
        add_test(NAME tide_platform_shaders COMMAND tide_platform_shaders)
        tide_gpu_test(tide_platform_shaders)
    endif()
    # The standard host has the pipelines of a game's shaders made before they
    # draw (tide_platform_prewarm): as the game starts, the ways the last run
    # drew them, kept in its temporary cache folder, and once a shader of a
    # kind drew, the others of that kind that way. Run twice, in a hidden
    # window, in a folder of the test's; in a page, once.
    tide_add_game(tide_platform_prewarm SOURCES tests/prewarm.tide NAME game HOST tests/prewarm.c)
    target_include_directories(tide_platform_prewarm PRIVATE src)
    target_link_libraries(tide_platform_prewarm PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_prewarm SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_prewarm TARGET tide_platform_prewarm PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_prewarm
            COMMAND "${CMAKE_COMMAND}" -DPROGRAM=$<TARGET_FILE:tide_platform_prewarm>
                "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/tide_platform_prewarm" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/prewarm.cmake")
        tide_gpu_test(tide_platform_prewarm)
    endif()
else()
    # An app there too: the device's Vulkan has to take what tidec writes as
    # the others do.
    tide_add_game(tide_platform_shaders_app SOURCES tests/shaders.tide NAME game HOST tests/shaders.c WINDOW
                  WARNINGS "'source' may say Filter.Trilinear or Filter.Anisotropic, which this Sample can't read")
    target_include_directories(tide_platform_shaders_app PRIVATE src)
    tide_android_app_test(tide_platform_shaders_app GPU)
    # ...and the prewarmed pipelines, run in prewarm.cmake's order, the app's cache folder kept between its runs
    tide_add_game(tide_platform_prewarm_app SOURCES tests/prewarm.tide NAME game HOST tests/prewarm.c WINDOW)
    target_include_directories(tide_platform_prewarm_app PRIVATE src)
    tide_android_app_test(tide_platform_prewarm_app GPU
        RUNS first again corrupt again cut again rested again idle again)
endif()

if(NOT TIDE_ANDROID)
    tide_add_game(tide_platform_texture_capacity SOURCES ../compiler/tests/shaders/texture_capacity.tide NAME game HOST tests/texture_capacity.c)
    target_link_libraries(tide_platform_texture_capacity PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_texture_capacity SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_texture_capacity TARGET tide_platform_texture_capacity PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_texture_capacity COMMAND tide_platform_texture_capacity)
        tide_gpu_test(tide_platform_texture_capacity)
    endif()

    tide_add_game(tide_platform_gpu_functions STRIP_NAMES SOURCES ../compiler/tests/e2e/gpu_functions.tide NAME game HOST tests/gpu_functions.c)
    target_link_libraries(tide_platform_gpu_functions PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_gpu_functions SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_gpu_functions TARGET tide_platform_gpu_functions PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_gpu_functions COMMAND tide_platform_gpu_functions)
        tide_gpu_test(tide_platform_gpu_functions)
    endif()

    tide_add_game(tide_platform_fills STRIP_NAMES SOURCES tests/fills.tide NAME game HOST tests/fills.c)
    target_link_libraries(tide_platform_fills PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_fills SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_fills TARGET tide_platform_fills PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_fills COMMAND tide_platform_fills)
        tide_gpu_test(tide_platform_fills)
    endif()

    tide_add_game(tide_platform_float_bits SOURCES ../compiler/tests/shaders/float_bits.tide NAME game HOST tests/float_bits.c)
    target_link_libraries(tide_platform_float_bits PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_float_bits SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_float_bits TARGET tide_platform_float_bits PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_float_bits COMMAND tide_platform_float_bits)
        tide_gpu_test(tide_platform_float_bits)
    endif()
    # Distant cameras preserve depth, world-space materials and explicit clip placement.
    tide_add_game(tide_platform_camera_precision SOURCES tests/camera_precision.tide NAME game HOST tests/camera_precision.c)
    target_link_libraries(tide_platform_camera_precision PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_camera_precision SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_camera_precision TARGET tide_platform_camera_precision PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_camera_precision COMMAND tide_platform_camera_precision)
        tide_gpu_test(tide_platform_camera_precision)
    endif()
    # Variable influence streams, deterministic pose samples, generated skin stage and matching shadow draws.
    tide_add_game(tide_platform_skinned SOURCES tests/skinned.tide NAME game HOST tests/skinned.c)
    target_link_libraries(tide_platform_skinned PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_skinned SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_skinned TARGET tide_platform_skinned PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_skinned COMMAND tide_platform_skinned)
        tide_gpu_test(tide_platform_skinned)
    endif()
    # Baked poses: clip rows skinned from each instance's frame, fades, sockets, and a depth target's draw.
    tide_add_game(tide_platform_baked SOURCES tests/baked.tide NAME game HOST tests/baked.c)
    target_link_libraries(tide_platform_baked PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_baked SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_baked TARGET tide_platform_baked PIXELS EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_baked COMMAND tide_platform_baked)
        tide_gpu_test(tide_platform_baked)
    endif()
else()
    # Each an app on Android, as the shaders' checks are
    tide_add_game(tide_platform_texture_capacity_app SOURCES ../compiler/tests/shaders/texture_capacity.tide NAME game
        HOST tests/texture_capacity.c WINDOW)
    tide_android_app_test(tide_platform_texture_capacity_app GPU)
    tide_add_game(tide_platform_gpu_functions_app STRIP_NAMES SOURCES ../compiler/tests/e2e/gpu_functions.tide NAME game
        HOST tests/gpu_functions.c WINDOW)
    tide_android_app_test(tide_platform_gpu_functions_app GPU)
    tide_add_game(tide_platform_fills_app STRIP_NAMES SOURCES tests/fills.tide NAME game HOST tests/fills.c WINDOW)
    tide_android_app_test(tide_platform_fills_app GPU)
    tide_add_game(tide_platform_float_bits_app SOURCES ../compiler/tests/shaders/float_bits.tide NAME game
        HOST tests/float_bits.c WINDOW)
    tide_android_app_test(tide_platform_float_bits_app GPU)
    tide_add_game(tide_platform_camera_precision_app SOURCES tests/camera_precision.tide NAME game
        HOST tests/camera_precision.c WINDOW)
    tide_android_app_test(tide_platform_camera_precision_app GPU)
    tide_add_game(tide_platform_skinned_app SOURCES tests/skinned.tide NAME game HOST tests/skinned.c WINDOW)
    tide_android_app_test(tide_platform_skinned_app GPU)
    tide_add_game(tide_platform_baked_app SOURCES tests/baked.tide NAME game HOST tests/baked.c WINDOW)
    tide_android_app_test(tide_platform_baked_app GPU)
endif()

if(NOT TIDE_WEB AND NOT TIDE_ANDROID)
    # The watching host's Ctrl+R: a library is reopened so C statics reset
    # along with its local state and match. Scripted headless input, no visible window.
    add_library(tide_platform_reload_game SHARED tests/reload_game.c)
    target_include_directories(tide_platform_reload_game PRIVATE include "${PROJECT_SOURCE_DIR}/engine/include")
    target_link_libraries(tide_platform_reload_game PRIVATE tide_flags)
    # ...and a build of another layout, which the host swaps in while the game runs
    add_library(tide_platform_reload_game_next SHARED tests/reload_game.c)
    target_compile_definitions(tide_platform_reload_game_next PRIVATE RELOAD_GAME_HASH=4343)
    target_include_directories(tide_platform_reload_game_next PRIVATE include "${PROJECT_SOURCE_DIR}/engine/include")
    target_link_libraries(tide_platform_reload_game_next PRIVATE tide_flags)
    # ...and one that says it was built by another tide (its tables' sizes), which the host doesn't load
    add_library(tide_platform_reload_game_other SHARED tests/reload_game.c)
    target_compile_definitions(tide_platform_reload_game_other PRIVATE RELOAD_GAME_HASH=4343 RELOAD_OTHER_SHAPE)
    target_include_directories(tide_platform_reload_game_other PRIVATE include "${PROJECT_SOURCE_DIR}/engine/include")
    target_link_libraries(tide_platform_reload_game_other PRIVATE tide_flags)
    # ...and one of the same tables that another tide built (its made-by text), which a host that says its own doesn't load
    add_library(tide_platform_reload_game_foreign SHARED tests/reload_game.c)
    target_compile_definitions(tide_platform_reload_game_foreign PRIVATE RELOAD_GAME_HASH=4343
        "RELOAD_MADE_BY=\"9.9.9-test (0000000000000002)\"")
    target_include_directories(tide_platform_reload_game_foreign PRIVATE include "${PROJECT_SOURCE_DIR}/engine/include")
    target_link_libraries(tide_platform_reload_game_foreign PRIVATE tide_flags)
    add_executable(tide_platform_reload tests/reload_host.c)
    target_link_libraries(tide_platform_reload PRIVATE tide_platform)
    add_executable(tide_platform_reload_plain tests/reload_host.c tests/reload_game.c)
    target_compile_definitions(tide_platform_reload_plain PRIVATE TIDE_RELOAD_PLAIN)
    target_link_libraries(tide_platform_reload_plain PRIVATE tide_platform)
    if(TIDE_NODE)
        add_test(NAME tide_platform_reload
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/reload.mjs" $<TARGET_FILE:tide_platform_reload>
                $<TARGET_FILE:tide_platform_reload_plain> $<TARGET_FILE:tide_platform_reload_game>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_reload-run" $<TARGET_FILE:tide_platform_reload_game_next>
                $<TARGET_FILE:tide_platform_reload_game_other> $<TARGET_FILE:tide_platform_reload_game_foreign>)
        set_tests_properties(tide_platform_reload PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_reload)
    endif()
    # The same game with its own engine copy reading a GPU list back through the host's renderer, and a build of
    # another layout whose list is bigger, made once the first one's state was freed
    foreach(reads IN ITEMS tide_platform_reload_reads tide_platform_reload_reads_next)
        add_library(${reads} SHARED tests/reload_game.c)
        target_compile_definitions(${reads} PRIVATE RELOAD_GAME_READS)
        target_include_directories(${reads} PRIVATE include)
        target_link_libraries(${reads} PRIVATE tide_pic)
    endforeach()
    target_compile_definitions(tide_platform_reload_reads_next PRIVATE RELOAD_GAME_HASH=4343)
    if(TIDE_NODE)
        add_test(NAME tide_platform_reload_reads
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/reload_reads.mjs" $<TARGET_FILE:tide_platform_reload>
                $<TARGET_FILE:tide_platform_reload_reads> $<TARGET_FILE:tide_platform_reload_reads_next>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_reload_reads-run")
        set_tests_properties(tide_platform_reload_reads PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_reload_reads)
    endif()

    # The loading screen: a window's pack loads on the pool while its frames
    # go on, and the game begins once it's in. A hidden window, the real loop.
    add_executable(tide_platform_loading tests/loading.c)
    target_link_libraries(tide_platform_loading PRIVATE tide_platform)
    add_test(NAME tide_platform_loading COMMAND tide_platform_loading)
    set_tests_properties(tide_platform_loading PROPERTIES TIMEOUT 60)
    tide_gpu_test(tide_platform_loading)

    # A game with no window (tide/run.h's --capture, --frames and --script): a
    # run with a script of every kind of input, whose pictures are read back
    # and checked. Nothing shows, but it needs a desktop session with Vulkan,
    # as tide_platform_draw does. What a run refuses before it opens anything,
    # a flag or a script's line that's wrong, needs none.
    tide_add_game(tide_platform_capture SOURCES tests/capture.tide)
    tide_add_game(tide_platform_profile SOURCES tests/profile.tide VISUALIZERS)
    # Like the debugger fixture, keep debug types even in a Release build:
    # VISUALIZERS needs debug info for its type-preservation compiler flags.
    target_compile_options(tide_platform_profile PRIVATE -g)
    tide_add_game(tide_platform_data_directory SOURCES tests/data_directory.tide)
    if(TIDE_NODE)
        add_test(NAME tide_platform_profile
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/profile.mjs" $<TARGET_FILE:tide_platform_profile>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_profile-run")
        set_tests_properties(tide_platform_profile PROPERTIES TIMEOUT 180)
        tide_gpu_test(tide_platform_profile)
        add_test(NAME tide_platform_data_directory
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/data_directory.mjs" $<TARGET_FILE:tide_platform_data_directory>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_data_directory-run")
        set_tests_properties(tide_platform_data_directory PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_data_directory)
        add_test(NAME tide_platform_capture
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/capture.mjs" $<TARGET_FILE:tide_platform_capture>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_capture-run")
        set_tests_properties(tide_platform_capture PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_capture)
        add_test(NAME tide_platform_capture_refused
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/capture.mjs" $<TARGET_FILE:tide_platform_capture>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_capture-refused" refused)
    endif()

    # The standard host's stats (tide/stats.h), in such a run: a drawer that
    # starts as one line, which a script's click, tap and F8 open and close,
    # and whose presses never reach the game.
    tide_add_game(tide_platform_stats SOURCES tests/stats.tide)
    if(TIDE_NODE)
        add_test(NAME tide_platform_stats
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/stats.mjs" $<TARGET_FILE:tide_platform_stats>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_stats-run")
        set_tests_properties(tide_platform_stats PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_stats)
    endif()

    # A match started from a menu, in such a run: its first tick reads what's
    # held as it starts, never what the devices kept from before it.
    tide_add_game(tide_platform_first_tick SOURCES tests/first_tick.tide)
    if(TIDE_NODE)
        add_test(NAME tide_platform_first_tick
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/first_tick.mjs" $<TARGET_FILE:tide_platform_first_tick>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_first_tick-run")
        set_tests_properties(tide_platform_first_tick PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_first_tick)
    endif()

    # A game that quits itself (Application.Quit), in such a run: it ends at
    # that frame with exit code 0, its last picture that frame's.
    tide_add_game(tide_platform_quit SOURCES tests/quit.tide)
    if(TIDE_NODE)
        add_test(NAME tide_platform_quit
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/quit.mjs" $<TARGET_FILE:tide_platform_quit>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_quit-run")
        set_tests_properties(tide_platform_quit PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_quit)
    endif()

    # Such a run of several players (tide/run.h's --players): each a process of
    # its own, a frame at a time together on a made-up network. A game whose
    # Main is the match's, where the first player opens it and the others join,
    # and one that starts in a menu, where the script has them open and join by
    # the rooms' codes, and one whose script has players leave, drop and rejoin:
    # every player's pictures are read, and a run repeats byte for byte. What
    # such a run refuses before it opens anything needs no GPU.
    # Its network alone, with no window at all (tests/players_net.c): three
    # processes that send text through it and check what arrives, frame by
    # frame, one that ends before the run does, and one that drops and rejoins.
    # It starts processes and listens on this machine, with no GPU, so every
    # desktop's tests run it.
    add_executable(tide_platform_players_net tests/players_net.c)
    target_include_directories(tide_platform_players_net PRIVATE src)
    target_link_libraries(tide_platform_players_net PRIVATE tide_platform)
    add_test(NAME tide_platform_players_net COMMAND tide_platform_players_net)
    add_test(NAME tide_platform_players_net_ended COMMAND tide_platform_players_net die)
    add_test(NAME tide_platform_players_net_drop COMMAND tide_platform_players_net drop)
    add_test(NAME tide_platform_players_net_control COMMAND tide_platform_players_net control)
    set_tests_properties(tide_platform_players_net_control PROPERTIES TIMEOUT 60)
    set_tests_properties(tide_platform_players_net tide_platform_players_net_ended tide_platform_players_net_drop PROPERTIES TIMEOUT 60)

    # The machine about to sleep, from a logind of the test's own on a D-Bus of its own (tests/sleep_logind.c):
    # Linux desktops, where logind is. Skipped (77) without dbus-daemon or libdbus.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_executable(tide_platform_sleep_logind tests/sleep_logind.c)
        target_include_directories(tide_platform_sleep_logind PRIVATE src)
        target_link_libraries(tide_platform_sleep_logind PRIVATE tide_platform)
        add_test(NAME tide_platform_sleep_logind COMMAND tide_platform_sleep_logind)
        set_tests_properties(tide_platform_sleep_logind PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()

    tide_add_game(tide_platform_players SOURCES tests/players.tide)
    tide_add_game(tide_platform_players_menu SOURCES tests/players_menu.tide)
    tide_add_game(tide_platform_players_leave SOURCES tests/players_leave.tide)
    # A dev build: the menu under Escape shows its dev views and its tweaks. A copy of its code in a folder of the
    # build's, whose tweaks.json the menu writes and the test changes
    configure_file(tests/dev_menu.tide "${CMAKE_CURRENT_BINARY_DIR}/dev_menu_game/dev_menu.tide" COPYONLY)
    tide_add_game(tide_platform_dev_menu DEV SOURCES "${CMAKE_CURRENT_BINARY_DIR}/dev_menu_game/dev_menu.tide")
    if(TIDE_NODE)
        add_test(NAME tide_platform_dev_menu
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dev_menu.mjs" $<TARGET_FILE:tide_platform_dev_menu>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_dev_menu-run" "${CMAKE_CURRENT_BINARY_DIR}/dev_menu_game"
                # What tide run does as a .tweaks file changes: tidec works the values out again, beside the game's C
                "${TIDEC_PATH}" "${CMAKE_CURRENT_BINARY_DIR}/tide/tide_platform_dev_menu" tide_platform_dev_menu)
        set_tests_properties(tide_platform_dev_menu PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_dev_menu)
        add_test(NAME tide_platform_interactive
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/interactive.mjs" $<TARGET_FILE:tide_platform_capture>
                $<TARGET_FILE:tide_platform_players> "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_interactive-run")
        set_tests_properties(tide_platform_interactive PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_interactive)
        add_test(NAME tide_platform_players
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/players.mjs" $<TARGET_FILE:tide_platform_players>
                $<TARGET_FILE:tide_platform_players_menu> $<TARGET_FILE:tide_platform_players_leave>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_players-run")
        set_tests_properties(tide_platform_players PROPERTIES TIMEOUT 180)
        tide_gpu_test(tide_platform_players)
        add_test(NAME tide_platform_players_refused
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/players.mjs" $<TARGET_FILE:tide_platform_players>
                $<TARGET_FILE:tide_platform_players_menu> $<TARGET_FILE:tide_platform_players_leave>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_players-refused" refused)
    endif()

    # A run nobody watches (TIDE_HIDDEN in the environment, as a build
    # server has it): no window shows, a game or a host
    # that only its window's closing would end doesn't start, and a stop shows
    # no dialog. None of that needs a window. That a run with no window and a
    # test's hidden window go as they do without the variable, but that the
    # window opens no audio device, does, as tide_platform_draw does. The
    # program's audio devices are its own (tests/hidden.c), in the place of
    # desktop/audio.c's.
    add_executable(tide_platform_hidden tests/hidden.c)
    target_include_directories(tide_platform_hidden PRIVATE src)
    target_link_libraries(tide_platform_hidden PRIVATE tide_platform)
    if(TIDE_NODE)
        add_test(NAME tide_platform_hidden
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/hidden.mjs" $<TARGET_FILE:tide_platform_hidden>
                $<TARGET_FILE:tide_platform_capture> "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_hidden-refused")
        add_test(NAME tide_platform_hidden_runs
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/hidden.mjs" $<TARGET_FILE:tide_platform_hidden>
                $<TARGET_FILE:tide_platform_capture> "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_hidden-runs" runs)
        set_tests_properties(tide_platform_hidden_runs PROPERTIES TIMEOUT 120)
        tide_gpu_test(tide_platform_hidden_runs)
    endif()

    # The program's log and what a crash leaves (src/log.c): no window, no GPU
    add_executable(tide_platform_log tests/log.c)
    target_link_libraries(tide_platform_log PRIVATE tide_platform)
    if(TIDE_NODE)
        add_test(NAME tide_platform_log
            COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/log.mjs" $<TARGET_FILE:tide_platform_log>
                "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_log-runs")
    endif()

    # What tide-crash masks before a report leaves the machine (crash/scrub.c)
    if(TARGET tide-crash)
        add_executable(tide_platform_scrub tests/scrub.c crash/scrub.c)
        target_link_libraries(tide_platform_scrub PRIVATE tide_flags)
        add_test(NAME tide_platform_scrub COMMAND tide_platform_scrub)
    endif()

    # The window's images on Vulkan: made again when the window is resized and
    # when the device is lost, in a hidden window, so it needs a desktop
    # session with a GPU. It's Vulkan's alone, so it refuses to draw with
    # anything else.
    add_executable(tide_platform_swapchain tests/swapchain.c)
    target_include_directories(tide_platform_swapchain PRIVATE src third_party)
    target_link_libraries(tide_platform_swapchain PRIVATE tide_platform)
    add_test(NAME tide_platform_swapchain COMMAND tide_platform_swapchain)
    set_tests_properties(tide_platform_swapchain PROPERTIES TIMEOUT 120)
    tide_gpu_test(tide_platform_swapchain)

    # Match work between completed render callbacks while a Vulkan frame's
    # fence is pending, with deterministic forced waits in a hidden window.
    add_executable(tide_platform_gpu_wait tests/gpu_wait.c)
    target_include_directories(tide_platform_gpu_wait PRIVATE src third_party)
    target_link_libraries(tide_platform_gpu_wait PRIVATE tide_platform)
    add_test(NAME tide_platform_gpu_wait COMMAND tide_platform_gpu_wait)
    add_test(NAME tide_platform_gpu_wait_headless COMMAND tide_platform_gpu_wait --headless)
    set_tests_properties(tide_platform_gpu_wait tide_platform_gpu_wait_headless PROPERTIES TIMEOUT 120)
    tide_gpu_test(tide_platform_gpu_wait)
    tide_gpu_test(tide_platform_gpu_wait_headless)

    # Vulkan's pipelines kept across runs, in the game's temporary cache folder,
    # and every way the file it reads can be wrong (tests/pipeline_cache.c)
    add_executable(tide_platform_pipeline_cache tests/pipeline_cache.c)
    target_include_directories(tide_platform_pipeline_cache PRIVATE src third_party)
    target_link_libraries(tide_platform_pipeline_cache PRIVATE tide_platform)
    add_test(NAME tide_platform_pipeline_cache
        COMMAND "${CMAKE_COMMAND}" -DPROGRAM=$<TARGET_FILE:tide_platform_pipeline_cache>
            "-DDIR=${CMAKE_CURRENT_BINARY_DIR}/tide_platform_pipeline_cache" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/pipeline_cache.cmake")
    set_tests_properties(tide_platform_pipeline_cache PROPERTIES TIMEOUT 300)
    tide_gpu_test(tide_platform_pipeline_cache)

    if(APPLE)
        # MoltenVK beside the programs loads and makes a Vulkan instance with the
        # window's extensions: no window or GPU, so CI's Macs run it
        add_executable(tide_platform_moltenvk tests/moltenvk.c)
        target_include_directories(tide_platform_moltenvk PRIVATE third_party)
        add_test(NAME tide_platform_moltenvk COMMAND tide_platform_moltenvk)
    endif()

    # The cursor's lock on desktop: hidden windows never hold it, regardless
    # of focus. It needs a desktop session, as
    # tide_platform_draw does.
    add_executable(tide_platform_cursor tests/cursor.c)
    target_link_libraries(tide_platform_cursor PRIVATE tide_platform)
    add_test(NAME tide_platform_cursor COMMAND tide_platform_cursor)
    tide_gpu_test(tide_platform_cursor)
    # What a window with the focus does with it (desktop/cursor.h): Escape gives
    # the cursor back to the player, and a click or a key takes it again. No
    # window, so it runs everywhere.
    add_executable(tide_platform_cursor_rules tests/cursor_rules.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_cursor_rules PRIVATE "${PROJECT_SOURCE_DIR}/tests" desktop)
    target_link_libraries(tide_platform_cursor_rules PRIVATE tide)
    add_test(NAME tide_platform_cursor_rules COMMAND tide_platform_cursor_rules)
    # The web's GPU that draws nothing (src/gpu_none.c), built natively too, where the sanitizers see its read backs.
    # No window or GPU.
    add_executable(tide_platform_gpu_none tests/gpu_none.c src/gpu_none.c "${PROJECT_SOURCE_DIR}/tests/test_main.c")
    target_include_directories(tide_platform_gpu_none PRIVATE "${PROJECT_SOURCE_DIR}/tests" src)
    target_link_libraries(tide_platform_gpu_none PRIVATE tide)
    add_test(NAME tide_platform_gpu_none COMMAND tide_platform_gpu_none)
endif()

# On Android, those of them a window's program runs as an app: the loading screen, the waits for a frame's fence,
# Vulkan's pipelines kept across runs, in pipeline_cache.cmake's order with the app's cache folder kept between them,
# and the window's images as the window changes, where the runner turns the screen and sends the app home and back
# (STEPS) for GLFW's resizing. The others are the desktop's: the watching host's reload, runs with no window
# (tide_platform_open_headless and tide/run.h's --capture, --script and --players) and GLFW's cursor.
if(TIDE_ANDROID)
    add_library(tide_platform_swapchain_app SHARED tests/swapchain.c)
    target_include_directories(tide_platform_swapchain_app PRIVATE src third_party)
    target_link_libraries(tide_platform_swapchain_app PRIVATE tide_platform)
    tide_android_app(tide_platform_swapchain_app LABEL "Tide swapchain")
    tide_android_app_test(tide_platform_swapchain_app GPU STEPS)

    add_library(tide_platform_loading_app SHARED tests/loading.c)
    target_include_directories(tide_platform_loading_app PRIVATE src)
    target_link_libraries(tide_platform_loading_app PRIVATE tide_platform)
    tide_android_app(tide_platform_loading_app LABEL "Tide loading")
    tide_android_app_test(tide_platform_loading_app GPU)

    add_library(tide_platform_gpu_wait_app SHARED tests/gpu_wait.c)
    target_include_directories(tide_platform_gpu_wait_app PRIVATE src third_party)
    target_link_libraries(tide_platform_gpu_wait_app PRIVATE tide_platform)
    tide_android_app(tide_platform_gpu_wait_app LABEL "Tide GPU waiting")
    tide_android_app_test(tide_platform_gpu_wait_app GPU)

    add_library(tide_platform_pipeline_cache_app SHARED tests/pipeline_cache.c)
    target_include_directories(tide_platform_pipeline_cache_app PRIVATE src third_party)
    target_link_libraries(tide_platform_pipeline_cache_app PRIVATE tide_platform)
    tide_android_app(tide_platform_pipeline_cache_app LABEL "Tide pipeline cache")
    tide_android_app_test(tide_platform_pipeline_cache_app GPU
        RUNS fresh warm corrupt warm foreign warm cut warm outgrown warm)
endif()

if(TIDE_WEB)
    # Real saved host state crosses three fresh instances, even with the same WASM bytes.
    tide_add_game(tide_platform_reload_revision SOURCES tests/reload_revision.tide NAME game LAYOUT
        HOST tests/reload_revision.c)
    target_include_directories(tide_platform_reload_revision PRIVATE web)
    target_link_libraries(tide_platform_reload_revision PRIVATE tide_platform)
    add_custom_command(TARGET tide_platform_reload_revision POST_BUILD
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/reload_revision_page.mjs"
            "$<TARGET_FILE:tide_platform_reload_revision>" "${CMAKE_CURRENT_SOURCE_DIR}/web/test_shell.html"
            "${CMAKE_CURRENT_SOURCE_DIR}/web/tide.js"
            "$<TARGET_FILE_DIR:tide_platform_reload_revision>/tide_platform_reload_revision.html"
        VERBATIM)
    set_property(TARGET tide_platform_reload_revision APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/reload_revision_page.mjs"
        "${CMAKE_CURRENT_SOURCE_DIR}/web/test_shell.html" "${CMAKE_CURRENT_SOURCE_DIR}/web/tide.js")
    add_test(NAME tide_platform_reload_revision
        COMMAND "${TIDE_NODE}" "${PROJECT_SOURCE_DIR}/cmake/run_web_served_test.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_reload_revision>/tide_platform_reload_revision.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_reload_revision-browser")
    set_tests_properties(tide_platform_reload_revision PROPERTIES TIMEOUT 150
        PROCESSORS ${TIDE_WEB_TEST_PROCESSORS} SKIP_REGULAR_EXPRESSION "SKIPPED:")
    # Keys by physical position on the web, where the typed character would be wrong.
    add_executable(tide_platform_web_io tests/web_io.c)
    target_link_libraries(tide_platform_web_io PRIVATE tide_platform)
    tide_web_page(tide_platform_web_io SHELL tests/web_io.html)
    add_test(NAME tide_platform_web_io
        COMMAND "${TIDE_NODE}" "${PROJECT_SOURCE_DIR}/cmake/run_web_served_test.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_web_io>/tide_platform_web_io.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_web_io-browser")
    # The guard around the runner's own 100 seconds and what it asks the page after them (cmake/WebTest.cmake)
    set_tests_properties(tide_platform_web_io PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 150)

    add_executable(tide_platform_web_keys tests/web_keys.c)
    target_link_libraries(tide_platform_web_keys PRIVATE tide_platform)
    tide_web_page(tide_platform_web_keys SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_keys TARGET tide_platform_web_keys)

    # Fingers on the canvas: the touchscreen's, never the mouse's.
    add_executable(tide_platform_web_touch tests/web_touch.c)
    target_link_libraries(tide_platform_web_touch PRIVATE tide_platform)
    tide_web_page(tide_platform_web_touch SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_touch TARGET tide_platform_web_touch)

    # The page's safe area: a phone's notch and corners, as the program reads it (tide_platform_safe_area).
    add_executable(tide_platform_web_safe_area tests/web_safe_area.c)
    target_link_libraries(tide_platform_web_safe_area PRIVATE tide_platform)
    tide_web_page(tide_platform_web_safe_area SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_safe_area TARGET tide_platform_web_safe_area)

    # A game in a page that scrolls (`embedded` in its page's address) leaves
    # the page the wheel, and a finger until one taps the game.
    add_executable(tide_platform_web_embedded tests/web_embedded.c)
    target_link_libraries(tide_platform_web_embedded PRIVATE tide_platform)
    tide_web_page(tide_platform_web_embedded SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_embedded TARGET tide_platform_web_embedded QUERY embedded)

    # The cursor's lock: the browser's to give at a click or a key press, and
    # to take back. The page stands in for the browser, which gives a script's
    # events no lock.
    add_executable(tide_platform_web_cursor tests/web_cursor.c)
    target_link_libraries(tide_platform_web_cursor PRIVATE tide_platform)
    tide_web_page(tide_platform_web_cursor SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_cursor TARGET tide_platform_web_cursor)

    # The standard host's debug views (tide/host.h): F7 shows the profiler where
    # they're on, by the command line or the game's setting, and nowhere else.
    # The page's address also has --latency, --jitter and --loss in it.
    tide_add_game(tide_platform_web_debug_views SOURCES tests/debug_views.tide NAME game HOST tests/web_debug_views.c)
    target_link_libraries(tide_platform_web_debug_views PRIVATE tide_platform)
    tide_web_page(tide_platform_web_debug_views SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_debug_views TARGET tide_platform_web_debug_views QUERY "debug-views&latency=80&jitter=10&loss=5")

    # ...and its stats (tide/stats.h): a drawer that a game's setting shows
    # closed, which F8, a click and a tap open and close, whose presses the
    # game never reads, and for which nothing is measured while it's closed.
    tide_add_game(tide_platform_web_stats SOURCES tests/stats.tide NAME game HOST tests/web_stats.c)
    target_link_libraries(tide_platform_web_stats PRIVATE tide_platform)
    tide_web_page(tide_platform_web_stats SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_stats TARGET tide_platform_web_stats PIXELS)

    # ...and what its devices keep for a tick's sample: nothing while no tick
    # can sample, so a match started from a menu doesn't read what was pressed
    # before it, and everything between two ticks of a match that runs.
    tide_add_game(tide_platform_web_first_tick SOURCES tests/first_tick.tide NAME game HOST tests/web_first_tick.c)
    target_link_libraries(tide_platform_web_first_tick PRIVATE tide_platform)
    tide_web_page(tide_platform_web_first_tick SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_first_tick TARGET tide_platform_web_first_tick)

    # ...and a game that quits itself (Application.Quit): the page stops
    # running it and hears it end with exit code 0, which only the quit makes.
    # The standard host's frames are the page's animation frames, which run in
    # real time: served, not in the file runner's virtual time.
    tide_add_game(tide_platform_web_quit SOURCES tests/quit.tide)
    tide_web_page(tide_platform_web_quit SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_quit TARGET tide_platform_web_quit SECONDS 60)

    # Two players in a room: a relay on this machine, and WebRTC between two
    # frames of one page, in real time rather than the other tests' virtual time.
    add_executable(tide_platform_web_rooms tests/web_rooms.c)
    target_link_libraries(tide_platform_web_rooms PRIVATE tide_platform)
    tide_web_page(tide_platform_web_rooms SHELL tests/web_rooms.html)
    add_test(NAME tide_platform_web_rooms
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/web_rooms.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_web_rooms>/tide_platform_web_rooms.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_web_rooms-browser")
    set_tests_properties(tide_platform_web_rooms PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 120
        PROCESSORS ${TIDE_WEB_TEST_PROCESSORS})
    # Host migration in the browser: the host's frame leaves, and the two
    # others carry on in the room, one of them hosting it.
    add_test(NAME tide_platform_web_rooms_handover
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/web_rooms.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_web_rooms>/tide_platform_web_rooms.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_web_rooms_handover-browser" handover)
    set_tests_properties(tide_platform_web_rooms_handover PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 120
        PROCESSORS ${TIDE_WEB_TEST_PROCESSORS})
    # ...and a match its host ended stays ended, for a player who missed the goodbye.
    add_test(NAME tide_platform_web_rooms_ended
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/web_rooms.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_web_rooms>/tide_platform_web_rooms.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_web_rooms_ended-browser" ended)
    set_tests_properties(tide_platform_web_rooms_ended PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 120
        PROCESSORS ${TIDE_WEB_TEST_PROCESSORS})

    # A page told to play at a slow connection (`Tide.lag`): its lag is the
    # round trip its player gets, what the trip takes already in it. The page
    # stands in for the relay and for WebRTC, in the other tests' virtual time.
    add_executable(tide_platform_web_lag tests/web_lag.c)
    target_link_libraries(tide_platform_web_lag PRIVATE tide_platform)
    tide_web_page(tide_platform_web_lag SHELL web/test_shell.html)
    tide_add_web_test(tide_platform_web_lag TARGET tide_platform_web_lag)

    # Ticks on threads in a browser: a cross-origin isolated page, whose
    # threads are workers sharing its memory, against ticks on one thread.
    tide_add_game(tide_platform_web_threads SOURCES tests/jobs.tide tests/jobs_tasks.c NAME game HOST tests/web_threads.c)
    target_link_libraries(tide_platform_web_threads PRIVATE tide_platform)
    tide_web_page(tide_platform_web_threads SHELL tests/web_threads.html)
    add_test(NAME tide_platform_web_threads
        COMMAND "${TIDE_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/web_threads.mjs" "${TIDE_BROWSER}"
            "$<TARGET_FILE_DIR:tide_platform_web_threads>/tide_platform_web_threads.html"
            "${CMAKE_CURRENT_BINARY_DIR}/tide_platform_web_threads-browser")
    set_tests_properties(tide_platform_web_threads PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED:" TIMEOUT 120
        PROCESSORS ${TIDE_WEB_TEST_PROCESSORS})
endif()

# Reversed float precision and the public forward conventions, including the forced legacy path.
if(NOT TIDE_ANDROID)
    foreach(case camera reads)
        set(target tide_platform_depth_${case})
        tide_add_game(${target} SOURCES tests/depth_${case}.tide NAME game HOST tests/depth_${case}.c)
        target_link_libraries(${target} PRIVATE tide_platform)
        target_include_directories(${target} PRIVATE web src)
        if(TIDE_WEB)
            tide_web_page(${target} SHELL web/test_shell.html)
            tide_add_web_test(${target} TARGET ${target} PIXELS QUERY "frames=1" EXPECT "regression complete")
            if(case STREQUAL "reads")
                tide_add_web_test(${target}_fallback TARGET ${target} PIXELS QUERY "frames=1&depth-fallback=1" EXPECT "regression complete")
            endif()
        else()
            add_test(NAME ${target} COMMAND ${target} --frames=1)
            tide_gpu_test(${target})
            if(case STREQUAL "reads")
                add_test(NAME ${target}_fallback COMMAND ${target} --frames=1)
                tide_gpu_test(${target}_fallback)
                set_property(TEST ${target}_fallback APPEND PROPERTY ENVIRONMENT "TIDE_TEST_DEPTH_FALLBACK=1")
            endif()
        endif()
    endforeach()
else()
    # Apps on Android, given the bounded run as the intent's arguments
    foreach(case camera reads)
        set(target tide_platform_depth_${case}_app)
        tide_add_game(${target} SOURCES tests/depth_${case}.tide NAME game HOST tests/depth_${case}.c WINDOW)
        target_include_directories(${target} PRIVATE src)
        tide_android_app_test(${target} GPU ARGS --frames=1)
        if(case STREQUAL "reads")
            tide_android_app_test(${target} GPU NAME ${target}_fallback ARGS --frames=1
                ENVIRONMENT TIDE_TEST_DEPTH_FALLBACK=1)
        endif()
    endforeach()
endif()

# Exercise depth arrays, stencil, sample-zero resolves, shadows, conservative occlusion and depth cubes on legacy
# storage too.
if(NOT TIDE_ANDROID)
    foreach(case targets shaders occlusion images)
        set(target tide_platform_${case})
        if(TIDE_WEB)
            tide_add_web_test(${target}_depth_fallback TARGET ${target} PIXELS QUERY "depth-fallback=1"
                EXPECT "renderer: WebGPU" SECONDS 240)
        else()
            add_test(NAME ${target}_depth_fallback COMMAND ${target})
            tide_gpu_test(${target}_depth_fallback)
            set_property(TEST ${target}_depth_fallback APPEND PROPERTY ENVIRONMENT "TIDE_TEST_DEPTH_FALLBACK=1")
        endif()
    endforeach()
else()
    # ...on Android too, where many phones' depth is 24 bits
    foreach(case targets shaders occlusion)
        tide_android_app_test(tide_platform_${case}_app GPU NAME tide_platform_${case}_app_depth_fallback
            ENVIRONMENT TIDE_TEST_DEPTH_FALLBACK=1)
    endforeach()
endif()

# On Android a window is an app's (tide_android_app): the same program
# started through adb waits for one for good, so there it is an app, as the
# shaders' checks are.
if(TIDE_PLATFORM AND TIDE_ANDROID)
    tide_add_game(tide_platform_readback_app SOURCES tests/readback.tide NAME game HOST tests/readback.c WINDOW)
    target_include_directories(tide_platform_readback_app PRIVATE src third_party) # Vulkan's headers, for src/gpu_vk.h
    tide_android_app_test(tide_platform_readback_app GPU)
    tide_android_app_test(tide_platform_readback_app GPU NAME tide_platform_readback_app_depth_fallback
        ENVIRONMENT TIDE_TEST_DEPTH_FALLBACK=1)
elseif(TIDE_PLATFORM)
    tide_add_game(tide_platform_readback SOURCES tests/readback.tide NAME game HOST tests/readback.c)
    target_include_directories(tide_platform_readback PRIVATE src)
    if(NOT TIDE_WEB)
        target_include_directories(tide_platform_readback PRIVATE third_party) # Vulkan's headers, for src/gpu_vk.h
    endif()
    target_link_libraries(tide_platform_readback PRIVATE tide_platform)
    if(TIDE_WEB)
        tide_web_page(tide_platform_readback SHELL web/test_shell.html)
        tide_add_web_test(tide_platform_readback TARGET tide_platform_readback PIXELS EXPECT "renderer: WebGPU")
        # ...and where depth is stored forward, in 24 bits: ReadDepth gives the same forward depths
        tide_add_web_test(tide_platform_readback_depth_fallback TARGET tide_platform_readback PIXELS QUERY "depth-fallback=1"
            EXPECT "renderer: WebGPU")
    else()
        add_test(NAME tide_platform_readback COMMAND tide_platform_readback)
        tide_gpu_test(tide_platform_readback)
        add_test(NAME tide_platform_readback_depth_fallback COMMAND tide_platform_readback)
        tide_gpu_test(tide_platform_readback_depth_fallback)
        set_property(TEST tide_platform_readback_depth_fallback APPEND PROPERTY ENVIRONMENT "TIDE_TEST_DEPTH_FALLBACK=1")
    endif()
endif()
