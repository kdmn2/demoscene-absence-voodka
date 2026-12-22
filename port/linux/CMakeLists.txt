# Native Linux build of VOODKA (exact/Classic renderer).
#
# This is a standalone project beside the Windows one: it assembles the same
# scene, geometry and tracker NASM sources as ELF64 and links them to a small
# SDL3 host in src/. Nothing under engine/ or demo/ is forked for Linux.
cmake_minimum_required(VERSION 3.24)
project(voodka_linux LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    message(FATAL_ERROR "This build targets x86-64 Linux: the demo core is x64 assembly.")
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_ASM_NASM_OBJECT_FORMAT elf64)
enable_language(ASM_NASM)
find_package(SDL3 3.2 REQUIRED CONFIG)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The shared assembly keeps pointer tables in read-only sections, which a
# position-independent executable could only load with text relocations. Some
# files also lack .note.GNU-stack; none of them needs an executable stack.
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-pie>)
add_link_options(-no-pie -Wl,-z,noexecstack)

get_filename_component(PORT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
get_filename_component(REPO "${PORT}/.." ABSOLUTE)
set(GEN "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GEN}")

# ---- original data ----------------------------------------------------------
# The DOS manifest and the files on disk disagree about upper/lower case, so
# stage the data under the exact names the manifest uses.
set(LINKER_DIR "${REPO}/demoscene-absence-voodka-master/CODE/LINKER")
set(MANIFEST "${LINKER_DIR}/VODKA.TXT")
set(DANE "${CMAKE_BINARY_DIR}/dane")
set(MUSIC "${REPO}/music/amnezja2.mod")
include(cmake/StageDane.cmake)
voodka_stage_dane("${MANIFEST}" "${LINKER_DIR}/DANE" "${DANE}" DANE_INPUTS)

set(ASSET_IDS "${GEN}/vodka_asset_ids.inc")
# Called in-process: run as a script, it fails before CMake 4 for want of a policy.
include("${PORT}/tools/vodka_pack/vodka_asset_ids.cmake")
voodka_generate_asset_ids("${MANIFEST}" "${DANE}" "${ASSET_IDS}" _ids_ok _ids_error)
if(NOT _ids_ok)
    message(FATAL_ERROR "Cannot generate VODKA asset IDs: ${_ids_error}")
endif()

add_executable(vodka_pack "${PORT}/tools/vodka_pack/vodka_pack.cpp")
add_executable(sin_tables "${PORT}/tools/vodka_pack/sin_tables.cpp")

set(ARCHIVE "${GEN}/vodka.dat")
add_custom_command(OUTPUT "${ARCHIVE}"
    COMMAND vodka_pack "${MANIFEST}" "${DANE}" "${ARCHIVE}" > "${GEN}/vodka_pack.log"
    DEPENDS vodka_pack "${MANIFEST}" ${DANE_INPUTS}
    COMMENT "Packing vodka.dat" VERBATIM)

set(SIN_TABLES "${GEN}/sin_tables.asm")
add_custom_command(OUTPUT "${SIN_TABLES}"
    COMMAND sin_tables
    WORKING_DIRECTORY "${GEN}"
    DEPENDS sin_tables
    COMMENT "Generating sine tables" VERBATIM)

# ---- shared assembly core ---------------------------------------------------
set(DEMO "${PORT}/demo/voodka")
set(ENGINE "${PORT}/engine/core")
set(CORE_ASM
    ${DEMO}/application/demo_scene_orchestrator.asm
    ${DEMO}/compatibility/arena_contract.asm
    ${DEMO}/compatibility/bridge_services.asm
    ${DEMO}/compatibility/demo_runtime_state.asm
    ${DEMO}/compatibility/enhanced_renderer_stub.asm
    ${DEMO}/compatibility/eos_dispatch.asm
    ${DEMO}/compatibility/voodka_legacy_geometry_state.asm
    ${DEMO}/compatibility/voodka_legacy_rotation_adapter.asm
    ${DEMO}/compatibility/voodka_legacy_sort_adapter.asm
    ${DEMO}/compatibility/voodka_legacy_sort_setup_adapter.asm
    ${DEMO}/compatibility/voodka_mesh_normals_adapter.asm
    ${DEMO}/content/object_loader.asm
    ${DEMO}/content/object_normals.asm
    ${DEMO}/scenes/p1/eye_glass_scene.asm
    ${DEMO}/scenes/p2/camera_path.asm
    ${DEMO}/scenes/p2/temple_city_scene.asm
    ${DEMO}/scenes/p2/temple_city_world_state.asm
    ${DEMO}/scenes/p3/tunnel_table_generator.asm
    ${DEMO}/scenes/p3/tunnel_wiggles_scene.asm
    ${DEMO}/scenes/p4/processor_showcase_scene.asm
    ${DEMO}/scenes/p4/textured_triangle_rasterizer.asm
    ${DEMO}/scenes/p5/torus_village_scene.asm
    ${DEMO}/scenes/p6/bump_mapped_face_scene.asm
    ${DEMO}/scenes/p7/palette_blend.asm
    ${DEMO}/scenes/p7/water_ripple_scene.asm
    ${DEMO}/scenes/p8/red_lamp_scene.asm
    ${DEMO}/scenes/shared_vr/engine_math_compat.asm
    ${DEMO}/scenes/shared_vr/object_rasterizer.asm
    ${DEMO}/scenes/shared_vr/vr_compatibility_state.asm
    ${DEMO}/scenes/shared_vr/vr_object_prepare.asm
    ${DEMO}/scenes/shared_vr/vr_project_vertices.asm
    ${DEMO}/scenes/shared_vr/vr_visibility_compat.asm
    ${DEMO}/scenes/shared_vr/vr_world_render_loop.asm
    ${DEMO}/scenes/shared_vr/world_profile.asm
    ${DEMO}/scenes/shared_water/water_state.asm
    ${ENGINE}/math/camera_matrix_q15.asm
    ${ENGINE}/math/cpu_dispatch.asm
    ${ENGINE}/math/fixed_rotation_q15.asm
    ${ENGINE}/math/rotation_q15.asm
    ${ENGINE}/math/sqrt3_u32.asm
    ${ENGINE}/math/stable_depth_sort_q15.asm
    ${ENGINE}/math/stable_radix_sort_u32.asm
    ${ENGINE}/math/vertex_normals_q15.asm
    ${ENGINE}/math/visibility_q15.asm
    ${ENGINE}/math/xyz_transform_q15.asm
    ${ENGINE}/render/software_sprite_blit.asm
    ${ENGINE}/render/texture_triangle_rasterizer.asm
    ${SIN_TABLES})
set(AUDIO_ASM
    ${ENGINE}/audio/audio_runtime_storage.asm
    ${ENGINE}/audio/module_parser.asm
    ${ENGINE}/audio/module_validate.asm
    ${ENGINE}/audio/pcm_mixer.asm
    ${ENGINE}/audio/tracker_effects.asm
    ${ENGINE}/audio/tracker_event_decoder.asm
    ${ENGINE}/audio/tracker_sequencer.asm)

file(GLOB_RECURSE CORE_INCLUDES CONFIGURE_DEPENDS
    ${DEMO}/*.inc ${DEMO}/*.def ${DEMO}/*.rgb6 ${DEMO}/*_table.asm ${ENGINE}/*.inc)
set_source_files_properties(${CORE_ASM} ${AUDIO_ASM} PROPERTIES
    OBJECT_DEPENDS "${CORE_INCLUDES};${ASSET_IDS}")

add_library(voodka_core STATIC ${CORE_ASM} ${AUDIO_ASM})
file(GLOB SCENE_DIRS LIST_DIRECTORIES true ${DEMO}/scenes/*)
target_include_directories(voodka_core PRIVATE
    "${GEN}" ${SCENE_DIRS}
    ${DEMO}/compatibility ${DEMO}/content ${DEMO}/content/palettes
    ${DEMO}/reference ${DEMO}/render ${DEMO}/render/shared_raster ${DEMO}/timeline
    ${ENGINE} ${ENGINE}/audio ${ENGINE}/math ${ENGINE}/memory
    ${ENGINE}/render ${ENGINE}/water
    ${PORT}/engine/contracts)

# ---- the program ------------------------------------------------------------
configure_file(src/assets.asm.in "${GEN}/assets.asm" @ONLY)
set_source_files_properties("${GEN}/assets.asm" PROPERTIES
    OBJECT_DEPENDS "${ARCHIVE};${MUSIC}")

add_library(voodka_host STATIC
    src/audio.cpp src/clock.cpp src/services.cpp src/video.cpp "${GEN}/assets.asm")
target_include_directories(voodka_host PUBLIC src "${DEMO}/timeline" "${ENGINE}/audio")
target_compile_options(voodka_host PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
target_link_libraries(voodka_host PUBLIC voodka_core SDL3::SDL3)
# The core and the host call each other, so the archives are cyclic.
target_link_libraries(voodka_core PUBLIC voodka_host)

add_executable(voodka src/main.cpp)
target_compile_options(voodka PRIVATE -Wall -Wextra)
target_link_libraries(voodka PRIVATE voodka_host)

include(GNUInstallDirs)
install(TARGETS voodka RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# ---- tests ------------------------------------------------------------------
enable_testing()
add_executable(audio_golden tests/audio_golden.cpp)
target_link_libraries(audio_golden PRIVATE voodka_host)
add_test(NAME audio.golden COMMAND audio_golden)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME archive.original
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_archive.py"
                "${ARCHIVE}" "${REPO}/reference/release/abc_voda/VOODKA.EXE")
    foreach(_scene p1 p2 p3 p4 p5 p6 p7 p8)
        add_test(NAME frames.${_scene}
            COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_frames.py"
                    $<TARGET_FILE:voodka> "${REPO}/reference/captures/renderer-contract-baseline"
                    ${_scene})
    endforeach()
    add_test(NAME demo.full_run
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_full_run.py"
                $<TARGET_FILE:voodka>)
endif()
