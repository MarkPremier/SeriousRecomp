cmake_minimum_required(VERSION 3.20)

# ============================================================================
# Serious Sam - Static Recompilation
#
# Copy this template to your game project root and customize:
#   1. Change the project name below
#   2. Set XBOXRECOMP_DIR to where you cloned xboxrecomp
#   3. Adjust source file lists as you add game-specific code
#   4. Add any game-specific compile definitions or link libraries
# ============================================================================

project(serious_sam_recomp C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Common definitions
add_compile_definitions(
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# A first configure once cached every CMAKE_C_FLAGS_* as empty, which built
# all translated C unoptimized (about 3x slower) without any error. Fail loudly
# instead; a fresh build directory gets CMake's normal /O2 /Ob2 /DNDEBUG.
if(MSVC AND NOT CMAKE_C_FLAGS_RELEASE MATCHES "/O2")
    message(FATAL_ERROR "CMAKE_C_FLAGS_RELEASE is '${CMAKE_C_FLAGS_RELEASE}' "
        "(no /O2). Delete ${CMAKE_BINARY_DIR}/CMakeCache.txt and configure again.")
endif()

# ── xboxrecomp toolkit ──────────────────────────────────────────
#
# Option A: xboxrecomp as a subdirectory (simplest)
#   Place xboxrecomp/ next to your game project and use a relative path.
#
# Option B: find_package (if you install xboxrecomp system-wide)
#   find_package(xboxrecomp REQUIRED)
#
# Adjust this path to point to your xboxrecomp clone:
set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp" CACHE PATH
    "Path to the xboxrecomp toolkit root directory")

# Add xboxrecomp as a subdirectory -- this builds all 6 runtime libraries
# and provides the 'xboxrecomp' umbrella target to link against.
if(NOT EXISTS "${XBOXRECOMP_DIR}/src/kernel/nv2a_gfx_vulkan.cpp")
    message(FATAL_ERROR "XBOXRECOMP_DIR (${XBOXRECOMP_DIR}) has no Direct3D 12 and Vulkan renderers: "
        "it must be the toolkit's sam-native branch.")
endif()
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# ── Recompiled game executable ──────────────────────────────────

# Collect generated recompiled code.
# The recomp pipeline outputs files into src/recomp/gen/.
# With --split 1000, you get gen_0000.c, gen_0001.c, etc.
# CONFIGURE_DEPENDS so re-running the recompiler picks up added/removed files
# without a manual re-configure. A plain GLOB is evaluated once at configure
# time, so a newly generated file (an extra chunk, recomp_stubs_unresolved.c)
# is silently left out of the build and shows up as unresolved externals.
file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "src/recomp/gen/*.c")

# Core game sources
set(GAME_SOURCES
    src/main.c
    src/recomp_manual.c
    src/native_d3d.c
    src/native_dsound.c
    src/native_input.c
    src/native_lifts.c
    src/game_files.c
    src/pc_controls.c
    src/pc_settings.c
    src/pc_cheats.c
    src/pc_stick.c
    src/pc_shadows.c
    # Add game-specific sources here, e.g.:
    # src/asset_loader.c
    # src/custom_renderer.c
)

# The recomp pipeline also generates a dispatch header and function declarations.
# These are included by the generated .c files:
#   src/recomp/gen/recomp_funcs.h    - extern declarations for all recompiled functions
#   src/recomp/recomp_dispatch.h     - binary search dispatch table
#   src/recomp/recomp_types.h        - register model, ICALL macros, MEM helpers

# The busiest functions once more (tools/generate_native.py); without them the generated code runs.
file(GLOB LIFTED_SHARED CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/native/shared_*.c)
if(LIFTED_SHARED)
    list(APPEND GAME_SOURCES ${LIFTED_SHARED})
    set_source_files_properties(src/native_lifts.c PROPERTIES COMPILE_DEFINITIONS RECOMP_HAVE_LIFTED_SHARED)
endif()

add_executable(${PROJECT_NAME} WIN32
    ${GAME_SOURCES}
    ${RECOMP_GEN_SOURCES}
)

# Link against the xboxrecomp umbrella target (all 6 runtime libraries)
target_link_libraries(${PROJECT_NAME} PRIVATE xboxrecomp)

