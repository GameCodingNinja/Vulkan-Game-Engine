# Plan: Match Invaders Run State Logic to the JavaScript Reference

## Standalone context (read this first)
This plan is self-contained so it can be started from a fresh session.

Workspace layout:
- Repository root: `/home/howie/Development/Vulkan-Game-Engine`
  (the library lives in `library/`; Invaders lives in `invaders/`).
- Target file: `invaders/data/objects/scripts/runstate.as`, the `CRunState`
  AngelScript class in the `(main)` script group.
- Reference file (read-only):
  `/home/howie/Development/javajcript-webgl-game-engine/invaders/source/state/level1state.js`
  (`Level1State` in the JavaScript Invaders game). Never edit reference
  repositories.
- Other Invaders files used by this plan:
  - `invaders/data/objects/scripts/run/game_defs.as` (shared gameplay values)
  - `invaders/data/objects/scripts/run/shared_utilities.as` (Random helpers)
  - `invaders/data/objects/scripts/run/enemy_shared.as` (`IsBuildingTargeted`, etc.)
  - `invaders/data/objects/scripts/run/wreck00.as` (wreck00 hit/die scripts)
  - `invaders/data/objects/scripts/run/pest00.as`,
    `invaders/data/objects/scripts/run/pest01.as`,
    `invaders/data/objects/scripts/run/pest01_leaves.as` (Pest hit/die scripts)
  - `invaders/data/objects/scripts/run/health_character.as` (health spawn/hit)
  - `invaders/data/objects/scripts/run/boss00.as`, `boss00_ai.as` (boss hit/die)
  - `invaders/data/objects/scripts/run/levelscripts.as` (building die)
  - `invaders/data/objects/scripts/game.as`,
    `invaders/data/objects/scripts/main.as` (frame/event loop)
  - `invaders/source/game/game.cpp` (host PollEvents/GameLoop order)
  - `invaders/data/objects/scripts/game.as` and `main.as`:
    each frame does `handleEvents()`, `update()`, `transform()`,
    `beginFrame()/render()/endFrame()`. `CScriptMgr::update()` executes spawned
    scripts before the main context resumes next frame.
  - `invaders/AGENTS.md` and `library/AGENTS.md`: project rules and engine
    conventions. Read `library/AGENTS.md` before editing; rules include: never
    commit (Howard commits each phase), ask before deleting/installing, update
    AGENTS notes in the same phase as the behavior change, keep file/function
    header style, and do not port platform-only JS features.
- Build:
  ```bash
  cmake --build /home/howie/Development/Vulkan-Game-Engine/invaders/build
  ```
  (If the build directory differs, use the existing Invaders build tree that
  produces `source/invaders`.)
- Quick smoke test from `invaders/`:
  ```bash
  env -u WAYLAND_DISPLAY timeout 8s xvfb-run -a -s '-screen 0 1600x900x24' \
    <path-to>/source/invaders
  ```
  Expected exit is timeout (`124`) with no script/runtime error. Start the game
  in a play test by pressing Return on the game start menu.
- AngelScript model in this port:
  - `runstate.as` is in the `(main)` group. Enemy/pest/health AI behavior and
    helper classes (`Run_TrySpawnHealthCharacter`, `Run_SpawnPest01Swarm`,
    `AI_Pest01_Group`, `gBuildingYOffset`) are in the `(run)` group. Cross-group
    calls from `runstate.as` use the global `Spawn("FunctionName", "(run)")`;
    those functions run at the start of the next frame before state update.
  - `CStrategy` active head nodes are in `m_activeVec`; newly created loader
    nodes sit in `m_activateVec` until the strategy's first `update()`.
  - `CCamera::getPos().x` is the negated world X position of the camera center
    (camera matrix translates by `m_pos`). `CCamera::incPos(x)` stores
    `CObject::incPos(-x)`: positive `x` moves the camera right (increases
    center X / decreases `getPos().x`). Screen X of a world point is
    `worldX - cameraCenterX = worldX + camera.getPos().x`.
  - `CEasing::init(start, end, seconds, curve, a, b, resetCurrent)`; the 7th
    bool argument is available in the script binding.
  - JS uses `Timer` objects with `performance.now()` wall-clock elapsed time,
    `pause()`/`resume()`, `disable()`, `reset(interval = null)`, and
    `expired(resetOnExpire = false, disableOnExpire = false)`. The AngelScript
    port uses manual float countdowns and `m*Enabled` booleans; many are only
    advanced while `!MenuMgr.isActive()`.
  - Events dispatched with `DispatchEvent(type, code)` go through
    `CEventQueue`; they are delivered through `PollEvents()` / `ActionMgr`
    before the next state update. Enemy/score/building events from scripts can
    therefore take effect one frame later than direct state code in JS.
  - The JS reference contains rewarded-ad, mobile-touch, `GOD_MODE`, and
    platform-lifecycle code. These are intentionally out of scope per
    `invaders_port_plan.md` (desktop only, no portal/ads/touch); do not port
    them.

## Goal
Fix the 13 shared desktop gameplay logic differences found by comparing
`invaders/data/objects/scripts/runstate.as` with `level1state.js`. Each
inconsistency gets its own phase so Howard can review, play test, and commit
one focused change at a time. Preserve existing public interfaces and the
port's script-group architecture. Do not commit; Howard commits each phase.

## Global decisions and constraints
- Match the current JS reference behavior for shared gameplay rules, even
  where the Vulkan port previously copied an older JS version.
- All 13 phases are required. Do not combine two inconsistencies in one phase.
  If a later phase naturally touches code moved by an earlier phase, adapt to
  the current code rather than reverting the earlier phase.
- Keep the existing `Spawn(...)` cross-group calls for health and Pest01 swarm
  creation. Their one-frame deferred creation is an accepted module-boundary
  difference; no new engine script API is needed for this plan.
- Event ordering/delivery through `CEventQueue` is retained where the port uses
  it, except where the phase explicitly changes event payloads/score grouping.
