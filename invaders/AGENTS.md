# Vulkan Game Engine - Invaders

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This folder holds the desktop C++26 Vulkan Invaders game: executable, states,
strategies, scripts, and runtime assets. The shared engine implementation lives
in `../library/` in the same repository. The game is desktop-only: no touch
input, mobile menus, portal SDKs, ads, or hooks. HUD background/frame heights
are 69/77 (screen frame 70); radar cameras keep their XML 66 px projection
height matching the 66 px strip. Upper HUD text is `Level 1` / `Level N`.

## Architecture
- **`source/game/`** — Main game loop, entry point (`main.cpp`), and `CGame`.
- **`source/state/`** — Two `iGameState` states, `CStartUpState` and
  `CRunState`.
  - `CStartUpState::Init()` loads `(startup)` and the strategy/loader list
    tables, constructs `CAIMgr::Instance()` on the main thread (needed before
    the load thread registers AI bindings), creates the script engine and
    registers string, array, string-utils, globals, color, `CVisual`,
    high-resolution timer, and easing bindings. It loads the `(state)` script
    group and `state/startup.loader` (logo and loading bar), disables actions,
    records the load-count start, prepares `ScreenFade(0, 1, 500,
    ESE_FADE_GAME_STATE_CHANGE)`, and resets the frame timer. The load thread
    starts when that fade sends `ESE_FADE_IN_COMPLETE` with code
    `ESE_FADE_GAME_STATE_CHANGE`.
  - The load thread loads fonts, `controllerMapping.json`, the remaining
    bindings in dependency order (size, point, bitmask, timer, settings,
    device, action manager, sound, sprite, AI, uiControl, CMenu, CMenuMgr,
    strategy, camera, collision, physics), the scriptmath add-on, the menu
    list table, the `(menu)`/`(run)` script groups, `CRunState::Load()`, menu
    actions, and the `(menu)` menus. Errors are caught and rethrown on the
    main thread. The loading bar shows `GetLoadCount()` since the end of
    `Init()`, out of `LOAD_FILE_COUNT` (185; update when assets change); the
    log reports the real count ("StartUp State load complete!: N files").
  - On `ESE_THREAD_LOAD_COMPLETE` (0x9003), the main thread loads the sound
    list table and `(menu)`, `(music)`, `(run)` groups, enables actions, and
    schedules `ScreenFade(1, 0, 500, ESE_FADE_GAME_STATE_CHANGE)` for
    max(now + 500 ms hold, load start + 1500 ms `MIN_LOAD_TIME`). On
    `ESE_FADE_OUT_COMPLETE` with that code, `CGame::DoStateChange()` swaps to
    `CRunState`. `~CStartUpState()`/`cleanUp()` recycle the fade, join the
    load thread, and free `_startup_` and `(startup)`.
  - `CRunState::Load()` (load thread) loads the `(run)` and `(menu)` object
    groups (`runSpriteSheetDataList.lst` maps `run.xml` glyphs through the run
    sheet) and the `-run-` loader group: `run.loader` (background, buildings
    back/front, foreground, upper/lower HUD), `train.loader`,
    `buildings.loader`, `playership.loader`, `enemy.loader`, and
    `enemyshot.loader`. The last two build `_enemy_` and `_enemy_shot_`;
    `enemy.strategy` holds `explode`, `wreck00_ship`, `pest00_ship`,
    `pest01_ship`, `mini_boss_00_ship`, `mini_boss_01_ship`, `boss00_ship`
    (children `boss00_beam`, `boss00_body`, `UIBossHealthBar`,
    `UIBossHitBar`), `health_character`, and `help`; `enemyshot.strategy` holds
    `wreck00_shot`, `boss00_shot`, `mini_boss_00_mine`, `pest00_shot`, and
    `pest01_shot`. Explode scripts use `forceUpdate="true"`; player-ship and
    HUD progress bars use `.ctrl` files.
  - `CRunState::Init()` sets the collision signal to `collisionCallBack`,
    prepares the fade, clears the event queue and last-used device, allows
    menus, activates `pause_tree`, `game_start_tree`, `game_over_tree`, and
    transitions `game_start_tree` in. It activates `_background_`,
    `_buildingsback_`, `_buildingsfront_`, `_buildings_`, `_forground_`, gets
    the HUD/enemy/player strategies and controls, schedules the main-thread
    script `Run_RegisterAndLoadAI` in `(run)` via `prepareSpawn()`, places the
    eight clouds (`initClouds()`, kept across restarts), sets HUD colors,
    gets/resets cameras and the radar array, updates `_buildings_`, computes
    per-building health-character Y offsets by node unique id, calls
    `initPlayerShip()` and `initMiscObjects()`, sets the HUD run bar (max 10,
    value 0) and `m_playerRun` to 1, clears easings, caches action IDs, primes
    `player_thrust` paused, resets menu/pause flags, and shuffles the three
    music tracks. The destructor clears the collision signal.
  - `Run_RegisterAndLoadAI()` registers `AI_Enemy_Head` and every enemy AI
    registrar/leaf/condition/group in `(run)` and loads the six `.ai` trees on
    the main thread at run start. `Run_ClearRunAI()` clears AI heads,
    per-enemy AI/health/building data, groups, and AI data before restart.
  - `initPlayerShip()` prepares `fireTailAnim`, resets ship transform,
    collision enable, bars, shield/fire-tail visibility, speed/boost/shield
    state, and the ship collision timer. `initMiscObjects()` resets music,
    wreck00 spawn/max, mini-boss, health, pest, slow-heal, and train timers,
    boss/battle/streak fields, hit counts, and per-node maps, then pauses
    menu-paused timers. `pauseGameTimers()`/`resumeGameTimers()` cover music,
    wreck00 spawn/max, mini-boss, train, health, and pest timers.
  - `HandleEvent()` calls `CMenuMgr::handleEvent()` first, then handles state
    events: `ESE_FADE_IN_START` pre-updates StrategyMgr, lower/upper HUD,
    enemy, and player strategies; menu `TRANS_IN`/`TRANS_OUT` begin/end drive
    ambient/game music crossfades, timer and looping-sound pause/resume, and
    dropping held shoot/shield state; `ESE_SHOW_GAME_OVER_MENU` clears
    `m_restartPicked`/queue/last device, transitions `game_over_tree`,
    crossfades to ambient, and fades mini-boss loops/boss alarm;
    `EGE_BOSS_DEFEATED` ends boss music, clears `m_bossSprite`, resets the
    mini-boss timer, and clears fought flags; `EGE_BUILDING_DESTROYED` opens
    the game over menu once every building node is `DELETING`; `EGE_RESTART`
    with `m_restartPicked` prepares the 500 ms `ESE_GAME_RELOAD` fade;
    `ESE_FADE_OUT_COMPLETE` for that reload calls `restartGame()`; focus loss
    opens `pause_tree` only when no menu is active. Non-user input processes
    shoot and shield releases even in menus; with no active menu and a live
    ship it handles movement, shooting/rapid-fire, boost, and shield presses;
    with a menu up it handles release-only movement and boost.
    `getActionPress()` maps action press/release/idle.
  - `collisionCallBack` owns hit/death effects and scoring: shield child
    detection, player damage/effects/death, player-shot/enemy branches, health
    pickup/shot, boss vulnerability/hit bar, and `updateHudProgress()`.
    Wreck00 ram/hit counters and mini-boss counts per node live in C++ maps;
    synchronous `(run)` helpers called by C++ include `Wreck00_IsShaking`,
    `Run_IsBuildingFree`, `HealthCharacter_SetTarget`/`ClearTarget`,
    `Pest01_Killed`, `Pest00_ApplyShotHit`, `Boss00_IsVulnerable`,
    `Boss00_ApplyShotHit`, `Run_SpawnPest01Swarm`, and `Run_ClearRunAI`.
    `wreck00Hit`/`buildingSaveBonus` handle passive/aggressive kills and the
    building-save heal/bonus; `pest01Killed` scores member/swarm bonus.
    `updateHudProgress()` updates the HUD bar/run text and enables pest spawns
    at run 2, mini-bosses at run 3, health at run 3, and faster wreck spawns
    at runs 5/10/20/40. `GOD_MODE` in `runstate.cpp` is a false compile-time
    developer constant granting damage immunity and unlimited boost when
    changed.
  - `Update()` runs the fade and menu update each frame; while no menu is
    active it runs easings and camera-edge braking, `handleBossScreenLock()`,
    `handleEnemySpawn()`, rapid fire, train, clouds, radar movement, music
    rotation, slow heal, boost/shield bars, camera movement/wraps, ship
    movement/bounds/clamp/wrap, then strategy manager and manual strategy
    updates. `handleEnemySpawn()` resets the pest timer when a pest01 swarm is
    gone, spawns pests (random swarm/pest00, streak limit, blocked during
    mini-boss/boss until `PEST_BATTLE_SPAWN_RUN`), wrecks up to
    `m_wreck00Max` (slowed during boss battles), mini-bosses (alternating
    types; after both fought spawns the boss), and health characters on free
    buildings. `handleBossScreenLock()` locks scrolling when a vulnerable boss
    is within 200 px of center (`BOSS00_SCREEN_LOCK_INSET` 440), re-arms and runs
    the entry brake each attack (and on lock start) within
    `BOSS00_BRAKE_START_DIST` so boost stops before the boss, ignores
    left/right/boost during braking, smooths the ship's own move to the screen
    edge while locked (`handleBossLockEdgeBrake()`), and unlocks when the boss
    stops attacking or leaves the side.
  - `restartGame()` stops `(run)` audio, re-primes paused `player_thrust`,
    resets the music channel, calls `Run_ClearRunAI`, releases level pointers,
    deletes `_buildings_`, `_enemy_`, `_enemy_shot_`, `_player_ship_`,
    `_train_`, loads `-reload-` (buildings, player ship, enemy, enemy shot,
    train), activates/updates `_buildings_`, recomputes health offsets,
    reacquires manual strategies, reinitializes player ship and misc state,
    updates the player strategy behind the menu, sorts strategies, resets
    cameras/radar, input/easings, HUD/run/`Level 1` text, applies
    `setupRewards()`, resets the last device, closes `game_over_tree`, opens
    `displayGameStartMenu()`, and prepares the reload fade-in. `Transform()`
    runs menus, then cameras, then strategies/manual strategies. `render()`
    draws StrategyMgr, wrap-around passes when the buildings camera is outside
    `-4900..5000` (buildings/foreground/active train) and enemies in the wider
    `±4500` band, enemy/enemy-shot/player/lower HUD, the radar strip in a
    `deviceSize.w × 66` design-space viewport with `radarCamera1` then
    `radarCamera2` passes, `clearViewport()`, upper HUD, and menus last.
