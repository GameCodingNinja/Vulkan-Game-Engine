# Vulkan Game Engine - Game Template

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This folder holds the C++26 Vulkan game executable, states, strategies, and
runtime assets. The shared engine implementation lives in `../library/` in the
same repository; the game renders with Vulkan through the library.

## Architecture
- **`source/game/`** — Main game loop, entry point (`main.cpp`), and `CGame`.
- **`source/state/`** — Two `iGameState` states, `CStartUpState` and
  `CRunState`.
  - `CStartUpState::Init()` loads the `(startup)` group and the `_startup_`
    strategy (logo and loading bar), creates the script engine and registers
    the fade-script bindings (string, globals, color, `CVisual`, high-res
    timer, easing), loads the `(state)` script group, finds the loading bar,
    disables actions, records the load-count start, prepares
    `State_StartUpFadeIn` (250 ms black hold, then 500 ms fade in), and resets
    the frame timer. The load thread starts when that script sends
    `ESE_FADE_IN_COMPLETE`.
  - The load thread registers the remaining bindings, loads fonts,
    `controllerMapping.json`, light/menu list tables, the `(menu)` and `(run)`
    script groups, `CRunState::Load()`, menu actions, and menus while the game
    loop draws. Errors are caught and rethrown on the main thread. The loading
    bar counts `NGenFunc::GetLoadCount()` since the end of `Init()`, out of
    `LOAD_FILE_COUNT` (133; update when assets change); the log reports the
    real count ("StartUp State load complete!: N files").
  - On `ESE_THREAD_LOAD_COMPLETE` (0x9003), the main thread loads the sound
    list table and `(menu)`/`(music)` groups, enables actions, and schedules
    `State_FadeOut` for max(500 ms after the sound loads, load start + 1500 ms
    `MIN_LOAD_TIME`). On `ESE_FADE_OUT_COMPLETE`, `CGame::DoStateChange()`
    swaps to `CRunState`, whose `Init()` prepares `State_FadeIn`; that is the
    only state change. States initialize members in constructors and load in
    `Init()`, called by `CGame` after creating the state. Fades in the `(state)`
    script group (`state.as`) set the `CVisual` additive color; event IDs are
    in `source/state/statedefs.h` and `data/scripts/state_defs.as`.
  - `CRunState::Load()` loads the `(run)`/`(menu)` object groups, the
    `(default)` light group, and the `-run-` loader group; add run assets to
    `Load()` and their sprites to strategies in XML, not to `CRunState`.
    `CRunState::Init()` activates `_run_`, runs one strategy update so its
    nodes show behind the menu, activates and transitions `pause_tree`, and
    starts `State_FadeIn`. Strategy updates stop while `CMenuMgr::isActive()`;
    transform and render always run, strategies before menus. It forwards
    events to `CMenuMgr` and opens `pause_tree` on `EVENT_WINDOW_FOCUS_LOST`
    when no menu is active. Menu updates apply developer-only `device.cursor`
    settings from `data/settings/settings.json` (`hideDuringGamePlay`,
    `lockToWindow`, both default false).
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`, `textures/`.
- The template has no physics scene. `data/objects/2d/physics/` holds an
  example `physicsListTable.json` and `gamePhysics.cfg` that nothing loads;
  the default of `data/objects/2d/objectDataList/runData.lst` shows every
  `<physics>` member. A state using physics loads its world group, steps it
  before strategy updates, and creates physics sprites after the world loads.

## Load Thread, Menus, and Strategies
- The load thread loads only what the main thread does not read: fonts, action
  bindings, list tables, object data, lights, script groups, menus, and
  strategies it does not activate. Sound loads on the main thread because
  `CSoundMgr::update()` walks sound groups every frame. Through the load,
  the main thread must not `Spawn()`, prepare scripts, or activate/deactivate/
  delete strategies; fade in has ended before it starts and fade out starts
  after it ends. Script files live in `data/scripts/`.
- Menus load and initialize on the load thread. Init prepares control scripts;
  a `prepareOnInit` + `forceUpdate` script runs there, so it must not play
  sounds or touch other main-thread state. `data/objects/2d/menu/` holds
  `menuListTable.json`, `main_menu.cfg` (one tree, `pause_tree`, with pause,
  settings, key bindings, and confirmation menus), `.menu`/`.ctrl` files, and
  `menu_action.json`. The `(menu)` script group holds `defs.as`, `uidefs.as`,
  shared utilities, `menu.as`, `confirmbtn.as`, and the settings/key-binding
  control scripts. Key binding scroll-box rows match `playerVisible` actions
  in `controllerMapping.json`. Player choices live in
  `data/settings/usersettings.json`, never `settings.json`.
- Sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps strategies to `.strategy` templates and
  `loaderListTable.json` maps load groups to `.loader` files.
  `state/startup.loader` (main thread, the only loader using
  `activate="true"`) builds `_startup_`; the `-run-` group's `run/run.loader`
  loads on the load thread by `CRunState::Load()` and builds `_run_` (the
  background needs no template). A load-thread loader must not use
  `activate="true"`. The `(run)` script group (`run.as`) holds the run state's
  sprite scripts; a script that must not act during the update that activates
  its node behind the pause menu `Suspend()`s once first.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows. Needs Vulkan 1.3
  headers, loader, and `glslc` (Vulkan SDK on Windows). CMake compiles
  `data/shaders/` to `.spv` files (git-ignored build outputs);
  `sprite2d.vert`/`.frag` draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Raspberry Pi 5: configure with `-DVULKAN_PI5=ON` to build the single-texture
  device/renderer from `../library/vulkan/pi5/` and `data/shaders/pi5/` shaders
  instead of the desktop bindless files/shaders.
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake` (makes the `vulkan-1` import library and copies system
  Vulkan headers), then run the `.exe` under Steam's Proton (Wine passes Vulkan
  to the host driver). From `gameTemplate/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/gametemplate WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/gametemplate.exe
  ```

  `WINEPATH` finds MinGW runtime DLLs. Wine is not Windows; Howard also builds
  with MSVC and tests on Windows. Check validation in the Linux build (not
  confirmed under Wine). GCC ignores `#pragma comment(lib, ...)`, so list every
  Windows library in `source/CMakeLists.txt`.

## Engine Integration
- `CGame` loads settings/cameras, starts sound/thread pool/window, initializes
  gamepads, and runs the loop. `CGame::Create()` initializes `CSoundMgr`;
  `~CGame()` frees the state, strategies, menus, and physics worlds before
  `CScriptMgr::cleanup()`, then sound, gamepads, and Vulkan. Sprites recycle
  script contexts in strategy cleanup; physics worlds release contact scripts
  before the engine.
- The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`; `CStartUpState` disables actions until it completes because
  `CActionMgr::handleEvent()` runs on the main thread for every event.
- Runtime sound data lives in `data/sound/`; `CStartUpState` loads the sound
  list table and `(menu)`/`(music)` groups when the load thread completes.
  Load a sound group before any group whose playlists use its sounds (e.g.
  `(music)`/`(menu)` before a level group) and free in reverse order;
  `freeGroup()` throws otherwise. `CGame` calls `CSoundMgr::update()` once per
  frame and uses `pauseAll()`/`resumeAll()` on focus loss/gain.
- `CGame` calls `CGamepadMgr::init("data/settings/gamecontrollerdb.txt")` after
  window creation, `poll()` in `PollEvents()`, `setFocus()` on focus loss/gain,
  and `cleanup()` in `~CGame()`.
- `data/settings/settings.json` `sound.channels` sets mixer channels per type.
  Ambient and dialog are 0 in this template; raise a count before adding sounds
  of those types.