- Do not make doc-only phases. Fold AGENTS notes for changed behavior into the
  phase that changes it.
- Every phase ends with a build, an Xvfb smoke test, focused play testing (or
  deterministic debug instrumentation where gameplay timing is hard to observe),
  and Howard's review. Howard commits before the next phase starts.
- No deletions, installations, or unrelated edits without asking Howard.
- Platform-only JS code remains excluded: rewarded ads and `game_over_ad_tree`,
  mobile touch callbacks/touch shield state, `GOD_MODE`, `setYTGameScore`,
  `platform.gameplayStart/Stop`, `platform.loadingStop`, and
  `eventManager.setGameplayMouse()` (cursor handling lives in `CMenuMgr`).

## Current state and the 13 inconsistencies
The port is functional and Phases 1–11 of the original port plan are
committed. Recent fixes in `c8f440f` added `buildingsCamera`/`wrapAroundCamera`
to the camera transform list and fixed train scroll speed to use `easingVal`.
The following 13 shared gameplay differences remain:

1. **Camera edge handling / ship bounds.** `runstate.as` uses the old
   `dir > halfSize.w - CAMERA_EASING_OFFSET` + `CAMERA_EASING_DIVISOR` edge
   stop; it has no JS soft-limit camera brake; it clamps the ship only while
   `mBossScreenLock` is true; vertical edge easing takes 0.25 s instead of JS's
   immediate reset. JS: constants at `level1state.js` lines 53-58, brake in
   `update()` lines 2191-2217, Y edge reset line 2357, ship clamp lines
   2365-2372.
2. **Boost/shield state and unlimited boost.** `HandleBoostActivation()` lacks
   JS's `unlimitedBoost` bypass (`level1state.js` 1435-1450); AS
   `HandleBoostRelease()` lacks the `!bossBrake` guard (`1423-1431`). AS
   `UpdatePlayer()` boost/shield recharge branches skip hiding bars when
   already full (`952-978`) and has no unlimited-boost hide branch; JS
   `2262-2313` handles `EAP_UP`/`EAP_IDLE` and hides bars at max/unlimited.
3. **Wreck max-count timer.** AS `mWreck00MaxTimer -= elapsed` only inside the
   wreck-spawn block (`1155-1174`) subtracts one frame per spawn instead of JS
   `wreck00MaxTimer.expired(true)`'s elapsed interval (`1720-1732`).
4. **Pest01 kills reset shared Pest spawn timer.** AS `handleEvent()` resets
   `mPestSpawnTimer` on every `EGE_PEST_KILLED` (`549-555`); both pest00 and
   pest01 dispatch that event (`pest00.as` 68, `pest01.as` 101). JS resets only
   on pest00 death (`816-819`) and when the swarm is gone (`1675-1677`), not in
   `pest01Killed()` (`1899-1908`).
5. **Enemy spawn scheduling/order.** JS `handleEnemySpawn()` runs near the top
   of `update()` (`2238-2240`) before camera/ship movement and player wrap,
   with `if (wreck expired) ... else if (mini-boss expired) ... else if (health
   expired) ...` (`1720-1815`). AS runs pest/mini-boss/wreck at the end of
   `UpdatePlayer()` (`1098-1175`) and health in `update()` (`876-882`), after
   movement/wrap, with independent `if`s; health/swarm creation is deferred
   through `Spawn` (`880-881`, `1142`).
6. **Level-up resets wreck spawn timer.** AS `UpdateHudProgress()` always sets
   `mWreck00SpawnTimer = mWreck00SpawnInterval` (`1446`); JS resets it only
   when speed thresholds at levels 5/10/20/40 change the interval
   (`1504-1514`).
7. **Health spawn interval semantics.** AS rerolls `mHealthSpawnTimer` with
   `RandomArbitrary(20000, 60000)` on every level threshold/pickup/shot
   (`1417`, `1791`, `1850`). JS creates one random 20–60 s Timer
   (`416-417`) and `reset()` keeps that interval (`750`, `950`, `1501`).
8. **Battle-time train frame.** AS `SetStrategyFrame()` iterates active nodes
   only (`2052-2060`); after restart `_train_` is inactive, so `ApplyBattleTime()`
   (`2016-2025`) skips it. JS directly sets the template node frame
   (`level1state.js` `1035`: `strategyManager.get('_train_').get('train').get().setFrame(index)`).
9. **Clouds reset on restart.** AS `InitLevel()` always calls `InitClouds()`
   (`246`, `371`) and `ReleaseLevelHandles()` clears cloud arrays; JS creates
   clouds only in the constructor (`219-232`) and keeps them across restarts.
10. **Menu/focus/game-over input reset and duplicate restart guard.** JS resets
    `shootHeld`, shield button state, and calls `setShield(false)` on the
    game-start/pause menu transition (`level1state.js` 1128-1147) and guards
    duplicate game-over restart picks with `restartPicked` (`317`, `1190`,
    `1217-1225`). AS only branches on `MenuMgr.isActive()` for sound/crossfade
    (`834-856`) and spawns a new `Run_RestartFade` on every `EGE_RESTART`
    (`595-599`).
11. **Extra wrap-pass renders.** AS renders `_buildingsback_` and
    `_buildingsfront_` with `wrapAroundCamera` (`2099-2101`); JS wrap pass
    renders only `buildingsStrategy`, `forgroundStrategy`, and train
    (`level1state.js` 2431-2437).
12. **Split score updates for wreck/building save.** JS combines kill points
    and save bonus in one `updateHudProgress((WRECK00_SHIP_HIT_VALUE * 2) +
    saveBonus)` call (`620-625`). AS dispatches separate `EGE_ENEMY_KILLED`
    and `EGE_BUILDING_SAVED` events (`runstate.as` 520-538, `wreck00.as`
    138-142), each calling `UpdateHudProgress()`; because the bar-max check
    happens at the start of each call, level-up timing can differ.
