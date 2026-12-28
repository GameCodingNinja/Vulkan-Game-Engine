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
  `LOAD_FILE_COUNT` (currently 167). The load logs the real count ("StartUp State load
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
- `CRunState` is the run world and player setup. `Load()` (load thread) loads
  the `(run)` and `(menu)` object data (`runSpriteSheetDataList.lst`, which
  maps `run.xml` glyphs through the run sprite sheet), the default light
  group, and the `-run-` loader group (`run`, `train`, `buildings`,
  `playership`). Empty `_enemy_` and `_enemy_shot_` strategies are created
  as placeholders until Phase 5 adds their loaders, scripts, and AI data.
  `Init()` sets the collision signal to `CRunState::collisionCallBack`,
  prepares the state-change `ScreenFade`, clears the event queue, resets the
  last used device, allows menu actions and activates/transitions
  `pause_tree`, `game_start_tree`, and `game_over_tree`; activates
  `_background_`, `_buildingsback_`, `_buildingsfront_`, `_buildings_`, and
  `_forground_`; acquires `_lower_hud_`, `_upper_hud_`, the HUD run font and
  progress bar, `_enemy_`, `_enemy_shot_`, and `_player_ship_`; places the
  eight clouds at random with speeds/scales/flips; sets the day/night/dawn
  HUD color arrays; gets the world, radar, and train cameras; resets the
  world cameras; fills the camera transform list; sets the radar cameras'
  projection height to `device height * 0.1` (`CCamera::setProjHeight`);
  moves the buildings into the active list (their strategy `update()`) and
  computes per-building health-character Y offsets keyed by node unique id;
  calls `initPlayerShip()` and `initMiscObjects()`; resets the HUD run bar
  (max 10, value 0, `Run 1`); clears easings; caches the movement, shoot,
  boost, and shield action ids; primes the paused `player_thrust` loop;
  shuffles the three gameplay music tracks and points the `music` channel
  at the first; and sets the menu/pause defaults. The player is the
  `SPlayerShip` struct (strategy, node, object, sprite, health/boost/shield
  bars, shield and fire-tail sprites, fire-tail paused flag, speed, boost
  and shield button/wait state, collision timer), the train is `STrain`,
  and per-node ram/hit counts are C++ maps keyed by node unique id.
  `initPlayerShip()` prepares `fireTailAnim` on the tail sprite and resets
  the ship transform, collision enable/mask, bars, and shield.
  `initMiscObjects()` initializes the music, wreck00 spawn/max, mini-boss,
  health, pest, slow-heal (disabled until the reward), and train timers,
  boss/battle/streak fields, per-node maps, and pauses the menu-paused
  timers; `pauseGameTimers()`/`resumeGameTimers()` cover the music,
  wreck00, mini-boss, train, health, wreck00-max, and pest timers (disabled
  timers ignore pause as in JS).
  `HandleEvent()` calls `CMenuMgr::handleEvent()` first, then handles:
  `ESE_FADE_IN_START` for `ESE_FADE_GAME_STATE_CHANGE` by pre-updating the
  strategy manager, lower HUD, upper HUD, enemy, and player strategy;
  menu transition in/out crossfades and the game start/stop toggle (dropping
  shoot/shield state, pausing timers and looping `(run)` sounds on begin;
  resuming them when a gameplay menu closes); `ESE_SHOW_GAME_OVER_MENU` by
  clearing the restart flag and event queue, resetting the last device,
  transitioning `game_over_tree`, crossfading to ambient, and fading out the
  mini-boss loops and boss alarm; `EGE_BOSS_DEFEATED` by calling
  `endBossMusic()`, clearing `m_bossSprite`, resetting the mini-boss timer
  and fought flags; `EGE_BUILDING_DESTROYED` by opening the game over menu
  when the buildings strategy has no remaining active head; `EGE_RESTART`
  with the `m_restartPicked` guard preparing the 500 ms `ESE_GAME_RELOAD`
  fade out; `ESE_FADE_OUT_COMPLETE` for that reload by calling
  `restartGame()`; and `EVENT_WINDOW_FOCUS_LOST` by opening `pause_tree`
  only when no menu is active. Raw gameplay events handle shoot and shield
  releases even in menus, and while no menu is up and the ship is alive:
  movement, shooting (rapid-fire flag/timer), boost press/release, and
  shield press (empty-bar/full-charge rules), with release-only movement and
  boost handling while a menu is up. `GetActionPress()` maps the action
  manager's current press/release mask to IDLE/DOWN/UP.
  `restartGame()` stops `(run)` audio, re-primes the paused thrust loop,
  resets the music channel, releases level pointers, deletes `_buildings_`,
  `_enemy_`, `_enemy_shot_`, `_player_ship_`, and `_train_`, loads
  `-reload-` (buildings, player ship, train; empty enemy placeholders are
  recreated), activates and updates `_buildings_`, recomputes the health
  offsets, reacquires the manual strategies, calls `initPlayerShip()` and
  updates the player strategy so the new ship activates behind the menu,
  then `initMiscObjects()`, sorts strategies, resets cameras/radar array,
  resets input/easings, resets the HUD/run to `Run 1` and bar 0/10, applies
  `setupRewards()` (unlimited boost, double health with 0.6/0.5 bar scale,
  slow-heal timer, rapid fire, shield overdrive 1.5x, and battle time
  frames/HUD colors), resets the last device, closes the game over tree,
  opens `displayGameStartMenu()` (default start messages), and prepares the
  reload fade in. The collision callback and per-node helpers cover the
  player branches in JS order: wreck00 shot/ram, boss missile, mine, pest
  shots/ships, mini-boss/boss ram with the shared collision timer, health
  pickup, and player death (disable ship, hide bars/fire tail, pause thrust,
  prepare `die`); player-shot branches for wreck00, pest00/01, mini-bosses,
  boss, and health are present with the future script helper calls
  (`Wreck00_IsShaking`, `Pest00_ApplyShotHit`, `Pest01_Killed`,
  `Boss00_IsVulnerable`/`Boss00_ApplyShotHit`) staged for the enemy phases.
  `GOD_MODE` is a false developer constant that grants damage immunity and
  unlimited boost when changed.
  `Update()` runs the fade script and `CMenuMgr::update()` (which also
  applies the developer-only `device.cursor` settings), and while no menu is
  active runs the JS order: easings; camera brake at the 400 px soft limit
  and 90 px ship edge; boss lock hook; `handleEnemySpawn()` scaffold (Phase
  5); rapid fire; train; clouds; radar camera swap; music rotation; slow
  heal; boost bar drain/recharge/lockout/unlimited; shield bar
  drain/recharge/overdrive; camera increments and background wrap; the
  wrap-around camera; vertical bounds (`0.73`/`-0.92` of half design
  height); ship move; X clamp; player/run-camera wrap; and manual strategy
  updates (manager, upper HUD, lower HUD, enemy, enemy shot, player).
  `Transform()` runs menus, cameras, then the strategy manager and manual
  strategies. `render()` draws the manager, the wrap-around passes
  (`_buildings_`, `_forground_`, and active train when the buildings camera
  is outside `-4900..5000`; enemy strategies in the wider `±4500` band),
  enemy/enemy-shot/player/lower-HUD, the radar strip using
  `CDevice::setViewport(0, 0, designWidth, designHeight * 0.1)` and
  fixed `radarCamera1` then `radarCamera2` passes (buildings, enemies,
  enemy shots, player), `CDevice::clearViewport()`, upper HUD, and menus.
  The `(run)` script group holds `state_defs.as`, `shared_utilities.as`,
  `game_defs.as` (plain constants; its game events match `gamedefs.h`),
  `utilityscripts.as`
  (`PlayAnim`), `runscripts.as` (`Explode_animation` with optional offsets,
  recomputes positions and wrap math; `Building_Die` tracking destroyed
  building unique ids and dispatching `EGE_BUILDING_DESTROYED` after its
  node is destroyed; `EnemyShip_CheckForCollideWithPlayer` using the player
  camera and shield visibility for child checks), `playership.as`
  (`PlayerShip_FireTailAnim`, `PlayerShip_ShootLazer`, `PlayerShip_Hit`,
  `PlayerShip_Die`), and the retained placeholder `run.as`. `Explode_animation`
  derives its owner strategy from the hit ship (player vs enemy), follows
  the ship except the health character, and frees its node when done.
  Unused template files (`data/scripts/run.as`, `button_list.ctrl`, and
  other template leftovers) are kept during the port, not deleted.
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`,
  `textures/`.
- The template has no physics scene. A state that uses physics loads its
  world group, steps it before its strategy updates, and creates its
  physics sprites after the world loads.

## Strategy and Menu Usage
- The game's sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps a strategy to its `.strategy` templates and
  `loaderListTable.json` maps a load group to `.loader` files.
  `state/startup.loader` (loaded by file on the main thread, and the only
  loader that activates) builds `_startup_`. The `-run-` group's loaders
  (`run.loader`, `train.loader`, `buildings.loader`, `playership.loader`),
  loaded on the load thread by `CRunState::Load()`, build the world
  strategies `_background_`, `_buildingsback_`, `_buildingsfront_`,
  `_forground_`, `_upper_hud_`, `_lower_hud_`, `_buildings_`, `_train_`,
  and `_player_ship_`; the enemy and enemy-shot loaders join the group in
  Phase 5. `-reload-` holds buildings, player ship, and train for
  `restartGame()` until the enemy loaders join it. A loader on the load
  thread must not use `activate="true"`, and the startup state must not
  activate, deactivate, or delete strategies while the thread runs, because
  the thread adds them to the strategy manager.
- The `(run)` script group holds the run scripts (`state_defs.as`,
  `shared_utilities.as`, `run/game_defs.as`, `run/utilityscripts.as`,
  `run/runscripts.as`, `run/playership.as`, and the retained `run.as`).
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
