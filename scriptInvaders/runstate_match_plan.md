# Plan: Align Invaders Run State with runstate.js

## Status
Plan reviewed; all seven open questions resolved (including keeping the
port's current no-`gameReady` implementation and updating JS in Phase 14,
dropping rewarded-ad blocking via the ad/menu flow). Phases 1-13 are
committed; Phase 14 is implemented and awaiting review/commit in the JS
repository. Phase 3 consolidated timer handling on the engine script timer; old
timer-only phases (health interval, level-up wreck reset, pause timing) were
folded into it.

## Standalone context (read first)
Workspace layout:
- Repository root: `/home/howie/Development/Vulkan-Game-Engine`
  (`library/` is the shared engine; `scriptInvaders/` is this game).
- Target: `scriptInvaders/data/scripts/runstate.as` (the `CRunState`
  class in the `(main)` script group, 2219 lines).
- Reference (read-only except Phase 14, explicitly requested by Howard):
  `/home/howie/Development/javajcript-webgl-game-engine/invaders/source/state/runstate.js`
  (the JavaScript `RunState`, 2650 lines). Its last logic change was
  `1a7acac` (camera edge brake); `39595ad` renamed levels to runs.
  Never edit the reference repository in any other phase.
- Other files involved:
  - `scriptInvaders/data/scripts/run/game_defs.as` (shared constants)
  - `scriptInvaders/data/scripts/run/ai_data.as`, `health_character.as`,
    `pest01.as`, `pest00.as`, `wreck00.as`, `boss00.as`, `boss00_ai.as`,
    `levelscripts.as`, `playership.as`
  - `scriptInvaders/data/scripts/state.as`, `state_defs.as`, `menu.as`,
    `startupstate.as`, `shared_utilities.as`
  - `scriptInvaders/data/objects/camera.lst`,
    `data/objects/strategy/run/`, `data/objects/2d/objectDataList/`,
    `data/objects/2d/run/`, `data/sound/gameSound.lst`
  - `library/script/scriptmanager.*`, `library/script/scriptscriptmanager.cpp`
    (only for the synchronous cross-group call in Phase 2)
  - `scriptInvaders/AGENTS.md` and `library/AGENTS.md`
- Prior plan: `scriptInvaders/runstate_parity_plan.md` compared the old
  `level1state.js`. Its phases 1, 3, 4 and parts of 2 and 5 are already in
  the current tree. This plan covers what remains against the current
  `runstate.js`, including additional mismatches found now. Where a phase
  repeats an old phase, the details below supersede the old wording.
- Build:
  `cmake --build /home/howie/Development/Vulkan-Game-Engine/scriptInvaders/build`
- Smoke test from `scriptInvaders/`:
  `env -u WAYLAND_DISPLAY timeout 8s xvfb-run -a -s '-screen 0 1600x900x24' build/source/scriptInvaders`
  Expect timeout exit 124 with no script/runtime error. Full play tests as
  noted per phase.
- Scripts are loaded at runtime, so a script change only needs the game run;
  C++/library changes (Phase 2) need the build.

## Clarification on the reported missing functions
In the current working tree, both functions are present:
- `HandleMusicChange()` is at `data/scripts/runstate.as:491` and called from
  `update()` at line 900.
- `HandleEnemySpawn()` is at `data/scripts/runstate.as:1114` and called from
  `update()` at line 883.
Both were added in commit `1fec6cc` ("C++ merge of invaders game project").
If your editor showed them missing, it was a stale copy/branch. They do
still differ from the JavaScript `handleMusicChange()` (line 1523) and
`handleEnemySpawn()` (line 1650/1670 area), so Phase 4 below covers their
behavior/order, after the Phase 1 rename gives them the JS names.

## Decisions from Howard's answers to open questions
Resolved:
1. **Naming:** Rename to JS `run*`/camelCase naming (Phase 1).
   Assumption for Phase 1: rename the run-state methods/functions and
   fields (`mPlayerLevel` -> `mPlayerRun`, `mHudLevelFont` -> `mHudRunFont`,
   etc.) to JS camelCase names, and rename the `level*` state data/camera/
   HUD/object/sound/constant names to `run*` (see Phase 1 file list).
   Port-only glue outside runstate.as and `(run)` helper functions keep
   their existing port style unless Howard asks for a full-project rename.
2. **Deferred `Spawn`:** Make health-character and Pest01 swarm creation
   synchronous like JS (Phase 2; includes a small library call binding).
3. **Event messaging:** Option A — keep `EGE_*` event messaging only where
   the matching JavaScript script dispatches the same event, fix
   duplicate/grouping issues, and document that event-driven reactions can
   land one frame later than JS direct state calls. Other state (boss
   vulnerability, enemy collision scoring, etc.) is queried or handled
   synchronously through `(run)` helpers.
4. **`gameReady`/menu gating:** Keep the current port implementation (no
   `mGameReady`, no `MenuMgr.allow(false/true)`); the always-present game
   start menu and synchronous restart cover the not-ready window. Add Phase
   16 to update JS `invaders/source/state/runstate.js` to remove
   `gameReady` and match the port. Rewarded-ad blocking via the ad/menu flow
   is also no longer needed and is dropped from JS.
5. **Restart fade timing:** Go with the recommendation: match JS fade
   timing, removing the extra `Hold(250)` black pause (Phase 11).
6. **Fire tail:** Port the JS `PlayerShip_FireTailAnim` script and add its
   strategy entry (Phase 13).
7. **Touch/ads/GOD_MODE:** Keep them out of scope per existing port
   decisions; keep the `mGodMode` developer switch as-is.

No open questions remain. Overall direction from Howard: the JavaScript
game code base is where development starts and the C++/AngelScript port
should stay similar so logic is easy to port; mismatches are fixed in `(run)`
or in JS as appropriate. For `gameReady` specifically, the port's current
no-`gameReady` implementation is kept and the JS state is updated to match
in Phase 14.

## Goal
Bring the shared desktop gameplay logic, ordering, timing, naming, and
state updates of `runstate.as` in line with `runstate.js`, except where the
port's implementation is deliberately kept (for `gameReady`, Phase 14
updates JS to match the port). Overall direction: the JavaScript game code
base is where development starts and the C++/AngelScript port stays similar
so logic is easy to port; mismatches are fixed on the appropriate side.
Each phase is focused enough for Howard to review, play test, and commit
separately. Do not commit yourself; Howard commits each phase (and commits
the JS change in its own repository for Phase 14).

## Constraints from AGENTS.md / existing port decisions
- Never commit; never delete/install anything without asking first.
- Ask before implementing; this plan is the approval step.
- Keep the existing `(main)`/`(run)`/`(menu)` script groups and the
  port's engine adaptations.
- No ads/portal code, no mobile/touch code. `mGodMode` is the existing
  developer switch (JS `GOD_MODE` is also still present and false).
- Health-character and Pest01 swarm creation become synchronous in Phase 2;
  no `Spawn` deferral remains for those two helpers.
- Cross-group score/state messages use `DispatchEvent` (resolved decision
  3: Option A). Events dispatched from `(run)` scripts are delivered
  through the frame event queue, so some reactions are one frame behind
  direct JS state calls; this plan fixes duplicate/incorrect events and
  score grouping without adding a new event API, and documents the
  one-frame reaction timing in AGENTS notes.
- Every phase ends with build, Xvfb smoke test, focused verification, and
  Howard's review/commit. Update the AGENTS notes touched by behavior in the
  same phase; never make a doc-only phase.

## Current findings from the comparison (with decisions applied)

