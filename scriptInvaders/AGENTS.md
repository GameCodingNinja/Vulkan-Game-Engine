# Vulkan Game Engine - Script Invaders

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This folder holds a C++26 Vulkan Invaders game written entirely in AngelScript:
a small C++ host, scripts, and runtime assets. The shared engine lives in
`../library/` in the same repository. The game is desktop-only: no touch input,
mobile menus, portal SDKs, ads, or hooks. Data and script groups for the level
are named `(run)`.

## Architecture
- **`source/game/`** — C++ host `CGame` (`main.cpp` and `game.cpp`); there are no
  C++ states. `Create()` loads settings/cameras, starts sound, thread pool,
  window, and gamepads, polls the first configure, shows a black frame, enables
  the action event queue, creates the script engine, registers all bindings in
  dependency order (`RegisterScripts()`, including AI, `NScriptCleanup`, and
  global `scriptCleanupCallback`), builds `(main)`, prepares `main()` in its
  own context list, and initializes elapsed time.
- `PollEvents()` (bound for script) clears the action queue, polls window and
  gamepads, keeps the newest resize for after the loop, answers focus
  loss/gain (`pauseAll()`/`resumeAll()`, `CGamepadMgr::setFocus()`), calls
  `CActionMgr::handleEvent()` then `CMenuMgr::handleEvent()`, and calls
  `CSoundMgr::update()` once. Menus see every event in order and ignore raw
  input until `MenuMgr.allow()`; `MenuMgr.handleEvent`/`SoundMgr.update` aren't
  bound. `GameLoop()` runs `CScriptMgr::update()` (spawned scripts and
  load-thread errors), then `main()` to its next `Suspend()`; it ends when
  `main()` returns even if spawned scripts run. `~CGame()` calls
  `waitForThreads()`, aborts errored main contexts, frees strategies, menus,
  and physics worlds before `CScriptMgr::cleanup()`, then sound, gamepads, and
  Vulkan. Scripts free only what their states loaded.
- **`data/scripts/`** — `(main)` holds `state_defs.as`, `uidefs.as`,
  `shared_utilities.as`, `shared_visual_utilities.as`, `state.as`,
  `igamestate.as`, `startupstate.as`, `run/game_defs.as`, `runstate.as`,
  `game.as`, `main.as`. `(menu)` holds `defs.as`, `uidefs.as`, shared
  utilities, `run/game_defs.as`, `menu.as`, `menusettings.as`, `confirmbtn.as`,
  resolution/fullscreen/dead-zone/apply controls, and `keybindbtn.as`. `(run)`
  holds shared utilities, state/game defines, and the gameplay/AI scripts.
- `main()` creates `CGame` and calls `gameLoop()` once per frame with
  `Suspend()` between. `gameLoop()` changes state (a state-change frame returns
  immediately), calls `PollEvents()`, reads events with `ActionMgr.pollEvent()`
  (quit hides the window and ends the loop), restarts the frame timer via
  `HighResTimer.restart()` on the first frame and after state changes, calls
  `calcElapsedTime()`, state `update()`/`transform()`, `Device.beginFrame()`,
  state `render()` (default draws strategies then menus), `Device.endFrame()`,
  and `StatCounter.incCycle()`.
- States derive from `iGameState` (`init`, `destroy`, `handleEvent`, `update`,
  `transform`, `render`, `doStateChange`, `getNextState`); a state names its
  successor and startup→run is the only change. `ScreenFade(current, final,
  time, fadeType)` in `state.as` sets `CVisual` additive color and dispatches
  `ESE_FADE_IN_START`/`ESE_FADE_OUT_START`/`ESE_FADE_IN_COMPLETE`/
  `ESE_FADE_OUT_COMPLETE` with fadeType as code. `State_StartUpFadeIn` holds
  250 ms black then fades 0→1 over 500 ms; `State_FadeIn` 500 ms in;
  `State_FadeOut` 500 ms out. State IDs are in `state_defs.as` (example values:
  `ESE_ASSET_LOAD_COMPLETE` 0x9007, `ESE_FADE_GAME_STATE_CHANGE` 0x9008,
  `ESE_GAME_RELOAD` 0x9009).
