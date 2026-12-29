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
  `CVisual`, high resolution timer; the thread registers the rest,
  including the `scriptmath` add-on and `NScriptAI`), loads the `(state)`
  script group, and prepares `ScreenFade` (0→1 over 500 ms); the thread
  starts when that script sends `ESE_FADE_IN_COMPLETE`. `Init()` constructs
  `CAIMgr::Instance()` on the main thread before the load thread registers
  the AI bindings, because the singleton records its main thread when first
  constructed and `NScriptAI::Register()` touches it on the load thread.
  States set up members in the constructor and do their loading and manager
  calls in `Init()`, which `CGame` calls right after creating the state. As in
  the JavaScript engine, the bar counts files: each frame the main thread
  sets it, through the control it finds once, to the library's file load
  count (`NGenFunc::GetLoadCount()`) since the end of `Init()`, out of
  `LOAD_FILE_COUNT` (currently 185). The load logs the real count ("StartUp State load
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
  `run/game_defs.as`. The `(state)` group has `state_defs.as`,
  `shared_utilities.as`, and `utilityscripts.as` (`FadeTo`, `ColorTo`,
  `ScreenFade`); `PlayAnim` and the run utilities live in
  `run/utilityscripts.as`. That is the
  only state change. `iGameState` is the base (`cleanUp`, `physics` included);
  there is no CommonState. Add
  run state assets to `CRunState::Load()` and its sprites to its strategies
  in XML, not to `CRunState`.
- The load thread must only load what the main thread doesn't read while it
  runs: object data, textures, scripts, and fonts. Sound loads on the main thread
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
- `CRunState` is the run world and player setup. `Load()` (load thread) loads
  the `(run)` and `(menu)` object data (`runSpriteSheetDataList.lst`, which
  maps `run.xml` glyphs through the run sprite sheet) and the `-run-` loader
  group (`run`, `train`, `buildings`, `playership`, `enemy`, `enemyshot`).
  The loaders create `_enemy_` and `_enemy_shot_` from their templates:
  `enemy.strategy` holds
  `explode`, `wreck00_ship`, `pest00_ship`, `pest01_ship`,
  `mini_boss_00_ship`, `mini_boss_01_ship`, `boss00_ship` (with its
  `boss00_beam`, `boss00_body`, `UIBossHealthBar`, and `UIBossHitBar`
  children), `health_character`, and `help`; `enemyshot.strategy` holds
  `wreck00_shot`, `boss00_shot`, `mini_boss_00_mine`, `pest00_shot`, and
  `pest01_shot`. The `wreck00.ai`, `mini_boss_00.ai`, `mini_boss_01.ai`,
  `pest00.ai`, `pest01.ai`, and `boss00.ai` trees are loaded later in
  `Init()` (see below).
  `Init()` sets the collision signal to `CRunState::collisionCallBack`,
  prepares the state-change `ScreenFade`, clears the event queue, resets the
  last used device, allows menu actions and activates/transitions
  `pause_tree`, `game_start_tree`, and `game_over_tree`; activates
  `_background_`, `_buildingsback_`, `_buildingsfront_`, `_buildings_`, and
  `_forground_`; acquires `_lower_hud_`, `_upper_hud_`, the HUD run font and
  progress bar, `_enemy_`, `_enemy_shot_`, and `_player_ship_`; places the
  eight clouds at random with speeds/scales/flips; sets the day/night/dawn
  HUD color arrays; gets the world, radar, and train cameras; resets the
  world cameras; fills the camera transform list (the radar cameras keep
  their XML projection height of 66, which matches the radar strip);
  moves the buildings into the active list (their strategy `update()`) and
  computes per-building health-character Y offsets keyed by node unique id;
  calls `initPlayerShip()` and `initMiscObjects()`; resets the HUD run bar
  (max 10, value 0, and the desktop `Level 1` text); clears easings; caches the movement, shoot,
  boost, and shield action ids; primes the paused `player_thrust` loop;
  shuffles the three gameplay music tracks and points the `music` channel
  at the first; and sets the menu/pause defaults. It also schedules the
  main-thread script `Run_RegisterAndLoadAI` in the `(run)` group with
  `CScriptMgr::prepareSpawn()`: `AIMgr.registerHead("AI_Enemy_Head")`,
  `Wreck00_RegisterAI()` (the wreck00 group/leaves and `wreck00.ai`),
  `MiniBoss00_RegisterAI()`/`MiniBoss01_RegisterAI()` (their leaves and
  `mini_boss_00.ai`/`mini_boss_01.ai`), and
  `Pest00_RegisterAI()`/`Pest01_RegisterAI()` (their leaves, the
  `AI_Pest01_Group` swarm group, and `pest00.ai`/`pest01.ai`), and
  `Boss00_RegisterAI()` (the boss leaves, `CBossData`/`gBossData`, and
  `boss00.ai`) have to run in the `(run)` module context, an
  engine-required main-thread timing difference from the JavaScript game's
  `load()`. The
  player is the `SPlayerShip` struct (strategy, node, object, sprite,
  health/boost/shield bars, shield and fire-tail sprites, fire-tail paused
  flag, speed, boost and shield button/wait state, collision timer), the
  train is `STrain`, and per-node ram/hit counts are C++ maps keyed by node
  unique id; per-node AI data lives in the `(run)` scripts keyed by node
  unique id.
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
  resets the music channel, calls `CScriptMgr::Instance().call("(run)",
  "Run_ClearRunAI")` to clear AI heads, wreck/health/mini-boss/pest/boss
  state, group state, destroyed-building ids, and `gAIData` before its
  strategies reload, then
  releases level pointers, deletes `_buildings_`, `_enemy_`, `_enemy_shot_`,
  `_player_ship_`, and `_train_`, loads `-reload-` (buildings, player ship,
  enemy, enemy shot, train), activates and updates `_buildings_`, recomputes
  the health offsets, reacquires the manual strategies, calls
  `initPlayerShip()` and updates the player strategy so the new ship
  activates behind the menu, then `initMiscObjects()`, sorts strategies,
  resets cameras/radar array, resets input/easings, resets the HUD/run to
  `Level 1` and bar 0/10, applies `setupRewards()` (unlimited boost, double
  health with 0.6/0.5 bar scale, slow-heal timer, rapid fire, shield
  overdrive 1.5x, and battle time frames/HUD colors), resets the last
  device, closes the game over tree, opens `displayGameStartMenu()` (default
  start messages), and prepares the reload fade in. The collision callback
  and per-node helpers cover the player branches in JS order: wreck00
  shot/ram, boss missile, mine, pest shots/ships, mini-boss/boss ram with
  the shared collision timer, health pickup (clears the target building,
  heals, resets the spawn timer, removes health and help), and player death
  (disable ship, hide bars/fire tail, pause thrust, prepare `die`);
  player-shot branches for wreck00, pest00/01, mini-bosses, boss, and health
  are present, with wreck00's helping handled (`Wreck00_IsShaking`,
  `HealthCharacter_ClearTarget`). The boss branches are complete: boss
  missiles deal 20 and prepare `hit` (`Boss00Shot_Hit` hides the missile,
  whose flight script frees it on its lifetime or off-view); boss rams use
  the shared `playerShip.collisionTimer` (1 s) and deal 15, keeping the boss
  collidable; player shots check `Boss00_IsVulnerable` (only while
  attacking a building), call `Boss00Ship_Hit` (explosion and hidden shot)
  and `Boss00_ApplyShotHit` (drains the 20-point hit bar, updating its
  control; when empty it clears vulnerability, sets `interrupted`, shortens
  `fireInterval` by 250 ms, and costs one of 5 health points, updating the
  health bar); when `Boss00_ApplyShotHit` reports the health depleted the
  boss collision is disabled, `die` is prepared, and
  `updateHudProgress(10)` scores 10. Boss defeat dispatches
  `EGE_BOSS_DEFEATED` from `Boss00Ship_Die`, which `HandleEvent` handles by
  calling `endBossMusic()`, clearing `m_bossSprite`, resetting (and
  re-enabling) `m_miniBossSpawnTimer`, and clearing the fought flags. The
  pest branches are complete: pest00 missiles deal 5 and prepare `hit`;
  pest00 ram uses its own 500 ms per-node ram cooldown and deals 15 without
  damaging the pest; pest00 player shots call `Pest00_ApplyShotHit` (while
  spinning a hit slows the spin and at 5 spin hits knocks it out, leaving
  one more hit to kill; otherwise 3 hits kill), killing scores 2 and resets
  the shared Pest spawn timer. Pest01 bolts deal 5 and prepare `hit`;
  pest01 ram deals 15 and disturbs the swarm; pest01 shots and rams call
  `pest01Killed` (disturbs the swarm, removes the member through
  `Pest01_Killed`, disables collision, prepares `die` with the killer, scores
  1 plus the 3-point swarm bonus when the last living member dies); a swarm
  gone resets the Pest spawn timer. The mini-boss branches are
  complete: ram uses the shared `playerShip.collisionTimer` (1 s), mines deal
  5 damage and prepare `hit` (`Wreck00Shot_Hit`), and player shots use
  per-node hit counts (`incMiniBossHit`) and kill at the scaled count
  (`updateHudProgress` 5 for 00 and 3 for 01, `prepare("die")`, loop fade
  stop, spawn timer reset, and +5 next hit count capped at 60). Wreck00
  kills call
  `updateHudProgress(1)` in passive mode (frame 0) and
  `updateHudProgress(2 + buildingSaveBonus)` in aggressive mode (frame 1,
  three hits), where `buildingSaveBonus` heals 10 when `Wreck00_IsShaking`
  says it is attacking a building and returns 2 bonus points.
  `updateHudProgress()` also enables pest spawns when the run reaches
  `PEST_RUN_THRESHOLD` (2), resetting `m_pestSpawnTimer`, and enables
  mini-boss spawns when the run reaches `MINI_BOSS_01_RUN_THRESHOLD` (3),
  resetting `m_miniBossSpawnTimer` and setting `m_allowMiniBoss`.
  `GOD_MODE` is a false developer constant that grants damage immunity and
  unlimited boost when changed.
  `Update()` runs the fade script and `CMenuMgr::update()` (which also
  applies the developer-only `device.cursor` settings), and while no menu is
  active runs the JS order: easings; camera brake at the 400 px soft limit
  and 90 px ship edge; `handleBossScreenLock()`; `handleEnemySpawn()`; rapid fire;
  train; clouds; radar camera swap; music rotation; slow heal; boost bar
  drain/recharge/lockout/unlimited; shield bar drain/recharge/overdrive;
  camera increments and background wrap; the wrap-around camera; vertical
  bounds (`0.73`/`-0.92` of half design height); ship move; X clamp;
  player/run-camera wrap; and manual strategy updates (manager, upper HUD,
  lower HUD, enemy, enemy shot, player). `handleEnemySpawn()` keeps the
  JavaScript order: resets the Pest spawn timer when a swarm is gone
  (`m_swarmActive && countPest01() == 0`); on Pest spawn timer expiry
  (`expired(true)`) resets it to a random 20-50 s, and when
  `run >= PEST_BATTLE_SPAWN_RUN` (15) or no boss battle/mini-boss is out and
  `countPests() == 0`, picks pest01 or pest00 50/50, swaps after
  `MAX_PEST_STREAK` (2) of the same type, updates the last type/streak, and
  either calls `spawnSwarm()` (runs `(run)` `Run_SpawnPest01Swarm` and sets
  `m_swarmActive`) or creates `pest00_ship` at `(0, designHeight)`; on the
  wreck00 spawn timer expiry creates `wreck00_ship` at
  `(0, designHeight)` while
  `(enemy count - countPests()) < m_wreck00Max` (every
  `BOSS00_WRECK00_SPAWN_SLOWDOWN`th tick during the boss battle), and
  increments `m_wreck00Max` on `m_wreck00MaxTimer` up to `MAX_WRECK00`; else
  if the mini-boss timer expires (`expired(false, true)`) disables it and
  calls `spawnBoss()` when both `m_foughtMiniBoss00` and
  `m_foughtMiniBoss01` are set (creating `boss00_ship` at `(0,
  designHeight)`, storing `m_bossSprite`, and calling `startBossMusic()`; the
  mini-boss timer stays disabled until `EGE_BOSS_DEFEATED` resets it),
  otherwise chooses `mini_boss_00_ship`, or at
  run ≥ 5 picks `mini_boss_01_ship` 60% / `mini_boss_00_ship` 40% and swaps
  after a streak of 2, marks the fought flag, updates the streak, spawns the
  ship at X = player X + wrap distance (wrapped into the map) and Y = design
  height + radius/2, and sets rotation 0 or 180 at random; else if the
  health timer is expired
  (`expired(false, false)`), counts free buildings with `isBuildingFree()`
  (calling `Run_IsBuildingFree` in `(run)`, which excludes destroyed and
  enemy-targeted buildings), picks one at random, plays
  `health_char_spawn`, creates `help` then `health_character`, places the
  health character at the building's loaded Y + its `initHealthCharYOffsets`
  offset and help 90 above it, calls `HealthCharacter_SetTarget`, and
  disables the health timer. `isBuildingFree()`/`setHealthTarget()`/
  `clearHealthTarget()` call the `(run)` helpers synchronously.
  `handleBossScreenLock()` runs before enemy spawning: while the boss battle
  is active and `m_bossSprite` is set it reads `Boss00_IsVulnerable` and the
  boss's wrapped screen X; it triggers `startBossBrake()` once when a
  vulnerable boss is within `BOSS00_BRAKE_START_DIST` (640 px) and in view
  vertically (re-armed once the boss is beyond `half width +
  BOSS00_SCREEN_LOCK_INSET`, 900 px), locks the screen while a vulnerable
  boss body is in view (`|bossScreenX| < half width - 260`) and unlocks it
  when the boss stops attacking or goes off the side; while locked `Update`
  zeroes `easingVal` so the cameras/world stop scrolling, while the player
  ship moves normally and its X clamp uses `BOSS00_SCREEN_LOCK_EDGE` (60 px
  from the screen sides instead of 90). `startBossBrake()` zeroes boost and
  eases the ship's X easing to 0 over `BOSS00_LOCK_BRAKE_SEC` (0.4 s) if the
  ship is moving toward the boss; left/right/boost input is ignored while
  `m_bossBrake` is set (releases still clear boost/change camera easing), and
  when the brake finishes a held direction resumes cruise speed and camera
  easing, otherwise camera easing settles. `startCameraEasing()` uses fast
  easing toward the boss during the boss battle (speed 25, ramp 0.5 s)
  instead of normal speed 10 over 1 s. `endBossScreenLock()` clears the
  camera easing and restarts the facing camera easing if the ship is still
  moving. `spawnBoss()` at `(0, designHeight)` starts the boss battle and
  `startBossMusic()` plays the `boss_battle_start` playlist (alarm loop plus
  crossfade to `LOOP_City-Showdown` on the music channel, remembering the
  interrupted track); `endBossMusic()` plays `boss_battle_end`, restoring
  that game track (the restore fade has no stop action so the game music
  keeps playing), resets the 5-minute music rotation timer, and clears
  `m_bossBattleActive`. During the battle wreck00 spawns only on every
  `BOSS00_WRECK00_SPAWN_SLOWDOWN`th (4th) spawn tick, pests are gated until
  `PEST_BATTLE_SPAWN_RUN` (15), and the music rotation timer doesn't change
  tracks. `Transform()` runs menus, cameras, then the strategy manager and manual
  strategies. `render()` draws the manager, the wrap-around passes
  (`_buildings_`, `_forground_`, and active train when the buildings camera
  is outside `-4900..5000`; enemy strategies in the wider `±4500` band),
  enemy/enemy-shot/player/lower-HUD, the radar strip using
  `CDevice::setViewport(0, 0, designWidth, 66)` (matching the radar cameras'
  projection height and the strip's bottom frame line) and fixed
  `radarCamera1` then `radarCamera2` passes (buildings, enemies,
  enemy shots, player), `CDevice::clearViewport()`, upper HUD, and menus.
  The `(run)` script group holds `state_defs.as`, `shared_utilities.as`,
  `game_defs.as` (plain constants ported from `gamedefs.js` and the run
  state's wreck00/shooter/mini-boss/mine/pest/boss constants; game events
  match `gamedefs.h`),
  `utilityscripts.as` (`PlayAnim`), `runscripts.as`
  (`Explode_animation`, `Building_Die`, `EnemyShip_CheckForCollideWithPlayer`,
  `Building_MarkDestroyed`/`Building_IsDestroyedById`), `health_character.as`
  (`HealthCharacter_Animation`, `HealthCharacter_Hit`),
  `playership.as` (`PlayerShip_FireTailAnim`, `PlayerShip_ShootLazer`,
  `PlayerShip_Hit`, `PlayerShip_Die`), `ai_data.as` (`CAIData`/`gAIData`,
  `InitAIData`/`ClearAIData`, the building list and building-type Y offsets,
  AI head tracking `gAIHeads`, `Run_RegisterAndLoadAI`, `Run_ClearRunAI`,
  `RunAIScript`, `AI_Enemy_Head`), `enemy_shared.as` (the shared
  `MATH_PI`/`MATH_TWO_PI`/`MATH_DEG_TO_RAD` constants,
  `MinF`/`MaxF`/`NormalizeAngle`/`DegPerSecToRadPerMs`,
  `HealthCharacter_SetTarget`/`ClearTarget`, `IsBuildingTargeted`/
  `IsBuildingTargetedById`, `Run_IsBuildingFree`), `wreck00_ai.as`
  (`Wreck00_RegisterAI`, `CWreck00Data`/`gWreckData`, `AI_Wreck00_Group`
  lock cap/cooldown, and `AI_Wreck00_base`/`AI_Wreck00_Shoot`/`Descend`/
  `Roam`/`DescendToBuilding`/`DestroyBuilding` with the JS constants, easing,
  hover/path shape, building lock/save state and attack shake), `wreck00.as`
  (`AI_Wreck00`, `Wreck00Ship_Shoot`, `Wreck00Shot_Hit`, `Wreck00Ship_Hit`,
  `Wreck00_IsShaking`, `Wreck00Ship_Die`), `miniboss_shared.as`
  (`CMiniBossData` with `moveX`/`alive` keyed by node unique id, `MiniBossData`,
  `RemoveMiniBossData`, `ClearMiniBossData`, `CMiniBossNode`),
  `miniboss00_ai.as` (`MiniBoss00_RegisterAI`, `AI_MiniBoss00_Descend`/
  `Go`/`DropMines`), `miniboss00.as` (`AI_MiniBoss00`, `MiniBoss00Ship_Hit`,
  `MiniBossTriangleArea`, `MiniBossRandomPointOnShip`, `MiniBoss00Ship_Die`,
  `MiniBoss00Mine_Drop`), `miniboss01_ai.as` (`MiniBoss01_RegisterAI`,
  `AI_MiniBoss01_Descend`/`Seek_and_Destroy`), `miniboss01.as`
  (`AI_MiniBoss01`, `MiniBoss01Ship_Hit`, `MiniBoss01Ship_Die`),
  `pest00_ai.as` (`Pest00_RegisterAI`, `CPest00Data`/`gPest00Data`,
  `CPest00Node` flight/steering/spin/missile helpers, leaves
  `AI_Pest00_Descend`/`Roam`/`Charge`/`Spin`/`Flee`/`SpinControl`/`Volley`,
  conditions `AI_Pest00_CaughtUp`/`NotCaughtUp`/`NotKnockedOut`),
  `pest00.as` (`AI_Pest00`, `Pest00_ApplyShotHit`, `Pest00Ship_Die`,
  `Pest00Shot_Fire`), `pest01_ai.as` (`Pest01_RegisterAI`,
  `CPest01Data`/`gPest01Data`, `Pest01Data`/`RemovePest01Data`/
  `ClearPest01Data`, the `IAIGroup` class `AI_Pest01_Group` with descend,
  roam/hover, scatter/regroup wait, avoid/attack-run/evade hunt, and
  `memberDied`/`clear`), `pest01_leaves.as` (`CPest01Node` flocking helpers,
  `AI_Pest01_Spawn`/`Flock`/`Scatter`/`Regroup`/`Shoot`, condition
  `AI_Pest01_Calm`), `pest01.as` (`AI_Pest01`, `Run_SpawnPest01Swarm`,
  `Pest01_Killed`, `Pest01Ship_Die`, `Pest01Shot_Fire`), `boss00_ai.as`
  (`Boss00_RegisterAI`, `CBossData`/`gBossData`, `BossData`/`BossDataById`/
  `RemoveBossData`/`ClearBossData`, `CBoss00Node` selection/beam/building
  helpers, leaves `AI_Boss00_Descend`/`PickAndMoveToBuilding`/`StartAttack`/
  `GrowBeam`/`Destroy`/`Shoot`/`RetractBeam`/`SaveBuilding`/`EndAttack`/
  `StartHold`, conditions `AI_Boss00_OverBuilding`/`Interrupted`), `boss00.as`
  (`AI_Boss00`, `Boss00_IsVulnerable`, `Boss00_ApplyShotHit`,
  `Boss00Ship_Hit`, `Boss00Ship_Die`, `Boss00Shot_Fire`, `Boss00Shot_Hit`).
  The mini-boss AI leaves follow JS easing:
  descend (00 picks a random height 0/-33/-50 and fades its descend sound to
  the loop; 01 descends to the player's height and starts its loop), 00 Go
  (3 s linear X speed shared with DropMines through `CMiniBossData.moveX`,
  map wrap), 00 DropMines (conditional behind/close/height/in-view and
  camera `inViewWrapped` check, vertical speed lead, scatter clamp, drop
  with ship velocity/target height), and 01 Seek_and_Destroy (chases player
  height, off-screen speed-up to 300 and wrap-aware facing flip). The ship
  scripts handle hit explosions/hiding player shots, 00's fall with
  spinning and random death bursts inside its collision polygon (using
  `Explode_animation`'s offset overload, no separate `DeathBurst_animation`;
  bursts follow the falling ship), 01's fall/spin with `data.alive = false`,
  and 00's mine (drag, gravity, tumble, map wrap, lifetime 6 s, player/shield
  collision check). Both dies call `RemoveAIHead`, `RemoveMiniBossData`, and
  destroy their node; `MiniBoss00Ship_Die` leaves the AI running while it
  falls so 00's Go keeps moving X, while 01's `alive = false` stops its Y
  seek but keeps X moving. The pest scripts follow the JS behavior:
  `Pest00` descends (caught up in view it skips to Spin), roams with lookahead
  band/avoid-ship/weave/loops, charges to a braking stop point beside the
  player, spins up and throws a ring of 5 homing missiles (slowed one step
  per spin hit, knocked out at 5 and eased to a stop by `SpinControl`), then
  flees at 800 px/s with swoops and shot dodges while `Volley` fires every
  2 s in view; `Pest00Shot_Fire` slows to cruise speed, homes, commits to a
  straight run when close/lined up, wraps and checks player/shield
  collision, and dies after 8 s or off-view. `Pest01` is the shared
  `AI_Pest01_Group` swarm: six members spawn above the screen, descend as a
  docile flock with boids cohesion/alignment/separation, wander or hover
  around the player, then on a shot/ram or after 60 s turn angry: scatter
  for 1 s, pick an off-screen regroup point, rejoin (`allRegrouped`/8 s
  max), avoid the player, fire staggered bolts in view, and cycle into
  attack runs past the player (offset ±150 Y, turned back into avoid past
  900 px), evading with sharp jinks while chased. `Run_SpawnPest01Swarm`
  starts the group and creates/adds the six `pest01_ship` nodes; `Pest01_Killed`
  disturbs the group, clears the slot and marks `swarmAlive=false`;
  `Pest01Ship_Die` uses the angry frame, removes the AI/data and falls
  spinning; `Pest01Shot_Fire` adds the shooter's velocity toward the player
  to the bolt speed, wraps, checks player/shield collision and frees after
  `deviceWidth` distance. `Pest00Ship_Die`/`Pest01Ship_Die` remove their AI
  head and data; `Run_ClearRunAI` clears `ClearPest00Data`/
  `ClearPest01Data` and `AIMgr.clearGroups()` calls `AI_Pest01_Group::clear()`
  (disturb/regroup flags and member slots reset, data arrays emptied). The
  boss scripts follow the JS behavior: `Boss00` descends (outSine at 300 px/s
  to `BOSS00_RESTING_Y` 55) onto a building in the far half of the map from
  the player, or onto an empty spot at least `BOSS00_MIN_TARGET_DIST` (3000)
  away and clear of standing buildings within `BOSS00_SPOT_CLEAR_DIST` (150)
  when no building is free; collision is off while descending and the health
  (max 5) and hit (max 20) bars show only while vulnerable over a building.
  On a building it starts the beam thin, grows it over 1 s to
  `BOSS00_BEAM_WIDTH` (33), then runs the 7 s destroy countdown (shaking
  starts after 1 s, interval 80→15 ms, amplitude 2→7 px, downward jitter
  only), restores the building, prepares its `die` (marking it destroyed at
  once), clears vulnerability, retracts the beam over 0.4 s, hides it, and
  releases the building. The hit bar absorbs shots while vulnerable; when it
  empties, `interrupted` makes the tree restore the building, retract the
  beam, wait 1 s, end the attack and move on (the saved building is not
  destroyed; each interruption shortens `fireInterval` by 250 ms from 2000
  and costs 1 of 5 health). Between attacks it picks a building at least
  `BOSS00_MIN_TARGET_DIST` (3000) away wrap-aware, or an empty spot (always
  when none are free, with 50% chance when 4 or fewer are free or only near
  ones remain), goes the long way around when only near buildings are left,
  has a 50% chance to charge toward the player instead when seen in view,
  and fast-moves with inOutSine at 1300 px/s, wrapping at the map edges; on
  arrival over a building it refills the hit bar to 20 and becomes
  vulnerable, while over an empty spot it holds 2-4 s firing missiles then
  moves again. While attacking, `AI_Boss00_Shoot` fires a missile every
  `fireInterval` while the player is alive and the boss is in view wrapped:
  `Boss00Shot_Fire` launches ±30 px from the boss straight up or down,
  forces an outward loop when launched away from the player, homes at
  180°/s (outward loop 120°/s), locks into a straight final run within 200
  px and 10° alignment after 250 ms, flies at 0.3 px/ms with two animation
  frames every 80 ms, wraps, checks player/shield collision, and ends after
  6 s or when out of vertical view; `Boss00Shot_Hit` hides a missile that
  hit. `Boss00Ship_Hit` shows the hit explosion and hides the player shot.
  `Boss00Ship_Die` removes the AI, dispatches `EGE_BOSS_DEFEATED`, hides the
  beam and bars, restores a building caught mid-attack, falls with sineIn
  easing at 450 px/s while spinning, emits 10 death bursts 100 ms apart
  (scale 2-4, spread ±260/±150, `enemy_explosion` each, following the boss),
  plays `boss_crash`, and removes its data and node. `Boss00_IsVulnerable`
  and `Boss00_ApplyShotHit` are called synchronously from the C++ collision
  branch and `handleBossScreenLock()`.
  `Explode_animation` derives its owner strategy from the hit ship
  (player vs enemy), computes its position from `projectileSprite` and
  `shipSprite`, follows the ship except the health character, and frees its
  node when the animation ends; because a wreck or health character can be
  freed while the animation runs, it looks its target up by node unique id
  in the owner strategy each frame instead of using the original sprite
  handle. The explode scripts in `playerShip.strategy` and `enemy.strategy`
  have `forceUpdate="true"` so their initial position is computed when
  prepared while both sprites still exist. `Building_Die` marks the
  building destroyed (`Building_MarkDestroyedById`) at fall start and
  removes it from the AI's `gAIData.buildings` list (`RemoveBuildingDataById`)
  once its node is destroyed; `AI_Wreck00_DestroyBuilding` also marks the
  building destroyed as soon as it prepares its `die` script, matching the
  JavaScript constructor timing so health selection and other wrecks skip
  it immediately. Buildings are still freed when the fall completes, and
  the C++ event check opens the game over menu once every building node is
  being removed. `health_character.as` handles the animation and hit
  (explosion, hiding the player shot, clearing the target, removing the
  health character and help marker); pickup removal and healing stay in the
  C++ collision callback. `enemy_shared.as` tracks the health character's
  target building id alongside the wreck00 AI's and boss's `targetBuilding`,
  so `Run_IsBuildingFree` and `IsBuildingTargetedById` exclude all three;
  this also drives the C++ health spawn selection and keeps wrecks/health
  off the boss's target. AI registration/loading/cleanup uses the `(run)` module via
  `Run_RegisterAndLoadAI` and `Run_ClearRunAI`; `AIMgr.registerHead`,
  `registerGroup`, `registerLeaf`, and `loadFromXML` run on the main thread
  when the spawned script executes, while `clearGroups` and the script-side
  data clears (including `ClearMiniBossData`, `ClearPest00Data`,
  `ClearPest01Data`, `ClearBossData`, and `ClearAIHeads`) run on restart.
  `Run_RegisterAndLoadAI` loads `wreck00.ai` through `Wreck00_RegisterAI`,
  `mini_boss_00.ai`/`mini_boss_01.ai` through
  `MiniBoss00_RegisterAI`/`MiniBoss01_RegisterAI`,
  `pest00.ai`/`pest01.ai` through `Pest00_RegisterAI`/`Pest01_RegisterAI`,
  and `boss00.ai` through `Boss00_RegisterAI`.
  The AI group owns the lock cap/cooldown and the wreck00 AI classes own
  per-enemy fields keyed by node unique id in `(run)`; the mini-boss AI
  leaves and ship scripts share `CMiniBossData` keyed by node unique id,
  pest00 shares `CPest00Data`, the pest01 group/member leaves share
  `CPest01Data`, and the boss AI leaves and ship scripts share `CBossData`;
  C++ keeps per-node hit/ram counters and timers. `enemy.strategy` and
  `enemyshot.strategy` hold every enemy and enemy-shot template.
- **`data/`** — Runtime assets: `objects/`, `settings/`, `sound/`,
  `textures/`.
- The template has no physics scene. A state that uses physics loads its
  world group, steps it before its strategy updates, and creates its
  physics sprites after the world loads.

## JavaScript parity and desktop differences
- The JavaScript game is the source of truth for behavior, values, branch
  order, names, and update/render order. The desktop game keeps the converted
  `scriptInvaders` data layout where it is authoritative: no mobile/touch
  input, mobile menus, portal SDKs, ads, or hooks; HUD heights are
  `hud_background`/`run_background` 69, `hud_frame`/`run_frame` 77, and
  `hud_screen_frame` 70; radar cameras keep the XML 66 px projection height,
  matching the 66 px radar viewport.
- The upper HUD text is intentionally `Level 1` / `Level N` (desktop wording),
  while the JavaScript game and `scriptInvaders` use `Run 1` / `Run N`.
  `upper_hud.strategy`, `restartGame()`, and `updateHudProgress()` are the
  three places that set it.
- Native C++ owns state, timers, spawning, scoring, and collision callbacks;
  AI behavior and per-node AI state live in `(run)` AngelScript, keyed by node
  unique id, with narrow synchronous `(run)` helpers across the boundary.
  AI registration and tree loading run on the main thread through
  `Run_RegisterAndLoadAI` (`CScriptMgr::prepareSpawn()`), rather than in the
  JavaScript `load()`.
- Engine `CObject::prepare()` queues scripts and `forceUpdate` scripts run to
  their first `Suspend()` when prepared. Explosion scripts use
  `forceUpdate="true"` so their initial position sees both sprites; enemy hit
  scripts and `Boss00Shot_Hit` hide the shot and let its movement script free
  it on lifetime/off-screen instead of recycling it in the same call.
- `resetCameras()` resets every listed camera (including `forgroundCamera` and
  the radar cameras) as a `scriptInvaders` adaptation; the JavaScript version
  resets a subset.
- The `boss_battle_end` playlist's restore fade omits `end="stop"` so the game
  music keeps playing; this matches the docs and `scriptInvaders` and fixes
  the later JavaScript change that would stop it.
- Desktop fullscreen is chosen in the Settings menu (`Full Screen` +
  `Apply`); the JavaScript `fullscreen_toggle` key binding/row is intentionally
  omitted.
- Final cleanup removed template leftovers that were loaded but unused:
  `data/scripts/run.as`, `state.as`, `shared_visual_utilities.as`,
  `data/objects/2d/menu/control/button_capture_label.ctrl`,
  `button_interface_275x55.ctrl`, `button_list.ctrl`,
  `button_spin_275x55.ctrl`, `meter_label.ctrl`,
  `data/textures/fonts/dejavu_sans_bold_50.*`, `dejavu_sans_bold_70.*`,
  `dejavu_sans_reg_32.*`, `data/textures/run/title_background-1600x900.jpg`,
  and `data/objects/lightDataList/`. The three unused scripts were removed
  from `scriptListTable.lst` and the unused light list/load calls were removed.
  Individual source-art PNGs packed into the run/menu sprite sheets remain as
  authoring sources.

## Strategy and Menu Usage
- The game's sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps a strategy to its `.strategy` templates and
  `loaderListTable.json` maps a load group to `.loader` files.
  `state/startup.loader` (loaded by file on the main thread, and the only
  loader that activates) builds `_startup_`. The `-run-` group's loaders
  (`run.loader`, `train.loader`, `buildings.loader`, `playership.loader`,
  `enemy.loader`, `enemyshot.loader`), loaded on the load thread by
  `CRunState::Load()`, build the world strategies `_background_`,
  `_buildingsback_`, `_buildingsfront_`, `_forground_`, `_upper_hud_`,
  `_lower_hud_`, `_buildings_`, `_train_`, `_player_ship_`, `_enemy_`, and
  `_enemy_shot_`. `-reload-` holds buildings, player ship, enemy, enemy
  shot, and train for `restartGame()`. A loader on the load thread must not
  use `activate="true"`, and the startup state must not activate,
  deactivate, or delete strategies while the thread runs, because the thread
  adds them to the strategy manager.
- The `(run)` script group holds the run scripts (`state_defs.as`,
  `shared_utilities.as`, `run/game_defs.as`, `run/utilityscripts.as`,
  `run/runscripts.as`, `run/health_character.as`, `run/playership.as`,
  `run/ai_data.as`, `run/enemy_shared.as`, `run/wreck00_ai.as`,
  `run/wreck00.as`, `run/miniboss_shared.as`, `run/miniboss00_ai.as`,
  `run/miniboss00.as`, `run/miniboss01_ai.as`, `run/miniboss01.as`,
  `run/pest00_ai.as`, `run/pest00.as`, `run/pest01_ai.as`,
  `run/pest01_leaves.as`, `run/pest01.as`, `run/boss00_ai.as`, and
  `run/boss00.as`).
  `enemy.strategy` and `enemyshot.strategy` are in `strategyListTable.json`
  as `_enemy_` and `_enemy_shot_`; `data/objects/ai/wreck00.ai`,
  `mini_boss_00.ai`, `mini_boss_01.ai`, `pest00.ai`, `pest01.ai`, and
  `boss00.ai` are loaded when `Run_RegisterAndLoadAI` runs. A sprite script that shouldn't act during
  the update that activates its node behind a menu `Suspend()`s once first.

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