### 1. Naming and state/data names (Phase 1)
Current `runstate.as` uses PascalCase methods (`HandleEnemySpawn`,
`HandleMusicChange`, `UpdateHudProgress`, `SetShield`, `ApplyRewards`,
`ApplyBattleTime`, etc.), `mPlayerLevel`, `mHudLevelFont`, node names
`level_background`/`level_frame`/`level_font`/`level_progress_bar`, camera
`levelCamera`, sound `level_up`, object names `level_frame`/`level_background`/
`level_font`/`level_progress_frame`/`level_progress_solid`, control file
`levelprogressbar.ctrl`, HUD strings `Level 1`/`Level N`, and constants
`MINI_BOSS_00_LEVEL_THRESHOLD`, `MINI_BOSS_01_LEVEL_THRESHOLD`,
`PEST_LEVEL_THRESHOLD`, `PEST_BATTLE_SPAWN_LEVEL`. JS uses camelCase methods
and `run*` names (`playerRun`, `hudRunFont`, `run_font`,
`run_progress_bar`, `runCamera`, `run_background`, `run_frame`, `run_up`,
`run_progress_frame`, `run_progress_solid`, `Run 1`/`Run N`,
`MINI_BOSS_*_RUN_THRESHOLD`, `PEST_RUN_THRESHOLD`,
`PEST_BATTLE_SPAWN_RUN`).

### 2. Synchronous health/swarm creation (Phase 2)
- `runstate.as` calls `Spawn("Run_SpawnPest01Swarm", "(run)")` (1155) and
  `Spawn("Run_TrySpawnHealthCharacter", "(run)")` (1213); those helpers run
  next frame instead of creating nodes in the same frame before strategy
  updates as JS does.
- Health spawn helper dispatches `EGE_HEALTH_SPAWNED`; runstate disables
  `mHealthSpawnTimerEnabled` on the event (565-568). JS disables
  `healthSpawnTimer` immediately in `handleEnemySpawn()` after success
  (1815).
- Need a synchronous cross-group call (Phase 2): add `ScriptMgr` bindings
  for a pooled-context call into another group (both helpers finish without
  `Suspend`), or equivalent callback slots, and use them from runstate.
  `Run_TrySpawnHealthCharacter` can return `bool` success so runstate
  disables the timer immediately; retire `EGE_HEALTH_SPAWNED` (no other
  listeners).

### 3. Update loop order and the two named functions (Phase 4)
`runstate.js` `update()` (2173-2397) runs in this order while gameplay is
not paused and `gameReady`:
1. execute easing X/Y/camera easing
2. compute `easingVal` (time-scaled) and apply camera soft-limit brake
3. `handleBossScreenLock()` (may zero `easingVal`)
4. `handleEnemySpawn()`
5. Rapid Fire shot creation
6. `handleTrainSpawn(easingVal)`
7. `handleCloudMovement()`
8. `handleRadarMovement(easingVal)`
9. `handleMusicChange()`
10. slow-heal timer
11. boost bar drain/recharge
12. shield bar drain/recharge
13. move cameras (run/forground/buildings/back/front) and wrap backgrounds
14. reset buildings camera at ±wrap and position wrap-around camera
15. stop vertical movement at screen edges
16. move ship, clamp ship X, wrap player strategy/cameras
17. update strategies (along with menu updates)

Current `runstate.as` (`update()` 849-932 and `UpdatePlayer()` 938-1105)
instead:
- calls `HandleEnemySpawn()` before easings/brake/boss lock
- runs boost/shield bar logic and the manual fire-tail animation before
  `HandleBossScreenLock()`
- runs strategy updates before `MoveClouds()`, `HandleTrain()`, ram timer
  updates, `HandleMusicChange()`, Rapid Fire and slow-heal
- runs `HandleRadar()` at the end of `UpdatePlayer()` after player wrap

Effects: Rapid Fire and train activation created after the strategy update
wait a frame to become active; spawn timing relative to boss lock/easings
differs; ram/cooldown timers are updated after collision callbacks; music,
slow-heal, boost/shield and camera order differ.

`HandleEnemySpawn()` details still differing from JS:
- Function exists, but its call point/order is wrong (above).
- Pest timer is manual `float + bool enabled` instead of JS `Timer`; level-2
  threshold rerolls the interval instead of reusing the initial random
  interval (same range, minor).
- Pest01 last-member death currently dispatches `EGE_PEST_KILLED` in
  `run/pest01.as:105`, which resets the shared Pest timer in `handleEvent` at
  runstate.as:569-575; then `HandleEnemySpawn()` sees `mSwarmActive &&
  CountPest01()==0` and resets it again. JS only resets via the swarm-gone
  check (1672-1677); pest01 kills only score (1899-1908). This also changes
  in Phase 2 when swarm spawn is synchronous.
- `SpawnMiniBoss()`/`SpawnBoss()` are split helpers vs JS inline +
  `startBossMusic()`; `SpawnBoss()` has no early "already active" guard and
  inlines music start.
- Health free-building check uses `gAIData.buildings` / `IsBuildingTargeted`
  in `(run)` (wreck/boss targets only); health itself does not target a
  building (only one can exist because the timer disables on spawn), so it
  is equivalent in practice but differs in structure.
- `HandleEnemySpawn()` computes one `elapsed` and subtracts manual timers;
  JS `Timer.expired()` accumulates real elapsed time since its last call.
  Keep manual accumulation for timers checked in `else if` branches (or
  advance explicitly) so skipped checks do not lose time.

`HandleMusicChange()` details still differing from JS:
- Function exists, but runs after strategy updates instead of before
  slow-heal/boost/shield/camera moves.
- It subtracts elapsed during `mBossBattleActive`, whereas JS short-circuits
  `if(!bossBattleActive && musicTimer.expired(true))` so the timer does not
  advance during a boss battle; JS `endBossMusic()` resets it anyway, so the
  visible result is usually the same, but align the check order.
- It resolves `SoundMgr.getSound("(music)", GetRotationMusic())` each time
  vs JS storing sound objects in `musicAry`; functionally equivalent given
  the port's sound bindings. `mMusicTimer` is paused implicitly by the
  `!menuActive` update skip; JS pauses it via `pauseGameTimers()`.

### 4. Boost and shield bar state (Phase 5)
- `runstate.as:965-1008` has an unlimited-boost hide branch now, allows
  `mUnlimitedBoost` in `HandleBoostActivation()` (819-831), and
  `HandleBoostRelease()` has the `!mBossBrake` guard.
- Still uses booleans `mBoostButtonDown`/`mShieldButtonDown` and skips
  recharge/hide when the bar is already full (`!IsBarMax(...)` guards).
  JS uses `boostButtonPress`/`shieldButtonPress` with
  `EAP_UP`/`EAP_IDLE`, runs the recharge branch when the button is up even
  if the bar is max so it hides a bar left visible by a quick press/release,
  then sets `EAP_IDLE` at full. Currently a quick boost/shield press can
  leave its bar visible at full.

### 5. Progress/level-up and spawn intervals (Phase 3)
- `UpdateHudProgress()` (`runstate.as:1439-1486`) unconditionally sets
  `mWreck00SpawnTimer = mWreck00SpawnInterval` at line 1482 after the
  level-5/10/20/40 checks. JS only calls `wreck00SpawnTimer.reset(newInterval)`
  inside those branches when the interval is above the threshold (1504-1514);
  other level-ups do not reset the wreck spawn timer.
- `mPlayerLevel += int(value)` truncates float values vs JS `playerRun +=
  value`; all current score values are integral, but keep numeric value for
  parity.
- Health spawn timer has no stored per-run interval. `ResetLevelState()`
  sets `mHealthSpawnTimer = 0; enabled=false` (301-302), and
  `UpdateHudProgress()` (1451-1455), pickup (1828-1829) and shot
  (1887-1888) reroll `RandomArbitrary(20000,60000)`. JS creates one
  `Timer(randomInt(20000,60000))` in `initMiscObjects()` (416-417) and
  `reset()` on level-3 threshold (1500-1501), pickup (750) and shot (950)
  reuses that interval.
- Pest level threshold rerolls instead of `Timer.reset()` preserving the
  initial interval (handled in Phase 3).