- `CStartUpState` (`startupstate.as`) loads `(startup)` and strategy/loader
  list tables, `state/startup.loader` (`_startup_` logo/loading bar), sets
  additive color black, disables actions, records load-count start, and spawns
  `State_StartUpFadeIn`. On `ESE_FADE_IN_COMPLETE` with state-change code it
  records load start and calls `LoadStartUpAssets()` via `SpawnByThread`. Each
  frame it sets the bar to `GetLoadCount()` since `init()`, out of
  `LOAD_FILE_COUNT` (184; update when assets change); the load logs the real
  count ("StartUp State load complete!: N files"). On `ESE_ASSET_LOAD_COMPLETE`
  (0x9007, sent at thread end) it loads sounds on the main thread, enables
  actions, and schedules fade-out for max(now + 500 ms after sounds, load
  start + 1500 ms `MIN_LOAD_TIME`); `update()` spawns `State_FadeOut` when due.
  `ESE_FADE_OUT_COMPLETE` with that code changes to the run state. It
  overrides `render()` to draw strategies only. A quit during load leaves
  `_startup_`/`(startup)` frees to the host because `CGame` waits for the
  thread; `CGame` stops passing events after quit.
- `LoadStartUpAssets()` loads fonts, `controllerMapping.json`, the menu list
  table, builds `(menu)`/`(run)` groups, calls `loadRunAssets()` (`runstate.as`:
  object data groups `(run)`/`(menu)` and `-run-` strategies), loads menu
  actions, and loads `(menu)`. Add run assets to `loadRunAssets()` and their
  sprites to its strategies in XML.
- `CRunState` (`runstate.as`): `init()` sets `gRunState` and collision signal
  `runCollisionCallback`, spawns `State_FadeIn`, clears event queue, resets
  last device, activates `pause_tree`/`game_start_tree`/`game_over_tree`,
  transitions `game_start_tree`, calls `MenuMgr.allow()`, calls
  `Run_RegisterAndLoadAI` synchronously, activates world strategies via
  `initLevel()`, `initClouds()`, `initCameras()`, updates `_buildings_`,
  initializes player ship, resets level state, initializes HUD (`Run 1`, bar
  max 10/value 0), rewards, and easings, primes paused `player_thrust`, clears
  `mRestartPicked`, and shuffles music. Clouds persist across restarts;
  `destroy()` clears strategy handles, clouds, collision signal, and
  `gRunState`.
- `initPlayerShip()` prepares `fireTailAnim`, resets ship transform, collision
  enable, bars, shield/fire-tail visibility, speed/boost/shield state, and
  `mCollisionTimer`. `resetLevelState()` resets train, wreck spawn/max,
  mini-boss, pest, boss, health, slow-heal, music, easings, and menu-paused
  timers (`pauseGameTimers()`/`resumeGameTimers()` cover music, wreck spawn/
  max, mini-boss, train, health, pest; slow-heal and ram timing stay
  wall-clock). `initHud()` sets bar max 10/value 0 and `Run 1`;
  `updateHudProgress()` updates bar/run text and enables pest spawns at run 2,
  mini-bosses at run 3, health at run 3, and faster wreck spawns at runs
  5/10/20/40.
- `handleEvent`: focus loss opens `pause_tree` if no menu active;
  `ESE_FADE_IN_START` pre-updates strategies/HUD/enemy/player for the game
  start menu; `EGE_BUILDING_DESTROYED` dispatches `ESE_SHOW_GAME_OVER_MENU` when
  `Run_AllBuildingsToBeDeleted()` is true; `EGE_BOSS_DEFEATED` ends boss music,
  clears `mBossSprite`, resets `mMiniBossSpawnTimer`, and clears fought flags;
  `ESE_SHOW_GAME_OVER_MENU` resets `mRestartPicked`/queue/last device,
  transitions `game_over_tree`, crossfades to ambient, and fades mini-boss
  loops/boss alarm; `NMenuEvent::ACTION_EVENT` accepts the first `restart_game`
  match (`CalcCRC16`) guarded by `mRestartPicked` and spawns `runRestartFade`;
  `ESE_FADE_OUT_COMPLETE` does nothing (reload runs inline in
  `runRestartFade`). Raw events (`type < EVENT_USER`) handle shoot/shield
  releases even in menus, then movement/shoot/rapid-fire/boost/shield while no
  menu is active and the ship is alive, else release-only movement/boost in a
  menu.
