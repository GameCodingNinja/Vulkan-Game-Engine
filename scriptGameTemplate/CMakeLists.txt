# To build a release version on Linux, from within the scriptGameTemplate folder
# mkdir release
# cd release
# cmake -DCMAKE_BUILD_TYPE=Release ..
# make

# To build a debug version on Linux, from within the scriptGameTemplate folder
# mkdir build
# cd build
# cmake -DCMAKE_BUILD_TYPE=Debug ..
# make

cmake_minimum_required(VERSION 3.25)

project(scriptgametemplate)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Build the separate single-texture Vulkan device/renderer and Pi 5 shaders
# instead of the desktop bindless renderer. Off by default so normal Linux
# and Windows builds compile only the desktop files.
option(VULKAN_PI5 "Build the Raspberry Pi 5 single-texture Vulkan device and shaders" OFF)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The version number.
set(scriptgametemplate_VERSION_MAJOR 1)
set(scriptgametemplate_VERSION_MINOR 0)

if(MSVC)
    # MSVC doesn't advertise C++26 to CMake yet; use C++23 + /std:c++latest
    set(CMAKE_CXX_STANDARD 23)
    add_compile_options(/std:c++latest)
else()
    set(CMAKE_CXX_STANDARD 26)
endif()

# Vulkan headers and loader, and glslc to compile the shaders (Vulkan SDK
# on Windows)
find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

if(UNIX)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -no-pie -Wall -pthread")

    # Find packages
    find_package(PkgConfig REQUIRED)
    find_package(X11 REQUIRED)
    pkg_search_module(WAYLAND_CLIENT REQUIRED wayland-client)
    pkg_search_module(WAYLAND_CURSOR REQUIRED wayland-cursor)
    pkg_search_module(ALSA REQUIRED alsa)
endif()

# List all the include directories
include_directories(
    $<$<BOOL:${X11_INCLUDE_DIR}>:${X11_INCLUDE_DIR}>
    $<$<BOOL:${WAYLAND_CLIENT_INCLUDE_DIRS}>:${WAYLAND_CLIENT_INCLUDE_DIRS}>
    $<$<BOOL:${WAYLAND_CURSOR_INCLUDE_DIRS}>:${WAYLAND_CURSOR_INCLUDE_DIRS}>
    $<$<BOOL:${ALSA_INCLUDE_DIRS}>:${ALSA_INCLUDE_DIRS}>
    ../
    ../library )

if(VULKAN_PI5)
    # The Pi 5 specific Vulkan headers shadow the desktop device and renderer
    # headers, so shared call sites stay unchanged. Generate the vulkan/
    # include path in this build tree; the sources stay directly in
    # library/vulkan/pi5.
    set(PI5_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/pi5-include)
    file(MAKE_DIRECTORY ${PI5_INCLUDE_DIR}/vulkan)
    file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/../library/vulkan/pi5/vulkandevice.h
        ${PI5_INCLUDE_DIR}/vulkan/vulkandevice.h SYMBOLIC)
    file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/../library/vulkan/pi5/vulkanrender.h
        ${PI5_INCLUDE_DIR}/vulkan/vulkanrender.h SYMBOLIC)
    include_directories(BEFORE ${PI5_INCLUDE_DIR})
endif()

# AngelScript runtime, built by upstream's own CMake file. Set as a cache
# variable because its option() call predates policy CMP0077.
set(AS_DISABLE_INSTALL ON CACHE BOOL "Disable installation of AngelScript" FORCE)
add_subdirectory( ../angelscript/angelscript/projects/cmake ${CMAKE_CURRENT_BINARY_DIR}/angelscript )

# AngelScript add-ons used by the engine's script bindings
set(ANGELSCRIPT_ADDON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../angelscript/add_on)
add_library(
    angelscript_addons STATIC
    ${ANGELSCRIPT_ADDON_DIR}/scriptstdstring/scriptstdstring.cpp
    ${ANGELSCRIPT_ADDON_DIR}/scriptstdstring/scriptstdstring_utils.cpp
    ${ANGELSCRIPT_ADDON_DIR}/scriptarray/scriptarray.cpp
    ${ANGELSCRIPT_ADDON_DIR}/scriptdictionary/scriptdictionary.cpp
    ${ANGELSCRIPT_ADDON_DIR}/scriptmath/scriptmath.cpp )
target_include_directories(angelscript_addons PUBLIC ${ANGELSCRIPT_ADDON_DIR})
target_link_libraries(angelscript_addons PUBLIC angelscript)

# AngelScript's docs require -fno-strict-aliasing on GCC and Clang because it
# type-puns pointers; upstream's CMake file doesn't add it. Also silence the
# -Wall warnings in the unmodified third-party source (GCC/Clang only).
if(NOT MSVC)
    set(ANGELSCRIPT_COMPILE_OPTIONS -fno-strict-aliasing -Wno-unused-but-set-variable -Wno-maybe-uninitialized)
    target_compile_options(angelscript PRIVATE ${ANGELSCRIPT_COMPILE_OPTIONS})
    target_compile_options(angelscript_addons PRIVATE ${ANGELSCRIPT_COMPILE_OPTIONS})
endif()

# Box2D 2D physics, built by upstream's own CMake file. As a subproject it
# builds only the static library: its samples, tests, and benchmarks are off.
add_subdirectory( ../box2d ${CMAKE_CURRENT_BINARY_DIR}/box2d )

# List the directories in the order they are to be built
add_subdirectory( ../library ${CMAKE_CURRENT_BINARY_DIR}/library )
add_subdirectory( source )

# Compile each GLSL shader in data/shaders (or data/shaders/pi5 for the Pi 5
# build) to SPIR-V beside it, as name.stage.spv. A shader rebuilds when it or
# a file it includes changes: glslc writes the includes to a depfile.
if(VULKAN_PI5)
    set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/data/shaders/pi5)
else()
    set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/data/shaders)
endif()
file(GLOB SHADER_SOURCES CONFIGURE_DEPENDS
    ${SHADER_DIR}/*.vert
    ${SHADER_DIR}/*.frag
    ${SHADER_DIR}/*.comp )
set(SHADER_BINARIES)
foreach(SHADER ${SHADER_SOURCES})
    get_filename_component(SHADER_NAME ${SHADER} NAME)
    set(SHADER_SPV ${SHADER}.spv)
    set(SHADER_DEP ${CMAKE_CURRENT_BINARY_DIR}/shaders/${SHADER_NAME}.d)
    add_custom_command(
        OUTPUT ${SHADER_SPV}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/shaders
        COMMAND ${Vulkan_GLSLC_EXECUTABLE} --target-env=vulkan1.3 -MD -MF ${SHADER_DEP} -o ${SHADER_SPV} ${SHADER}
        DEPENDS ${SHADER}
        DEPFILE ${SHADER_DEP}
        COMMENT "Compiling shader ${SHADER_NAME}" )
    list(APPEND SHADER_BINARIES ${SHADER_SPV})
endforeach()
add_custom_target(shaders ALL DEPENDS ${SHADER_BINARIES})
add_dependencies(scriptgametemplate shaders)
