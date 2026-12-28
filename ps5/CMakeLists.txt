# Conker for the PS5: the recompiled game's runtime (Live & Recompiled), its Vulkan renderer and RADV as one native title. GPL-3.0-or-later.
# No game code is in here: CK_GENERATED names the folder with the C++ made from the player's own disc; without it only the runtime is built,
# from the addresses in image_symbols.h.
cmake_minimum_required(VERSION 3.20)
project(ck_ps5 C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(SRC "${CMAKE_CURRENT_SOURCE_DIR}/../src" CACHE PATH "Live & Recompiled's source tree")
set(DEPS "" CACHE PATH "Folder with its dependencies' sources (CMake's _deps)")
set(CK_GENERATED "" CACHE PATH "Folder with the C++ generated for the game")
set(UI_FONT "" CACHE FILEPATH "xbe_ui_font.cpp, the overlay's font as bytes")
set(XBE_HASH "" CACHE FILEPATH "Game_xbe.cpp, the SHA-1 of the supported releases")
add_compile_options(-march=znver2 -mno-vzeroupper -ffp-contract=off -ffunction-sections -fdata-sections -fno-strict-aliasing -w)

file(GLOB RT "${SRC}/src/runtime/*/*.cpp")
list(FILTER RT EXCLUDE REGEX "/(app/main|app/crash|app/splash|app/handover|app/system_info|audio/xaudio2)\\.cpp$")
file(GLOB GAME "${SRC}/src/conker/*/*.cpp")
set(IMGUI "${DEPS}/imgui-src")
add_library(ckhost STATIC ${RT} ${GAME} main_ps5.cpp sdl3_ps5.cpp "${UI_FONT}" "${XBE_HASH}"
    ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp ${IMGUI}/backends/imgui_impl_vulkan.cpp)
set_source_files_properties("${SRC}/src/runtime/app/main_sdl.cpp" PROPERTIES COMPILE_DEFINITIONS "main=conker_main")
target_include_directories(ckhost PRIVATE "${SRC}/src/conker" "${SRC}/src/runtime" "${CK_GENERATED}" inc/compat "${DEPS}/tomlplusplus-src/include" "${IMGUI}"
    "${DEPS}/sdl3-src/include" "${DEPS}/vulkan_headers-src/include" "${DEPS}/volk-src" "${DEPS}/vma-src/include" "${DEPS}/glslang-src" "${CMAKE_BINARY_DIR}/glslinc")
target_compile_definitions(ckhost PRIVATE XBE_CONSOLE UNICODE _UNICODE XBE_SDL ENABLE_HLSL IMGUI_IMPL_VULKAN_USE_VOLK VK_NO_PROTOTYPES)

# the renderer's HLSL is compiled on the console at its first use
set(G "${DEPS}/glslang-src")
file(GLOB GLS "${G}/glslang/MachineIndependent/*.cpp" "${G}/glslang/MachineIndependent/preprocessor/*.cpp" "${G}/glslang/GenericCodeGen/*.cpp" "${G}/glslang/HLSL/*.cpp"
    "${G}/glslang/CInterface/*.cpp" "${G}/glslang/ResourceLimits/*.cpp" "${G}/glslang/OSDependent/Unix/*.cpp" "${G}/SPIRV/*.cpp" "${G}/SPIRV/CInterface/*.cpp")
add_library(ckglsl STATIC ${GLS})
file(WRITE "${CMAKE_BINARY_DIR}/glslinc/glslang/build_info.h" "#pragma once\n#define GLSLANG_VERSION_MAJOR 15\n#define GLSLANG_VERSION_MINOR 0\n#define GLSLANG_VERSION_PATCH 0\n#define GLSLANG_VERSION_FLAVOR \"\"\n#define GLSLANG_VERSION_GREATER_THAN(a,b,c) 0\n#define GLSLANG_VERSION_LESS_THAN(a,b,c) 0\n")
target_include_directories(ckglsl PRIVATE "${G}" "${CMAKE_BINARY_DIR}/glslinc")
target_compile_definitions(ckglsl PRIVATE ENABLE_HLSL)

file(GLOB NATIVE prospero/runtime/*.c)
add_library(cknative STATIC prospero/app_crt.cpp compat_ps5.cpp ${NATIVE} prospero/runtime/dlmalloc/mspace.c)
target_include_directories(cknative PRIVATE inc prospero/runtime)
set_source_files_properties(prospero/app_crt.cpp PROPERTIES COMPILE_OPTIONS "-fno-builtin;-fno-exceptions;-fno-rtti")
set_source_files_properties(${NATIVE} prospero/runtime/dlmalloc/mspace.c PROPERTIES COMPILE_OPTIONS "-O2;-fvisibility=hidden;-fno-visibility-from-dllstorageclass")

file(GLOB UNITS "${CK_GENERATED}/x86_*.cpp")
if(UNITS)
    add_library(ckgame STATIC ${UNITS})
    target_include_directories(ckgame PRIVATE "${CK_GENERATED}" "${SRC}/src/runtime")
endif()