- `update()` updates menus, detects menu edge changes to crossfade game/ambient
  music, drop held fire/shield state, and pause/resume timers and looping
  `(run)` sounds. With no menu active it runs easings and camera brake (400 px
  soft limit), `handleBossScreenLock()`, `handleEnemySpawn()`, rapid fire,
  train, clouds, radar, music rotation, slow heal, boost/shield bars, camera
  increments/background wraps, wrap camera, vertical bounds (0.73/-0.92 half
  design height), ship move, X clamp (90 px edge, 60 px during boss lock),
  player/camera wrap, then strategy updates (manager, upper/lower HUD, enemy,
  enemy shot, player). `handleEnemySpawn()` resets pest timer when a pest01
  swarm ends; spawns pests (swarm/pest00, streak limit, blocked during
  mini-boss/boss until `PEST_BATTLE_SPAWN_RUN` 15), wrecks up to `mWreck00Max`
  (every 4th tick during boss battle; max timer raises cap to 30), mini-bosses
  (random/streak-selected; both fought spawns boss), or health characters on
  free buildings. `spawnMiniBoss()` creates `mini_boss_00_ship`/
  `mini_boss_01_ship` above view; `spawnBoss()` creates `boss00_ship`, stores
  `mBossSprite`, starts boss music. `handleBossScreenLock()` locks scrolling
  when a vulnerable boss is within 200 px of center (`BOSS00_SCREEN_LOCK_INSET`
  440), re-arms and runs the entry brake each attack (and on lock start)
  within `BOSS00_BRAKE_START_DIST` so boost stops before the boss, ignores
  left/right/boost during braking, smooths the ship's own move to the screen
  edge while locked (`handleBossLockEdgeBrake()`), and unlocks when the boss
  stops attacking or leaves the side.
- `runRestartFade()` fades out 500 ms (`ESE_GAME_RELOAD`), calls `restartGame()`,
  transitions `game_over_tree`, opens `displayGameStartMenu()`, and fades back
  in 500 ms. `restartGame()` stops `(run)` audio, re-primes `player_thrust`,
  resets music, calls `scriptCleanupCallback.call()` (`Run_ClearRunAI`),
  releases strategy handles, deletes `_buildings_`/`_enemy_`/`_enemy_shot_`/
  `_player_ship_`/`_train_`, loads `-reloadrun-` (enemy, enemy shot, buildings,
  player ship, train), activates/reacquires strategies, updates buildings and
  player behind the menu, resets level state, sorts strategies, resets cameras,
  movement/easings, HUD, calls `setupRewards()`, and resets last device.
  `setupRewards()` applies feature/battle-time picks: unlimited boost (starts
  from `mGodMode`), double health (bar max/value 200, scale 0.6/0.5), slow
  heal (2 s), rapid fire, shield overdrive (bar max/value 1.5×), and
  `setBattleTime()` (world sprite frames, train frame, HUD colors). `mGodMode`
  is a mutable developer switch, default false, granting damage immunity and
  unlimited boost.
- `transform()` runs menus, cameras, then strategies. `render()` draws
  StrategyMgr, wrap passes (buildings/foreground/train when buildings camera
  is outside `-4900..5000`; enemy/enemy shot in the wider `±4500` band),
  enemy/enemy-shot/player/lower HUD, radar strip via
  `Device.setViewport(0, 0, 1280, 66)` with `radarCamera1` then `radarCamera2`
  passes (buildings, enemies, enemy shots, player), `Device.clearViewport()`,
  upper HUD, and menus last. Runtime assets live under `data/`; the game has no
  physics scene.