### 6. Wreck / building-save scoring and building-destroyed detection (Phases 7-8)
- `run/wreck00.as` `Wreck00Ship_Die()` (135-143) dispatches
  `EGE_ENEMY_KILLED` for the base kill value and then `EGE_BUILDING_SAVED`
  if shaking a building. `runstate.as` handles them separately (540-558):
  first `UpdateHudProgress(base)` then heal + `UpdateHudProgress(2)`. JS
  `wreck00Hit()` (605-627) computes `buildingSaveBonus()` first (heal),
  then calls `updateHudProgress((WRECK00_SHIP_HIT_VALUE*2)+bonus)` once.
  The two-call split changes when the bar-max check/level-up happens.
  Passive wrecks (frame 0) never call buildingSaveBonus in JS; guard that.
- Building destroyed: AS `Building_Die` (`run/levelscripts.as` ~160-195)
  calls `RemoveBuildingData()` at the start of falling (so `gAIData.buildings`
  no longer contains it) and at the end dispatches
  `EGE_BUILDING_DESTROYED` with `gAIData.buildings.length()`. `runstate.as`
  checks `event.getCode() == 0` (562-563). With two buildings falling and
  one finishing first, code can be 0 while the other still falls, opening
  game over early. JS only sets `toBeDeleted` after reaching the bottom
  (runscripts.js Building_Die) and the state checks all building nodes have
  `toBeDeleted` (runstate.js 1277-1292). Fix the event payload/tracking.

### 7. Battle-time train frame; clouds; pause timing (Phase 3 and Phases 9-10)
- `SetStrategyFrame()` (`runstate.as:2089-2102`) loops active nodes only,
  so `ApplyBattleTime()` skips inactive `_train_` after a reload. JS
  `setBattleTime()` (1018-1043) sets the train's `train` node frame directly
  even when inactive (line 1035), so the next spawned train uses it.
- `InitLevel()` always calls `InitClouds()` (252), and
  `ReleaseLevelHandles()` clears cloud arrays (335-336). JS initializes clouds
  only in the constructor (219-232) and keeps positions/scales/rotations/
  speeds across restarts. Cloud init/update use float `RandomArbitrary` for
  pixel position and integer scale vs JS `randomInt`; `MoveClouds()`
  hardcodes 640 instead of `settings.deviceRes_half.w` / constants.
  `CLOUD_MIN_Y= -150`, `CLOUD_MAX_Y = 300`, `MAX_CLOUDS = 8` are hardcoded
  vs named JS constants.
- AS skips the whole gameplay update while a menu is active, so
  `mSlowHealTimer` (913-930), `mRamClock` (897) and `mBossRamTimer` (898)
  stop during menus. JS `pauseGameTimers()`/`resumeGameTimers()`
  (1363-1386) pauses only music/wreck/mini-boss/train/health/wreck-max/pest
  timers; `slowHealTimer` (2251-2260) and `playerShip.collisionTimer` /
  per-sprite `ramTime` using `performance.now()` keep wall time through
  menus. Also `mRamClock`/`mBossRamTimer` update after strategy updates so
  collision checks see the previous frame's value.

### 8. Menus, input reset, restart guard, restart/fade flow (Phase 11)
- No duplicate-restart guard: `EGE_RESTART` at runstate.as:615-619 spawns
  `Run_RestartFade` every time. JS `restartPicked` (317, 1190, 1217-1225)
  allows only the first pick per game-over menu.
- No held-input reset on menu open: JS `EME_MENU_TRANS_IN` BEGIN
  (1128-1147) clears `shootHeld`, releases shield button and
  `setShield(false)` (and touch flag), pauses timers/loops. AS only reacts
  to `menuActive != mMenuWasActive` for sound (853-877). Add equivalent
  reset when a menu begins/becomes active.
- Missing `ActionMgr.resetLastUsedDevice()` in `init()` and `RestartGame()`
  (JS `actionManager.clearLastDeviceUsed()` constructor 194 and restartGame
  548; AS has it only on game over at 597).
- Menu crossfades: AS menuActive change unconditionally crossfades music;
  JS checks `soundMusicEnabled` (and `asnd.isPaused()` on TRANS_IN) and only
  crossfades back for game_start/pause/settings/key_bindings menus
  (1122-1187). The game-over handler (601-603) plus the next update's
  menuActive change can trigger a duplicate crossfade; check `isPaused()`
  and match the JS conditions/menu list.
- No `gameReady` equivalent: resolved decision 4 keeps the port's current
  implementation (no `mGameReady`/menu gating; the game start menu and
  synchronous restart cover it) and Phase 14 updates JS `runstate.js` to
  match.
- Restart/fade flow: AS `Run_RestartFade()` (2187-2205) fades out 500 ms,
  runs cleanup + `RestartGame()`, holds 250 ms black, then fades in 500 ms;
  `RestartGame()` transitions game over and game start menus immediately
  (2008-2009). Decision 5: remove the extra `Hold(250)` and match JS timing:
  fade out, on `ESE_FADE_OUT_COMPLETE` close game over and call
  `restartGame()`, after load prepare fade in with `ESE_GAME_RELOAD`; on
  `ESE_FADE_IN_START` `displayGameStartMenu()` sets menu messages (desktop
  default path, no ads) and transitions `game_start_tree` (477-558,
  1104-1120, 1234-1246).
- `startBossMusic()` in JS (1547-1554) has an early return when already
  active; AS `SpawnBoss()` sets the flag/plays sound inline without guard.
  Inline helper split is a naming/detail difference.

### 9. Render / transform differences (Phase 12)
- `render()` (`runstate.as:2125-2172`) always renders (no `gameReady` guard,
  kept per resolved decision 4; Phase 14 removes the JS guard too); it
  renders `_buildingsback_` and `_buildingsfront_` again with
  `wrapAroundCamera` (2137-2138) while JS only wrap-renders buildings,
  forground and the active train (2431-2437).
- Radar render loops `mRadarCamAry` whose order swaps on wrap (2160-2166);
  JS always renders `radarCamera1` then `radarCamera2` (2454-2461). Use the
  fixed camera1/camera2 order or preserve order separately. The design-space
  `Device.setViewport(0,0,1280,66)` is an agreed engine adaptation (JS uses
  pixel viewport via raw GL); keep it.
- Wrap thresholds `-4900/5000` and `-4500/4500` are hardcoded; JS uses
  `BUILDINGS_WRAP_RENDER_MIN/MAX` and `ENEMY_WRAP_RENDER_DIST` constants.
- `transform()` (`runstate.as:2107-2119`) always transforms (no `gameReady`
  guard, kept per decision 4; Phase 14 removes the JS guard too); JS
  transforms menus then cameras then strategies (2402-2417), AS does camera,
  strategies, then menus. Align the order if safe.

### 10. Fire tail animation (Phase 13)
- JS stores `fireTailScript = prepareScript('fireTailAnim')` and toggles its
  `pause` flag; `PlayerShip_FireTailAnim` lives in JS
  `playershipscripts.js:26-55` and is listed in playerShip.strategy on
  `player_fire_tail`. The port's data/strategy and `run/playership.as` do
  not have that script; `runstate.as` manually cycles frames in
  `UpdatePlayer()` (1011-1020), with `mFireTailTime` starting at 0, so the
  first update advances immediately instead of JS PlayAnim's first
  1/24 s delay. Decision 6: port the script and strategy entry.

### 11. Collision/event delegation details (fold into relevant phases)
- `HandleCollision()` (1707-1951) matches JS damage values/order mostly, but
  delegates much of the hit/death logic to `(run)` scripts (`run/wreck00.as`,
  `run/pest00.as`, `run/pest01.as`, `run/boss00.as`, `run/health_character.as`).
  `EGE_*` score/state events are delivered through the event queue, so score
  updates/death effects can land a frame later than JS's direct state calls;
  per resolved decision 3 (Option A), keep event messaging, fix
  duplicate/grouping issues, and document this in AGENTS notes.
- Boss vulnerability is read directly through `Boss00_IsVulnerable` (as JS
  reads `bossSprite.vulnerable`); the `EGE_BOSS_VULNERABLE` event and
  `mBossVulnerable` mirror were removed. `SetBossVulnerable` in
  `run/boss00_ai.as` only sets the state.
