# Vulkan Game Engine - Script Game Template

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This folder holds a C++26 Vulkan game written entirely in AngelScript: a small
C++ host, scripts, and runtime assets. It provides the startup screen with its
load thread and the run state behind the pause menu, exercising the library's
script-only support. The shared engine lives in `../library/` in the same
repository; Vulkan rendering goes through the library.

## Architecture
- **`source/game/`** — The C++ host: `main.cpp` and `CGame`; there are no C++
  states. `CGame::Create()` loads settings/cameras, starts sound, thread pool,
  window, and gamepads, polls the first configure, shows a black frame, enables
  the action event queue, creates the script engine, registers all bindings in
  dependency order (`RegisterScripts()`), builds the `(main)` group, prepares
  the script's `main()` in its own context list, and initializes elapsed time.
  It binds `PollEvents()` for script: clear the action queue, poll window and
  gamepads, keep the newest resize for after the loop, answer focus loss/gain
  (`pauseAll()`/`resumeAll()`, `CGamepadMgr::setFocus()`), pass each event to
  `CActionMgr::handleEvent()` (queuing it) then `CMenuMgr::handleEvent()`, and
  call `CSoundMgr::update()` once. Menus see every event in order and ignore
  raw input until the run state calls `MenuMgr.allow()`; `MenuMgr.handleEvent`
  and `SoundMgr.update` aren't bound. `GameLoop()` runs `CScriptMgr::update()`
  (spawned scripts and load-thread error rethrow), then `main()` up to its
  next `Suspend()`; it ends when `main()` returns, even with spawned scripts
  running. `~CGame()` calls `waitForThreads()`, aborts errored `main()`
  contexts, frees strategies, menus, and physics worlds before script cleanup,
  then sound, gamepads, and Vulkan. Scripts free only what their states loaded.
