# Vulkan Game Engine - Invaders

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This repository contains the game executable, states, strategies, and runtime
assets for a C++26 Vulkan game. The shared engine implementation lives in
`../library/`, in the same repository. It renders with Vulkan, replacing the
engine's original software rasterizer.

## Architecture
- **`source/game/`** — Main game loop, entry point (`main.cpp`), and game class.
- **`source/state/`** — Two states, like the JavaScript `gameTemplateSimple`:
  `CStartUpState` loads the `(startup)` group and the `_startup_` strategy
  (its logo and loading bar), then loads the fonts, bindings, the other
  script groups and list tables, the run state's assets
  (`CRunState::Load()`) and the menus on a thread while the game loop keeps
  drawing. As in Vulkan, its `Init()` also creates the script engine,
  registers only the bindings the fades use (string, globals, color,
  `CVisual`, high resolution timer; the thread registers the rest), loads the `(state)` script group, and prepares
  `State_StartUpFadeIn` (250 ms black, 500 ms fade in); the thread starts
  when that script sends `ESE_FADE_IN_COMPLETE`.
  States set up members in the constructor and do their loading and manager
  calls in `Init()`, which `CGame` calls right after creating the state. As in
  the JavaScript engine, the bar counts files: each frame the main thread
  sets it, through the control it finds once, to the library's file load
  count (`NGenFunc::GetLoadCount()`) since the end of `Init()`, out of
  `LOAD_FILE_COUNT` (currently 146). The load logs the real count ("StartUp State load
  complete!: N files"); update `LOAD_FILE_COUNT` when assets change. When the thread's `ESE_THREAD_LOAD_COMPLETE`
  (0x9003) event arrives, it loads the sounds and starts the minimum-logo
  wait: the finished bar holds for 500 ms and the logo stays up until
  `MIN_LOAD_TIME` (1500 ms) has elapsed since the load began, then the
  `ScreenFade` script fades out. When the script sends
  `ESE_FADE_OUT_COMPLETE`, `CGame::DoStateChange()` calls `cleanUp()` and
  swaps to `CRunState`, which runs for the rest of the session.
  `CRunState::Init()` prepares `ScreenFade`. The fades are in the `(state)`
  script group (`utilityscripts.as`), run by each state's
  `CScriptComponent`, and set the `CVisual` additive color; their events
  carry the fade type in `user.code` (`ESE_FADE_GAME_STATE_CHANGE`,
  `ESE_GAME_RELOAD`). State and game event IDs are in
  `source/state/statedefs.h`, `gamedefs.h`, `state_defs.as`, and
  `run/game_defs.as`. The `(state)` group also has `PlayAnim`, `FadeTo`,
  `ColorTo`, and the shared utilities. That is the
  only state change. `iGameState` is the base (`cleanUp`, `physics` included);
  there is no CommonState. Add
  run state assets to `CRunState::Load()` and its sprites to its strategies
  in XML, not to `CRunState`.
- The load thread must only load what the main thread doesn't read while it
  runs: object data, textures, and lights. Sound loads on the main thread
  because `CSoundMgr::update()` walks the sound groups every frame. Errors on
  the thread are caught and rethrown from the main thread.
- Menus load and init on the thread. Init prepares the controls' scripts,
  which is safe because no script runs on the main thread until the load
  completes. A `prepareOnInit` script with `forceUpdate` runs on the load
  thread, so it must not play sounds or touch other main-thread state.
  `data/objects/2d/menu/` holds the menu list table, tree files, `.menu` and
  `.ctrl` files, and `menu_action.json`. `main_menu.cfg` has three trees:
  `pause_tree` (pause, settings, key bindings, confirmation), and one modal
  tree each for `game_start_menu` and `game_over_menu`. The game over menu
  holds the desktop rewards and battle time lists plus Exit Game. The
  `(menu)` script group holds `defs.as`, `uidefs.as`, the shared utilities,
  `run/game_defs.as`, `menu.as`, `menusettings.as`, `confirmbtn.as`,
  `resolutionbtn.as`, `fullscreencheckbox.as`, `deadzoneslider.as`,
  `applybtn.as`, and `keybindbtn.as`. The menu scripts show the saved sound
  toggles and settings, apply resolution/full screen/dead zone through
  `ApplyBtn_execute`, save with `CSettings::saveSettings()` and
  `CActionMgr::saveToFile()`, and handle key binding capture (Enter and
  Escape cancel; the confirmation menu's yes button resets defaults through
  `KeyBindBtn_reset`). The key binding scroll box rows must match the
  `playerVisible` actions in `controllerMapping.json`. Player choices go in
  the save file `data/settings/usersettings.json`, never in `settings.json`.
  `button_list.ctrl` in the menu control folder is an unused template file
  kept during the port.
- `CRunState` opens the game start menu over the run shell: `Init()` prepares
  the state-change `ScreenFade`, clears the event queue, resets the last used
  device, allows menu actions, activates `pause_tree`, `game_start_tree`, and
  `game_over_tree`, starts `game_start_tree`'s transition in, activates
  `_run_`, initializes the reward/menu state, and pauses the game timers.
  `HandleEvent()` calls `CMenuMgr::handleEvent()` first, then handles:
  `ESE_FADE_IN_START` for `ESE_FADE_GAME_STATE_CHANGE` by pre-updating the
  strategies; `NMenuEvent::TRANS_IN` at `BEGIN` by crossfading the game music
  to ambient when music is enabled and ambient is paused, and when the game
  start stop toggle is set, toggling it off, dropping the shoot/shield state,
  and pausing the game timers and looping run sounds; `NMenuEvent::TRANS_OUT`
  at `END` when no tree is active by crossfading ambient back to the game
  music for the gameplay menus and toggling the stop state back on to resume
  timers and looping sounds; `ESE_SHOW_GAME_OVER_MENU` by clearing the restart
  flag and event queue, resetting the last device, transitioning
  `game_over_tree`, crossfading to ambient, and fading out the mini-boss loops
  and boss alarm; `EGE_RESTART` with the `m_restartPicked` guard preparing the
  500 ms `ESE_GAME_RELOAD` fade out; `ESE_FADE_OUT_COMPLETE` for that reload by
  calling `restartGame()`; and `EVENT_WINDOW_FOCUS_LOST` by opening
  `pause_tree` only when no menu is active. `restartGame()` stops the run
  sounds and re-primes the thrust loop, applies the game over menu's picks in
  `setupRewards()` (`setBattleTime()` sets the world sprite frames, train
  frame, and HUD colors), closes the game over tree, resets the last device,
  opens the game start menu in `displayGameStartMenu()`, and prepares the
  reload fade in. The run world pointers used by `setupRewards()` and
  `setBattleTime()` are filled when the run world is set up.
  `Update()` runs the fade script and `CMenuMgr::update()`; the strategy
  manager updates only while `CMenuMgr::isActive()` is false. Transform and
  render always run, strategies before menus. `CMenuMgr::update()` also applies the
  developer-only `device.cursor` settings from `data/settings/settings.json`
  (`hideDuringGamePlay` and `lockToWindow`, both default `false`): hiding
  during gameplay, staying hidden in menus for gamepad input, and confining
  the pointer to the window while windowed and hidden. When the window cannot
  lock the pointer (Wayland without `zwp_pointer_constraints_v1`), hiding only
  happens in full screen.
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`,
  `textures/`.
- The template has no physics scene. The default of
  `data/objects/2d/objectDataList/runData.lst` shows every `<physics>` member.
  A state that uses physics loads its world group,
  steps it before its strategy updates, and creates its physics sprites
  after the world loads.

## Strategy and Menu Usage
- The game's sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps a strategy to its `.strategy` templates and
  `loaderListTable.json` maps a load group to `.loader` files.
  `state/startup.loader` (loaded by file on the main thread, and the only
  loader that activates) builds `_startup_`. The `-run-` group's
  `run/run.loader`, loaded on the load thread by `CRunState::Load()`, builds
  `_run_` (the backgrounds, which need no template) that shows behind the
  game start menu. A loader on the load
  thread must not use `activate="true"`, and the startup state must not
  activate, deactivate, or delete strategies while the thread runs, because
  the thread adds them to the strategy manager.
- The `(run)` script group (`run.as`) holds the run state's sprite scripts.
  A sprite script that shouldn't act during the update that activates its
  node behind a menu `Suspend()`s once first.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows.
- Vulkan 1.3 headers, loader, and `glslc` (on Windows, the Vulkan SDK).
  The build compiles `data/shaders/` to `.spv` files, which are build
  outputs and ignored by git.
  `sprite2d.vert` and `sprite2d.frag` draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake`, which makes the `vulkan-1` import library and
  copies the system Vulkan headers, then run the `.exe` under Steam's
  Proton, whose Wine passes Vulkan to the host driver. From `invaders/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/invaders WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/invaders.exe
  ```

  `WINEPATH` finds MinGW's runtime DLLs. Wine isn't Windows: Howard still
  builds with MSVC and tests on Windows. Check validation in the Linux
  build; it isn't confirmed to run under Wine. GCC ignores
  `#pragma comment(lib, ...)`, so list every Windows library in
  `source/CMakeLists.txt`.

## Engine Integration
- Light data lives in `data/objects/lightDataList/`.
- Initialize `CSoundMgr` in `CGame::Create()` and call its `cleanup()` in
  `CGame::~CGame()`. `~CGame()` frees the state, the strategies, the
  menus, and the physics worlds (`CPhysicsWorldMgr2D::clear()`) before
  `CScriptMgr::cleanup()`, so their scripts' contexts are recycled and the
  worlds release their contact scripts before the engine shuts down.
- Everything else that can load on the load thread does. It builds the
  `(menu)` and `(run)` script groups before the run state's assets. No
  script runs on the main thread while it runs: the fade in ends before it
  starts and the fade out starts after it ends. Script files live in
  `data/scripts/`.
- The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`. `CStartUpState` turns actions off with `enableAction(false)`
  until the load completes, because `CActionMgr::handleEvent()` runs on the
  main thread for every event and only reads the bindings while actions are on.
- Load the sound list table and required groups in `CStartUpState` when the
  load thread finishes (`ESE_THREAD_LOAD_COMPLETE`).
  Runtime sound data lives in `data/sound/`.
- `CGame` calls `CGamepadMgr::init( "data/settings/gamecontrollerdb.txt" )`
  after the window is created,
  `poll()` right after the window's `PollEvents()`, `setFocus()` on window
  focus loss and gain, and `cleanup()` in `~CGame()`.
- `CGame` calls `CSoundMgr::update()` once per frame to run script playlists,
  and answers window focus loss and gain with `pauseAll()` and `resumeAll()`.
- Load a group before any group whose playlists use its sounds (for example
  `(music)` and `(menu)` before a level group), and free them in the reverse
  order; `freeGroup()` throws otherwise.
- `data/settings/settings.json` `<sound><channels>` sets the mixer channels per
  sound type. Ambient is 0 (unused); dialog is 4 for the health character's
  sounds. Raise a count before adding sounds of that type.