- Mini-boss hit count uses `>=` on the running map vs JS `==` on sprite
  `hitCount`; likely equivalent, tidy if touching.
- Health pickup adds an extra `else mHealthBar.setVisible(true)` (1837-1838)
  not in JS; `DestroyHealthCharacter()` destroys all health/help nodes vs JS
  recycling the hit node + `'help'`.
- Death sets `mPlayerDead` and blocks all input; JS gates movement/fire/
  boost/shield presses by ship collision enable while still processing
  shoot/shield releases. Match if not risky.

### Out of scope / already accepted differences
- Rewarded ads are out of scope for the port (`startAd`,
  `rewardedAdCallbacks`, `ESE_GAME_AD_FINISHED`, `restart_game_with_ad`,
  `game_over_ad_tree`, ad messages, `platform.hasRewardedAds()`). After
  Phase 14 this ad support was also removed from the JS library, index.html,
  and game (menus, state events, startup hooks, platform ad APIs), followed
  by all CrazyGames/YouTube Playables integration (platform.init/loading/
  gameplay/score/audio/pause hooks, portal saves, SDK script comments,
  soundManager platform mute, Invaders score/setYTGameScore), so both engines
  are free of ads and portal SDK code.
- Mobile touch callbacks and touch state (`onLeftTouch`, `onLeftTouchEnd`,
  `onRightTouch`, `onRightTouchEnd`, touch shield/hold fields).
- Portal score/lifecycle (`setYTGameScore`, `platform.gameplayStart/Stop`,
  `platform.loadingStop`, portal mute/audio hooks); also removed from the JS
  games in the post-Phase-14 cleanup.
- `eventManager.setGameplayMouse()` (port cursor rule handled by
  `CMenuMgr::update()`).
- Port engine adaptations: design-space radar viewport, `trainCamera` in
  camera transform list, `CameraMgr.reset()` resetting all cameras (JS
  re-inits a subset), and event-based cross-group messaging (resolved
  decision 3: keep events and document one-frame reaction latency).

## Phases

### Phase 1 — Naming alignment: run*/camelCase and data renames
**Scope:** Finding #1 / resolved decision 1.
**Changes:**
- In `data/scripts/runstate.as`: rename methods/functions to JS camelCase
  names matching `runstate.js` and port helpers in camelCase:
  `initLevel`, `resetLevelState`, `releaseLevelHandles`, `initClouds`,
  `initPlayerShip`, `initHud`, `initMusic`, `resetMusicChannel`,
  `handleMusicChange`, `getRotationMusic`, `isBarMin`, `isBarMax`,
  `setShield`, `getActionPress`, `handleShipMovement`, `easeToCruiseSpeed`,
  `startCameraEasing`, `firePlayerShot`, `handleBoostActivation`,
  `handleBoostRelease`, `updatePlayer`, `handleEnemySpawn`,
  `handleBossScreenLock`, `startBossBrake`, `endBossScreenLock`,
  `wrapCameraIfPast`, `handleRadarMovement`, `handleCloudMovement`,
  `handleTrainSpawn`, `updateHudProgress`, `damagePlayer`,
  `playerHitEffect`, `canCollide`, `countPests`, `countPest01`,
  `isMiniBossActive`, `spawnMiniBoss`, `spawnBoss`, `startBossMusic`,
  `endBossMusic`, `incMiniBossHit`, `collisionCallBack` (rename
  `HandleCollision` to JS `collisionCallBack`), `destroyHealthCharacter`,
  `restartGame`, `setupRewards` (rename `ApplyRewards`),
  `setBattleTime` (rename `ApplyBattleTime`), `setStrategyFrame`,
  `transform`, `render`; rename top-level glue `Run_CollisionCallback` ->
  `runCollisionCallback`, `Run_RestartFade` -> `runRestartFade`,
  `LoadRunAssets` -> `loadRunAssets` and update callers
  (`startupstate.as`, `Spawn` strings, `SetCollisionSignal`).
- Rename state members/identifiers: `mPlayerLevel` -> `mPlayerRun`,
  `mHudLevelFont` -> `mHudRunFont`, comments/text `Level 1`/`Level N` ->
  `Run 1`/`Run N`; field names remain camelCase with existing `m` private
  prefix (final review can adjust if Howard wants no prefix).
- Rename `run/game_defs.as` constants:
  `MINI_BOSS_01_LEVEL_THRESHOLD` -> `MINI_BOSS_01_RUN_THRESHOLD`,
  `MINI_BOSS_00_LEVEL_THRESHOLD` -> `MINI_BOSS_00_RUN_THRESHOLD`,
  `PEST_BATTLE_SPAWN_LEVEL` -> `PEST_BATTLE_SPAWN_RUN`,
  `PEST_LEVEL_THRESHOLD` -> `PEST_RUN_THRESHOLD`; update all references
  (runstate and scripts).
- Rename data names to JS `run*`:
  - `data/objects/camera.lst`: `levelCamera` -> `runCamera`.
  - `data/objects/strategy/run/playerShip.strategy`:
    `defaultCamera="runCamera"`.
  - `data/objects/strategy/run/upper_hud.strategy` and `run.loader`:
    `level_background` -> `run_background`, `level_frame` -> `run_frame`,
    `level_font` -> `run_font`, `level_progress_bar` ->
    `run_progress_bar`; font string `Level 1` -> `Run 1`; filePath
    `levelprogressbar.ctrl` -> `runprogressbar.ctrl`.
  - `data/objects/2d/objectDataList/runDataList.lst` and
    `runSpriteSheetDataList.lst`: object names `level_frame`,
    `level_background`, `level_font`, `level_progress_frame`,
    `level_progress_solid` -> `run_frame`, `run_background`, `run_font`,
    `run_progress_frame`, `run_progress_solid`.
  - `data/objects/2d/run/levelprogressbar.ctrl` -> `runprogressbar.ctrl`
    (file rename; confirm exact filename during review) and its sprite
    object names to `run_progress_frame`/`run_progress_solid`.
  - `data/sound/gameSound.lst`: `level_up` -> `run_up`; script plays
    `"run_up"`.
  - Update any other references found by grep for `levelCamera`,
    `level_background`, `level_frame`, `level_font`, `level_progress`,
    `level_up`, `levelprogressbar`, and threshold constants; update
    comments/docs/AGENTS references where they describe run names.
- Do not rename unrelated building/menu "level" wording or `(run)` helper
  functions unless Howard asks for a broader rename.
**Testing:** Build (C++ unaffected except lib if any, scripts runtime);
Xvfb smoke; verify all assets load without unknown camera/node/sound/object
errors; HUD shows `Run 1` and run-up sound plays on level-up; play movement/
radar/pause/restart; grep confirms no stale `level*` state/asset references.
**Review/commit:** Howard reviews, tests, commits Phase 1.

### Phase 2 — Synchronous health-character and Pest01 swarm creation
**Scope:** Finding #2 / resolved decision 2.
**Changes:**
- Add a small library API for a synchronous cross-group call from script:
  in `library/script/scriptmanager.*` add `void call(const std::string & group,
  const std::string & funcName)` (or expose existing `getPtrToFunc` + `call`
  via a new `CScriptMgr` method), and register it in
  `library/script/scriptscriptmanager.cpp` as `ScriptMgr.call(group, funcName)`;
  add `bool callBool(group, funcName)` (or a callback slot equivalent) for
  the health spawn success result. It runs on a pooled context with
  `CScriptMgr::call`, throws if the target suspends/fails, and is
  main-thread only. Update `library/AGENTS.md` script bindings list and
  `scriptInvaders/AGENTS.md` (remove the accepted one-frame `Spawn`
  deferral note for these two helpers).
- In `run/health_character.as`: change `Run_TrySpawnHealthCharacter()` to
  return `bool` (`true` when help/health nodes were created and positioned);
  keep `InitAIData()` if needed; play spawn sound as now; remove
  `EGE_HEALTH_SPAWNED` dispatch.