13. **Pause timer semantics.** JS `pauseGameTimers()` pauses only seven timers
    (`level1state.js` 1364-1374); `slowHealTimer` and player ram cooldown
    (`playerShip.collisionTimer`) are not paused. AS freezes
    `mSlowHealTimer`, `mBossRamTimer`, and `mRamClock` whenever menus prevent
    update (`runstate.as` 872-873, 906-920).

## Phase 1 — Camera soft brake and ship edge bounds
**Scope:** Inconsistency #1 only.

Changes in `invaders/data/objects/scripts/runstate.as`:
- Replace the old edge-stop constants/block:
  - Remove `CAMERA_EASING_DIVISOR`; add constants matching JS:
    `CAMERA_EASING_SOFT_LIMIT = 400`,
    `CAMERA_EASING_BRAKE_DIST = 120`,
    `CAMERA_EASING_BRAKE_ACCEL = (CAMERA_EASING_SPEED * CAMERA_EASING_SPEED) /
    (2 * CAMERA_EASING_BRAKE_DIST)`, `PLAYER_SCREEN_EDGE = 90`.
  - In `UpdatePlayer()`, after `mEasingX/Y/CameraEasingX.execute()` and
    computing `easingVal = (mEasingX.getValue() + mCameraEasingX.getValue()) *
    HighResTimer.getTimeScale()`, apply JS's brake before any camera/ship
    movement:
    - `camEase = mCameraEasingX.getValue()`.
    - if nonzero: `shipScreenX = mShipSprite.getPos().x +
      CameraMgr.get("levelCamera").getPos().x` (or the already-fetched
      levelCamera; do not use transformed positions).
    - `distLeft = (camEase > 0) ? (CAMERA_EASING_SOFT_LIMIT + shipScreenX) :
      (CAMERA_EASING_SOFT_LIMIT - shipScreenX)`.
    - `absEase = abs(camEase)`.
    - if `distLeft < (absEase * absEase) / (2 *
      CAMERA_EASING_BRAKE_ACCEL)`: compute
      `brakeEase = sqrt(2 * CAMERA_EASING_BRAKE_ACCEL * max(distLeft,0))`
      (use a ternary/ClampValue; `MaxF` is in the `(run)` group, not accessible
      from `runstate.as`), then
      `easingVal += (((camEase > 0) ? brakeEase : -brakeEase) - camEase) *
      HighResTimer.getTimeScale()`.
  - Delete the old `if(mMoveDirX > MOVE_NULL) { const dir = ...; if(dir >
    halfSize.w - CAMERA_EASING_OFFSET) { ... CAMERA_EASING_DIVISOR ... } }`
    block (`1040-1056`). Keep `mMoveDirX` used by other logic/HandleShipMovement.
  - Keep the final `easingVal` (after `HandleBossScreenLock` may set it to 0)
    returned by `UpdatePlayer()`; the brake adjustment is part of the camera
    delta passed to `HandleTrain`, `HandleRadar`, and camera moves.
- Ship clamp:
  - Replace the boss-only clamp (`if(mBossScreenLock)`) with an always-on
    horizontal clamp after `mShipSprite.incPos(...)`:
    `shipScreenX = mShipSprite.getPos().x + levelCamera.getPos().x`;
    `shipLimitX = halfSize.w - (mBossScreenLock ? BOSS00_SCREEN_LOCK_EDGE :
    PLAYER_SCREEN_EDGE)`; clamp with `mShipSprite.incPos(shipLimitX -
    shipScreenX)` or the negative counterpart, matching JS 2365-2372.
- Vertical edge stop:
  - Change the Y edge stop init from `mEasingY.init(0,0,0.25,linear)` to
    `mEasingY.init(0,0,0,linear,0,0,true)` (instant reset/current zero) to
    match JS's `easingY.init(0,0,0,linear,true)` (`level1state.js` 2357).
- Check ordering with `HandleBossScreenLock`: the JS brake/edge math runs before
  `handleBossScreenLock()`; keep the current boss lock location unless moving
  only the brake math is needed. Ensure `easingVal` used by train/radar/cameras
  matches.

Testing:
- Build and smoke test.
- In gameplay, hold right/left with cruise and boost toward screen edges; verify
  the ship brakes smoothly at `PLAYER_SCREEN_EDGE` (90 px from screen edge) with
  no overshoot, jitter, or old `dir` stop; test both edges and boss screen lock
  (`BOSS00_SCREEN_LOCK_EDGE` while locked).
- At top/bottom screen movement edges, verify vertical motion stops instantly
  as JS does.
- Verify train/radar/camera still move smoothly with brake; no script errors.
- Update `invaders/AGENTS.md` notes for camera movement limits.
- Howard reviews, play tests, and commits Phase 1.

## Phase 2 — Boost/shield state machine and unlimited boost
**Scope:** Inconsistency #2 only.

Changes in `invaders/data/objects/scripts/runstate.as`:
- Match JS `handleBoostActivation()` (`level1state.js` 1435-1450):
  - Condition must allow `mUnlimitedBoost`:
    `if( mUnlimitedBoost || !mWaitForFullBoost || IsBarMax(mBoostBar) )`.
  - On activation set `mWaitForFullBoost=false`, `mBoostSpeed =
    NGameDefs::PLAYER_SHIP_BOOST_SPEED`, show boost bar, and
    `EaseToCruiseSpeed()` (as current).
- Match JS `handleBoostRelease()` (`1423-1431`):
  - Always clear `mBoostSpeed=0` and boost button state (`mBoostButtonDown=false`).
  - Only call `EaseToCruiseSpeed()` when `mLastMoveAction == EAP_DOWN` **and**
    `!mBossBrake`. Currently AS lacks `!mBossBrake`.
