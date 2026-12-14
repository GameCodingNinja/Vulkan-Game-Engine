# Cross-compile the game for 64-bit Windows with MinGW-w64 on Linux, for a
# smoke test under Wine or Proton before running it on Windows.
#
#   cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
#   cmake --build mingw
#
# MinGW has no Vulkan headers or vulkan-1 import library, so this copies the
# system's Vulkan headers (they cover every platform) into the build folder
# and makes the import library with dlltool from the functions the headers
# declare. Call extension functions through vkGet*ProcAddr: the real loader
# doesn't export them all, so a direct call links but fails to start.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(MINGW_PREFIX x86_64-w64-mingw32)
set(CMAKE_C_COMPILER ${MINGW_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${MINGW_PREFIX}-g++)
set(CMAKE_RC_COMPILER ${MINGW_PREFIX}-windres)

set(CMAKE_FIND_ROOT_PATH /usr/${MINGW_PREFIX})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# The .exe uses MinGW's runtime DLLs (libstdc++, libgcc_s, winpthread): GCC
# 16's static libstdc++ defines std::logic_error's copy constructor again.
# Under Wine, find them with WINEPATH=/usr/x86_64-w64-mingw32/bin.

# The toolchain file also runs for CMake's compiler checks, which have their
# own binary folder; only the main configure makes the Vulkan files
if(NOT CMAKE_PROJECT_NAME STREQUAL "CMAKE_TRY_COMPILE")
    set(MINGW_VULKAN_DIR ${CMAKE_BINARY_DIR}/mingw-vulkan)
    set(MINGW_VULKAN_LIB ${MINGW_VULKAN_DIR}/lib/libvulkan-1.dll.a)

    if(NOT EXISTS ${MINGW_VULKAN_LIB})
        file(MAKE_DIRECTORY ${MINGW_VULKAN_DIR}/include ${MINGW_VULKAN_DIR}/lib)
        file(COPY /usr/include/vulkan /usr/include/vk_video DESTINATION ${MINGW_VULKAN_DIR}/include)

        # One export per vkFunction prototype in the core and Win32 headers
        set(VULKAN_DEF "LIBRARY vulkan-1.dll\nEXPORTS\n")
        foreach(HEADER vulkan_core.h vulkan_win32.h)
            file(STRINGS /usr/include/vulkan/${HEADER} PROTO_LINES REGEX "^VKAPI_ATTR .* VKAPI_CALL vk[A-Za-z0-9]+\\(")
            foreach(LINE ${PROTO_LINES})
                string(REGEX MATCH "VKAPI_CALL (vk[A-Za-z0-9]+)\\(" MATCHED "${LINE}")
                string(APPEND VULKAN_DEF "    ${CMAKE_MATCH_1}\n")
            endforeach()
        endforeach()
        file(WRITE ${MINGW_VULKAN_DIR}/vulkan-1.def "${VULKAN_DEF}")

        execute_process(
            COMMAND ${MINGW_PREFIX}-dlltool -d ${MINGW_VULKAN_DIR}/vulkan-1.def -l ${MINGW_VULKAN_LIB}
            RESULT_VARIABLE DLLTOOL_RESULT )
        if(NOT DLLTOOL_RESULT EQUAL 0)
            message(FATAL_ERROR "dlltool couldn't make the vulkan-1 import library")
        endif()
    endif()

    # Point FindVulkan at them, and at the host's glslc
    set(Vulkan_INCLUDE_DIR ${MINGW_VULKAN_DIR}/include CACHE PATH "Vulkan headers for MinGW" FORCE)
    set(Vulkan_LIBRARY ${MINGW_VULKAN_LIB} CACHE FILEPATH "vulkan-1 import library for MinGW" FORCE)
    set(Vulkan_GLSLC_EXECUTABLE /usr/bin/glslc CACHE FILEPATH "Host glslc" FORCE)
endif()