- In `runstate.as` `handleEnemySpawn()` health branch: call
  `ScriptMgr.callBool("(run)", "Run_TrySpawnHealthCharacter")` synchronously;
  on `true` disable the health spawn timer immediately (matching JS
  `healthSpawnTimer.disable()`); otherwise leave timer expired to retry next
  frame. Remove the `EGE_HEALTH_SPAWNED` event handler branch and constant
  from `run/game_defs.as` (no other listeners; confirm in review before
  deleting).
- In `runstate.as` pest01 branch: replace
  `Spawn("Run_SpawnPest01Swarm", "(run)")` with synchronous
  `ScriptMgr.call("(run)", "Run_SpawnPest01Swarm")`; keep
  `mSwarmActive = true` set in the same call as JS `spawnSwarm()`. Ensure
  the helper still initializes `gAIData` if needed and creates all six
  members before strategy updates this frame.
- Keep `Run_RegisterAndLoadAI` spawned as before; it runs before gameplay
  updates while the start menu is active. Verify both helper functions never
  `Suspend` (they just create nodes and return).
**Testing:** Build library/game; Xvfb smoke; with timers forced/observed,
verify health character and help marker appear on the same frame timer
expires and timer is disabled immediately (no duplicate spawn); health
retries next frame when no free building; Pest01 swarm members and group
appear on the same frame Pest timer expires and are updated/rendered that
frame; restart still clears AI data/groups; no script errors.
**Review/commit:** Howard reviews, tests, commits Phase 2.

### Phase 3 — Use the engine script timer and remove manual timing
**Scope:** Replace manual timer fields/accumulators and the duplicate
`CGameTimer` script class with the engine script timer (`CTimer` in
`library/script/scripttimer.cpp` / `library/utilities/timer.*`). This folds
the old timer-only phases (health spawn interval, level-up wreck timer
reset, pause timer semantics) into one migration so later phases use normal
Timer calls like JavaScript `runstate.js`.
**Changes:**
- Bring `CTimer`/`scripttimer.cpp` to JavaScript `Timer` parity:
  - Use `HighResTimer.getTime()` wall-clock milliseconds with accumulated
    elapsed time (`lastTime`, `expiredTime`, `timeInterval`, `isPaused`,
    `disabled`, `disableValue`) so skipped `expired()` calls catch up, as JS
    `Timer` does with `performance.now()`; current absolute-deadline
    behavior is not enough.
  - Support `Timer(interval, startExpired)`, `pause()`, `resume()`,
    `reset(interval = null)`, `set(interval)`, `setExpired()`,
    `expired(resetOnExpire = false, disableOnExpire = false)`,
    `disable(bool = true)`, `getElapsedTime()`, `setDisableValue(bool)`,
    and interval/disabled accessors matching JS (`timeInterval`,
    `disabled`, etc.; keep existing names/aliases where needed).
  - Register the full API in `scripttimer.cpp` (and update
    `library/AGENTS.md`); keep the existing non-copyable value-type
    behavior. If JS naming is desired, expose it as `Timer` (or keep
    `CTimer` with JS API) consistent with Phase 1 naming review.
- Remove the unused duplicate `CGameTimer` class from
  `data/scripts/shared_utilities.as` (no current callers; name the exact
  section for deletion in review).
- Replace every manual Timer equivalent in `runstate.as` with `CTimer`
  instances matching `runstate.js`, and delete the manual timer fields and
  parallel flags/interval variables:
  - `musicTimer` (`CTimer(300000)`), reset/reused as JS does.
  - `wreck00SpawnTimer` (`CTimer(2500)`) and remove
    `mWreck00SpawnInterval`; use timer interval getter/setter
    (`timeInterval`) for level 5/10/20/40 checks and `reset(newInterval)`.
  - `wreck00MaxTimer` (`CTimer(20000)`); check `expired(true)` inside the
    wreck-spawn branch like JS.
  - `miniBossSpawnTimer` (`CTimer(randomInt(30000,130000))`, disabled
    initially); remove `mMiniBossSpawnInterval` and
    `mMiniBossSpawnTimerEnabled`; use `disable()`/`reset()` and
    `expired(false,true)`.
  - `train.timer` (`CTimer(randomInt(10000,25000))`, disabled while a
    train is active; reset with new random interval when it leaves).
  - `healthSpawnTimer` (`CTimer(randomInt(20000,60000))`, disabled until
    run 3); remove `mHealthSpawnTimerEnabled`; level-3 threshold/pickup/
    shot call `reset()` (keeps the initial interval), spawn success calls
    `disable()` (Phase 2 `ScriptMgr.callBool`), `expired(false,false)`
    retries while no free building.
  - `pestSpawnTimer` (`CTimer(randomInt(20000,50000))`, disabled until
    run 2); remove `mPestSpawnTimerEnabled`; `reset()` at level 2 keeps the
    initial interval, `reset(randomInt(...))` on expiry/pest00 death/swarm
    gone, `expired(true)` checks as JS.
  - `slowHealTimer` (`CTimer(2000)`, disabled until reward feature 3);
    enable/reset via `reset(2000)`; use `expired(true)` when active and
    keep it wall-clock across menus as JS does.
  - `collisionTimer` (`CTimer(1000, true)` shared for mini-boss/boss ram,
    replacing `mBossRamTimer`; `expired(true)` on collision, reset on
    `initPlayerShip` as JS).
  - Replace per-enemy ram `mRamClock` manual accumulation with
    `HighResTimer.getTime()` timestamps stored in `mRamTimes` (`now -
    ramTime > cooldown` matching JS `performance.now()`); remove
    `mRamClock`.
  - Keep manual elapsed arithmetic only where JS itself uses it (e.g.,
    `rapidFireTime`; fire-tail anim is Phase 13; easing is `CEasing`).
- Add `pauseGameTimers()`/`resumeGameTimers()` matching JS `pause()`/
  `resume()` on the seven timers (music, wreck, mini-boss, train, health,
  wreck-max, pest); slow-heal and the collision timer stay unpaused through
  menus. Wire menu open/close to these calls (or keep update skip only for
  gameplay as appropriate) so wall-clock behavior matches JS.
- Update later phase descriptions where they mention manual counters:
  use these Timer instances/APIs; Phase 6 keeps only the pest kill/event
  logic changes, and timer interval/reset behavior is handled here.
- Update `library/AGENTS.md` and `scriptInvaders/AGENTS.md` timer notes.
**Testing:** Build (library/game); Xvfb smoke; play/test each timer:
wreck/pest/mini-boss/health/train/music/wreck-max/slow-heal/collision/ram
timing, pause/resume across menus (seven paused timers stop; slow-heal and
collision keep wall time), disable/retry behavior for health when no free
building, reset preserving/replacing intervals at thresholds, restart
resets all timers to JS initial values, and no stale manual timer fields
remain. Temporary debug prints allowed, removed before review.
**Review/commit:** Howard reviews, tests, commits Phase 3.

### Phase 4 — Update loop order and handleEnemySpawn/handleMusicChange alignment
**Scope:** Finding #3; uses Phase 1 names and Phase 2 sync calls.
**Changes in `data/scripts/runstate.as`:**
- Restructure `update()`/`updatePlayer()` (helpers as needed so code stays
  readable) to match JS order exactly while `!menuActive`:
  execute easings -> camera brake -> `handleBossScreenLock()` (zero
  `easingVal` if locked) -> `handleEnemySpawn()` -> Rapid Fire shot ->
  `handleTrainSpawn(easingVal)` -> `handleCloudMovement()` ->
  `handleRadarMovement(easingVal)` -> `handleMusicChange()` -> slow-heal
  update -> boost bar -> shield bar -> camera moves/wraps -> buildings
  camera reset and wrap-around camera -> vertical edge stop -> ship move/
  clamp -> player wrap -> strategy updates.
- Keep fire-tail manual update only until Phase 13 ports its script; do not
  change boost/shield logic yet (Phase 5) or render (Phase 12).