- Match JS boost bar update (`2262-2292`):
  - When `!mUnlimitedBoost`:
    - If boost speed equals `PLAYER_SHIP_BOOST_SPEED` and bar is not min:
      drain `mBoostBar -= elapsed`; at min set `mWaitForFullBoost=true`,
      `mBoostSpeed=0`, `EaseToCruiseSpeed()`.
    - Else if boost button is **up** (use explicit button state matching JS
      `boostButtonPress == EAP_UP`; do not rely on `!mBoostButtonDown` alone if
      `EAP_IDLE` needs distinct tracking): recharge `elapsed*1.5`; when max,
      hide `mBoostBar` and mark button state idle (`EAP_IDLE` equivalent).
      If bar starts at max while visible/up, this branch must still run and hide
      it (do not guard the branch with `!IsBarMax`).
  - When `mUnlimitedBoost`:
    - Never drain. If boost button is up, hide `mBoostBar` and mark idle.
    - Activation still shows bar when pressed and runs `EaseToCruiseSpeed`.
  - Use a clean representation for boost `EAP_UP`/`EAP_IDLE`/`EAP_DOWN` (for
    example `mBoostButtonPress` int/`EActionPress` or booleans that preserve
    the "just released" state) so repeated recharge/hide is not run every frame
    and stuck-visible bars are impossible. Reset in `InitPlayerShip`/
    `ResetLevelState` consistently with JS `boostButtonPress=EAP_UP`.
- Match JS shield bar update (`2295-2313`):
  - While `mShieldOn`: drain bar by `elapsed`; at min set
    `mWaitForFullShield = !mShieldOverdrive; SetShield(false);`.
  - Else if shield button is **up** (same explicit `EAP_UP`/`EAP_IDLE` state
    as JS `shieldButtonPress === EAP_UP`): recharge with `elapsed *
    SHIELD_RECHARGE_SPEED * (mShieldOverdrive ? SHIELD_OVERDRIVE_SCALE : 1)`;
    when bar reaches max, hide `mShieldBar` and mark shield button idle. This
    must work when the bar was already max when the shield button was released.
  - Do not guard the recharge branch with `!IsBarMax(mShieldBar)`.
  - Update `SetShield(bool)` to keep visibility/collision/mask behavior the
    same; ensure state reset in `InitPlayerShip`/`ResetLevelState`.
- Keep existing event handling for boost/shield up/down; verify release events
  during menu/dead still clear state as currently designed. Do not change
  unrelated input ordering.

Testing:
- Build and smoke test.
- Normal boost: hold, drain to min, release; verify boost ends, bar recharges
  and hides exactly at max; press/release quickly at full also hides bar.
- Shield: raise at full, release, verify bar hides at max; hold until empty,
  verify overdrive/non-overdrive lockout behavior; ensure shield collision mask
  toggling still works.
- Unlimited-boost reward: restart/select feature 1, verify boost works, boost
  bar shows while pressed and hides immediately after release, boost never
  drains, and shield bar behavior remains unchanged.
- Boss brake: trigger boss screen lock/brake, press/release boost during
  brake; verify release does not re-enable cruise acceleration/cancel brake.
- Update `invaders/AGENTS.md` boost/shield notes if behavior changed.
- Howard reviews, tests, and commits Phase 2.

## Phase 3 — Wreck maximum-count timer
**Scope:** Inconsistency #3 only.

Changes in `invaders/data/objects/scripts/runstate.as`:
- Current code at `UpdatePlayer()` `mWreck00SpawnTimer`/`mWreck00MaxTimer`
  (`1155-1174`): `mWreck00MaxTimer -= elapsed` only executes when
  `mWreck00SpawnTimer <= 0`.
- JS `wreck00MaxTimer = new Timer(1000 * 20)` and only calls
  `wreck00MaxTimer.expired(true)` inside the wreck-spawn branch
  (`level1state.js` 1720-1732). `Timer.expired` accumulates real elapsed time
  since the previous call, and pause/resume excludes menu time.
- Change AS to accumulate `mWreck00MaxTimer` over gameplay time independent of
  the wreck spawn check:
  - Simplest faithful approach: decrement `mWreck00MaxTimer` by `elapsed`
    every gameplay update (while `!menuActive`), not only inside the wreck
    spawn `if`. Because JS only checks it on a spawn tick, keep the check
    inside the wreck-spawn block:
    - When wreck spawn timer expires: reset spawn timer/interval as current;
      execute wreck spawn condition; then if `mWreck00MaxTimer <= 0`: reset
      `mWreck00MaxTimer = 20000`, and if `mWreck00Max < MAX_WRECK00`, increment
      `mWreck00Max++`. (Do not increment if `MAX_WRECK00` reached; JS still
      resets the expired timer via `expired(true)` before checking max.)
  - Ensure `mWreck00MaxTimer` isn't also decremented inside only the wreck
    spawn branch after moving.
  - If menu timing: AS paused menu update already stops decrement; keep that
    matching JS `wreck00MaxTimer.pause()/resume()`.

Testing:
- Build/smoke test.
- Instrument or debug-log `mWreck00Max` and `mWreck00MaxTimer`; run/verify over
  ~20s (or temporary accelerated debug test) that max rises from 6 at the
  expected ~8 wreck spawns (20s) and continues toward 30, not staying at 6.
- Verify wreck spawn timings still follow 2.5s base and level speed changes;
  `MAX_WRECK00` cap respected.
- Update AGENTS notes if timers/AGENTS mention wreck cap.
- Howard reviews, tests, and commits Phase 3.

## Phase 4 — Pest spawn timer resets
**Scope:** Inconsistency #4 only.

Changes:
- `runstate.as` `handleEvent()` `EGE_PEST_KILLED` branch (`549-555`): remove
  unconditional `mPestSpawnTimer = RandomArbitrary(...)` from the generic
  branch (it currently resets on every pest00 and pest01 kill).
- `pest00.as` `Pest00Ship_Die()` dispatches `EGE_PEST_KILLED` (line 68); keep
  score event and reset behavior for pest00 only.
- `pest01.as` `Pest01Ship_Die()` dispatches `EGE_PEST_KILLED` at lines 101-103
  with score including swarm bonus. Change pest01 kill path so it updates HUD
  score only and does **not** reset `mPestSpawnTimer`: use a score-only event
  path (e.g. `EGE_ENEMY_KILLED` or add a clearly named event/code if needed
  while keeping existing score semantics) or otherwise distinguish pest00 from
  pest01. Preserve event code score: `PEST01_SHIP_HIT_VALUE +
  (remaining == 0 ? PEST01_SWARM_BONUS : 0)`.
