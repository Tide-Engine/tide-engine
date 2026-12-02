# tidec: the Tide transpiler. Asset imports and baking share the CPU engine.
# Everything but main.c is a library, which the language server shares.
file(GLOB TIDEC_SOURCES CONFIGURE_DEPENDS src/*.c)
list(REMOVE_ITEM TIDEC_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c")

# Compatibility must change for local compiler/runtime edits too, even when
# TIDE_VERSION is unchanged. Normalize checkout line endings and use relative
# names so tools built on Windows/Linux/macOS identify the same source revision.
file(GLOB_RECURSE TIDE_IDENTITY_SOURCES CONFIGURE_DEPENDS LIST_DIRECTORIES false RELATIVE "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/compiler/src/*.c" "${PROJECT_SOURCE_DIR}/compiler/src/*.h" "${PROJECT_SOURCE_DIR}/compiler/src/*.inc"
    "${PROJECT_SOURCE_DIR}/engine/src/*.c" "${PROJECT_SOURCE_DIR}/engine/src/*.h" "${PROJECT_SOURCE_DIR}/engine/include/*.h")
list(APPEND TIDE_IDENTITY_SOURCES compiler/CMakeLists.txt engine/CMakeLists.txt cmake/TideFlags.cmake)
list(APPEND TIDE_IDENTITY_SOURCES compiler/src/graph_schema.json) # Which keys of a graph's nodes are wires
list(APPEND TIDE_IDENTITY_SOURCES compiler/cli/build.c platform/include/tide/managed_run.h platform/include/tide/host.h
    platform/include/tide/recording.h) # ...which those two include: a match's recording as they write it
list(SORT TIDE_IDENTITY_SOURCES)
set(tide_identity_text "Tide compiler/runtime sources 1\n")
foreach(source IN LISTS TIDE_IDENTITY_SOURCES)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${source}")
    file(READ "${PROJECT_SOURCE_DIR}/${source}" content)
    string(REPLACE "\r\n" "\n" content "${content}")
    string(SHA256 digest "${content}")
    string(APPEND tide_identity_text "${source}:${digest}\n")
endforeach()
string(SHA256 TIDE_SIMULATION_RUNTIME "${tide_identity_text}")
set(TIDE_SIMULATION_RUNTIME "${TIDE_SIMULATION_RUNTIME}" PARENT_SCOPE)
set_source_files_properties(src/version.c PROPERTIES COMPILE_DEFINITIONS
    "TIDE_VERSION=\"${TIDE_VERSION}\";TIDE_SIMULATION_RUNTIME=\"${TIDE_SIMULATION_RUNTIME}\"")

# The import cache (.tide/assets/imports) is keyed by the code that makes what it keeps, not the whole compiler, so
# that a compiler or engine edit elsewhere keeps a game's imports. A file whose code changes what an import, a
# prepared texture, converted audio or generated tangents come out as belongs in this list.
file(GLOB_RECURSE tide_asset_importers CONFIGURE_DEPENDS LIST_DIRECTORIES false RELATIVE "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/compiler/third_party/ufbx/*.c" "${PROJECT_SOURCE_DIR}/compiler/third_party/ufbx/*.h"
    "${PROJECT_SOURCE_DIR}/compiler/third_party/dr_libs/*.c" "${PROJECT_SOURCE_DIR}/compiler/third_party/dr_libs/*.h"
    "${PROJECT_SOURCE_DIR}/compiler/third_party/stb_image/*.h" "${PROJECT_SOURCE_DIR}/compiler/third_party/stb_dxt/*.h"
    "${PROJECT_SOURCE_DIR}/compiler/src/asset_cache.*" "${PROJECT_SOURCE_DIR}/compiler/src/asset_files.*"
    "${PROJECT_SOURCE_DIR}/compiler/src/asset_import_cache.*" "${PROJECT_SOURCE_DIR}/compiler/src/assets.h"
    "${PROJECT_SOURCE_DIR}/compiler/src/audio_files.*" "${PROJECT_SOURCE_DIR}/compiler/src/fbx_files.*"
    "${PROJECT_SOURCE_DIR}/compiler/src/image_files.*" "${PROJECT_SOURCE_DIR}/compiler/src/mesh_files.*"
    "${PROJECT_SOURCE_DIR}/compiler/src/model_metadata.*" "${PROJECT_SOURCE_DIR}/compiler/src/psd_files.*"
    "${PROJECT_SOURCE_DIR}/compiler/src/sha256.*" "${PROJECT_SOURCE_DIR}/compiler/src/texture_cache.*"
    "${PROJECT_SOURCE_DIR}/compiler/src/texture_compress.*"
    "${PROJECT_SOURCE_DIR}/engine/src/mesh_decode.c" "${PROJECT_SOURCE_DIR}/engine/src/skinned_data.c"
    "${PROJECT_SOURCE_DIR}/engine/src/skinned_decode.c" "${PROJECT_SOURCE_DIR}/engine/src/vorbis.c"
    "${PROJECT_SOURCE_DIR}/engine/src/png_read.c" "${PROJECT_SOURCE_DIR}/engine/src/wav.c"
    "${PROJECT_SOURCE_DIR}/engine/src/sha256.c" "${PROJECT_SOURCE_DIR}/engine/src/math.c"
    "${PROJECT_SOURCE_DIR}/engine/src/math64/*"
    "${PROJECT_SOURCE_DIR}/engine/include/tide/math*.h" "${PROJECT_SOURCE_DIR}/engine/include/tide/mesh_data.h"
    "${PROJECT_SOURCE_DIR}/engine/include/tide/skinned_data.h" "${PROJECT_SOURCE_DIR}/engine/include/tide/vorbis.h"
    "${PROJECT_SOURCE_DIR}/engine/include/tide/png.h" "${PROJECT_SOURCE_DIR}/engine/include/tide/wav.h"
    "${PROJECT_SOURCE_DIR}/engine/include/tide/sha256.h" "${PROJECT_SOURCE_DIR}/engine/include/tide/texture_blocks.h"
    "${PROJECT_SOURCE_DIR}/engine/include/tide/internal/*.h")
list(SORT tide_asset_importers)
set(tide_asset_importer_text "Tide asset cache importers 1\n")
foreach(source IN LISTS tide_asset_importers)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${source}")
    file(READ "${PROJECT_SOURCE_DIR}/${source}" content)
    string(REPLACE "\r\n" "\n" content "${content}")
    string(SHA256 digest "${content}")
    string(APPEND tide_asset_importer_text "${source}:${digest}\n")
endforeach()
string(SHA256 tide_asset_importer_hash "${tide_asset_importer_text}")
set(TIDE_ASSET_CACHE_IMPORTERS "${tide_asset_importer_hash}" PARENT_SCOPE)
set_source_files_properties(src/asset_cache.c PROPERTIES COMPILE_DEFINITIONS
    "TIDE_ASSET_CACHE_IMPORTERS=\"${tide_asset_importer_hash}\"")

# Web and Android builds use a native tidec instead (cmake/HostTidec.cmake),
# and the language server and tide run natively, so only native builds have them.
if(NOT TIDE_WEB AND NOT TIDE_ANDROID AND NOT TIDE_IOS)
    # Assets: tidec reads PNG/PSD itself, imports JPEG/TGA/BMP pixels and
    # converts MP3/FLAC into PCM WAV, then writes
    # its pack with the engine's own builder (tide/png.h, tide/pack.h), so what
    # it packs is what the game reads; those files bring the engine's pages and
    # hashes. Retargeted clips use the runtime's sampler and prepared maps.
    # Linking that same library keeps bake and runtime math identical, including
    # in the native host tool used by cross builds; no platform is linked.
    # Meshes: tidec reads glTF and OBJ directly and imports FBX through ufbx,
    # and a file's colors become the screen's with the engine's own pow
    # (tide/math.h), which gives the same bits whichever machine builds.
    # FBX is a build-time dependency only. Its portable math implementation
    # keeps imported transforms/animations independent of the host's libm.
    add_library(tide_fbx STATIC third_party/ufbx/ufbx.c third_party/ufbx/ufbx_math.c)
    target_include_directories(tide_fbx SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ufbx")
    target_compile_definitions(tide_fbx PRIVATE UFBX_EXTERNAL_MATH UFBX_STANDARD_C UFBX_NO_STDIO
        UFBX_NO_FORMAT_OBJ UFBX_NO_SUBDIVISION UFBX_NO_TESSELLATION UFBX_NO_GEOMETRY_CACHE)
    target_link_libraries(tide_fbx PUBLIC tide_flags)
    target_compile_options(tide_fbx PRIVATE -w) # Vendored code, as the other third-party libraries.
    install(FILES third_party/ufbx/LICENSE third_party/ufbx/MATH-LICENSE
        DESTINATION licenses/ufbx COMPONENT tide)
    # Source audio decoders are build-time tools; games retain WAV/Vorbis playback.
    add_library(tide_audio_import STATIC third_party/dr_libs/dr_decoders.c)
    target_include_directories(tide_audio_import SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/third_party/dr_libs")
    target_link_libraries(tide_audio_import PUBLIC tide_flags)
    target_compile_options(tide_audio_import PRIVATE -w)
    install(FILES third_party/dr_libs/LICENSE DESTINATION licenses/dr_libs COMPONENT tide)
    install(FILES third_party/stb_image/LICENSE DESTINATION licenses/stb_image COMPONENT tide)
    install(FILES third_party/stb_dxt/LICENSE DESTINATION licenses/stb_dxt COMPONENT tide)
    add_library(tidec_core STATIC ${TIDEC_SOURCES})
    target_link_libraries(tidec_core PUBLIC tide tide_fbx tide_audio_import)
    if(NOT WIN32)
        # What's made ahead of the pack is made on every processor (build_threads.c)
        find_package(Threads REQUIRED)
        target_link_libraries(tidec_core PUBLIC Threads::Threads)
    endif()
    target_include_directories(tidec_core SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb_image")
    target_include_directories(tidec_core SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb_dxt")
    # Expected asset digests and emitted loaders share this exact private walker.
    set(TIDEC_PACK_FINGERPRINT_C "${CMAKE_CURRENT_BINARY_DIR}/pack_fingerprint_source.c")
    add_custom_command(OUTPUT "${TIDEC_PACK_FINGERPRINT_C}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/src/pack_fingerprint.inc"
            "-DOUTPUT=${TIDEC_PACK_FINGERPRINT_C}" "-DNAME=tide_pack_fingerprint_source"
            -P "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS src/pack_fingerprint.inc "${PROJECT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
    target_sources(tidec_core PRIVATE "${TIDEC_PACK_FINGERPRINT_C}")
    # The part of every game's LLDB views (tidec --visualizers) that's the same for all.
    set(TIDEC_DEBUG_VIEWS_C "${CMAKE_CURRENT_BINARY_DIR}/debug_views_py.c")
    add_custom_command(OUTPUT "${TIDEC_DEBUG_VIEWS_C}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/src/debug_views.py"
            "-DOUTPUT=${TIDEC_DEBUG_VIEWS_C}" "-DNAME=tide_debug_views_py"
            -P "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS src/debug_views.py "${PROJECT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
    target_sources(tidec_core PRIVATE "${TIDEC_DEBUG_VIEWS_C}")
    # What a .tidegraph holds, which tidec reads its nodes' ports from and tidels serves to graph editors
    set(TIDEC_GRAPH_SCHEMA_C "${CMAKE_CURRENT_BINARY_DIR}/graph_schema_json.c")
    add_custom_command(OUTPUT "${TIDEC_GRAPH_SCHEMA_C}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/src/graph_schema.json"
            "-DOUTPUT=${TIDEC_GRAPH_SCHEMA_C}" "-DNAME=tide_graph_schema"
            -P "${PROJECT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS src/graph_schema.json "${PROJECT_SOURCE_DIR}/cmake/embed.cmake" VERBATIM)
    target_sources(tidec_core PRIVATE "${TIDEC_GRAPH_SCHEMA_C}")
    # `#if TIDE_0_3_OR_NEWER` and packages' `tide 0.3` compare with it (version.h).
    target_link_libraries(tidec_core PUBLIC tide_flags)
    # tidec reads the device member lists from tide/devices.h so Tide and C agree.
    target_include_directories(tidec_core PUBLIC src "${PROJECT_SOURCE_DIR}/engine/include")

    add_executable(tidec src/main.c)
    target_link_libraries(tidec PRIVATE tidec_core)

    # Android apps (cli/apk.c), which tide makes itself, for this repo's
    # Android builds (tide_android_app), and their keys and signatures
    # (cli/sign.c, cli/rsa.c). Hashes and random bytes are the platform layer's.
    set(TIDE_APK_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/cli/apk.c" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sign.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/cli/rsa.c" "${PROJECT_SOURCE_DIR}/platform/src/rtc/crypto.c"
        "${PROJECT_SOURCE_DIR}/engine/src/sha256.c")
    set(TIDE_APK_SOURCES ${TIDE_APK_SOURCES} PARENT_SCOPE)
    add_executable(tide_apk cli/apk_main.c ${TIDE_APK_SOURCES})
    target_include_directories(tide_apk PRIVATE cli "${PROJECT_SOURCE_DIR}/platform/src/rtc" "${PROJECT_SOURCE_DIR}/engine/include")
    target_link_libraries(tide_apk PRIVATE tide_flags)

    # The renderer's own shaders as SPIR-V, for its Vulkan backend, through
    # tidec's translator: the platform layer's desktop builds run it, with a
    # native one in cross builds (cmake/HostTidec.cmake), as they do tidec.
    add_executable(tide_spirv_shaders "${PROJECT_SOURCE_DIR}/platform/tools/spirv_shaders.c" src/spirv.c src/hlsl.c)
    target_include_directories(tide_spirv_shaders PRIVATE src "${PROJECT_SOURCE_DIR}/platform/src")
    target_link_libraries(tide_spirv_shaders PRIVATE tide_flags)
    if(TIDE_TOOLS_ONLY)
        return()
    endif()
    add_subdirectory(lsp)
    add_subdirectory(cli)
endif()

add_subdirectory(tests)