- `handleEnemySpawn()`: keep one entry point at JS position; retain the
  JS `if (wreck expired) ... else if (mini-boss expired) ... else if (health
  expired) ...` behavior; ensure manual timers still advance correctly now
  that call order changed (they are CTimer wall-clock timers from Phase 3).
  Do not fix pest event details (Phase 6).
- `handleMusicChange()`: only check `musicTimer.expired(true)` when
  `!mBossBattleActive` (matching JS short-circuit; reset handled by Timer),
  keep sound lookup/play; run at JS position before slow-heal/boost/shield/
  camera moves.
- Confirm both functions called once per gameplay frame and Rapid Fire/
  train nodes created before strategy updates.
- Update `AGENTS.md` if update order/spawn/music notes mention it.
**Testing:** Build; Xvfb smoke; play test Rapid Fire shot visibility/
timing, train spawn activation, enemy spawn while moving/boss lock, music/
slow-heal timing, no duplicate/missed updates. Temporary debug prints
allowed but remove before review.
**Review/commit:** Howard reviews, play tests, commits Phase 4.

### Phase 5 — Boost and shield bar state machine
**Scope:** Finding #4 only (old parity #2 remaining).
**Changes in `runstate.as`:**
- Replace boolean-only button state with explicit press states or equivalent
  booleans that reproduce JS `EAP_UP`/`EAP_IDLE` semantics:
  - Boost: while not unlimited, drain while `boostSpeed ==
    NGameDefs::PLAYER_SHIP_BOOST_SPEED` and bar not min; at min set
    `waitForFullBoostCharge`, stop boost, ease cruise. Otherwise when boost
    button is up (`EAP_UP`), recharge `elapsed * 1.5`, and when bar reaches
    max hide the bar and mark idle. Do not guard the recharge branch with
    `!isMax` so a visibly full bar is hidden/cleared. Unlimited boost: never
    drains; hide bar when button released/up; activation still shows bar and
    works with `handleBoostActivation()` condition `unlimitedBoost ||
    !waitForFullBoostCharge || boostBar.isMaxValue()`.
  - Shield: while shield on, drain by elapsed; at min set
    `waitForFullShieldCharge = !shieldOverdrive` and `setShield(false)`.
    Otherwise when shield button is up (`EAP_UP`), recharge by elapsed *
    `SHIELD_RECHARGE_SPEED` * overdrive scale; at max hide bar and mark
    idle. Do not guard with `!isMax`. Shield release handler must reset
    state and `setShield(false)`; keep boss-brake/collision mask behavior.
- Reset boost/shield button state consistently in init/restart/reset paths.
- Update AGENTS boost/shield notes if behavior changes.
**Testing:** Build/smoke; quick press/release boost at full hides bar;
drain to min then release recharges/hides at max; same shield test; shield
full drain lockout and overdrive bypass; unlimited boost reward/god mode;
boss brake boost release guard; no script errors.
**Review/commit:** Howard reviews, tests, commits Phase 5.

### Phase 6 — Pest kill/timer event semantics
**Scope:** Finding #3/#5 pest parts / old parity #4 refinement.
**Changes:**
- In `run/pest01.as` `Pest01Ship_Die()`: for non-last and last members,
  dispatch score-only `EGE_ENEMY_KILLED` with score = member value +
  swarm bonus if remaining == 0; do not dispatch `EGE_PEST_KILLED` for
  pest01. Let `handleEnemySpawn()`'s `swarmActive && countPest01()==0`
  reset the shared Pest timer once, as JS does. Use synchronous swarm spawn
  from Phase 2.
- In `run/pest00.as`/runstate: keep `EGE_PEST_KILLED` for pest00 only
  (score + timer reset), or call a clear score+reset event; verify no
  duplicate reset from any other path. Update `game_defs.as` comments.
- Ensure `handleEnemySpawn()` Pest timer checks still respect the
  `CTimer` disabled/expired state, boss/mini-boss spawn gating,
  `PEST_BATTLE_SPAWN_RUN`, pest streak, count, and synchronous
  `Run_SpawnPest01Swarm`.
- Update `AGENTS.md` event notes (`EGE_PEST_KILLED` usage).
**Testing:** Build/smoke; kill pest00 resets timer once; kill individual
pest01 members does not reset timer; kill last member resets once when
swarm-gone check runs (same frame appropriately); score and swarm bonus
correct; restart clears state.
**Review/commit:** Howard reviews, tests, commits Phase 6.

