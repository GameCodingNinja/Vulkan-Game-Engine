
# Add the game level executable files
if(WIN32)
    add_executable(
        scriptgametemplate WIN32
        game/game.cpp
        game/main.cpp )
else()
    add_executable(
        scriptgametemplate
        game/game.cpp
        game/main.cpp )
endif()

# List all the libraries to link against
if(WIN32)
    target_link_libraries(
        scriptgametemplate
        library
        user32
        gdi32
        xinput9_1_0
        hid
        ole32
        avrt )
else()
    target_link_libraries(
        scriptgametemplate
        library
        ${X11_LIBRARIES}
        ${WAYLAND_CLIENT_LIBRARIES}
        ${WAYLAND_CURSOR_LIBRARIES}
        ${ALSA_LIBRARIES} )
endif()

install(TARGETS scriptgametemplate DESTINATION ${CMAKE_BINARY_DIR})