- **Battle time cycle** — `m_battleTimeTimer` advances `m_battleTimeIndex`
  every 3 minutes: 0 Daytime → 1 Nighttime → 2 Dawn → 0 (fresh runs start
  Daytime; `setupRewards()` applies the game-over `battle_time_btn_lst` picker
  as the next run's starting index). `setBattleTime()` sets the frame and alpha
  of the environment strategies (`_background_`, `_buildingsback_`,
  `_buildingsfront_`, `_buildings_`, `_forground_`, train) and the HUD colors;
  the default `tintAlphaBlend` shader blends the alpha fades.
  `handleBattleTimeChange()` starts `startBattleTimeTransition()` every
  3 minutes, including during a boss battle; `render()` draws the old theme,
  then the new theme at `m_battleTimeFadeAlpha` via `renderEnvironment()`,
  restores the old frame/alpha 1 before HUD and gameplay, while the radar's
  buildings crossfade the same way and HUD colors lerp
  (`setBattleTimeHudLerp()`). The transition is 2 seconds with a smooth ease
  (`BATTLE_TIME_CROSSFADE_MS`). Menus pause `m_battleTimeTimer` and the
  transition; it resets on each run/restart. The music rotation uses the
  5-minute `m_musicTimer` (`handleMusicChange()`); it is skipped during a boss
  battle and `endBossMusic()` resets only `m_musicTimer`.
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`, `textures/`.
  The game has no physics scene.

## Scripts and Gameplay Data
- The `(state)` script group holds `state_defs.as`, `shared_utilities.as`, and
  `utilityscripts.as` (`FadeTo`, `ColorTo`, `ScreenFade`). Fades set the
  `CVisual` additive color and dispatch fade events with the fade type in
  `user.code` (`ESE_FADE_GAME_STATE_CHANGE`, `ESE_GAME_RELOAD`). State/game
  event IDs live in `source/state/statedefs.h`, `gamedefs.h`,
  `data/scripts/state_defs.as`, and `run/game_defs.as` (game events start at
  0x9100).
- The `(run)` group's gameplay scripts live in `data/scripts/run/`. Gameplay scripts:
  `run/game_defs.as` (constants/node IDs), `run/utilityscripts.as` (`PlayAnim`),
  `run/runscripts.as` (building destroyed-id tracking, `FindActiveSpriteByUniqueId`,
  `Explode_animation`, `Building_Die`, `EnemyShip_CheckForCollideWithPlayer`),
  `run/health_character.as` (1.5 fps idle loop; hit creates explosion/hides
  player shot/clears target/destroys health and help nodes; pickup/heal stay
  in C++), and `run/playership.as` (24 fps fire tail while visible,
  `PlayerShip_ShootLazer` swept/wrapped shot that destroys off-view, hit, and
  fall death dispatching `ESE_SHOW_GAME_OVER_MENU`).
- `run/ai_data.as` defines `CAIData`/`gAIData`, building list/Y offsets
  (`gBuildingTypeOrder` follows fixed `buildings.loader` order), AI head
  maps, `Run_RegisterAndLoadAI`, `Run_ClearRunAI`, `RunAIScript`, and
  `AI_Enemy_Head`. Per-enemy state lives in `(run)` data records keyed by
  node unique id (`CWreck00Data`, `CMiniBossData` with `moveX`/`alive`,
  `CPest00Data`, `CPest01Data`, `CBossData`). `run/enemy_shared.as` has math
  helpers, health target (`HealthCharacter_SetTarget`/`ClearTarget`), building
  targeting/free checks, and `EnemyShip_CheckForCollideWithPlayer` (caches
  player strategy/camera/shield, checks camera, stops if a hit disables the
  sprite).
- AI: `wreck00_ai.as`/`wreck00.as` (`AI_Wreck00_Group` lock cap/cooldown,
  Descend/Roam/DescendToBuilding/DestroyBuilding/Shoot leaves; homing shot
  wraps, collides, frees on distance; hit hides shot, die spins/falls);
  `miniboss_shared.as` + `miniboss00_ai.as`/`miniboss00.as` (Descend/Go/
  DropMines, mine drag uses `pow` because the math add-on lacks `exp`, death
  bursts) + `miniboss01_ai.as`/`miniboss01.as` (Descend/Seek_and_Destroy);
  `pest00_ai.as`/`pest00.as` (Descend/Roam/Charge/Spin/Flee/SpinControl/Volley,
  conditions, hit count 3, spinning hits slow/knock out, homing missiles with
  lifetime/wrap); `pest01_ai.as`/`pest01_leaves.as`/`pest01.as`
  (`AI_Pest01_Group : IAIGroup` docile flock, scatter/regroup, angry attack
  runs/evade; Spawn/Flock/Scatter/Regroup/Shoot/Calm leaves; `Run_SpawnPest01Swarm`,
  `Pest01_Killed`); `boss00_ai.as`/`boss00.as` (Descend/PickAndMoveToBuilding/
  StartAttack/GrowBeam/Destroy/Shoot/RetractBeam/SaveBuilding/EndAttack/
  StartHold, OverBuilding/Interrupted conditions; `Boss00Ship_Die` dispatches
  `EGE_BOSS_DEFEATED`, falls with bursts, restores a mid-attacked building).
- The boss descends onto a far building (or clear spot), grows a 33 px beam
  over 1 s, destroys over 7 s with escalating shake, and is vulnerable only
  while attacking with a 20-point hit bar and 5 health; depleting the hit bar
  interrupts, restores the building, raises future fire rate, and costs one
  health. Between attacks it picks far targets or may charge the player;
  while attacking it fires homing missiles on an interval. Death bursts use
  `Explode_animation`'s offset overload.
- Wreck00 kills save a building (heal 10 + bonus 2) when `Wreck00_IsShaking`
  is true; health targets count as building occupancy; health pickup/shot
  recycle only that character and its help marker; hit scripts hide shots and
  movement scripts destroy them (no node pool); synchronous helper functions
  called by C++ run side effects before queued `prepare("die")` coroutines.

## Strategy and Menu Usage
- Sprites live in XML under `data/strategy/`; `strategyListTable.json`
  maps strategy names to `.strategy` templates and `loaderListTable.json` maps
  load groups to `.loader` files. `state/startup.loader` (main thread, the only
  loader using `activate="true"`) builds `_startup_`. The `-run-` group's
  loaders build `_background_`, `_buildingsback_`, `_buildingsfront_`,
  `_forground_`, `_upper_hud_`, `_lower_hud_`, `_buildings_`, `_train_`,
  `_player_ship_`, `_enemy_`, and `_enemy_shot_`; `-reload-` lists buildings,
  player ship, enemy, enemy shot, train. Load-thread loaders must not use
  `activate="true"`; the startup state must not change strategies while the
  load thread runs.
- `data/objects/2d/menu/` holds `menuListTable.json`, `main_menu.cfg`, `.menu`
  and `.ctrl` files, and `menu_action.json` (default tree `pause_tree`).
  `main_menu.cfg` has three trees: `pause_tree` (pause, settings, key bindings,
  confirmation), `game_start_tree` (modal `game_start_menu`), and
  `game_over_tree` (modal `game_over_menu`). The game over menu has feature
  rewards (Unlimited Boost, Double Health, Slow Heal, Rapid Fire, Shield
  Overdrive), battle time lists, Ok, and Exit Game.
- The `(menu)` script group holds `defs.as`, `uidefs.as`, shared utilities,
  `run/game_defs.as`, `menu.as`, `menusettings.as`, `confirmbtn.as`,
  `resolutionbtn.as`, `fullscreencheckbox.as`, `deadzoneslider.as`,
  `applybtn.as`, and `keybindbtn.as`. Menu transitions/alpha use
  `Menu_TransIn`/`Menu_TransOut`/`Menu_Show`/`Menu_Hide`. `GameOver_Ok_execute`
  dispatches `EGE_RESTART`; the game over Exit button runs `ConfirmBtn_execute`
  to configure the confirmation action. `ConfirmBtn_execute` sets confirmation
  Yes to `quit_game` for `exit_btn` or `back`/`keybind_reset` for
  `Key_Binding_reset_btn`; `ConfirmYesBtn_execute` runs `KeyBindBtn_reset`
  when its execution action is `keybind_reset` (resets/saves bindings,
  re-inits key-binding rows).
- Sound checkboxes in `menusettings.as` load saved settings on init and save/
  apply immediately on execute via `Settings.saveSettings()` and
  `SoundMgr.setEnabled`/`setTypeEnabled`. `DeadZoneSlider_init`/`transIn`
  load the saved value; `DeadZoneSlider_select`/`change` apply and save the
  0–70% dead zone immediately when changed (label `GPad Deadzone: %d%%`).
  `ApplyBtn_execute` handles resolution and full-screen changes and saves
  settings; full screen is controlled only through the Settings menu Full
  Screen checkbox + Apply (no `fullscreen_toggle` action/row). `KeyBindBtn_init`
  disables the whole binding button if all device entries are non-configurable;
  key capture ignores Enter and Escape and calls `ActionMgr.saveToFile()` after
  updates; `KeyBindBtn_reset` refreshes scroll-box rows. Key binding rows must
  match `playerVisible` actions in `controllerMapping.json`. Player choices
  live in `data/settings/usersettings.json`, never `settings.json`.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows. Needs Vulkan 1.3
  headers, loader, and `glslc` (Vulkan SDK on Windows). CMake compiles
  `data/shaders/` to `.spv` files (git-ignored outputs);
  `sprite2d.vert`/`.frag` draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Raspberry Pi 5: configure with `-DVULKAN_PI5=ON` to build the single-texture
  device/renderer and `data/shaders/pi5/` instead of the desktop bindless
  renderer/shaders. Desktop builds compile only desktop files/shaders.
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake` (makes the `vulkan-1` import library and copies system
  Vulkan headers), then run the `.exe` under Steam's Proton (Wine passes Vulkan
  to the host driver). From `invaders/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/invaders WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/invaders.exe
  ```

  `WINEPATH` finds MinGW runtime DLLs. Wine isn't Windows; Howard also builds
  with MSVC and tests on Windows. Check validation in the Linux build (not
  confirmed under Wine). GCC ignores `#pragma comment(lib, ...)`, so list every
  Windows library in `source/CMakeLists.txt`.

