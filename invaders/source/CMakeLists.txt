
# Add the game level executable files
if(WIN32)
    add_executable(
        invaders WIN32
        game/game.cpp
        game/main.cpp
        state/startupstate.cpp
        state/runstate.cpp )
else()
    add_executable(
        invaders
        game/game.cpp
        game/main.cpp
        state/startupstate.cpp
        state/runstate.cpp )
endif()

# List all the libraries to link against
if(WIN32)
    target_link_libraries(
        invaders
        library
        user32
        gdi32
        xinput9_1_0
        hid
        ole32
        avrt )
else()
    target_link_libraries(
        invaders
        library
        ${X11_LIBRARIES}
        ${WAYLAND_CLIENT_LIBRARIES}
        ${WAYLAND_CURSOR_LIBRARIES}
        ${ALSA_LIBRARIES} )
endif()

install(TARGETS invaders DESTINATION ${CMAKE_BINARY_DIR})
