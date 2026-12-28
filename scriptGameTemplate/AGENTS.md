# Vulkan Game Engine - Script Game Template

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This repository holds a C++26 Vulkan game written entirely in AngelScript:
a small C++ host, the game's scripts, and its runtime assets. It does what
`../gameTemplate` does (the startup screen with its load thread, then the
run state behind the pause menu) and tests the library's script-only game
support. The shared engine lives in `../library/`, in the same repository.
The game moved into script following the SDL2 engine's `scriptGameTemplate`.

## Architecture
- **`source/game/`** — The C++ host: `main.cpp` and `CGame`. There are no
  C++ states.
  - `CGame::Create()` loads the settings and cameras, starts sound, the
    thread pool, the window, and the gamepads, shows a black frame, calls
    `CActionMgr::enableEventQueue()`, creates the script engine, registers
    every binding in dependency order (`RegisterScripts()`), builds the
    `(main)` script group, and prepares the script's `main()` in its own
    context list.
  - It binds `PollEvents()` for script. That clears the action queue,
    polls the window and gamepads, and per event: keeps the newest resize
    for after the loop, answers focus loss and gain (`pauseAll()`/
    `resumeAll()`, `CGamepadMgr::setFocus()`), and calls
    `CActionMgr::handleEvent()`, which queues it for script, then
    `CMenuMgr::handleEvent()`. Then it calls `CSoundMgr::update()` once.
    Menus see every event in order; they ignore raw input until the run
    state calls `MenuMgr.allow()`. `MenuMgr.handleEvent` and
    `SoundMgr.update` aren't bound, and scripts must not do this work.
  - `CGame::GameLoop()` runs `CScriptMgr::update()` (spawned scripts; it
    also rethrows a load thread's error), then the script's `main()` up to
    its next `Suspend()`. The loop ends when the script's `main()`
    returns, even while spawned scripts still run.
  - `~CGame()` calls `CScriptMgr::waitForThreads()`, aborts a `main()`
    an error stopped, then frees the strategies, menus, and physics
    worlds before `CScriptMgr::cleanup()`, then sound, gamepads, and
    Vulkan. Scripts free only what their states loaded.
- **`data/scripts/`** — The game. The `(main)` group, built at
  startup, holds `main.as`, `game.as`, `igamestate.as`, the two states,
  the fades (`state.as`), and their utilities.
  - `main()` makes a `CGame` (`game.as`) and calls `gameLoop()` once a
    frame, with a `Suspend()` between frames. `gameLoop()` changes state,
    calls `PollEvents()`, reads the frame's events with
    `ActionMgr.pollEvent()` (a quit event hides the window and ends the
    loop), calls `HighResTimer.calcElapsedTime()`, the state's `update()`
    and `transform()`, `Device.render()` (strategies, then menus), and
    `StatCounter.incCycle()`.
  - States derive from `iGameState` (`init`, `destroy`, `handleEvent`,
    `update`, `transform`, `doStateChange`, `getNextState`). A state
    names the one that follows; the startup state's change to the run
    state is the only one.
  - `CStartUpState` (`startupstate.as`) loads `(startup)` and the
    strategy and loader list tables, loads `state/startup.loader` (the
    `_startup_` logo and loading bar), turns actions off, and spawns
    `State_StartUpFadeIn` (250 ms black, 500 ms fade in). On
    `ESE_FADE_IN_COMPLETE` it starts `LoadStartUpAssets()` with
    `SpawnByThread`. Each frame it sets the bar to `GetLoadCount()` since
    its `init()`, out of `LOAD_FILE_COUNT`. The load logs the real count
    ("StartUp State load complete!: N files"); update `LOAD_FILE_COUNT`
    when assets change. On `ESE_THREAD_LOAD_COMPLETE` (0x9003, sent at
    the end of the thread function) it loads the sounds, turns actions
    on, and schedules the fade-out for max(now + 500 ms post-load hold,
    load start + 1500 ms `MIN_LOAD_TIME`); `update()` spawns
    `State_FadeOut` when that time arrives. On `ESE_FADE_OUT_COMPLETE` it changes
    to the run state. State event IDs are in `state_defs.as`. A quit
    during the load skips its `destroy()` frees, since `~CGame()` waits
    for the thread before it frees the managers; `CGame` stops passing
    events to the state after a quit.
  - `LoadStartUpAssets()` loads the fonts, bindings, light and menu list
    tables, builds the `(menu)` and `(run)` script groups, calls
    `LoadRunAssets()` (`runstate.as`: object data, lights, and the `-run-`
    strategies), then loads the menu actions and the `(menu)` menus. Add
    run state assets to `LoadRunAssets()` and their sprites to its
    strategies in XML.
  - `CRunState` (`runstate.as`) activates `_run_`, runs one strategy
    update so its nodes show behind the menu, activates and transitions
    in `pause_tree`, calls `MenuMgr.allow()`, and spawns `State_FadeIn`.
    It updates the menus each frame and the strategies only while
    `MenuMgr.isActive()` is false; it transforms strategies, then menus.
    It reopens the pause menu on `EVENT_WINDOW_FOCUS_LOST`. `MenuMgr.update()`
    also applies the developer-only `device.cursor` settings from
    `data/settings/settings.json` (`hideDuringGamePlay` and `lockToWindow`,
    both default `false`): hiding during gameplay, staying hidden in menus
    for gamepad input, and confining the pointer to the window while windowed
    and hidden. When the window cannot lock the pointer (Wayland without
    `zwp_pointer_constraints_v1`), hiding only happens in full screen.
- The load thread must only load what the main thread doesn't read while
  it runs: object data, textures, lights, script groups, menus, and
  strategies it doesn't activate. Sound loads on the main thread because
  `CSoundMgr::update()` walks the sound groups every frame. Until the
  load completes the main thread must not `Spawn()`, prepare scripts, or
  activate, deactivate, or delete strategies; `main()` and the startup
  state keep running meanwhile, as AngelScript allows.
- Menus load and init on the thread. Init prepares the controls' scripts.
  A `prepareOnInit` script with `forceUpdate` runs on the load thread, so
  it must not play sounds or touch other main-thread state.
  `data/objects/2d/menu/` holds the menu list table, tree files, `.menu`
  and `.ctrl` files, and `menu_action.json`. `main_menu.cfg` has one tree,
  `pause_tree`, with the pause, settings, key bindings, and confirmation
  menus. The `(menu)` script group holds `defs.as`, `uidefs.as`,
  `menu.as`, `confirmbtn.as`, and the settings and key binding control
  scripts. The key binding scroll box rows must match the
  `playerVisible` actions in `controllerMapping.json`. Player choices go
  in the save file `data/settings/usersettings.json`, never in `settings.json`.
- **`data/`** — Runtime assets: `objects/`, `settings/`,
  `sound/`, `textures/`.
- The template has no physics scene. `data/objects/2d/physics/` holds an
  example world list table and `gamePhysics.cfg` that nothing loads, and
  the default of `data/objects/2d/objectDataList/runData.lst` shows every
  `<physics>` member. A state that uses physics loads its world group,
  steps it before its strategy updates, and creates its physics sprites
  after the world loads.

## Strategy and Menu Usage
- The game's sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps a strategy to its `.strategy` templates and
  `loaderListTable.json` maps a load group to `.loader` files.
  `state/startup.loader` (loaded by file on the main thread, and the only
  loader that activates) builds `_startup_`. The `-run-` group's
  `run/run.loader`, loaded on the load thread by `LoadRunAssets()`,
  builds `_run_` (the backgrounds, which need no template). A loader on
  the load thread must not use `activate="true"`.
- The `(run)` script group (`run.as`) holds the run state's sprite
  scripts. A sprite script that shouldn't act during the update that
  activates its node behind the pause menu `Suspend()`s once first.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows.
- Vulkan 1.3 headers, loader, and `glslc` (on Windows, the Vulkan SDK).
  The build compiles `data/shaders/` to `.spv` files, which are build
  outputs and ignored by git.
  `sprite2d.vert` and `sprite2d.frag` draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake`, which makes the `vulkan-1` import library and
  copies the system Vulkan headers, then run the `.exe` under Steam's
  Proton, whose Wine passes Vulkan to the host driver. From `scriptGameTemplate/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/scriptgametemplate WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/scriptgametemplate.exe
  ```

  `WINEPATH` finds MinGW's runtime DLLs. Wine isn't Windows: Howard still
  builds with MSVC and tests on Windows. Check validation in the Linux
  build; it isn't confirmed to run under Wine. GCC ignores
  `#pragma comment(lib, ...)`, so list every Windows library in
  `source/CMakeLists.txt`.

## Engine Integration
- `CGame` initializes `CSoundMgr` in `Create()` and calls its `cleanup()`
  in `~CGame()`.
- The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`. `CStartUpState` turns actions off with
  `ActionMgr.enableAction(false)` until the load completes, because
  `CActionMgr::handleEvent()` runs on the main thread for every event and
  only reads the bindings while actions are on.
- Runtime sound data lives in `data/sound/`. The startup state loads the
  sound list table and the `(menu)` and `(music)` groups when the load
  thread is done.
- `CGame` calls `CGamepadMgr::init( "data/settings/gamecontrollerdb.txt" )`
  after the window is created, `poll()` in `PollEvents()`, `setFocus()` on
  window focus loss and gain, and `cleanup()` in `~CGame()`.
- Load a sound group before any group whose playlists use its sounds (for
  example `(music)` and `(menu)` before a level group), and free them in
  the reverse order; `freeGroup()` throws otherwise.
- `data/settings/settings.json` `<sound><channels>` sets the mixer channels per
  sound type. Ambient and dialog are 0 (unused); raise them before adding
  sounds of those types.