## Engine Integration
- `CGame::Create()` initializes `CSoundMgr`; `~CGame()` frees the state,
  strategies, menus, and physics worlds before `CScriptMgr::cleanup()`, then
  sound, gamepads, and Vulkan. Sprites recycle script contexts in strategy
  cleanup; physics worlds release contact scripts first.
- The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`; `CStartUpState` disables actions until it completes because
  `CActionMgr::handleEvent()` runs on the main thread for every event.
- Runtime sound data lives in `data/sound/`. `CStartUpState` loads the sound
  list table and `(menu)`/`(music)`/`(run)` groups when the load thread
  completes.
- `CGame` calls `CGamepadMgr::init("data/settings/gamecontrollerdb.txt")` after
  creating the window, `poll()` after `PollEvents()`, `setFocus()` on focus
  loss/gain, and `cleanup()` in `~CGame()`. It calls `CSoundMgr::update()` once
  per frame and answers focus loss/gain with `pauseAll()`/`resumeAll()`.
- Load a sound group before any group whose playlists use its sounds (e.g.
  `(music)`/`(menu)` before `(run)`), and free in reverse order; `freeGroup()`
  throws otherwise.
- `data/settings/settings.json` `sound.channels` sets mixer channels per type
  (music 4, ambient 0, dialog 4 for the health character, effect 16).