### Phase 7 — Wreck/building-save score grouping
**Scope:** Finding #6 score part (old parity #12).
**Changes (implemented):**
- Handle wreck00 hit counting, death and scoring in the run state's
  collision callback, as the JavaScript game does, not in the wreck00
  script:
  - `run/wreck00.as` `Wreck00Ship_Hit()` only plays the hit effect/hides
    the shot; `Wreck00Ship_Die()` only handles the fall and cleanup.
  - `runstate.as` `collisionCallBack()` calls `wreck00Hit()` for player
    shots and rams; it counts per-wreck hits by node id (like the
    mini-boss counters), kills passive (frame 0) in one hit for
    `WRECK00_SHIP_HIT_VALUE`, and kills aggressive (frame 1) on
    `WRECK00_SHIP_HIT_COUNT` for `WRECK00_SHIP_HIT_VALUE * 2` plus
    `BUILDING_SAVE_BONUS`.
  - `buildingSaveBonus()` mirrors JS: only when the wreck is shaking a
    building, heal the player if the health bar is not max (inc
    `BUILDING_SAVE_HEAL`, hide if max) and return the bonus; score/heal
    happen directly, with one combined `updateHudProgress()` call per
    wreck death.
  - `Wreck00_IsShaking( int nodeId )` in `(run)` exposes the AI's shaking
    state to `buildingSaveBonus()` through a new
    `ScriptMgr.callBool( group, funcName, int )` overload.
  - Remove `EGE_BUILDING_SAVED`.
  - `collisionCallBack()` follows the JS branch order and player collision
    disable/re-enable pattern, splits the mini-boss branches with `==` hit
    counting, and drops the extra `setVisible(true)` on health pickup.
  - Move Pest00/Pest01/Boss collision handling into `collisionCallBack()`
    as in JS (superseding Phase 6's event-based pest score delivery):
    - Pest00: shot branch calls `Pest00_ApplyShotHit` for the spin/hit
      count, disables/prepares die at the threshold, scores
      `PEST00_SHIP_HIT_VALUE` and resets `mPestSpawnTimer` directly.
    - Pest01: `pest01Killed()` calls `Pest01_Killed` (disturb swarm/remove
      member), disables/prepares die, and scores member + swarm bonus if
      `countPest01() == 0`, matching JS.
    - Boss: shot branch checks `Boss00_IsVulnerable`, calls
      `Boss00_ApplyShotHit` for hit bar/interrupt/health, and kills/scores
      when health is depleted; `Boss00Ship_Hit` is only the hit effect.
    - Pest00/Pest01 now use `Wreck00Ship_Hit` like JS; removed
      `EGE_ENEMY_KILLED` and `EGE_PEST_KILLED` and their handlers.
- Update AGENTS and library notes for the helper call and score handling.
**Testing:** Build/smoke; passive kill +1; aggressive kill +2; aggressive
kill while shaking a building with damaged health heals +10 and scores +4
once; health full still scores +4 without heal; progress bar crossing max
levels up once at combined score; no double heal/bonus.
**Review/commit:** Howard reviews, tests, commits Phase 7.

### Phase 8 — Building destroyed/game-over timing
**Scope:** Finding #6 building-destroyed part (new).
**Changes (implemented):**
- Keep `RemoveBuildingData()` at the start of `Building_Die()` so falling
  buildings stay out of the AI/health building lists, and added
  `gBuildingsFallingCount` in `ai_data.as` (cleared in `ClearAIData()`) for
  buildings currently falling.
- `Building_Die()` increments the falling count at fall start and, at the
  bottom, destroys the node, decrements it, and dispatches
  `EGE_BUILDING_DESTROYED` with payload
  `int(gAIData.buildings.length()) + gBuildingsFallingCount` — the number of
  standing plus still-falling buildings. The run state opens the game over
  menu only when that payload is 0, so every building must finish falling
  and multiple simultaneous falls don't trigger early.
- Verify `EGE_BUILDING_DESTROYED` dispatch only once per building at bottom;
  game over menu opens once; multiple simultaneous falls don't trigger early.
- Audit `(run)` script `DispatchEvent` calls: only the functions that match
  JS dispatch (`Building_Die`, `Boss00Ship_Die`, `PlayerShip_Die`). Removed
  `SetBossVulnerable`'s `EGE_BOSS_VULNERABLE` event and the
  `mBossVulnerable` mirror; `handleBossScreenLock()` calls
  `Boss00_IsVulnerable` directly.
- Update AGENTS notes for the falling count and game-over payload.
**Testing:** Build/smoke; use debug or play to destroy two buildings near
simultaneously (or instrument) and verify game over only after both finish
falling; single last building still triggers normally; later restart works.
**Review/commit:** Howard reviews, tests, commits Phase 8.

### Phase 9 — Battle-time train frame
**Scope:** Finding #7 train part (old parity #8).
**Changes (implemented) in `runstate.as`:**
- `setupRewards()` reads both the reward and `battle_time_btn_lst` menu
  selections and calls `setBattleTime( battleTimeIndex )`, matching JS.
- `setBattleTime( int index = 0 )` takes the index argument and keeps
  applying `setStrategyFrame` to active world strategies and HUD colors;
  it sets the train node's frame directly via
  `StrategyMgr.getStrategy("_train_").getNode("train").getSprite().setFrame(index)`
  even while inactive, exactly like JS's direct `get('train').setFrame(index)`.
- No extra train state or `handleTrainSpawn()` frame logic is needed.
**Testing:** Build/smoke; restart into each battle time, wait for train
spawn (or temporary debug timer) and verify train texture frame matches
chosen day/night/dawn along with world/HUD; repeat restarts.
**Review/commit:** Howard reviews, tests, commits Phase 9.

### Phase 10 — Clouds across restart and cloud randomness/constants
**Scope:** Finding #7 clouds part (old parity #9 + minor cloud init parity).
**Changes (implemented):**
- Call `initClouds()` only on the initial setup (`initLevel(false)`), not
  reload; `releaseLevelHandles()` keeps `mClouds`/`mCloudSpeed` and
  `destroy()` clears them. The background strategy isn't deleted on restart,
  so cloud handles stay valid.
- Added `MAX_CLOUDS`, `CLOUD_MIN_Y`, and `CLOUD_MAX_Y` to `NGameDefs`.
- Match JS cloud randomization: `RandomArbitrary` for speed, `RandInt` for
  X (`-640..640`), Y (`CLOUD_MIN_Y..CLOUD_MAX_Y`), scale (`2..4`), and the
  `RandInt(0, 1)` rotation flip. `handleCloudMovement()` uses
  `Settings.getDeviceSizeHalf().w` and recomputes the sprite width after
  rescaling for the respawn X, matching JS.
**Testing:** Build/smoke; record cloud pos/scale/rotation/speed, restart,
verify clouds persist and continue moving; initial load still randomizes;
duration across restarts no crash; cloud spawn/flip distribution sane.
**Review/commit:** Howard reviews, tests, commits Phase 10.

### Phase 11 — Menu transition/input reset, restart guard, last device, fade/start-menu flow
**Scope:** Finding #8 (old parity #10 + new menu/restart/fade items;
includes resolved decision 5 where applicable).
**Changes (implemented):**
- Add `mRestartPicked` (initial false; reset on `ESE_SHOW_GAME_OVER_MENU`):
  in `EGE_RESTART`, ignore duplicates and only start `runRestartFade` the
  first time; the next game over shows the menu again with the flag reset.
- On menu open (`menuActive` false->true in `update()`, matching the JS
  pause transition reset), reset `mShootHeld`, `mShieldButtonPress = EAP_UP`,
  and `setShield(false)`; retain `mMenuWasActive` timer/looping behavior.
  Covers pause menu, game over menu, and focus-loss pause.
- Track the showing menu name through the new `CMenu.getName()` binding for
  the close crossfade check.
- Add `ActionMgr.resetLastUsedDevice()` in `init()` and `restartGame()`,
  keeping the existing game-over call.
- Match JS menu crossfade conditions: on menu open only crossfade if
  `Settings.getSoundMusicEnabled()` and ambient `LOOP_Synthetic_Humanity`
  `isPaused()`; on close only when `soundEnabled && soundMusicEnabled` and
  the closed menu is `game_start_menu`, `pause_menu`, `settings_menu`, or
  `key_bindings_menu`. Avoids the duplicate game-over crossfade.
- Do not add `mGameReady` or `MenuMgr.allow(false/true)` gating (resolved
  decision 4); keep the existing focus-loss check without a ready flag.
  Phase 14 updates JS `runstate.js` to remove its `gameReady` dependence.
- Align restart/fade flow (decision 5): remove extra `Hold(250)` from
  `runRestartFade`; after the 500 ms fade out, transition the game over menu
  out, clean up `(run)` AI, call `restartGame()`; at fade-in start call
  `displayGameStartMenu()` (default text via `createFontString(0)` and
  `game_start_tree` transition) then fade in 500 ms. Remove menu transitions
  from `restartGame()`; keep the strategy pre-update so the world draws
  behind the start menu.
- Add `startBossMusic()` helper with `mBossBattleActive` early return and call
  it from `spawnBoss()`; update AGENTS and library binding notes.
**Testing:** Build/smoke; hold fire/shield then lose focus/open pause menu
and release keys; resume verifies no stuck firing/shield; double-click
restart Ok during fade only restarts once; restart flow menus/fade timing
visually correct (no extra black hold), start menu messages/button active
by default; menu music crossfades once; game over/start/focus paths all
work; restart clears state on next game over.
**Review/commit:** Howard reviews, tests, commits Phase 11.

### Phase 12 — Wrap-pass render list, radar order, render/transform order
**Scope:** Finding #9 (old parity #11 + new render items).
**Changes (implemented):**
- Remove `_buildingsback_` and `_buildingsfront_` wrap renders in
  `render()`; match JS wrap pass: `_buildings_`, `_forground_` (with
  `forgroundCamera`), and active `_train_` (with `trainCamera`) only.
- Added `NGameDefs::BUILDINGS_WRAP_RENDER_MIN/MAX = -4900/5000` and use them
  and existing `ENEMY_WRAP_RENDER_DIST` in the render checks and wrap-around
  camera placement.
- Render radar cameras in fixed `radarCamera1` then `radarCamera2` order
  (matching JS), even though `radarCamAry` swaps for placement; keep the
  design-space viewport engine adaptation and no `gameReady` guard.
- The run state's member initializers acquire the strategies (including the
  background strategy), camera references (including radar and train),
  player/HUD references, radar list, and cached action ids like the JS
  constructor. `init()` calls `initClouds()` once to place the clouds at
  random using `mBackgroundStrategy`, then `initLevel()`, `initMusic()`, and
  `resetLevelState()`; `initLevel()` rebuilds `radarCamAry` after a restart
  clears it.
- Align `transform()` order to JS: `MenuMgr.transform()`,
  `CameraMgr.transform()`, then strategies.
- Updated AGENTS render/transform notes.
**Testing:** Build/smoke; fly to both wrap edges/marker; verify buildings/
parallax/forground/train/player/enemies/radar draw without seams/flashes
and same wrap behavior; radar strip aligned at 1280x720 and resized windows;
menus still correct.
**Review/commit:** Howard reviews, tests, commits Phase 12.

### Phase 13 — Fire tail script parity
**Scope:** Finding #10 / resolved decision 6, plus the Phase 12 wrap-around
camera constant follow-up.
**Changes (implemented):**
- Ported JS `PlayerShip_FireTailAnim` (playershipscripts.js:26-55) into
  `data/scripts/run/playership.as` as the coroutine function
  `PlayerShip_FireTailAnim(CSprite &sprite)`: it wraps `PlayAnim` at 24 fps,
  looping. The port has no script-object `pause` property; the state
  toggles the tail's visibility and JS pause flag together everywhere, so
  the coroutine calls `anim.execute()` only while `sprite.isVisible()` and
  otherwise suspends without advancing the animation.