# Include paths for generated recomp headers
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/recomp
    ${XBOXRECOMP_DIR}/include
)

# Windows SDK libraries needed at link time
target_link_libraries(${PROJECT_NAME} PRIVATE
    d3d11
    dxgi
    dxguid
    $<IF:$<BOOL:${MINGW}>,xinput1_4,xinput>   # see src/input/CMakeLists.txt
    winmm
    # Lets the fault handler resolve the host RIP back to the generated
    # function's symbol, i.e. to the guest function that faulted.
    dbghelp
    bcrypt
    comdlg32
)

# MSVC-specific: large address aware, increase section limit for big generated files
if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE
        /LARGEADDRESSAWARE
        /MAP
        /DYNAMICBASE:NO
        # Every thread's native stack (all are created with the default size).
        # A translated guest frame is several times the original's, and deep
        # loads ran out of 1 MB: a stack overflow loading Sand Canyon after
        # Hatshepsut. Reserved address space only; pages commit as used.
        /STACK:16777216
    )
    # The generated code files can be very large. Increase object file section limit.
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj)
    option(RECOMP_LTCG "Link-time code generation for Release builds" ON)
    if(RECOMP_LTCG)
        target_compile_options(${PROJECT_NAME} PRIVATE $<$<CONFIG:Release>:/GL>)
        target_link_options(${PROJECT_NAME} PRIVATE $<$<CONFIG:Release>:/LTCG>)
    endif()

    # A build laid out for what the game really runs: build one that counts
    # (generate), play it, and build again (use).
    set(RECOMP_PROFILE "" CACHE STRING "Profile-guided Release build: generate, use or nothing")
    set(RECOMP_PROFILE_DATA "${CMAKE_BINARY_DIR}/serious_sam.pgd" CACHE FILEPATH "Its counts")
    if(RECOMP_PROFILE AND NOT RECOMP_LTCG)
        message(FATAL_ERROR "RECOMP_PROFILE needs RECOMP_LTCG")
    elseif(RECOMP_PROFILE STREQUAL "generate")
        target_link_options(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Release>:/GENPROFILE:PGD=${RECOMP_PROFILE_DATA}>")
    elseif(RECOMP_PROFILE STREQUAL "use")
        target_link_options(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Release>:/USEPROFILE:PGD=${RECOMP_PROFILE_DATA}>")
    endif()

    # Microsoft's shader compiler beside the program as d3dcompiler_ms.dll
    # (the renderer prefers it): Wine's and Proton's own rejects the shaders.
    set(RECOMP_D3DCOMPILER "$ENV{ProgramFiles\(x86\)}/Windows Kits/10/Redist/D3D/x64/d3dcompiler_47.dll"
        CACHE FILEPATH "Redistributable d3dcompiler_47.dll to ship as d3dcompiler_ms.dll")
    if(EXISTS "${RECOMP_D3DCOMPILER}")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${RECOMP_D3DCOMPILER}" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/d3dcompiler_ms.dll")
    endif()
    # DXC beside the program: it makes the Vulkan renderer's shaders.
    foreach(dxc_dll dxcompiler.dll dxil.dll)
        if(EXISTS "${XBOXRECOMP_DEPS_DIR}/dxc/bin/x64/${dxc_dll}")
            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${XBOXRECOMP_DEPS_DIR}/dxc/bin/x64/${dxc_dll}" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/${dxc_dll}")
        else()
            message(WARNING "${dxc_dll} not found under XBOXRECOMP_DEPS_DIR: Vulkan will not start")
        endif()
    endforeach()
endif()

# ── Game-specific additions ─────────────────────────────────────
#
# Add any game-specific libraries, loaders, or custom renderers below.
# Examples:
#
# # Custom texture loader for your game's format
# target_sources(${PROJECT_NAME} PRIVATE src/texture_loader.c)
#
# # If your game uses RenderWare, you may need a RW bridge layer
# target_sources(${PROJECT_NAME} PRIVATE src/rw_bridge.c)
#
# # Additional compile definitions for debugging
# target_compile_definitions(${PROJECT_NAME} PRIVATE
#     ENABLE_ICALL_TRACE=1
#     VERBOSE_KERNEL_LOG=1
# )