- Keep reset in `runstate.UpdatePlayer()` when `mSwarmActive &&
  (CountPest01() == 0)` (`1107-1110`), matching JS `level1state.js`
  1675-1677.
- Check other `EGE_PEST_KILLED` listeners/docs (mostly AGENTS mentions and
  event defs) and update comments/notes if event use changes.

Testing:
- Build/smoke test.
- Test pest00 kills: spawn timer resets after pest00 death.
- Spawn pest01 swarm, kill one/member and several: verify shared Pest spawn
  timer does not reset on individual kills; when last member dies, verify
  swarm-gone reset occurs once.
- Verify HUD score for pest01 member kills, last-member swarm bonus, and pest00
  kill unchanged.
- Update AGENTS notes for Pest event/reset behavior.
- Howard reviews, tests, and commits Phase 4.

## Phase 5 — Enemy spawn scheduling and order
**Scope:** Inconsistency #5 only. Do not also fix timer bugs from #3/#4/#6/#7
here except keeping their current behavior intact while moving code.

Changes in `invaders/data/objects/scripts/runstate.as`:
- Extract/move enemy spawning from off the end of `UpdatePlayer()` (`1098-1175`)
  and from health timer handling in `update()` (`876-882`) into a single
  spawn pass (e.g. `HandleEnemySpawn(float elapsed)`) matching JS
  `handleEnemySpawn()` order/control flow:
  - Called once per gameplay frame from `update()`/early `UpdatePlayer()`
    **before** camera/ship movement and player wrap, matching JS update order:
    easings -> `easingVal` + camera brake (from Phase 1) -> boss screen lock ->
    enemy spawn pass -> rapid fire -> train/cloud/radar/music etc (keep AS
    architecture where practical).
  - The pass runs:
    1. Swarm-gone reset (`mSwarmActive && CountPest01()==0` -> `mSwarmActive=false`,
       new random `mPestSpawnTimer`) — same as current `UpdatePlayer` block.
    2. Pest spawn timer countdown/expiry block (uses `mPestSpawnTimerEnabled`,
       etc.; keeps exact current behavior/logic).
    3. Wreck timer block: `if(mWreck00SpawnTimer <= 0)` style branch mirroring
       JS `if(wreck00SpawnTimer.expired(true)) { ... }` with its existing
       spawn condition and wreck max timer/max count logic.
    4. `else if` mini-boss timer block after wreck block, matching JS
       `else if(miniBossSpawnTimer.expired(false,true))`: on expiry disable
       timer, check both fought -> SpawnBoss, choose type/streak, spawn etc.
    5. `else if` health timer block after mini-boss block, matching JS
       `else if(healthSpawnTimer.expired(false,false))`: use existing
       `Spawn("Run_TrySpawnHealthCharacter", "(run)")` or move current health
       spawning logic; keep timer enabled until EGE_HEALTH_SPAWNED event or
       success semantics; no mini-boss/health check on frames when wreck spawn
       timer expired, matching JS else-if chain.
  - Pest timer check remains separate before the wreck/mini/health chain, as
    JS checks `pestSpawnTimer` before `wreck00SpawnTimer`.
  - Use `elapsed` consistently (`HighResTimer.getElapsedTime()` once per update
    if possible) for countdowns; preserve menu pause behavior (only called when
    `!MenuMgr.isActive()`), matching current pause semantics.
  - Spawn positions now use pre-move/pre-wrap player position (because pass runs
    before movement); mini-boss `spawnX` uses `mShipSprite.getPos().x +
    GAMEPLAY_LOOPING_WRAP_DIST` before movement, matching JS.
  - Mini-boss/health `Spawn`/timer state flags match JS: mini-boss timer
    disabled after (successful) expiry; health timer stays enabled and retries
    next frame when no free building; existing spawn scripts/event behavior
    retained.
- Keep health spawn helper in `(run)` as `Spawn("Run_TrySpawnHealthCharacter")`
  and pest01 swarm `Spawn("Run_SpawnPest01Swarm")` per the accepted one-frame
  deferral decision. Do not add an engine API.
- Update `runstate.as` comments and `invaders/AGENTS.md` describing enemy spawn
  order/timing and accepted `Spawn` deferral.
