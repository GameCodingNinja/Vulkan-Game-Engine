
# Platform-independent source files
set(LIBRARY_SOURCES
    ai/ainodedata.cpp
    ai/ainodedatalist.cpp
    ai/ainode.cpp
    ai/aimanager.cpp
    objectdata/objectcollisiondata2d.cpp
    objectdata/objectdata2d.cpp
    objectdata/objectdata3d.cpp
    objectdata/objectdatamanager.cpp
    objectdata/objectphysicsdata2d.cpp
    objectdata/objectvisualdata2d.cpp
    objectdata/objectvisualdata3d.cpp
    system/device.cpp
    system/eventqueue.cpp
    system/gamepadmanager.cpp
    system/gamepadmapping.cpp
    system/windowfactory.cpp
    vulkan/vulkandevice.cpp
    vulkan/vulkanrender.cpp
    utilities/xmlparsehelper.cpp
    utilities/jsonparsehelper.cpp
    utilities/statcounter.cpp
    utilities/genfunc.cpp
    utilities/settings.cpp
    utilities/usersettings.cpp
    utilities/highresolutiontimer.cpp
    utilities/timer.cpp
    utilities/easing.cpp
    utilities/xmlParser.cpp
    utilities/mathfunc.cpp
    utilities/threadpool.cpp
    utilities/objmeshloader.cpp
    managers/texturemanager.cpp
    managers/managerbase.cpp
    managers/vertexbuffermanager.cpp
    managers/cameramanager.cpp
    managers/lightmanager.cpp
    sprite/sprite.cpp
    collision/collisioncomponent2d.cpp
    physics/physicsworld2d.cpp
    physics/physicsworldmanager2d.cpp
    physics/physicscomponent2d.cpp
    sprite/spritesheet.cpp
    managers/spritesheetmanager.cpp
    2d/visualcomponent2d.cpp
    2d/visualcomponentfont.cpp
    2d/font.cpp
    managers/fontmanager.cpp
    managers/actionmanager.cpp
    common/fontproperties.cpp
    3d/visualcomponent3d.cpp
    common/object.cpp
    common/matrix.cpp
    common/camera.cpp
    common/bitmask.cpp
    sound/mixengine.cpp
    sound/wavcodec.cpp
    sound/oggcodec.cpp
    sound/mp3codec.cpp
    sound/flaccodec.cpp
    sound/codecfactory.cpp
    sound/audiodevicefactory.cpp
    sound/sound.cpp
    sound/playlist.cpp
    sound/soundchannel.cpp
    sound/soundmanager.cpp
    node/nodedata.cpp
    node/nodedatalist.cpp
    node/node.cpp
    node/nodefactory.cpp
    node/compositenode.cpp
    strategy/strategy.cpp
    strategy/strategymanager.cpp
    strategy/strategyloader.cpp
    gui/uicontrol.cpp
    gui/uilabel.cpp
    gui/uibutton.cpp
    gui/scrollparam.cpp
    gui/uisubcontrol.cpp
    gui/uibuttonlist.cpp
    gui/uicheckbox.cpp
    gui/uislider.cpp
    gui/uiprogressbar.cpp
    gui/uiscrollbox.cpp
    gui/uimeter.cpp
    gui/uicontrolfactory.cpp
    gui/menu.cpp
    gui/menutree.cpp
    gui/menumanager.cpp
    script/scriptmanager.cpp
    script/scriptcomponent.cpp
    script/scriptglobals.cpp
    script/scriptsize.cpp
    script/scriptpoint.cpp
    script/scriptbitmask.cpp
    script/scriptcolor.cpp
    script/scripttimer.cpp
    script/scripthighresolutiontimer.cpp
    script/scripteasing.cpp
    script/scriptsettings.cpp
    script/scriptdevice.cpp
    script/scriptactionmanager.cpp
    script/scriptsound.cpp
    script/scriptsprite.cpp
    script/scripttable.cpp
    script/scriptuicontrol.cpp
    script/scriptmenu.cpp
    script/scriptmenumanager.cpp
    script/scriptstrategy.cpp
    script/scriptcleanup.cpp
    script/scriptcollision.cpp
    script/scriptphysics.cpp
    script/scriptobjectdatamanager.cpp
    script/scriptlightmanager.cpp
    script/scriptfontmanager.cpp
    script/scriptscriptmanager.cpp
    script/scriptcamera.cpp
    script/scriptstatcounter.cpp
    script/scriptvisual.cpp
    script/scriptai.cpp )

if(VULKAN_PI5)
    # The Pi 5 build replaces the desktop bindless Vulkan device and renderer
    # with the separate single-texture implementation.
    list(REMOVE_ITEM LIBRARY_SOURCES
        vulkan/vulkandevice.cpp
        vulkan/vulkanrender.cpp)
    list(APPEND LIBRARY_SOURCES
        vulkan/pi5/vulkandevice.cpp
        vulkan/pi5/vulkanrender.cpp)
endif()

# Linux-only source files
if(UNIX)
    list(APPEND LIBRARY_SOURCES
        system/x11window.cpp
        system/waylandwindow.cpp
        system/xdg-shell-protocol.c
        system/xdg-decoration-protocol.c
        system/plasma-shell-protocol.c
        system/pointer-constraints-unstable-v1-protocol.c
        system/cursor-shape-v1-protocol.c
        system/tablet-v2-protocol.c
        system/linuxgamepad.cpp
        sound/alsaaudiodevice.cpp )
endif()

# Windows-only source files
if(WIN32)
    list(APPEND LIBRARY_SOURCES
        system/windowswindow.cpp
        system/windowsgamepad.cpp
        sound/wasapiaudiodevice.cpp )
endif()

# Add the files to the library
add_library(library STATIC ${LIBRARY_SOURCES})

# Raspberry Pi builds use the labwc-safe Wayland fullscreen behavior
if(VULKAN_PI5)
    target_compile_definitions(library PRIVATE VULKAN_PI5)
endif()

# AngelScript and its add-ons, and Box2D, defined by the consuming game's
# CMakeLists.txt, and the Vulkan loader
target_link_libraries(library PUBLIC angelscript_addons box2d Vulkan::Vulkan)

# Suppress -Wclass-memaccess for third-party xmlParser.cpp (GCC/Clang only)
if(NOT MSVC)
    set_source_files_properties(utilities/xmlParser.cpp PROPERTIES COMPILE_FLAGS "-Wno-class-memaccess")
endif()

include_directories(
    ai
    objectdata
    system
    utilities
    managers
    sprite
    2d
    3d
    common
    sound
    node
    gui )