- **`data/scripts/`** — The game.
  - `(main)` (built at startup): `state_defs.as`, `shared_utilities.as`,
    `shared_visual_utilities.as`, `state.as`, `igamestate.as`, `startupstate.as`,
    `runstate.as`, `game.as`, `main.as`. `(menu)`: `defs.as`, `uidefs.as`,
    shared utilities, `menu.as`, `confirmbtn.as`, and settings/key-binding
    control scripts. `(run)`: `run.as`.
  - `main()` creates `CGame` (`game.as`) and calls `gameLoop()` once per frame
    with `Suspend()` between frames. `gameLoop()` changes state, calls
    `PollEvents()`, reads events with `ActionMgr.pollEvent()` (quit hides the
    window and ends the loop), calls `HighResTimer.calcElapsedTime()`, state
    `update()`/`transform()`, `Device.render()` (strategies then menus), and
    `StatCounter.incCycle()`.
  - States derive from `iGameState` (`init`, `destroy`, `handleEvent`,
    `update`, `transform`, `doStateChange`, `getNextState`), naming their
    successor; startup to run is the only change.
  - `CStartUpState` loads `(startup)` and strategy/loader list tables,
    `state/startup.loader` (`_startup_` logo and loading bar), disables
    actions, records the load-count start, and spawns `State_StartUpFadeIn`
    (250 ms black hold, 500 ms fade in; `state.as` fades set `CVisual`
    additive color and dispatch `ESE_FADE_IN_COMPLETE`/`ESE_FADE_OUT_COMPLETE`).
    On `ESE_FADE_IN_COMPLETE` it starts `LoadStartUpAssets()` via
    `SpawnByThread`. Each frame it sets the bar to `GetLoadCount()` since
    `init()`, out of `LOAD_FILE_COUNT` (131; update when assets change), and
    the load logs the real count ("StartUp State load complete!: N files"). On
    `ESE_THREAD_LOAD_COMPLETE` (0x9003, sent at thread end) it loads the sound
    list table and `(menu)`/`(music)` groups on the main thread, enables
    actions, and schedules fade-out for max(now + 500 ms post-load hold, load
    start + 1500 ms `MIN_LOAD_TIME`); `update()` spawns `State_FadeOut` when
    due. `ESE_FADE_OUT_COMPLETE` changes to the run state. A quit during load
    skips `destroy()` frees because `~CGame()` waits for the thread before
    freeing managers; `CGame` stops passing events after quit.
  - `LoadStartUpAssets()` runs on the load thread and loads only fonts,
    `controllerMapping.json`, the menu list table, the `(menu)` and `(run)`
    script groups, run assets via `LoadRunAssets()` (`runstate.as`: object
    data groups `(run)` and `(menu)`, `-run-` strategies), menu actions, and
    the `(menu)` menus. There are no light list tables or light groups. Add run
    assets to `LoadRunAssets()` and their sprites to its strategies in XML.
  - `CRunState` activates `_run_`, runs one strategy update so its nodes show
    behind the menu, activates and transitions `pause_tree`, calls
    `MenuMgr.allow()`, and spawns `State_FadeIn`. It updates menus each frame
    and strategies only while `MenuMgr.isActive()` is false; transform runs
    strategies then menus. It reopens `pause_tree` on
    `EVENT_WINDOW_FOCUS_LOST` only when no menu is active. `MenuMgr.update()`
    applies developer-only `device.cursor` settings from
    `data/settings/settings.json` (`hideDuringGamePlay`, `lockToWindow`, both
    default false).
  - The load thread loads only what the main thread does not read while it
    runs: fonts, action bindings, script groups, object data, textures, menus,
    and inactive strategies. Sound loads on the main thread because
    `CSoundMgr::update()` walks sound groups every frame. Until load ends the
    main thread must not `Spawn()`, prepare scripts, or change strategies;
    `main()` and the startup state keep running meanwhile.
  - Menus load and init on the load thread. Init prepares control scripts; a
    `prepareOnInit` + `forceUpdate` script runs there and must not play sounds
    or touch other main-thread state. `data/objects/2d/menu/` holds
    `menuListTable.json`, `main_menu.cfg` (one tree, `pause_tree`, with pause,
    settings, key bindings, and confirmation menus), `.menu`/`.ctrl` files, and
    `menu_action.json`. The `(menu)` group holds `defs.as`, `uidefs.as`,
    `menu.as`, `confirmbtn.as`, and the settings/key-binding controls. Key
    binding scroll-box rows match `playerVisible` actions in
    `controllerMapping.json`. Player choices live in
    `data/settings/usersettings.json`, never `settings.json`.
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`, `textures/`.
  There is no physics scene. `data/objects/2d/physics/` holds an unloaded
  example `physicsListTable.json`/`gamePhysics.cfg`; the default of
  `data/objects/2d/objectDataList/runData.lst` shows every `<physics>` member.
  A state using physics loads its world group, steps it before strategy
  updates, and creates physics sprites after the world loads.

## Strategy and Menu Usage
- Sprites live in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps strategies to `.strategy` templates and
  `loaderListTable.json` maps load groups to `.loader` files.
  `state/startup.loader` (main thread, the only loader using
  `activate="true"`) builds `_startup_`; the `-run-` group's `run/run.loader`
  loads on the load thread via `LoadRunAssets()` and builds `_run_` (the
  background needs no template). A load-thread loader must not use
  `activate="true"`.
- The `(run)` group (`run.as`) holds the run state's sprite scripts. A script
  that must not act during the update activating its node behind the pause
  menu `Suspend()`s once first.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows. Needs Vulkan 1.3
  headers, loader, and `glslc` (Vulkan SDK on Windows). CMake compiles
  `data/shaders/` to `.spv` outputs (git-ignored); `sprite2d.vert`/`.frag`
  draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Raspberry Pi 5: configure with `-DVULKAN_PI5=ON` to build the single-texture
  device/renderer and `data/shaders/pi5/` instead of the desktop renderer/
  shaders. Desktop builds compile only desktop files/shaders.
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake` (makes the `vulkan-1` import library and copies system
  Vulkan headers), then run the `.exe` under Steam's Proton (Wine passes Vulkan
  to the host driver). From `scriptGameTemplate/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/scriptgametemplate WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/scriptgametemplate.exe
  ```

  `WINEPATH` finds MinGW runtime DLLs. Wine isn't Windows; Howard also builds
  with MSVC and tests on Windows. Check validation in the Linux build (not
  confirmed under Wine). GCC ignores `#pragma comment(lib, ...)`, so list every
  Windows library in `source/CMakeLists.txt`.

## Engine Integration
- `CGame` initializes `CSoundMgr` in `Create()` and calls its `cleanup()` in
  `~CGame()`. The load thread loads `controllerMapping.json` into
  `CActionMgr`; `CStartUpState` calls `ActionMgr.enableAction(false)` until it
  completes because `CActionMgr::handleEvent()` runs on the main thread for
  every event and only reads bindings while actions are on.
- Runtime sound data lives in `data/sound/`. The startup state loads the sound
  list table and `(menu)`/`(music)` groups when the load thread completes.
- `CGame` calls `CGamepadMgr::init("data/settings/gamecontrollerdb.txt")` after
  window creation, `poll()` in `PollEvents()`, `setFocus()` on window focus
  loss/gain, and `cleanup()` in `~CGame()`.
- Load a sound group before any group whose playlists use its sounds (e.g.
  `(music)`/`(menu)` before a level group) and free in reverse order;
  `freeGroup()` throws otherwise.
- `data/settings/settings.json` `sound.channels` sets mixer channels per type;
  ambient and dialog are 0 in this template (raise a count before adding such
  sounds).