- **Battle time cycle** — `mBattleTimeTimer` advances `mBattleTimeIndex`
  every 3 minutes: 0 Daytime → 1 Nighttime → 2 Dawn → 0 (fresh runs start
  Daytime; `setupRewards()` applies the game-over `battle_time_btn_lst` picker
  as the next run's starting index). `setBattleTime()` sets the frame and alpha
  of the environment strategies (`_background_`, `_buildingsback_`,
  `_buildingsfront_`, `_buildings_`, `_forground_`, train) and the HUD colors;
  the default `tintAlphaBlend` shader blends the alpha fades.
  `handleBattleTimeChange()` starts `startBattleTimeTransition()` every
  3 minutes, including during a boss battle; `render()` draws the old theme,
  then the new theme at `mBattleTimeFadeAlpha` via `renderEnvironment()`,
  restores the old frame/alpha 1 before HUD and gameplay, while the radar's
  buildings crossfade the same way and HUD colors lerp
  (`setBattleTimeHudLerp()`). The transition is 2 seconds with a smooth ease
  (`BATTLE_TIME_CROSSFADE_MS`). Menus pause `mBattleTimeTimer` and the
  transition; it resets on each run/restart. The music rotation uses the
  5-minute `mMusicTimer` (`handleMusicChange()`); it is skipped during a boss
  battle and `endBossMusic()` resets only `mMusicTimer`.

## Scripts and Gameplay
- `Run_RegisterAndLoadAI()` registers `AI_Enemy_Head` and every enemy
  registrar/tree and stores `@Run_ClearRunAI` in `scriptCleanupCallback`.
  `Run_ClearRunAI()` clears AI heads, enemy/health data, groups, and AI data.
  `RunAIScript()` runs an AI head to completion. Per-enemy state lives in
  `(run)` data records keyed by node unique id (`CWreck00Data`,
  `CMiniBossData`, `CPest00Data`, `CPest01Data`, `CBossData`,
  `CHealthCharacterData`); `gBuildingTypeOrder`/`gBuildingYOffset` follow
  fixed `buildings.loader` order.
- `collisionCallBack` in `runstate.as` owns hit/death effects and scoring:
  shield child detection, wreck shot/ram, boss missile/mine/pest shots/ships,
  mini-boss/boss rams via shared 1 s `mCollisionTimer`, health pickup, player
  death, and player-shot branches for wreck00, health character, pest00/01,
  mini-bosses, and boss. Because `prepare("die")` queues a coroutine,
  synchronous `(run)` helpers perform prepare-time side effects first:
  `Wreck00_ApplyHit`/`Wreck00_PrepareDie`/`Wreck00_TryRam`,
  `Pest00_ApplyShotHit`/`Pest00_PrepareDie`/`Pest00_TryRam`, `Pest01_Killed`,
  `MiniBoss00_ApplyShotHit`/`MiniBoss01_ApplyShotHit`/`MiniBoss01_PrepareDie`,
  `Boss00_PrepareDie`, `HealthCharacter_Pickup`, and `Building_PrepareDie`.
  Scores: wreck00 1 passive or 2 + building-save bonus aggressive (shaking
  wreck00 heals 10 and adds 2); pest01 1 (+3 when swarm empties); pest00 2;
  mini-boss 5/3 raising future kill thresholds; boss 10.
  `Boss00_IsVulnerable`/`Boss00_ApplyShotHit` handle the 20-point hit bar,
  interrupts, fire-rate increase, and 5 health. `Building_Die` dispatches
  `EGE_BUILDING_DESTROYED`; `Boss00_PrepareDie` removes AI, dispatches
  `EGE_BOSS_DEFEATED`, hides beam/bars, and restores a mid-attacked building;
  `Boss00Ship_Die` falls with 10 bursts; `PlayerShip_Die` dispatches
  `ESE_SHOW_GAME_OVER_MENU`. `Explode_animation` follows its target by node
  unique id each frame, uses `forceUpdate` setup, suspends before its first
  animation step, and destroys its node at end;
  `EnemyShip_CheckForCollideWithPlayer` checks camera and shield-child
  visibility and exits when a hit disables the sprite.
- `PlayerShip_FireTailAnim` loops 24 fps while visible. `PlayAnim` holds
  `sprite`, `frameCount`, `time`, `fps`, `counter`, `loop` and
  `init(fps, loop = false, sprite = null)` (null keeps current sprite).
  `HealthCharacter_Animation` loops 1.5 fps; `HealthCharacter_Hit` recycles that
  character and help marker; pickup/heal stay in `runstate`. Shot hit scripts
  `Wreck00Shot_Hit`/`Boss00Shot_Hit` hide the shot and let its flight script
  destroy it out of view or at lifetime end; health shot/explosion prepare
  effects run synchronously in `collisionCallBack()`.
- Boss AI (`AI_Boss00`): descend, pick/move target, start attack, grow/retract
  beam, destroy (7 s with shake), shoot, save building, end attack, hold, and
  conditions; targets far buildings/empty spots, grows a 33 px beam over 1 s,
  is vulnerable only while attacking (20-point bar/5 health), interrupts on
  depletion, and fires homing missiles. `AI_Pest01_Group : IAIGroup` is a
  docile flock that scatters/regroups and makes angry attack runs/evasive
  moves, with Spawn/Flock/Scatter/Regroup/Shoot/Calm member leaves; pest00 has
  Descend/Roam/Charge/Spin/Flee/SpinControl/Volley leaves and a 5-missile ring;
  wreck00 uses lock caps/cooldowns for path/roam/building attacks; mini-boss 00
  descends/flies/drops mines and 01 seeks the player and wraps.
  `MiniBoss00Mine_Drop` uses `pow` (math add-on lacks `exp`); the boss beam
  step is inlined because AngelScript rejects `&inout` for non-handle value
  types like `CEasing`.
- `shared_utilities.as` provides `Hold`, `WrapDelta`, `RandomArbitrary`,
  `randomInt`, and `ShuffleIntArray`; the sprite utility script provides
  `ColorTo`/`AlphaTo` coroutines and the visual utility script `ColorTo`.
  `state.as` uses `NVisualUtils::ColorTo` for fades; menus use `AlphaTo` and
  an 80 ms frame-exact hold for fast-selected states.

## Strategy and Menu Usage
- Sprites live in XML under `data/strategy/`.
  `strategyListTable.json` maps strategies to `.strategy` templates and
  `loaderListTable.json` maps load groups to `.loader` files.
  `state/startup.loader` (main thread, only loader using `activate="true"`)
  builds `_startup_`. The `-run-` group (`run.loader`, `buildings.loader`,
  `enemy.loader`, `enemyshot.loader`, `playership.loader`, `train.loader`)
  loads on the load thread via `loadRunAssets()` and builds the level
  strategies; `run.loader` holds non-reloaded strategies (background, buildings
  back/front, foreground, lower/upper HUD), followed by buildings, enemy,
  enemy shots, player ship, and train. `-reloadrun-` orders enemy, enemy shot,
  buildings, player ship, train. Load-thread loaders must not use
  `activate="true"`.
- Strategy XML uses `<filePath>` progress-bar controls (`shieldbar.ctrl`,
  `boostbar.ctrl`, `healthbar.ctrl`, `runprogressbar.ctrl`), `forceUpdate` on
  explode scripts, and ordinary script keys `ai_enemy`/`ai_boss` (no generic
  script-table `ai` option; AI functions create trees through `AIMgr`). AI
  trees load in `CRunState.init()` via `Run_RegisterAndLoadAI` on the main
  thread before strategies activate.
- `data/objects/2d/menu/` holds `menuListTable.json`, `main_menu.cfg`, `.menu`
  and `.ctrl` files, and `menu_action.json` (default tree `pause_tree`).
  `main_menu.cfg` has three trees: `pause_tree` (pause, settings, key bindings,
  confirmation), `game_start_tree` (modal `game_start_menu`), and
  `game_over_tree` (modal `game_over_menu`); `confirmation.menu` is also modal.
  Modal menus ignore Escape/Toggle/Back while the top menu is idle; a running
  control action still allows its own Back/Close.
- `(menu)` holds `defs.as`, `uidefs.as`, shared utilities, `run/game_defs.as`,
  `menu.as`, `menusettings.as`, `confirmbtn.as`, resolution/fullscreen/
  dead-zone/apply controls, and `keybindbtn.as`; `uidefs.as` is also in
  `(main)` for the menu/control/transition enums. `Menu_TransIn` fades 0→1;
  `Menu_TransOut` keeps the menu visible while fading current alpha→0 and
  dispatches `TRANS_OUT END`; `Menu_Show`/`Menu_Hide` complete at once. The
  game-over Ok button uses `action_event`/`restart_game`; `CRunState` matches
  it with `CalcCRC16` and guards with `mRestartPicked`. `ConfirmBtn_execute`
  sets the confirmation Yes action to `quit_game` for Exit or
  `script_execute`/`keybindReset` for `Key_Binding_reset_btn`; confirmation's
  Yes button has `keybindReset="Control_OnKeybindReset"`, which resets/saves
  bindings, re-inits key-binding rows, and dispatches `BACK_ACTION`.
  Key-binding capture ignores keyboard Enter and Escape;
  `key_binding_button_label.ctrl` has the `changed` script and
  `KeyBindBtn_bindButtonPress` prepares it for updated/unbound labels;
  `KeyBindBtn_init` disables only non-configurable device labels.
- Fullscreening uses the Settings menu Full Screen checkbox + Apply; no
  `fullscreen_toggle` key binding/row exists. The dead-zone slider
  (`DeadZoneSlider_InitStatus`/`execute`) loads the saved 0–70 percentage, and
  execute stores/saves it and refreshes Apply; label `GPad Deadzone: %d%%`.
  `ApplyBtn_execute` applies the dead zone plus resolution/full-screen changes
  and saves settings. Sound checkboxes use `Settings.saveSettings()` and
  `SoundMgr.setEnabled`/`setTypeEnabled` around control-state/music updates.
  Key-binding rows must match `playerVisible` actions in
  `controllerMapping.json`. Player choices live in
  `data/settings/usersettings.json`, never `settings.json`.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows; needs Vulkan 1.3
  headers, loader, and `glslc` (Vulkan SDK on Windows). CMake compiles
  `data/shaders/` to `.spv` outputs (git-ignored); `sprite2d.vert`/`.frag` draw
  all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Raspberry Pi 5: `-DVULKAN_PI5=ON` builds `../library/vulkan/pi5/` and
  `data/shaders/pi5/` instead of the desktop renderer/shaders; desktop builds
  compile only desktop files/shaders.
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 via
  `mingw-w64.cmake` (makes `vulkan-1` import lib and copies system Vulkan
  headers), then run under Steam's Proton (Wine passes Vulkan to the host
  driver). From `scriptInvaders/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/scriptinvaders WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/scriptInvaders.exe
  ```

  `WINEPATH` finds MinGW runtime DLLs. Wine isn't Windows; Howard also builds
  with MSVC/tests on Windows. Validation is checked in the Linux build, not
  confirmed under Wine. GCC ignores `#pragma comment(lib, ...)`, so list every
  Windows library in `source/CMakeLists.txt`.

## Engine Integration
- `CGame` initializes `CSoundMgr` in `Create()` and calls `cleanup()` in
  `~CGame()`. The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`; `CStartUpState` calls `ActionMgr.enableAction(false)` until load
  completes because `CActionMgr::handleEvent()` runs on the main thread for
  every event and only reads bindings while actions are on.
- Runtime sound data lives in `data/sound/`. The startup state loads the sound
  list table and `(menu)`, `(music)`, and `(run)` groups when the load thread
  finishes.
- `CGame` calls `CGamepadMgr::init("data/settings/gamecontrollerdb.txt")` after
  window creation, `poll()` in `PollEvents()`, `setFocus()` on window focus
  loss/gain, and `cleanup()` in `~CGame()`.
- Load a sound group before any group whose playlists use its sounds (e.g.
  `(music)`/`(menu)` before `(run)`) and free them in reverse order;
  `freeGroup()` throws otherwise.
- `data/settings/settings.json` `sound.channels` sets mixer channels per type
  (music 4, ambient 0, dialog 4, effect 16).