- Added `<script fireTailAnim="PlayerShip_FireTailAnim"/>` to
  `data/objects/strategy/run/playerShip.strategy` under `player_fire_tail`
  (matching JS data); `playership.as` is already in the `(run)` group's
  script list, so no load registration change was needed.
- In `runstate.as`, `initPlayerShip()` prepares the script with
  `mFireTailSprite.prepare("fireTailAnim")`. Removed the manual
  `mFireTailFrame`/`mFireTailTime`/`mFireTailPaused` fields, their
  `resetLevelState()` resets, their pause toggles, and the manual animation
  block in the player update; the existing visibility toggles remain.
- Also replaced the hardcoded `-4500`/`4500` wrap-around camera thresholds
  in `updatePlayer()` with `NGameDefs::ENEMY_WRAP_RENDER_DIST` from Phase 12.
- Updated AGENTS notes.
**Testing:** Build/smoke; hold movement each direction, verify tail shows
same 24 fps animation with no immediate frame jump or pause/reset glitches;
release stops/hides; death hides and pauses; restart resets; no script
errors.
**Review/commit:** Howard reviews, tests, commits Phase 13.

### Phase 14 — Update JS runstate.js to remove `gameReady` (match port)
**Scope:** Resolved decision 4. **Explicit request from Howard:** this phase
edits the JavaScript reference repository
`/home/howie/Development/javajcript-webgl-game-engine/invaders/source/state/runstate.js`
(normally read-only per AGENTS rules; confirm Howard applies/commits it or
authorizes the edit). Goal: make JS match the port's current
no-`gameReady` implementation, because `gameReady` was a holdover from
before the game-start menu existed and the port does not need it.
**Changes (implemented in JS `runstate.js` and JS `AGENTS.md`):**
- Removed `this.gameReady` field and all assignments/checks (constructor,
  `restartGame()`, event forwarding, menu-transition resume check,
  focus-loss pause, gameplay input, `update()`, `transform()`, `render()`,
  touch callback). Rewarded-ad support was then removed entirely from the JS
  library (the platform wrapper and ad/GameMonetize APIs and docs),
  `invaders/index.html` (GameMonetize SDK block), and game (ad callbacks/
  events/action, `startAd`, ad game-over tree/menu/background, GameMonetize
  startup hooks). `game_over_tree` and `game_over_menu` are now the only
  game-over menu/tree; `setupRewards()` always applies the selected reward
  and `displayGameStartMenu()` always shows the default message.
- Removed all CrazyGames and YouTube Playables integration from the JS repo:
  `library/system/platform.js` was deleted and `showPageMessage()` moved to
  `library/utilities/genfunc.js` (`genFunc.showPageMessage()`);
  `library/utilities/localstorage.js` uses `window.localStorage` directly;
  `library/sound/soundmanager.js` dropped `setPlatformMuted()`/`platformMuted`;
  all three games' `game.js` use a synchronous `try`/`catch` init and call
  `genFunc.showPageMessage()` on failure; `startupstate.js` lost the portal mute/
  audio/pause/game-ready hooks; Invaders dropped `setYTGameScore()` and
  `sendScore()` calls; templates dropped `loadingStart/Stop`,
  `gameplayStart/Stop`, `gameplayActive`, saved `gameplayStart/Stop` event
  branches and index.html SDK comments; docs updated.
- `handleEvent()` continues to pass every event to `menuManager`, matching
  the port's C++ menu manager (always forwarded). Raw Escape/Toggle must
  still open the default pause tree when no menu is active; the requested
  `menuManager.active || GenericEvent` condition would have blocked that.
- `restartGame()` no longer clears `playerShip` before the async load: old
  refs stay valid for `transform()`/`render()` until the `.then()` swap. The
  game-over tree stays active through the async reload (the fade-out-complete
  handler no longer closes it); when the load completes, `restartGame()`
  closes the game-over tree and opens the game start menu before preparing
  the fade in; `displayGameStartMenu()` was removed from the
  `ESE_FADE_IN_START` `ESE_GAME_RELOAD` branch to avoid closing it again.
- `EME_MENU_TRANS_OUT` END resume check is now `!menuManager.getActiveTree()`;
  keeping the game-over tree active until reload and opening the start menu
  in the same `.then()` prevents resuming gameplay/timers behind the fade.
- Focus loss opens pause when `!menuManager.active`; gameplay input is always
  handled (menu checks inside gate actions); update/transform/render run
  unconditionally as in the port.
- Updated JS `invaders/AGENTS.md`, `library/AGENTS.md`,
  `gameTemplate/AGENTS.md` and `gameTemplateSimple/AGENTS.md` notes (mouse,
  touch/input, page-message-only platform helper, browser localStorage,
  playtesting debug anchor, menu trees, rewards, file count).
**Testing:** Headless Chrome (`--headless=new` with SwiftShader) verified:
Invaders initial game-start menu closes with Enter; Escape opens/closes pause
menu; focus-loss opens pause; game-over -> async reload -> game start menu
keeps a menu active throughout with no null `playerShip`/strategy frames and
no JS errors; `gameTemplate` title screen and `gameTemplateSimple` pause
screen load and render with no errors; WebGL-unavailable path shows the page
message; eslint and `webpack --mode development` pass in all three games.
**Review/commit:** Howard reviews the JS repo change, tests, and commits it
in the JS repository.

## Suggested follow-ups (optional / ask before doing)
- Keep constants in `NGameDefs` for all magic numbers moved from JS
  (`CLOUD_MIN_Y/MAX_Y`, `MAX_CLOUDS`, `RADAR_SCALE`, reward feature IDs,
  etc.) so future comparisons are easier.
- Consider a small phase to mirror remaining collision details
  (`DestroyHealthCharacter` individual recycle/destroy, health-character
  `targetBuilding` release) if play tests show differences.
- Document in AGENTS that cross-group `EGE_*` events add up to one frame of
  latency where JS uses direct state calls, so future ports don't re-report
  them as bugs (resolved decision 3).

## Open questions
All resolved:
1. Naming -> rename to JS `run*`/camelCase naming (Phase 1).
2. Deferred `Spawn` -> make health/Pest01 swarm creation synchronous like JS
   (Phase 2).
3. Event messaging -> Option A: keep `EGE_*` events only where the matching
   JavaScript script dispatches them, fix duplicate/grouping issues,
   document one-frame reaction latency.
4. `gameReady`/menu gating -> keep the current port implementation with no
   `mGameReady` flag and no `MenuMgr.allow(false/true)` gating: the game
   start menu is always present and the port's restart is synchronous, so
   `gameReady` was only needed when there was no game start menu. Phase 14
   updates JavaScript `invaders/source/state/runstate.js` to match this
   implementation (remove `gameReady` there; rewarded-ad blocking via the
   ad/menu flow is no longer needed and is dropped too).
5. Restart fade timing -> match JS, remove `Hold(250)` (Phase 11).
6. Fire tail -> port JS `PlayerShip_FireTailAnim` script + strategy entry
   (Phase 13).
7. Touch/ads/GOD_MODE -> confirmed out of scope; `mGodMode` stays.

No open questions remain.

## Relationship to previous plan
`runstate_parity_plan.md` remains as history. Completed there: camera soft
brake/edge bounds (#1), wreck max timer (#3), pest01 non-final kill reset
(#4 partial), plus parts of boost/shield/unlimited (#2 partial) and enemy
spawn move (#5 partial). This plan's phases supersede old phases 2, 4, 5
with current line/context updates and add naming alignment, synchronous
spawn, the script-timer migration (Phase 3), building-destroyed timing, fire
tail parity, menu/fade details, and Phase 14 to update JS `runstate.js` to
remove `gameReady`.