- Important: leave wreck max timer bug (#3), pest01 timer bug (#4), level-up
  timer reset (#6), health interval reroll (#7), and score grouping (#12) as-is
  in this phase; only move/reshuffle existing behavior.

Testing:
- Build/smoke test.
- Debug-log or observe spawn order: ensure wreck/mini/health do not trigger on
  same frame when wreck timer expires; pest timer check remains independent;
  spawn calls still create nodes; mini-boss appears at expected pre-move X near
  wrap; health char spawns on free building; no duplicate/missed spawns while
  flying near marker/wrap.
- Verify rapid fire, train, clouds, radar still update once per frame; no
  double update or skipped update.
- Verify game start/restart initial update still activates strategies/scripts
  correctly.
- Howard reviews, tests, and commits Phase 5.

## Phase 6 — Level-up wreck spawn timer reset
**Scope:** Inconsistency #6 only.

Changes in `runstate.as` `UpdateHudProgress()`:
- Current code sets `mWreck00SpawnTimer = mWreck00SpawnInterval` unconditionally
  after the level threshold branches (`~1446`).
- JS `updateHudProgress()` (`level1state.js` 1504-1514) only resets
  `wreck00SpawnTimer` with a new interval inside each level-5/10/20/40 branch
  when the existing interval exceeds the threshold:
  - Level 5 and interval > 2300 ms -> set interval 2250 and reset spawn timer to
    2250.
  - Level 10 and > 2100 ms -> interval 2000 and reset timer to 2000.
  - Level 20 and > 1800 ms -> interval 1750 and reset timer to 1750.
  - Level 40 and > 1600 ms -> interval 1500 and reset timer to 1500.
- Change AS `UpdateHudProgress()` to update `mWreck00SpawnInterval` and reset
  `mWreck00SpawnTimer` only inside those branches. Remove the unconditional
  reset after the branches. Leave the spawn timer countdown untouched on all
  other level-ups.
- Ensure normal timer expiry still sets `mWreck00SpawnTimer =
  mWreck00SpawnInterval` during wreck spawn (Phase 5 code).
- Update AGENTS notes if they state level-up timer reset behavior.

Testing:
- Build/smoke test.
- Debug-log wreck spawn timer across level-ups: verify levels other than
  5/10/20/40 do not reset the remaining time; at those levels with high enough
  interval, timer resets with new interval; when interval already lower (e.g.
  crossed thresholds in order) no unexplained reset.
- Howard reviews, tests, and commits Phase 6.

## Phase 7 — Health spawn timer interval
**Scope:** Inconsistency #7 only.

Changes in `runstate.as`:
- JS `healthSpawnTimer = new Timer(random 20–60 s)` created once per level
  reset (`level1state.js` 416-417); level threshold reset enables timer keeping
  that interval (`1500-1501`); pickup/heal reset (`750`) and health-character
  shot/kill reset (`950`) call `.reset()` without a new interval.
- AS currently rerolls `mHealthSpawnTimer = RandomArbitrary(20000, 60000)` at
  level threshold (`1417`), pickup (`1791`), and shot/kill (`1850`).
- Add a stored interval field (e.g. `mHealthSpawnInterval`) set once per run
  reset (`ResetLevelState` / equivalent where JS initializes it before level 3
  spawn threshold, range 20000–60000 ms).
- At level-3 threshold enabling and at pickup/shot resets, restart the timer's
  remaining time with `mHealthSpawnInterval`, not a new random value. Keep
  `mHealthSpawnTimerEnabled` enable/disable semantics and EGE_HEALTH_SPAWNED
  behavior.
- Ensure initial first-run and restart each choose one random interval like JS
  `initMiscObjects`.

Testing:
- Build/smoke test.
- Debug-log or observe health timer intervals: first spawn at level 3 uses
  random 20–60s; after pickup, after health shot/kill, and after restart timer
  resumes using the same interval value (not a new random roll each reset).
- Verify health character still spawns only when free buildings exist and
  disables timer after spawn, via `EGE_HEALTH_SPAWNED`.
- Update AGENTS notes if health timer behavior documented.
- Howard reviews, tests, and commits Phase 7.

## Phase 8 — Battle-time train frame
**Scope:** Inconsistency #8 only.

Changes in `runstate.as`:
- JS `setBattleTime(index)` sets frame on background, buildingsback,
  buildingsfront, buildings, forground, and directly on
  `strategyManager.get('_train_').get('train').get().setFrame(index)`
  (`level1state.js` 1018-1046, esp. 1035), including when `_train_` is
  inactive.
- AS `ApplyBattleTime()` (`2016-2025`) calls `SetStrategyFrame` on six
  strategies, but `SetStrategyFrame()` loops `getActiveCount()`/active nodes
  (`2052-2060`), so inactive `_train_` is skipped after reload.
- Fix:
  - Add state member (e.g. `int mBattleTimeIndex = 0`), reset to 0 on initial/
    level reset (`ResetLevelState` or equivalent before ApplyBattleTime; note
    `RestartGame()` order is `InitLevel(true); StrategyMgr.sort();
    ResetLevelState(); ... ApplyRewards(); ApplyBattleTime();`).
  - In `ApplyBattleTime()`, store selected `index` in `mBattleTimeIndex` and
    keep applying active frames/colors as now.
  - In `HandleTrain()` when activating/spawning the train node, apply
    `mTrainSprite.setFrame(...)` with `mBattleTimeIndex` if valid (frame <
    frame count), matching JS's persistently set train frame. Also if train
    currently active when ApplyBattleTime called, existing active-loop handles
    it.
  - Verify `SetStrategyFrame` on inactive train is not required; if preferred,
    add a library strategy accessor for pending/template frames only if needed
    and approved — default plan is state member + spawn-time frame, no library
    API change.
- Update AGENTS notes for battle-time selection/persistence.

Testing:
- Build/smoke test.
- Restart into each battle time (day/night/dawn) on game over menu; wait for
  train spawn (timer 10–25s; use debug timer or play test) and verify train
  texture frame matches selected time; background/buildings/buildingsfront/
  forground/HUD colors match selected battle time. Verify after multiple
  restarts the latest selected battle time applies.
- Verify train frame still changes correctly if battle time is applied while
  train active (if reachable).
- Howard reviews, tests, and commits Phase 8.

## Phase 9 — Clouds across restart
**Scope:** Inconsistency #9 only.

Changes in `runstate.as`:
- JS `cloudAry` is initialized once in constructor (`level1state.js` 219-232)
  and `restartGame()` does not reinitialize clouds; they keep positions,
  scales, rotations, speeds across restart.
- AS `InitLevel()` calls `InitClouds()` unconditionally (`246`, `371-389`) on
  both initial and `InitLevel(true)` reload; `ReleaseLevelHandles()` clears
  `mClouds`/`mCloudSpeed` (`~330-335`).
- Fix:
  - Call `InitClouds()` only on initial level setup (`if(!reload) InitClouds();`
    in `InitLevel()`), matching JS constructor-only init.
  - Preserve `mClouds` and `mCloudSpeed` arrays across `RestartGame()`:
    - Do not resize/clear them in `ReleaseLevelHandles()` when reloading; split
      cleanup if needed (e.g. keep `ReleaseLevelHandles` for handles and clear
      cloud arrays only in state `destroy()` or add `ReleaseLevelHandles(bool
      keepClouds)`; follow existing style).
    - Remember background strategy `_background_` is not deleted/reloaded on
      restart, so cloud sprite handles stay valid; verify no stale handles.
  - Ensure initial run still sets up 8 clouds exactly as before, and state
    destruction still releases cloud handles cleanly.
- Update AGENTS notes describing cloud persistence.

Testing:
- Build/smoke test.
- Record cloud positions/scales/rotations/speeds before restart (debug print or
  observation), restart, confirm clouds are at same state/not re-randomized and
  continue moving. Verify after multiple restarts no crash/invalid handle and
  initial load still randomizes clouds.
- Howard reviews, tests, and commits Phase 9.

## Phase 10 — Menu/focus/game-over input reset and restart-picked guard
**Scope:** Inconsistency #10 only.

Changes in `runstate.as`:
- JS resets gameplay held state when a menu transition begins
  (`level1state.js` 1128-1147):
  - `shootHeld = false` (fire button release can be missed while paused/focus
    lost)
  - shield button state = `EAP_UP`
  - `setShield(false)` (drop shield and let bar recharge)
  - touch shield state reset (not applicable desktop/no touch).
  JS guards duplicate restart picks with `restartPicked` (`317`, `1190`,
  `1217-1225`): set false on `ESE_SHOW_GAME_OVER_MENU`; only first restart
  action starts fade.
- AS `update()` currently compares `menuActive != mMenuWasActive` only for sound
  crossfade / pause looping sounds (`834-856`); AS `handleEvent()` on
  `ESE_SHOW_GAME_OVER_MENU` clears queue/resets last device (`572-593`);
  `EGE_RESTART` (`595-599`) spawns `Run_RestartFade` every event.
- Changes:
  - When `menuActive` becomes true (`!mMenuWasActive && menuActive`), reset
    held gameplay input state: `mShootHeld = false`, release shield button
    (`mShieldButtonDown = false` or equivalent shield button state), call
    `SetShield(false)`, and align any related held state with JS menu
    transition (do not reset movement/easing unless JS does; JS menu transition
    resets shootHeld/shield only plus touch; focus-lost pause menu uses same
    transition path).
  - Ensure this also applies for focus-loss pause menu and game-over menu
    opening; if focus loss transitions menu before update, branch catches it;
    if needed also call reset from `ESE_SHOW_GAME_OVER_MENU` handler (but keep
    reset once; no duplicate side effects if repeated).
  - Add `bool mRestartPicked` (default false, reset in state reset and on
    `ESE_SHOW_GAME_OVER_MENU`). In `handleEvent` `EGE_RESTART`: only if
    `!mRestartPicked` set true and `Spawn("Run_RestartFade")`; ignore duplicates
    during fade. Reset when new game over menu opens; ensure next restart works
    after restart/new run. Do not add ad restart with ad (out of scope).
  - Ensure existing menu sound/timer crossfade behavior remains.
- Update AGENTS notes for menu input reset and restart guard.

Testing:
- Build/smoke test.
- Hold fire (rapid fire with held shoot) and shield, then trigger focus loss
  (e.g. switch window under X11/Xvfb/desktop) to open pause menu; release keys
  while unfocused/menu active; resume game and verify no automatic firing,
  shield is off, shield bar can recharge.
- Test game over menu: hold fire/shield as player dies or last building falls,
  confirm menu open clears held state; click restart twice rapidly during fade
  or press restart again before fade completes, confirm only one restart fade
  occurs and game restarts cleanly once.
- Verify normal pause/resume and restart still work; no script errors.
- Howard reviews, tests, and commits Phase 10.

## Phase 11 — Wrap-pass render list
**Scope:** Inconsistency #11 only.

Changes in `runstate.as` `render()` wrap block (`2097-2107`):
- JS wraps only:
  - `buildingsStrategy.render(wrapAroundCamera)`
  - `forgroundStrategy.render(forgroundCamera)`
  - train strategy with `trainCamera` if train active
  (`level1state.js` 2431-2437).
- AS currently also renders `_buildingsback_` and `_buildingsfront_` with
  `wrapAroundCamera` (`2099-2101`); remove those two render calls. Keep
  buildings, forground, optional train wrap rendering.
- Check whether any strategy render call was intended to fix a seam; test near
  both wrap points and marker. The wrap camera is far from the parallax
  backdrop tiles, so the extra calls were normally culled; removing them
  matches JS without changing validated visuals.
- Update comments/AGENTS notes if wrap rendering documented.

Testing:
- Build/smoke test.
- Fly to both wrap points/marker; verify buildings, buildingsback,
  buildingsfront, forground, trees/tracks, train, enemies, player, and radar
  still render correctly with no seam/flash/pop; inspect wrap behavior on both
  sides and while reversing.
- Howard reviews, tests, and commits Phase 11.

## Phase 12 — Wreck/building-save score grouping
**Scope:** Inconsistency #12 only.

Changes:
- JS `wreck00Hit()` (`level1state.js` 605-627):
  - Passive wreck (frame 0) kills in one hit: `updateHudProgress(1)`, does not
    call buildingSaveBonus.
  - Aggressive wreck (frame 1) at hit count 3: `let saveBonus =
    buildingSaveBonus(sprite)` (heals if health not max, returns 2 if
    shaking) before die, then disables collision/prepares die, then
    `updateHudProgress((WRECK00_SHIP_HIT_VALUE * 2) + saveBonus)`.
- AS currently `runstate.as` `handleEvent()` EGE_ENEMY_KILLED updates progress
  by event code (`520-523`), EGE_BUILDING_SAVED heals and calls
  `UpdateHudProgress(BUILDING_SAVE_BONUS)` (`524-538`); `wreck00.as`
  `Wreck00Ship_Die()` dispatches `EGE_ENEMY_KILLED` value*1/2 (`138`) and then
  `EGE_BUILDING_SAVED` if shaking+building (`142`). Two UpdateHudProgress calls
  can change whether/when bar max triggers level-up.
- Fix:
  - Change wreck die script (`wreck00.as`) to emit one combined score update
    for a kill:
    - Compute saved flag from `data !is null && data.shaking && data.building
      !is null`; score = `WRECK00_SHIP_HIT_VALUE * (passive ? 1 : 2) +
      (saved ? BUILDING_SAVE_BONUS : 0)`.
    - Heal separately first like JS `buildingSaveBonus`: dispatch
      `EGE_BUILDING_SAVED` only for heal (or add a dedicated heal event /
      handle existing event as heal-only) before/with score; make sure state
      handler no longer adds `BUILDING_SAVE_BONUS` to `UpdateHudProgress`.
    - Dispatch one score event (`EGE_ENEMY_KILLED`) with combined score so
      `runstate.handleEvent` calls `UpdateHudProgress` once with total.
    - Preserve passive-wreck behavior: a passive wreck (frame 0) should not
      get building-save bonus/heal (JS only calls buildingSaveBonus in
      aggressive frame1 branch; passive can never be shaking in practice, but
      gate explicitly if needed to match JS).
    - Preserve `EGE_BUILDING_SAVED` event semantics/docs or update them to
      heal-only; check any other code/tests/AGENTS references.
  - Note event delivery via CEventQueue still one frame later than JS direct
    callback; accepted, but one combined progress call per kill fixes grouping.
  - `wreck00.as` already removes AI/stops shaking/restores building before
    event/free; keep this sequence valid; make sure saved/heal check runs while
    `data.shaking`/building still available before clearing.
- Update AGENTS notes for events/score behavior.

Testing:
- Build/smoke test.
- Test passive wreck kill (score +1, no save heal/bonus), aggressive wreck
  kill without building (score +2), aggressive wreck killed while shaking a
  building with player health not max (heal +10 capped hide bar, score +4
  total), and health already max (no heal, score +4 total/score +2 if not
  saved) matching JS.
- Test kills near HUD progress bar max and verify level-up timing matches
  combined JS call (one `UpdateHudProgress` per kill).
- Howard reviews, tests, and commits Phase 12.

## Phase 13 — Pause timing for slow-heal and ram timers
**Scope:** Inconsistency #13 only.

Changes in `runstate.as`:
- JS `pauseGameTimers()` (`level1state.js` 1364-1374) pauses only
  `musicTimer`, `wreck00SpawnTimer`, `miniBossSpawnTimer`, `train.timer`,
  `healthSpawnTimer`, `wreck00MaxTimer`, `pestSpawnTimer`; `resumeGameTimers()`
  (`1380-1385`) resumes those. It does not pause `slowHealTimer` (Timer created
  by reward, checked in update `2251-2259`) nor `playerShip.collisionTimer`/
  `ramTime` (collision callback `721-742`, timer expired in collision).
- AS currently skips `UpdatePlayer`/`update` gameplay block when menu active;
  `mRamClock += elapsed`, `mBossRamTimer -= elapsed` (`872-873`), and
  `mSlowHealTimer` (`906-920`) only advance inside that block, so menus pause
  them.
- Fix:
  - Keep the existing paused-timer behavior for the seven timers unchanged.
  - Make `mSlowHealTimer` reflect JS's wall-clock timer across menu opens:
    - While reward feature 3 active (`mSlowHealTimer`/enabled), advance its
      countdown by frame elapsed even while menu is open (or track a target
      expiry/start time with `HighResTimer.getTime()` / elapsed). Do not run
      the heal/bar update while menu active, but on first gameplay update
      after resume if it expired (`<= 0` or past target), perform the one heal
      and reset to 2000 ms like JS `expired(true)` behavior; ensure it doesn't
      repeatedly heal while menu stays open or while bar hidden/max. Keep
      existing only-heal-when-health-bar-visible condition matching JS.
  - Make `mBossRamTimer` and `mRamClock` use wall-clock elapsed across menus:
    - Increment `mRamClock` by elapsed even while `menuActive` (the same
      frame's elapsed value from `HighResTimer.getElapsedTime()`, read once
      and used; do not double-decrement).
    - Decrement `mBossRamTimer` by elapsed even while menu active (if positive)
      so boss/mini-boss ram cooldown finishes during pause as JS's
      `performance.now() - ramTime`/collisionTimer behavior. Ensure collision
      callback uses current `mRamClock` consistently; check update order so
      collision checks during strategy update use expected timestamp (may need
      increment before strategy updates or document one-frame granularity
      existing; preserve JS equivalent cooldown).
  - Ensure timer reset on restart (`ResetLevelState`) clears all values as
    before; no pause-time effects on music/wreck/miniboss/train/health/pest.
- Update AGENTS notes on pause/timer semantics.

Testing:
- Build/smoke test.
- With slow-heal reward active and damaged health bar, pause game for >2 s
  (or >remaining timer), resume; verify one heal triggers on first gameplay
  frame after resume, not while menu open, and timer resets to 2 s.
- Trigger mini-boss/boss ram cooldown, pause menu past cooldown, resume; verify
  ram can damage again immediately (cooldown elapsed during pause) matching
  JS wall-clock `performance.now`.
- Verify the seven paused timers (music, wreck, mini-boss, train, health, wreck
  max, pest) still do not advance while menu open.
- Howard reviews, tests, and commits Phase 13.

## Out of scope
Intentionally not ported from JS per `invaders_port_plan.md` and existing
decisions:
- Rewarded ads and ad game-over tree: `startAd`, `rewardedAdCallbacks`,
  `ESE_GAME_AD_FINISHED`, `restart_game_with_ad`, `game_over_ad_tree`,
  `platform.hasRewardedAds()/requestRewardedAd`, ad-dependent reward branches.
- Mobile touch controls, touch shield state, left-handed touch settings.
- `GOD_MODE` developer switch.
- Platform score/lifecycle hooks (`setYTGameScore`, `platform.gameplayStart`,
  `platform.gameplayStop`, `platform.loadingStop`).
- `eventManager.setGameplayMouse()` (this engine's cursor rule belongs to
  `CMenuMgr::update()`).
- Synchronous creation instead of deferred `Spawn` for health/swarm helpers.
- Older unused gameplay values/defines not referenced by the port.

## Open questions
None. If a phase's review reveals an additional shared gameplay inconsistency
not in these 13 items, add it to the plan as a new phase only after Howard's
approval; do not fold it into an unrelated phase.
