# Full Parity Audit and Plan: AngelScript Port vs JavaScript Invaders

## Status
Audit complete. All open questions OQ1-OQ8 are resolved.
**Phases 1-6 and the approved dead-code cleanup are committed. Phase 7
(final wiring, documentation, and verification) is implemented in the working
tree and awaiting Howard's review/commit (no commits made).**
Prior runstate work (`runstate_match_plan.md`) is treated as already committed and
verified; this audit covers every remaining script and the wiring that affects
script behavior.

## Decisions from Howard (open-question answers)
1. **OQ1 (naming):** Go with the recommendation: align all function/method names,
   constants, and data-field names with the JavaScript source. Keep the
   `C*`-prefixed class names and current script-file grouping unless later
   requested otherwise.
2. **OQ2 (mobile/touch):** Keep mobile/touch out of scope; document it as an
   engine limitation/exclusion. No touch phase.
3. **OQ3 (extra desktop controls):** Keep the port-added desktop
   settings/pause/game-over controls and their scripts/data (resolution,
   fullscreen, apply, exit, confirmation flow) as intentional port features.
4. **OQ4 (engine menu action support):** Extend `library/gui` to support the
   JS `action_event`/`ECAT_ACTION_EVENT` and `ECAT_SCRIPT_EXECUTE` menu action
   types and arbitrary execution script keys (Phase 6); use them in menu data/
   scripts to replace the AS workarounds while keeping the old workaround
   functions until that replacement (OQ5 amended).
5. **OQ5 (dead assets):** Originally keep all listed assets; Howard later
   approved removing everything not needed by a future phase. Items needed
   only until future phases (`GameOver_Ok_execute`/`ConfirmYesBtn_execute`/
   `keybind_reset` workarounds until Phase 6, now replaced and removed in
   Phase 6); the rest are removed (`destroyHealthCharacter` was removed with
   Phase 4 health behavior).
6. **OQ6 (`mGodMode`):** Keep the mutable `mGodMode` developer switch; document
   it as a port-only developer control.
7. **OQ7 (health Y offsets):** Keep the existing fixed `gBuildingTypeOrder`
   table/parallel offset array (buildings will never be reordered/edited);
   document the invariant in code/AGENTS; no data/engine change.
8. **OQ8 (startup):** Keep the current startup count (`LOAD_FILE_COUNT = 184`)
   and keep the existing 250 ms startup hold/fade behavior.

## Standalone Context
- Repository root: `/home/howie/Development/Vulkan-Game-Engine`
  - Target game: `scriptInvaders/` (`data/scripts/**`, `data/objects/**`,
    `data/settings/**`, `data/sound/**`)
  - Shared engine: `library/`
- Reference (read-only): `/home/howie/Development/javajcript-webgl-game-engine/invaders/`
  - JS game scripts: `source/scripts/*.js`
  - JS states: `source/state/*.js`
  - JS host: `source/game/*.js`
  - JS data used by those scripts: `data/objects/**`, `data/settings/**`, `data/sound/**`
- Rules that apply throughout:
  - Follow the JavaScript implementation (`javajcript-webgl-game-engine/invaders`)
    as the source of truth for logic, function/method names, code order, and
    structure. Keep C-style AngelScript syntax and only change what the engine
    requires.
  - Do not refactor beyond what is needed for parity/engine adaptation.
  - Never commit. Never delete a file/folder/section without asking Howard first.
  - Never install software without asking.
  - Each phase ends with build, Xvfb smoke test, focused verification/play test,
    and Howard's review/commit before the next phase begins.
  - Update `AGENTS.md` notes touched by a phase inside that same phase; no
    doc-only phase.
- Build:
  `cmake --build /home/howie/Development/Vulkan-Game-Engine/scriptInvaders/build`
- Smoke test (from `scriptInvaders/`):
  `env -u WAYLAND_DISPLAY timeout 8s xvfb-run -a -s '-screen 0 1600x900x24' build/source/scriptInvaders`
  Expect timeout exit 124 with no script/runtime error.

---

## Audit Findings

The JavaScript/AngelScript pair is already close in many gameplay behaviors.
The following summarizes what was verified as matching, then lists every
meaningful divergence found.

### Verified matching (do not regress)
- All six `.ai` AI tree XML files are identical between JS and AS.
- `run/game_defs.as` numeric values match `gamedefs.js` and the local constants
  moved from `runstate.js` (name casing differs in places; see Finding N1).
- Sound IDs used by scripts match; `runstate` sound names, music rotation, boss
  music, and menu sound names are the same (the JS `groupPlayer` abstraction is
  approximated with `SoundMgr` calls; see R10).
- `runstate` update order (easings, camera brake, boss screen lock, enemy spawn,
  Rapid Fire, train, clouds, radar, music, slow heal, boost, shield, cameras,
  wraps, vertical edge stop, ship move/clamp, player wrap, strategies) matches
  `runstate.js`, as do boost/shield state machines, camera soft-limit brake,
  boss screen lock/brake, rewards, HUD progress values, clouds persistence,
  radar render order, wrap-pass render order, collision scoring values, and
  transfer of per-enemy scoring into runstate.
- `Building_Die`, `Explode_animation`, `PlayerShip_*`, `Pest00/Pest01/Boss/Wreck`
  ship scripts largely preserve the JS formulas, constants, and order.
- `data/scripts/run/game_defs.as` contains all JS `gamedefs.js` constants and
  extra constants factored out of `runstate.js` with matching values.
- The building order used by AS `gBuildingTypeOrder` currently matches the
  active order of `buildings.loader` and therefore matches the JS health Y
  offsets; it is fragile, however (see R13).

### Severity legend
- **Blocker**: directly breaks or visibly changes gameplay/audio/UI behavior.
- **High**: clear JS/AS behavior divergence or missing JS feature in scope.
- **Medium**: structural/naming mismatch that makes porting error-prone, or
  timing/ownership divergence with limited visible effect.
- **Low**: dead code, comments, minor constants/literals.

---

## 1. Entry Loop, State Machine, Fades, Startup (`main.as`, `game.as`, `igamestate.as`, `state.as`, `state_defs.as`, `startupstate.as`)

### F1 — Blocker: missing `HighResTimer.restart()` / `restartTimer` behavior
- JS `source/game/game.js:32-34, 75-81, 120-137` keeps `restartTimer = true`
  after construction and after every state change; in `gameLoop()` it calls
  `highResTimer.restart()` before `calcElapsedTime()` so the first frame after
  startup/load/state change uses one frame's elapsed time instead of the whole
  load time.
- AS `data/scripts/game.as` and `data/scripts/main.as` never call
  `HighResTimer.restart()`; no `mRestartTimer` flag exists. Loading, the startup
  load thread, and fade/state transitions can therefore produce a huge first
  `getElapsedTime()` value for timers, easings, enemy movement, and animation
  (e.g. during the startup to run transition and restart).
- Change to: mirror JS `restartTimer` handling exactly in the AS game loop
  (`CGame` sets a flag on construction and state change; `gameLoop` calls
  `HighResTimer.restart()` before `calcElapsedTime()` and clears it).

### F2 — High: AS consumes a frame on state change; JS returns immediately
- JS `game.js:120-125`: `if (this.doStateChange()) return;` so on the frame the
  startup state changes to `RunState`, JS creates the new state and returns
  without polling/updating/rendering.
- AS `game.as:37-48, 79-101` calls `doStateChange()` and then continues through
  `handleEvents()`, `update()`, `transform()`, `render()` in the same
  `gameLoop()` pass. `CStateStartUp` sets `mChangeState` in `handleEvent`, so
  the switch happens on the following `gameLoop()` and still runs a frame of
  the new state immediately.
- Change to match JS: `doStateChange()` should report whether a change
  happened and `gameLoop()` should skip the rest of that frame (or change state
  at the JS-equivalent point). Verify fade-in/game-start-menu timing afterward.

### F3 — High: startup fade has an extra 250 ms black hold; JS fade event flow differs
- JS `StartUpState` (`source/state/startupstate.js:129, 137`) prepares
  `screen_fade` from 0 to 1 over 500 ms immediately (the JS game loop starts
  after preload, so there is no extra black hold). `ScreenFade`
  (`source/scripts/utilityscripts.js:171-228`) dispatches
  `ESE_FADE_IN_START` / `ESE_FADE_OUT_START` before the first step and
  `ESE_FADE_IN_COMPLETE` / `ESE_FADE_OUT_COMPLETE` (with the fade type) on
  completion.
- AS `data/scripts/state.as:10-23` `State_StartUpFadeIn()` adds
  `Hold( 250 )` before fading in 500 ms. `State_FadeIn`/`State_FadeOut` never
  dispatch start events and dispatch complete events without the fade type.
- AS `state_defs.as:6-16` only defines `ESE_FADE_IN_COMPLETE` (0x9001),
  `ESE_FADE_OUT_COMPLETE` (0x9002), `ESE_THREAD_LOAD_COMPLETE` (0x9003),
  `ESE_SHOW_GAME_OVER_MENU` (0x9004). JS `statedefs.js:11-18` has
  `ESE_FADE_GAME_STATE_CHANGE` (0x9008), `ESE_FADE_IN_START` (0x9005),
  `ESE_FADE_OUT_START` (0x9006), `ESE_FADE_IN_COMPLETE` (0x9001),
  `ESE_FADE_OUT_COMPLETE` (0x9002), `ESE_ASSET_LOAD_COMPLETE` (0x9007),
  `ESE_SHOW_GAME_OVER_MENU` (0x9004), `ESE_GAME_RELOAD` (0x9009).
- Changes:
  - Remove/confirm removal of the extra `Hold( 250 )` (or document why the
    engine requires it).
  - Add the missing JS state events (names/values) and dispatch start/complete
    events with fade type like `ScreenFade`.
  - Replace/purpose the port-only `ESE_THREAD_LOAD_COMPLETE`; see F4.
  - Ensure JS `ESE_FADE_IN_START` pre-update timing is equivalent to AS
    initial/restart pre-updates (or emit the event and handle it in
    `CRunState.handleEvent` as JS does).

### F4 — High: startup load flow, progress bar, load count, and event naming differ
- JS `StartUpState` constructor (`startupstate.js:78-133`) loads list tables,
  touch key codes (mobile), action mappings, menu actions, and all script
  modules synchronously; `preload()` loads shaders/startup object group and
  startup loader; `preloadComplete()` sets progress max to
  `STARTUP_ASSET_COUNT` (141 desktop, 133 mobile), activates `_startup_`, and
  starts the game loop. `assetLoad()` connects
  `signalManager.connect_loadComplete(progressBar.incCurrentValue)`, loads
  `(menu)/(music)` sounds, menu group object data/fonts/menu XML, runs
  `runState.load()` (which loads `(run)` object data, AI XMLs, strategy
  loaders, `(run)` sounds), waits 500 ms, then dispatches
  `ESE_ASSET_LOAD_COMPLETE`.
- AS `startupstate.as:37-160,167-192` loads the startup object/strategy on the
  main thread in `init()`, disables actions, polls
  `GetLoadCount() - mLoadCountStart` each frame to set the progress bar, spawns
  `LoadStartUpAssets` on a thread after fade-in complete, logs the real load
  count (`LOAD_FILE_COUNT = 184`), loads all sound groups on the main thread in
  `ESE_THREAD_LOAD_COMPLETE`, and schedules fade-out with
  max(now + 500 ms, start + 1500 ms).
- Differences found:
  - `state_defs.as` uses port-only `ESE_THREAD_LOAD_COMPLETE` instead of the
    JS `ESE_ASSET_LOAD_COMPLETE` event and does not define the other JS events.
  - `LOAD_FILE_COUNT = 184` vs JS `STARTUP_ASSET_COUNT = 141` (and mobile 133);
    the port loads menus/run assets/scripts on the thread, so counts differ.
    `AGENTS.md` requires updating this count when assets change; if JS count
    parity is desired, decide whether to count JS-equivalent loads or document
    engine difference.
  - AS loads script groups, fonts, action mappings, menu list, menu actions,
    run assets, and menus on the thread; JS loads script modules/action/menu
    action in the constructor and the rest on the promise/load thread flow.
    Engine constraints (script groups built before objects, sound on main
    thread) force some of this, but event name/order should match where
    possible.
  - AS startup progress bar node is `loading_bar`; JS uses `UIProgressBar`
    (`startupstate.js:174`, `startup.loader`). Verify whether this is an
    intentional engine data rename; if not, align data/script.
  - AS `CStartUpState` inherits `iGameState.render()`, which calls
    `StrategyMgr.render()` **and** `MenuMgr.render()` (`igamestate.as:50-54`);
    JS `StartUpState.render()` (`startupstate.js:239-242`) renders only
    strategies.
  - AS startup load-state state (`mLoading`, `mLoadStartTime`,
    `mFadeOutPending`, `mFadeOutStarted`) replaces JS `assetLoad` promise,
    `highResTimer.timerStart/timerStop`, `signalManager`, and `setTimeout`.
    Behavior should be checked against JS timing: JS waits for `assetLoad`
    (including 500 ms post-load timeout) and then waits until `MIN_LOAD_TIME`
    (1500 ms) from load start if needed; AS uses the same 500 ms/1500 ms values
    but starts the timer at fade-in complete and posts `ESE_THREAD_LOAD_COMPLETE`
    from thread end before main-thread sound loading. Ensure the 500 ms hold
    starts after ALL loads (including sound and menus), matching JS.
  - `LoadStartUpAssets()` loads fonts before action mapping/menu list/scripts;
    JS loads fonts in `assetLoad()` after fade-in complete. Engine load
    requirement; retain if needed but document in phase notes.
  - `StartUpState.destroy()` skips freeing `_startup_` and `(startup)` while
    `mLoading` is true; JS `cleanUp()` always deletes them; engine host waits
    for threads on shutdown (`library/AGENTS.md`). Retain engine adaptation.

### F5 — Medium: JS utility script objects are absent/replaced by coroutine functions
- JS `utilityscripts.js` defines `PlayAnim`, `FadeTo`, `ColorTo`, and
  `ScreenFade` classes (`utilityscripts.js:20-228`), with per-frame `execute()`
  methods and `recycle()`/`init()`.
- AS has `PlayAnim` in `run/runscripts.as:13-69` (moved file, no default
  `sprite` or default `loop` args), `NVisualUtils::ColorTo` in
  `shared_visual_utilities.as`, `NSpriteUtils::ColorTo/AlphaTo/Play` in
  `shared_sprite_utilities.as`, and `State_*Fade*` coroutine functions in
  `state.as`; there is no `FadeTo`/`ColorTo`/`ScreenFade` script object/class.
- The coroutine model is an engine necessity for sprite scripts; keep the
  engine-required function/coroutine form, but align names/behavior/order and
  remove unused duplicate helpers after approval (`NSpriteUtils::Play`,
  `ClampValue`, `MakeNodeStateKey` are unused; see Open Questions).

### F6 — Medium: host adaptions in `main.as`/`game.as` vs JS `game.js`/`main.js`
- JS `game.js` creates GL context/state, loads settings/user settings/local
  storage, handles touch listeners, polls gamepad/touch, clears screen via
  GL, calls state `physics()`, and unbinds managers after render. C++
  `source/game/game.cpp`/`main.cpp` owns most host work; AS `game.as`/`main.as`
  are intentionally thin. Verify/document each adaptation:
  - `CGame::Create` in C++ loads settings/cameras/sound/window/gamepads/scripts;
    no `physics()` phase (no physics scene; JS `physics()` is empty for this
    game).
  - AS `CGame::handleEvents()` calls `PollEvents()` and `ActionMgr.pollEvent`;
    C++ `PollEvents()` updates sounds and handles native events/menus; JS
    `pollEvents()` calls eventManager gamepad/touch and loops events. No
    touch handling in AS (see R17/F7).
  - Startup/run state lifecycle uses `init/destroy/getNextState` instead of JS
    constructors/`cleanUp`; keep engine adaptation but align visible behavior
    (see F1-F4).

---

## 2. Run State Remaining Parity Gaps (`data/scripts/runstate.as` vs `source/state/runstate.js`)

Prior plan phases 1-13 addressed most runstate differences. The following
remaining gaps were found against the current JS file (which now includes the
Phase 14 no-`gameReady` changes).

### R1 — Blocker: initial run never primes `player_thrust`
- JS constructor (`runstate.js:270-273`) creates `groupPlayer` for `(run)`,
  calls `groupPlayer.play('player_thrust', true)`, then pauses it. Ship movement
  later calls `groupPlayer.resume('player_thrust')`.
- AS `runstate.as` only plays/pauses `player_thrust` in `restartGame()`
  (`runstate.as:2110-2112`), not in `init()` (`runstate.as:179-216`). Initial
  `initPlayerShip()`/`resetLevelState()` never prime the sound.
  `SoundMgr.resume("(run)", "player_thrust")` only resumes an existing paused
  voice; if it was never played, the first run has no thrust loop audio.
- Change to match JS: prime `player_thrust` (play looping then pause) in run
  initialization (and keep the restart priming), or centralize the JS
  constructor equivalent in `init()`/`resetLevelState()`.

### R2 — High: gameplay event handling order and gating differs
- JS `runstate.js:1139-1201`:
  - Always checks shoot release (`shootHeld = false`) and shield release
    (`shieldButtonPress = UP; setShield(false)`) before any menu/alive gate.
  - Processes movement/shoot/boost/shield only when
    `!menuManager.active && playerShip.sprite.collisionComponent.enable`.
  - When a menu is active and ship alive, still calls `handleShipMovement`
    (releases only) and handles boost release.
  - Order inside alive branch: `handleShipMovement`, then shoot down /
    boost down / boost up (else-if chain), then shield down.
- AS `runstate.as:642-684`:
  - Wraps everything in `else if (!mPlayerDead)` (so shoot/shield releases are
    skipped while dead, unlike JS).
  - Checks shoot up, shoot down, boost up, shield up, then
    `handleShipMovement`, then boost down, then shield down.
  - Uses `mPlayerDead` rather than `mShipSprite.isCollisionEnabled()` as the
    alive flag; `handleShipMovement` itself has menu/release checks.
- Change to match JS exactly: use ship collision enabled state (or keep a
  clearly equivalent alive check) and JS gating/order; ensure releases are
  always processed; preserve JS boost/shield else-if semantics.

### R3 — High: health character does not register its building target
- JS `handleEnemySpawn()` (`runstate.js:1654-1661`) sets
  `_healthSprite.targetBuilding = _targetBuilding`, and `isBuildingFree()`
  (`runstate.js:1671-1681`) rejects buildings targeted by ANY enemy node
  (including health character). JS clears `targetBuilding` on pickup/shot
  (`runstate.js:687, 877`).
- AS `Run_TrySpawnHealthCharacter()` (`run/health_character.as:71-116`) creates
  `help`/`health_character` nodes and positions them but has no
  `targetBuilding` field/state; it creates nodes with instance names (`"help"`,
  `"health_character"`) unlike JS `create` without instance names. AS
  `IsBuildingTargeted()` (`run/enemy_shared.as:42-65`) checks only
  `CWreck00Data.building` and `gBossData.targetBuilding`, omitting health
  targets. AS `IsBuildingFree()` (`run/health_character.as:61-64`) only wraps
  `IsBuildingTargeted`.
- Effect: a wreck/boss/another health spawn can select the building occupied by
  a live health character in AS, unlike JS.
- Change: store health target state (e.g. a per-health-node data record /
  target node by unique id), set it on spawn, clear on pickup/shot, and include
  it in `IsBuildingTargeted()`/`isBuildingFree`; match JS `create` instance
  naming only if required by engine (verify no duplicate-instance issue).

### R4 — High: health pickup/shot removes all health/help nodes; explosion behavior differs
- JS pickup (`runstate.js:678-696`) recycles the specific health sprite node
  and `'help'`; JS health shot (`runscript.js:256-297` `HealthCharacter_Hit`)
  recycles the specific hit sprite and `'help'` on its `execute()`.
- AS pickup calls `destroyHealthCharacter()` (`runstate.as:1907-1921,
  2089-2099`) which destroys EVERY active node with id `HEALTH_CHARACTER` or
  `HEALTH_HELP`; `run/health_character.as:29-54` `HealthCharacter_Hit` likewise
  destroys all active health/help nodes (and also does this in the hit function
  rather than a separate execute script). `destroyHealthCharacter` is a
  port-only helper absent from JS.
- AS `run/runscripts.as:143-147` adds an extra `shipId == HEALTH_CHARACTER`
  branch in `Explode_animation` centering the explosion on the health character
  and stops following for health; JS `runscripts.js:24-127` has no such branch
  (health is an ordinary enemy for the explosion computation/follow).
- Change: match JS per-node recycling/destroy semantics (engine uses destroy
  instead of pool recycle if required, but only for the specific hit node and
  `help`), and align `HealthCharacter_Hit` execution timing/recycle behavior;
  remove the health-only explosion branch after verifying node-lifetime
  adaptation.

### R5 — High: `prepare`-queued scripts delay JS constructor/recycle side effects by a frame
- In JS, calling `prepareScript('die', ...)` immediately constructs/recycles
  the script object (constructor/recycle runs immediately; `execute()` runs on
  update). Several JS side effects therefore happen in the collision/attack
  frame before subsequent updates.
- In AS, `prepare(name, ...)` only queues a script context; the AS script
  function (a coroutine) begins on a later script update. Affected scripts:
  - `run/runscripts.as:225-248` `Building_Die`: JS constructor sets
    `sprite.destroyed = true` immediately (`runscripts.js:145-154`); AS
    `RemoveBuildingData()`/falling-count updates run when the function starts.
  - `run/wreck00.as:141-194` `Wreck00Ship_Die`: JS constructor/recycle removes
    AI, restores building, clears `targetBuilding` at prepare
    (`wreck00scripts.js:163-196`); AS does this when the die coroutine starts.
  - `run/pest00.as:83-120` `Pest00Ship_Die`: JS removes `AI_Pest00` at
    prepare (`pest00scripts.js:173-196`); AS `RemoveAIHead` runs later.
  - `run/pest01.as:82-127` `Pest01Ship_Die`: JS sets `swarmAlive = false`,
    frame 1, removes `AI_Pest01` at prepare (`pest01scripts.js:113-142`); AS
    partly compensates via `Pest01_Killed` helper for collisions, but other
    state changes run on die start.
  - `run/miniboss01.as:40-78` `MiniBoss01Ship_Die`: JS sets `alive = false` in
    recycle (`miniboss01scripts.js:79-98`); AS sets data.alive false when the
    coroutine starts; `AI_MiniBoss01_Seek_and_Destroy` checks `alive` and can
    run one extra update.
  - `run/boss00.as:96-185` `Boss00Ship_Die`: JS constructor/recycle removes AI,
    dispatches `EGE_BOSS_DEFEATED`, hides beam/bars, restores building at
    prepare (`boss00scripts.js:272-311`); AS performs them when the coroutine
    starts.
  - Timing effects: health/spawn/targeting checks, `isBuildingFree` (R3),
    building removal, AI updates, and active-count queries can differ by one
    update. AS-created synchronous helpers (`Pest00_ApplyShotHit`,
    `Pest01_Killed`, `Boss00_ApplyShotHit`, `Wreck00_IsShaking`,
    `Boss00_IsVulnerable`) were added to compensate for parts of collision
    callbacks, but not all side effects.
- Plan: either (a) add synchronous script helpers mirroring JS
  constructor/recycle side effects at the call sites (e.g. prepare-time state
  helpers called right before `prepare("die")`), or (b) add/use a library
  binding to run a script body immediately for state-only init (review with
  Howard; avoid changing engine unless approved). Keep JS order/names.

### R6 — High: spin direction in wreck00/pest00/pest01 death scripts is reversed
- JS:
  - `wreck00scripts.js:185-196`, `pest00scripts.js:184-195`,
    `pest01scripts.js:130-141`: `_dist = sprite.pos.getDistanceNoGC(projectile.pos)`
    which computes `sprite.pos - projectile.pos`; spin condition uses
    `_dist.y > 0` / `< 0`.
- AS:
  - `run/wreck00.as:166-176`, `run/pest00.as:93-103`, `run/pest01.as:101-111`:
    `distY = projectileSprite.getPos().y - sprite.getPos().y` — opposite sign.
    The spin direction condition is therefore inverted for the same hit
    geometry.
- Change: use `sprite.pos.y - projectile.pos.y` (or match JS `getDistanceNoGC`
  helper) in all three scripts.

### R7 — High: extra 500 ms Hold in mini-boss 00 and boss death
- JS `MiniBoss00Ship_Die` (`miniboss00scripts.js:175-211`) and
  `Boss00Ship_Die` (`boss00scripts.js:316-357`) recycle the parent node
  immediately when the easing finishes (after playing crash sound).
- AS `run/miniboss00.as:178-182` and `run/boss00.as:180-184` add `Hold( 500 )`
  before `RemoveAIHead`/destroy (comment: let last bursts finish).
- Effect: nodes/AIs stay active 500 ms longer; `isMiniBossActive()` and active
  counts include them longer; mini-boss AI keeps moving X during the hold; boss
  active node persists longer. Remove the extra Hold to match JS (if explosion
  follow needs a fix, change `Explode_animation` follow behavior, not the die
  script lifetime).

### R8 — Medium/High: wrong random helper in several places (`RandomArbitrary` vs `randomInt`/`RandomInt`)
- JS uses `genFunc.randomInt` (inclusive integer) in:
  - `runscripts.js:152` `Building_Die` rot direction: JS
    `randomInt(0,1) === 0` -> -0.005 else 0.005; AS
    `runscripts.as:232` `RandomArbitrary(0,2) < 1` (continuous float).
  - `miniboss00scripts.js:187` death burst interval `randomInt(100,220)`;
    AS `miniboss00.as:150-151` uses `RandomArbitrary(...)`.
  - `miniboss00aiscripts.js:249` mine target scatter `randomInt(-30,30)`;
    AS `miniboss00_ai.as:208-209` uses `RandomArbitrary(...)`.
  - `miniboss00aiscripts.js:257` next mine interval `randomInt(700,1200)`;
    AS `miniboss00_ai.as:225` uses `RandomArbitrary(...)`.
  - `runstate.js:1952` train direction `randomInt(0,1) === 0`; AS
    `runstate.as:1415` uses `RandomArbitrary(0,2) < 1`.
- JS uses `Math.random` / `randomArbitrary` elsewhere; AS uses
  `RandomArbitrary`/`RandInt` matching those. Scan all uses in phase testing
  and replace the listed integer sites with `RandomInt`/`RandInt`.
  Also check JS `Math.random` uses where AS uses `RandInt` accidentally (audit
  list is in Phase 4).

### R9 — High: shot collision/wrap constants and shield argument inconsistencies
- `run/wreck00.as:62-65` uses `SpriteCollisionCheck(sprite, playerStrategy)`
  which always calls `checkForCollision(strategy, true)`; JS
  `wreck00scripts.js:87` passes `playerShipSprite.shieldOn` as the
  check-children flag. Other AS shots (`pest00.as:211-214`,
  `pest01.as:173-176`, `boss00.as:291-294`, `miniboss00.as:248-251`) compute
  shield visibility/checkChildren, unlike Wreck00. Make all shots use the same
  JS-equivalent shield check.
- `run/wreck00.as:65` compares distance traveled to hardcoded `1280`; JS
  `wreck00scripts.js:90` uses `settings.deviceRes.w`. Use
  `Settings.getDeviceSize().w` (Pest01 already does; see
  `pest01.as:179`).
- Verify all shot scripts use `Settings.getDeviceSizeHalf()` where JS uses
  `settings.deviceRes_half` (e.g. Wreck00/Pest00/Pest01/Boss/MiniBoss).

### R10 — High: building-destroyed bookkeeping differs from JS (`destroyed`/`toBeDeleted` vs removal/event payload)
- JS `Building_Die` (`runscripts.js:132-179`) sets `sprite.destroyed = true`
  in its constructor, sets `sprite.toBeDeleted = true` at the bottom, recycles
  the node through `_buildings_`, and dispatches `EGE_BUILDING_DESTROYED`
  with no payload. JS `RunState.handleEvent` (`runstate.js:1122-1137`) scans
  every node in `_buildings_` and opens game over only when all have
  `toBeDeleted` set. JS AI/health checks skip buildings with `destroyed`
  (`wreck00aiscripts.js:417`, `boss00aiscripts.js:123`, `runstate.js:1673`).
- AS:
  - `run/runscripts.as:225-248` calls `RemoveBuildingData()` at the beginning
    of the coroutine, increments/decrements `gBuildingsFallingCount`, and
    dispatches `EGE_BUILDING_DESTROYED` with payload
    `int(gAIData.buildings.length()) + gBuildingsFallingCount`.
  - `runstate.as:588-594` checks `event.getCode() == 0` instead of scanning
    buildings. `ai_data.as` removals change `gAIData.buildings` membership
    immediately when the script runs (and one frame later than JS prepare,
    see R5).
- Effects: JS still includes destroyed/falling buildings in `gAIData.buildings`
  for some random checks (e.g., wreck00 picks a random index then skips
  destroyed) while AS removes them; health free check behavior differs; game
  over detection depends on event payload rather than JS scan; timing of
  removal differs (R5).
- Change: choose a faithful JS-equivalent state model that works in AngelScript
  (e.g., track destroyed/falling state by node id in `(run)` data, keep JS
  predicate names/logic), align random selection/free checks and game-over
  detection; if the event payload is kept as an engine adaptation, document it
  explicitly and keep count semantics identical.

### R11 — Medium/High: per-enemy state ownership/cleanup differs from JS sprite fields
- JS stores per-enemy mutable state on sprites: wreck `hitCount`, `ramTime`,
  `targetBuilding`, `shakingBuilding`, `buildingBaseX/Y`, `shootTime`,
  `shoot_player_time`; pest00 `hitCount`, `ramTime`, speed/heading/...;
  mini-boss `hitCount`/`alive`/`moveX`; boss controls/health/hitbar/beam/
  target; pest01 group members fields; etc.
- AS uses data records and lookup maps:
  - `CWreck00Data` has `building`, `shaking`, `shootPlayerTime`, `ramTime`
    (unused), `shooting` fields; missing `hitCount` (runstate
    `mWreckHitIds/mWreckHitCounts`), target is `building` not
    `targetBuilding`, `shaking` not `shakingBuilding`, casing differs.
  - `CPest00Data` matches most fields but has no `ramTime`
    (runstate `mRamIds/mRamTimes`).
  - `CMiniBossData` has `moveX`, `alive`; hit count lives in
    runstate `mMiniBossHitIds/mMiniBossHitCounts`.
  - `CPest01Data` matches most fields; no `RemovePest01Data` function exists
    and `Pest01Ship_Die` never erases its data entry (unlike Wreck/Pest00/
    Boss data cleanup at die end); `MiniBoss00/MiniBoss01` die scripts also
    never erase `CMiniBossData` (only `ClearMiniBossData` at restart).
  - `CBossData` matches fields; `RemoveBossData` called at die end.
  - Map entries in runstate (`mRamIds/mRamTimes`, `mMiniBossHitIds/Counts`,
    `mWreckHitIds/Counts`) are only cleared at `resetLevelState()`, not when
    individual nodes die; arrays grow for the whole run and rely on monotonic
    node unique ids.
- Change: keep data structs because AngelScript sprites cannot carry JS dynamic
  fields, but make field names/getter/setter usage match JS names (`targetBuilding`,
  `shakingBuilding`, `hitCount`, `ramTime`, `shoot_player_time` or exact JS
  underscore names if Howard wants literal parity), move hit counts/ram times
  into the owning data records like JS, clear data on node death/reuse, and
  ensure every spawn resets exactly the fields JS `init()` resets. Respect any
  prior decision to keep `mRamTimes` wall-clock semantics (CTimer/HighResTimer).

### R12 — Medium: `updateHudProgress` order and numeric type
- JS `runstate.js:1318-1360`: adds `value` (JS number, not truncated) to
  `playerRun`; then checks in order: mini-boss threshold, pest threshold,
  health threshold, wreck interval thresholds.
- AS `runstate.as:1431-1473`: adds `int(value)` (truncates floats), and checks
  health, pest, mini-boss, wreck in a different order. All current callers pass
  integer values, so value truncation is harmless today, but order/naming
  differs and future float scores would diverge.
- Change: preserve JS numeric value type/behavior (use float/double or keep
  int only if the game term is integer, with explicit cast matching JS where
  values are integral) and JS check order.

### R13 — Medium: health Y offsets are derived from a fixed table instead of building names
- JS `RunState.initHealthCharYOffsets()` (`runstate.js:301-308`) parses the
  numeric suffix of each building node name and stores
  `healthCharYOffset` on the sprite; spawn uses
  `targetBuilding.healthCharYOffset` (`runstate.js:1659-1660`).
- AS `run/ai_data.as:30-66` uses
  `gBuildingTypeYOffset = {80,102,45,86,110,68,66,98}` and
  `gBuildingTypeOrder = {1,4,7,2,3,8,1,5,3,2,7,4,6,5}`, then fills a parallel
  `gBuildingYOffset` array in `InitBuildingList()` using `i % 14`.
- Current `buildings.loader` order matches that table (verified), but any
  building reorder silently assigns wrong offsets; also `RemoveBuildingData`
  manipulates the parallel array. Change to a data-driven per-building value
  (or expose node name/CRC-to-type mapping in engine/data) and keep JS
  `healthCharYOffset` naming/access; at minimum add an assertion/documentation
  and verify against loader order. See Open Questions for implementation
  options that avoid engine changes.

### R14 — Medium: constants/literals and helper ownership differ
- Missing JS constants/names in AS:
  - `RADAR_SCALE` (AS uses literal `0.1` at `runstate.as:1343-1345, 1350`).
  - `PLAYER_SHIP_TOP_SPEED`, `PLAYER_SHIP_BOOST_TOP_SPEED`,
    `DEFAULT_SHIP_PROGRESS_BAR_VALUE`, `DEFAULT_SHIP_BOOST_BAR_VALUE`,
    `DEFAULT_SHIP_SHIELD_BAR_VALUE`, `GAME_START_MENU_DEFAULT_MSG`,
    `REWARD_FEATURE_*`, `TOUCH_*`; AS uses differently named constants
    (`PLAYER_SHIP_SPEED`, `PLAYER_SHIP_BOOST_SPEED`, `PLAYER_HEALTH_MAX`,
    `PLAYER_BOOST_MAX`, `PLAYER_SHIELD_MAX`) or literals (`0`, `1..5` in
    `setupRewards`).
  - `timeInterval`/`disabled` property names of JS Timer become
    `getInterval()/isDisabled()` in AS (`CTimer` binding); keep engine binding
    but use consistent naming/helpers in scripts.
- `setStrategyFrame()` (`runstate.as:2240-2253`) iterates active nodes and
  skips frames `>= frameCount`; JS `setBattleTime()` loops full strategy
  `nodeAry` and calls `setFrame(index)` unconditionally. Current data has 3
  frames everywhere, so behavior matches today; document/align if data changes.
- `handleTrainSpawn` hardcodes `640` and `-298` (`runstate.as:1398, 1418, 1423`);
  JS uses `settings.deviceRes_half.w` for the screen edge and literal `-298`.
  Use `Settings.getDeviceSizeHalf().w` for the edge.
- `handleRadarMovement`/`render` viewport literals `1280`, `66` are engine
  design-space adaptations; keep documented, but use `RADAR_SCALE` where
  applicable.
- `mGodMode` mutable developer switch vs JS `GOD_MODE = false` constant:
  deliberate port switch from prior decision; confirm whether to keep or rename.

### R15 — Medium: restart/fade/order differences
- JS `restartGame()` (`runstate.js:423-506`) is async via
  `strategyLoader.loadGroup('-reloadrun-').then(...)`: stops `(run)` sounds and
  re-primes thrust; sets music channel; clears AI data/groups; deletes
  `_buildings_`, `_enemy_`, `_enemy_shot_`, `_player_ship_`, `_train_`; reloads
  in JS order; activates `_buildings_` and adds buildings to active;
  initializes health offsets, enemy/shot strategies, player ship; explicitly
  `playerShip.strategy.addToActiveList()`; `initMiscObjects()`; sorts
  strategies; re-inits cameras/cameras radar list; resets move/easing/HUD text;
  `setupRewards()`; `clearLastDeviceUsed()`; closes `game_over_tree` and calls
  `displayGameStartMenu()`; prepares fade-in with `ESE_GAME_RELOAD`.
- AS `runRestartFade()` (`runstate.as:2332-2357`) fades out, transitions
  `game_over_tree` out **before** cleanup/restart, calls
  `scriptCleanupCallback.call()` (AI cleanup) before `restartGame()`, then
  `restartGame()` (`runstate.as:2106-2142`) synchronously stops sounds/reprimes
  thrust/resets music, releases handles, deletes strategies, loads
  `-reload-`, `initLevel(true)`, sorts, resets level state, pre-updates
  strategies, setupRewards, clear device; then `displayGameStartMenu()`, fade
  in. Differences:
  - order of AI cleanup vs sound/reset/strategy delete, and game-over menu
    close timing;
  - `initLevel(true)` calls `CameraMgr.reset()`/clears/re-adds all cameras
    (including `trainCamera`) vs JS re-init subset; port prior accepted
    adaptation but document; verify menu camera not affected;
  - AS `resetLevelState()` handles `initMiscObjects` equivalent and also
    `mMenuWasActive = true`/pause timers; check game-start transition/pause
    edge case;
  - AS calls `initHud()` inside initLevel (font "Run 1"), JS restart callback
    sets same;
  - AS pre-updates strategies after restart; JS `playerShip.strategy.addToActiveList()`
    + no pre-update in restart callback (only rAF fade-in update); check
    whether nodes render behind game start menu identically;
  - JS catches reload errors and shows page message; AS throws to host error
    display (host adaptation; document).
- JS `ESE_FADE_OUT_COMPLETE` with `ESE_GAME_RELOAD` calls restart; AS runRestartFade
  function handles fade inline. Keep engine coroutine approach but align
  event/order and UI state.

### R16 — Medium: menu pause/resume and pre-update timing behavior
- JS handles `EME_MENU_TRANS_IN` BEGIN / `EME_MENU_TRANS_OUT` END in
  `handleEvent()` (`runstate.js:1003-1062`) with `gameStartStopToggle`,
  crossfade conditions, `pauseGameTimers`/`resumeGameTimers`, shield/shoot
  reset, looping sound pause/resume, and pre-updates strategies on
  `ESE_FADE_IN_START` for `ESE_FADE_GAME_STATE_CHANGE`.
- AS `update()` detects `menuActive != mMenuWasActive`
  (`runstate.as:877-917`) and does the equivalent crossfades/resets/timer
  pause/resume; pre-updates happen in `init()`/`restartGame()` instead of on
  fade-in-start event; `mActiveMenuName` caches the menu name instead of using
  the event's menu argument.
- Behavior is close, but one-frame timing can differ on menu open/close and
  fade-in; align event flow if engine events are available, or document the
  polling adaptation and verify edge cases (focus-loss pause, rapid toggle,
  game over -> restart transition).
- Also verify JS `clearQueue` on game-over event, `ActionMgr.resetLastUsedDevice`
  calls, and `mRestartPicked` guard: AS has these (lines 605-639), but confirm
  event ordering matches JS after state/event changes.

### R17 — High/Open scope: mobile/touch code absent in AS
- JS `runstate.js` still contains:
  - constructor touch callback registration and `leftHandedTouch`
    (`runstate.js:142-152`);
  - `touchShieldHeld` field and reset in menu pause (`runstate.js:396, 1026`);
  - `onLeftTouch`, `onLeftTouchEnd`, `onRightTouch`, `onRightTouchEnd`
    (`runstate.js:2309-2451`).
- JS `startupstate.js:89-98, 175, 255-260` registers touch key codes, chooses
  `(menu_mobile)`, and uses mobile load count; JS
  `settingsmenuscripts.js:298-427` has mobile branches and
  `LeftHandedCheckBox_InitStatus/execute`; `gamedefs.js:267-271` has
  `TOUCH_*`.
- AS has none of these (only `TOUCH_*` omitted; engine has no touch API
  documented in `library/AGENTS.md`). If mobile is in scope, engine work is
  required; otherwise document as a deliberate engine limitation per prior
  decision. See Open Questions.

### R18 — Low/Medium: `init()` order and state fields
- AS `CRunState.init()` order (`runstate.as:179-216`) differs from JS
  constructor order: AS initializes clouds/level/music/reset state before
  spawning AI registration, then sets collision signal and pre-updates, clears
  last device, activates menus, spawns fade; JS registers collision first,
  prepares fade, clears event queue, sets touch/last device, activates menus,
  activates strategies, gets HUD, computes health offsets, clouds, cameras,
  player ship, misc objects, easing/rewards/groupPlayer/music. Most end state
  matches; verify:
  - collision signal availability during initialization/load,
  - `ActionMgr.clearQueue()` equivalent at run entry (host PollEvents clears
    queue each frame),
  - `mShieldOn`/boost reset,
  - initial `player_thrust` priming (R1),
  - `setupRewards()` intentionally only on restart (matches JS),
  - `mMenuWasActive`/pause state vs JS `gameStartStopToggle`/`pauseGameTimers`.
- Document engine-required ordering differences or move steps to match JS where
  safe.

### R19 — Low: dead/extra helpers in runstate/run scripts
- AS-only helpers in runstate: `initLevel`, `resetLevelState`,
  `releaseLevelHandles`, `initClouds`, `initHud`, `initMusic`,
  `resetMusicChannel`, `isBarMin`, `isBarMax`, `getActionPress`,
  `wrapCameraIfPast`, `canCollide`, `incMiniBossHit`, `incWreckHit`,
  `destroyHealthCharacter`, `setStrategyFrame`, etc. Many are engine
  factorization or helper replacements for JS inline code; align naming/order
  and only keep where needed. Some are dead/duplicative (`destroyHealthCharacter`
  vs JS inline; `mMs` fields).

---

## 3. Sprite/AI Scripts (`data/scripts/run/*.as` vs `source/scripts/*.js`)

### A1 — High/Medium: `ai_data.as` vs `aidata.js`
- JS `aidata.js:17-65`: `gAIData` has `playerShipStrategy`,
  `playerShipSprite`, `camera`, `buildings`, `minX`, `maxX`,
  `enemyStrategy`, `enemy`, `enemyShotStrategy`, `groupPlayer`;
  `initAIData()`/`clearAIData()`; `AI_Enemy_Head extends AIHead` with
  `data = gAIData` and `init()` calling `initAIData()`.
- AS `run/ai_data.as:13-115`: `CAIData` omits `groupPlayer` and `enemy`
  (uses `SoundMgr` and active nodes instead), adds `buildingsStrategy`,
  building Y offset arrays, `gBuildingsFallingCount`, `gBuildingListFilled`,
  AI head registry/execution maps (`gAIHeads`, ids), and functions
  `InitBuildingList`, `InitAIData`, `ClearAIData`, `RemoveBuildingData`,
  `RandomInt`, `Add/Has/Remove/ClearAIHead`, `Run_RegisterAndLoadAI`,
  `Run_ClearRunAI`, `RunAIScript`; `AI_Enemy_Head` has an empty constructor
  and calls `InitAIData()`.
- Naming: PascalCase `InitAIData`/`ClearAIData` vs JS `initAIData`/`clearAIData`;
  `RandomInt` lives here rather than utility; building list computed in AS
  because engine lacks dynamic sprite properties (engine adaptation).
- AI registration/load timing: JS scripts register classes at startup and
  `runState.load()` loads AI XML before strategy loader; AS registers AI
  scripts/loads trees in `Run_RegisterAndLoadAI` spawned at `CRunState.init`
  (after strategy load). Verify AI heads/trees available in same frame as
  enemy creation; align function names/fields and cleanup semantics.

### A2 — High: `runscripts.as`, `playership.as`, `health_character.as`, `enemy_shared.as` vs JS scripts
- File split differs from JS:
  - JS `runscripts.js` contains `Explode_animation`, `Building_Die`,
    `EnemyShip_CheckForCollideWithPlayer`, `HealthCharacter_Animation`,
    `HealthCharacter_Hit`.
  - JS `playershipscripts.js` contains `PlayerShip_FireTailAnim`,
    `PlayerShip_ShootLazer`, `PlayerShip_Die`, `PlayerShip_Hit`.
  - AS splits these across `run/runscripts.as`, `run/playership.as`,
    `run/health_character.as`, `run/enemy_shared.as` and adds
    `PlaceholderEnemy_CheckForCollideWithPlayer` (unused) and helpers. Plan to
    align file/section/function naming while preserving AS group list;
    ask before deleting dead functions/files.
- `PlayAnim` (`runscripts.as:13-69`): same algorithm as JS
  `utilityscripts.js:20-77`, but moved out of utility scripts; AS `init` has
  no default `sprite`; fields renamed `mSprite/mFrameCount/...` vs JS
  `sprite/frameCount/...`. Align signature/property names where AS permits.
- `Explode_animation` (`runscripts.as:106-201` vs `runscripts.js:24-127`):
  - AS adds health-character special branch (see R4).
  - AS follows ships by scanning active nodes by unique id
    (`FindActiveSpriteByUniqueId`) and stops following if the ship disappears;
    JS keeps the sprite reference and follows it, recycling the explosion's
    parent node at completion (`strategy.recycle`). AS uses
    `ownerStrategy.destroy`. Engine pool removal is an accepted adaptation;
    preserve JS position/follow math and behavior for non-health ships,
    verify pool vs destroy lifetime (R5/R7).
  - AS `PlayAnim` starts at first coroutine update; JS `PlayAnim` created in
    constructor/recycle and executes next update; `forceUpdate="true"` on
    explode script in AS strategy data is an engine adaptation (verify it
    matches JS initial frame timing).
- `Building_Die` (`runscripts.as:225-248` vs `runscripts.js:132-179`):
  covered by R8 (random), R5 (prepare side effects), R10
  (destroyed/falling/event); also AS destroys node at bottom vs JS
  `toBeDeleted` + recycle; align state tracking/behavior.
- `EnemyShip_CheckForCollideWithPlayer` (`enemy_shared.as:71-101` vs
  `runscripts.js:184-220`):
  - JS constructor caches player ship strategy/camera and `playerShipSprite`;
    execute checks camera in view, calls `checkForCollision(nodeAry, shieldOn)`,
    then returns `true` (stops script) if collision component becomes disabled;
    returns false otherwise each frame.
  - AS resolves player strategy/camera/player each frame from `gAIData` with
    fallback, checks `isCollisionEnabled()` first, checks camera in view,
    computes `checkChildren` from shield child visibility, calls collision,
    and loops forever (no return/stop when disabled). Align wrapper logic and
    name/location; keep engine strategy/boolean binding adaptation.
- `HealthCharacter_Animation` (`health_character.as:11-21` vs
  `runscripts.js:225-251`): matches (PlayAnim 1.5 loop); keep.
- `HealthCharacter_Hit` (`health_character.as:29-54` vs
  `runscripts.js:256-297`): covered by R4/R5; JS also checks
  `projectileSprite.parentNode.name === 'player_shot'` (AS uses node id ==
  `PLAYER_SHOT_ID`; equivalent for data but note), JS recycles specific hit
  node + `'help'` in execute, AS destroys all health/help immediately in hit.
- `PlayerShip_FireTailAnim` (`playership.as:12-24` vs
  `playership.js:26-55`): JS has a `pause` flag initialized true in `recycle`
  and toggled by runstate; AS script checks `sprite.isVisible()` instead and
  runstate only toggles sprite visibility (no `pause` field). Behavior matches
  while visibility is the only toggle, but code/naming differs; decide whether
  to restore a pause-like flag (e.g., data/state or runstate toggles visible as
  engine analog) and document.
- `PlayerShip_ShootLazer` (`playership.as:38-104` vs
  `playership.js:60-154`): logic matches; AS uses `const` local speed/ship
  node lookups, JS instance fields; AS destroys shot node vs JS recycle; AS
  adds null checks for `playerShip_object`; align names/order/comments and
  shield/sweep behavior remains JS.
- `PlayerShip_Die`/`PlayerShip_Hit` (`playership.as:111-158` vs JS
  `playership.js:159-246`): logic matches; check event/sound names and
  destroy/recycle adaptation; JS `PlayerShip_Hit` `recycle` creates explode
  sprite via `playerShipStrategy.create('explode').get()`; AS prepare matches.
- `Wreck00Shot_Hit`/`Boss00Shot_Hit` (`wreck00.as:92-95`,
  `boss00.as:313-316`): JS recycles the shot node immediately
  (`wreck00scripts.js:225-249`, `boss00scripts.js:187-211`); AS only hides
  it and lets flight script destroy at out-of-view/lifetime end. This changes
  node lifetime/collision timing (engine `recycle` vs `destroy`); align if
  engine supports hiding/reuse semantics or document adaptation.
- `run/runscripts.as` `PlaceholderEnemy_CheckForCollideWithPlayer` is unused
  port leftover (not referenced by data); request approval to remove.
- `shared_utilities.as` / `shared_sprite_utilities.as` / `shared_visual_utilities.as`:
  functions present (`Hold`, `WrapDelta`, `RandomArbitrary`, `ClampValue`,
  `ShuffleIntArray`, `MakeNodeStateKey`; `NSpriteUtils::ColorTo/AlphaTo/Play`;
  `NVisualUtils::ColorTo`). `ClampValue`, `MakeNodeStateKey`, `NSpriteUtils::Play`
  are unused; helper naming vs JS utility classes; see F5.

### A3 — High/Medium: Wreck00 (`wreck00.as`, `wreck00_ai.as` vs `wreck00scripts.js`, `wreck00aiscripts.js`)
- Naming/logic differences:
  - AS methods PascalCase: `PickPathShape` (`wreck00_ai.as:369`),
    `PathOffset` (`:396`), `Hover` (`:415`), `GetLegT` (`:513`),
    `CountLocks` (`:134`) vs JS `pickPathShape`, `pathOffset`, `hover`,
    no `GetLegT` (uses `easingX` time/totalTime), `countLocks`.
  - State moved from JS sprite fields to `CWreck00Data`
    (`wreck00_ai.as:36-45`): fields named `building`/`shaking`/`shootPlayerTime`
    instead of JS `targetBuilding`/`shakingBuilding`/`shoot_player_time`;
    `hitCount` is in runstate `mWreckHitIds/mWreckHitCounts`; `ramTime` in
    `CWreck00Data` is unused vs JS `sprite.ramTime` updated in runstate.
  - `AI_Wreck00_Group.countLocks` iterates active enemy nodes and calls
    `WreckData`, while JS iterates `gAIData.enemy` and checks node userId
    `WRECK00_SHIP_ID` + collision enable + targetBuilding.
  - `AI_Wreck00_Roam.evaluate` uses `gAIData.buildings` (already pruned) and
    `IsBuildingTargeted` (wrecks + bosses, no health) vs JS `buildings` with
    `destroyed === undefined`, enemy target scan; target selection behavior
    differs with destroyed/targeted buildings (R3/R5/R10).
  - `AI_Wreck00_Roam.PathOffset`/`GetLegT` uses `mElapsed`/`mTime` instead of
    JS `easingX.time/totalTime`; verify exact phase during leg start/settle
    (see `wreck00_ai.as:396-516` vs JS `wreck00aiscripts.js:335-347,364-390`).
  - `Wreck00Ship_Shoot` hardcoded distance/shield inconsistency (R9).
  - `Wreck00Ship_Die` spin sign (R6), prepare-time side effects (R5),
    `RemoveWreckData` cleanup is present.
  - `Wreck00_IsShaking` helper is AS-only (JS reads `sprite.shakingBuilding`);
    keep per approved cross-group query architecture or align data naming.
  - `AI_Wreck00_Descend.init` lacks JS `sprite.hitCount = 0` (runstate map
    handles counts); `CWreck00Data.shootPlayerTime` vs JS snake case; align.
  - `AI_Wreck00_DescendToBuilding` AS adds `building is null` guard; JS only
    checks collision enabled; harmless safety but note.
  - `AI_Wreck00_DestroyBuilding` AS creates `mShakeLevel` arrays and
    `CreateShakeLevel` helper vs JS `shakeRun` arrays literal; behavior same;
    AS sets `data.building=null` before `prepare("die")` vs JS prepares then
    sets `targetBuilding=null`; and building count/list timing (R5/R10).
  - `AI_Wreck00_Base` class vs AS `CWreck00Node` wrapper; function names/fields
    align.

### A4 — High/Medium: MiniBoss00 (`miniboss00.as`, `miniboss00_ai.as` vs JS)
- `MiniBoss00Ship_Die` (`miniboss00.as:115-183`):
  - extra `Hold( 500 )` (R7);
  - `burstTime` uses `RandomArbitrary` instead of JS `randomInt` (R8);
  - `MiniBossRandomPointOnShip`/`MiniBossTriangleArea` helpers vs JS
    `randomPointOnShip`/`triangleArea` methods; AS uses collision accessors
    and has a default polygon/point fallback that differs if polygons are
    empty/zero-area (verify); `sprite.transformPoint(local)` vs JS
    `sprite.matrix.transformPoint` adaptation;
  - `MiniBoss00Ship_Die` destroys node after Hold and calls `RemoveAIHead`
    then; JS leaves AI until recycle at end; data `CMiniBossData` never removed
    (R11).
- `MiniBoss00Mine_Drop` (`miniboss00.as:195-263`):
  - uses `pow(2.718281828, -drag*dt)` instead of JS `Math.exp` (engine math
    addon lacks `exp`; document approximation or use a library exp if added);
  - `RandomArbitrary` for mine scatter/interval in `miniboss00_ai.as:209,225`
    should be `randomInt` (R8);
  - collision uses shield child visibility vs JS `shieldOn` (adaptation);
  - destroys node vs JS recycle.
- `miniboss00_ai.as`:
  - `mNode.data.moveX` (CMiniBossData) vs JS `sprite.moveX`; `hitCount` missing
    from data because runstate map stores it; JS init sets `sprite.hitCount=0`;
  - sound calls via `SoundMgr.play/fadeTo` instead of
    `groupPlayer.getSound(...).play/fadeTo`; behavior equivalent if sound
    names/volumes match (verify `fadeTo` end actions/loop flags: AS
    `SoundMgr.play(..., true)` vs JS `.play(true)`);
  - `AI_MiniBoss00_DropMines` guards `elapsed > 0` around velocity calc (JS
    divides directly); fine, note;
  - class methods/names mostly match `init/reset/evaluate`; align formatting
    and JS field names where data structs allow.

### A5 — High/Medium: MiniBoss01 (`miniboss01.as`, `miniboss01_ai.as` vs JS)
- `MiniBoss01Ship_Die` (`miniboss01.as:40-78`):
  - `alive` moved from `sprite.alive` to `CMiniBossData.alive`; JS sets false
    in recycle/prepare (R5); AS sets at coroutine start; `MiniBoss01` die
    function does not remove `CMiniBossData` (R11);
  - `RemoveAIHead` at end vs JS doesn't explicitly remove AI script (recycle
    ends it), verify one-frame movement equivalence; no Hold.
- `AI_MiniBoss01_Descend.init` omits `sprite.hitCount = 0` because runstate
  map tracks hits; sets `alive = true` same as JS; sound calls via SoundMgr.
- `AI_MiniBoss01_Seek_and_Destroy` logic matches JS (`mEasingX/Y`, wrap,
  inViewX, flip, Y flush); names/fields differ (`mNode.data.alive` vs
  `sprite.alive`).

### A6 — High/Medium: Pest00 (`pest00.as`, `pest00_ai.as` vs JS)
- `Pest00_ApplyShotHit` (`pest00.as:24-76`) is an AS-only helper that moves
  JS `collisionCallBack` logic into `(run)` data; logic matches JS spin hits
  (`data.hitCount = PEST00_SHIP_HIT_COUNT - 1` on knockout) but verify:
  - `data.spinning`/`spinHitCount` reset and hit counts vs JS sprite fields;
  - helper lookup by unique id and creation fallback is extra; keep if needed
    for cross-group state or move state to data and keep helper only query/mutate.
- `Pest00Ship_Die` (`pest00.as:83-120`): spin sign reversal (R6);
  `RemoveAIHead` at coroutine start vs JS prepare removal (R5);
  `RemovePest00Data` at end is good.
- `Pest00Shot_Fire` (`pest00.as:129-227`): formula/logic matches; uses
  `NEasing::ease` vs JS `gSineIn` closure; shield child visibility vs JS
  `shieldOn`; destroy vs recycle; `DegPerSecToRadPerMs` helper vs JS precomputed
  constants; fine but align names/fields.
- `pest00_ai.as`:
  - `AI_Pest00_base` helper methods moved into `CPest00Node`
    (`ShipDeltaX`, `FaceAngle`, `ApproachSpeed`, `MoveForward`, `BandAngle`,
    `AvoidShip`, `Weave`, `ApplyRot`, `SpinTargetRate`, `SpinStep`,
    `FireMissiles`, `SteerToStopPoint`, `InView`) vs JS camelCase methods in
    `AI_Pest00_base`; rename to exact JS names and preserve order/body.
  - `CPest00Data` has all JS state fields except `ramTime` (runstate
    `mRamTimes` handles); JS `AI_Pest00_Descend.init` resets `ramTime = 0`;
    ensure new spawn resets runtime ram state (or move `ramTime` into data).
  - `AI_Pest00_Roam/AvoidPlayer/PickWaypoint` etc match formulas; AS uses
    `PickWaypoint` vs JS `pickWaypoint`, `AvoidPlayer` vs `avoidPlayer`.
  - `AI_Pest00_Flee` helpers `NewSwoop`, `FindShot`, `FleeHeading` vs JS
    camelCase; `FindShot` active nodes vs JS `nodeAry` (equivalent active);
    `mShot` handle vs JS `_shot`; `RandomArbitrary`/`RandomInt` match JS
    `Math.random`/`randomInt` (verify each).
  - `AI_Pest00_SpinControl`/`Volley`/conditions match.
  - Data map `CPest00Data` not removed until die end; okay; `RemovePest00Data`
    present.
  - AS uses `MATH_PI` approximations; check no angle drift issues.

### A7 — High/Medium: Pest01 (`pest01.as`, `pest01_ai.as`, `pest01_leaves.as` vs `pest01scripts.js`, `pest01aiscripts.js`)
- Split: JS has one `pest01aiscripts.js` containing group + base + leaves +
  conditions; AS splits `pest01_ai.as` (group) and `pest01_leaves.as` (base
  helpers + leaves + conditions) and puts spawn/kill helpers in `pest01.as`.
- `Pest01_Killed` helper (`pest01.as:51-74`): synchronously disturbs swarm,
  clears `data.swarmAlive`, calls new `swarm.memberDied(slot)` (JS has no
  `memberDied`; JS die script constructor sets `sprite.swarmAlive = false` at
  prepare and group loops skip dead members). `Pest01Ship_Die` also sets
  `swarmAlive=false`, frame 1, `RemoveAIHead`; `Pest01Ship_Die` never calls
  `RemovePest01Data` (there is no such function) and `ClearPest01Data` only
  runs at full run cleanup; `gPest01Data/gPest01Ids` entries leak for dead
  nodes.
- `Pest01Ship_Die` spin sign reversal (R6); `Run_SpawnPest01Swarm`
  (`pest01.as:19-42`) implements JS `RunState.spawnSwarm`
  (`runstate.js:1722-1736`) in `(run)` group: computes x, gets group, starts
  swarm, creates six `pest01_ship`s and adds members; JS sets
  `swarmActive=true` in spawnSwarm, AS sets it in runstate after call; helper
  early-returns if group null (JS assumes exists); `InitAIData` fallback is
  AS extra. Move/align with JS name/owner if cross-group constraint allows.
- `Pest01Group` in `pest01_ai.as`:
  - `SetRoamMode` vs JS `setRoamMode`;
  - `memberDied` extra; `clear` same fields; `startSwarm`, `addMember`,
    `disturbSwarm`, `pickWaypoint`, `pickRegroupPoint`, `updateRoamMode`,
    `startAvoid`, `startRun`, `huntTarget`, `evade`, `allRegrouped`, `update`
    mostly match; verify state fields `dx/dy/turnRate/jink/shipDx/chased` vs
    JS `_dx/_dy/_turnRate/_jink/_shipDx/_chased` and exact logic order;
  - `startSwarm`/`pickRegroupPoint` recompute center min/max locals instead of
    constants; same values; `update` captures elapsed once vs JS repeated
    highResTimer.elapsedTime (same frame value); descending guard `elapsed > 0`
    extra; `memberDied` sets slot null; `allRegrouped` null checks.
- `pest01_leaves.as`:
  - `CPest01Node` bundles JS `AI_Pest01_base` helpers; rename methods
    `ShipDeltaX/InView/Face/FaceToward/MoveByVelocity/TurnIntoBand/WrapX/
    Separate/AvoidShip/SteerVelocity/ArriveAt/Shoot/Flock` to JS camelCase
    names (`shipDeltaX`, `inView`, `face`, `faceToward`, `moveByVelocity`,
    `turnIntoBand`, `wrapX`, `separate`, `avoidShip`, `steerVelocity`,
    `arriveAt`, `shoot`, `flock`).
  - `CPest01Data` matches JS sprite fields (`slot`, `swarmAlive`, `regrouped`,
    `vx`, `vy`, `faceAngle`, `wiggleAngle`, `wiggleRate`, `fireTime`) but
    `AI_Pest01_Group.addMember` assigns data fields vs JS sprite properties;
    `Pest01_Killed` data cleanup missing.
  - `AI_Pest01_Scatter/Regroup/Shoot/Flock/Spawn/Calm` logic matches JS;
    `FindShot`/shoot create/prepare uses engine implicit object vs JS
    `_shootSprite`; `Shoot` sound `SoundMgr.play("(run)","pest01_shot")` vs
    `groupPlayer.play('pest01_shot')`; `RandomArbitrary`/`RandomInt` check
    matches JS `Math.random`/`randomInt`.
  - `AI_Pest01_Group.huntTarget`/`evade` etc formulas match JS; verify `Side`
    / `runDir` sign and `max(1, elapsed)` etc.
  - `Pest01Shot_Fire` (`pest01.as:135-190`): uses `CPest01Data` shooter
    velocity (`vx/vy`) instead of JS sprite fields; matches formula, but if
    data missing uses 0 (JS sprite fields always exist); shield visibility vs
    `shieldOn`; `Settings.getDeviceSize().w` matches JS `settings.deviceRes.w`;
    destroy vs recycle. Good otherwise.

### A8 — High/Medium: Boss00 (`boss00.as`, `boss00_ai.as` vs JS)
- `Boss00Ship_Die` (`boss00.as:96-185`):
  - extra `Hold(500)` (R7);
  - hides beam from cached `data.beamSprite` (populated in StartAttack); JS
    finds child `boss00_beam` at die time (`boss00scripts.js:283-285`) — if
    boss dies before StartAttack/cache mismatch; align find-child behavior or
    cache initialization;
  - `RemoveAIHead`/event/hide/restore happen at coroutine start vs JS
    constructor/recycle at prepare (R5);
  - `Boss00Ship_Hit`/`Boss00Shot_Hit` match JS behavior with destroy/recycle
    adaptation; `Boss00_IsVulnerable`/`Boss00_ApplyShotHit` are AS helpers
    replacing direct JS `sprite.vulnerable`/collision handler; logic matches
    JS hit bar -> interrupted/fireInterval/health/die, but verify exact order
    of `prepare('hit')`, sound, hit bar, health, die/score when called from
    `cross` (see `runstate.as:2045-2067` vs `runstate.js:828-868`).
- `Boss00Shot_Fire` (`boss00.as:193-308`): logic matches JS (sideSign/up/
  loopTurnSign, launch time, homing/lock, animation toggle, wrap, shield,
  lifetime); uses shield visibility, destroys node vs recycle; verify frame
  toggle `1 - currentFrame` and `getCurrentFrame`; sound names none.
- `boss00_ai.as`:
  - Helpers moved from JS `AI_Boss00_base` to `CBoss00Node`:
    `SetBarsVisible`, `ShootPlayer`, `RestoreBuilding`, `WrapDistX`,
    `WrapDeltaX`, `GatherTargets`, `SelectDescendBuilding`,
    `SelectNextBuilding`, `PickSpotX`, `IsSpotClear`; rename to JS camelCase
    (`setBarsVisible`, `shootPlayer`, `restoreBuilding`, `wrapDistX`,
    `wrapDeltaX`, `gatherTargets`, `selectDescendBuilding`,
    `selectNextBuilding`, `pickSpotX`, `isSpotClear`). Missing `stepBeam`
    helper (AS inlines execute+setScale in Grow/Retract; behavior same; align
    if desired).
  - `CBossData` maps JS sprite fields; verify names match
    (`healthBarCtrl`, `hitBarCtrl`, `bossHealth`, `bossHitBar`, `fireInterval`,
    `vulnerable`, `interrupted`, `targetBuilding`, `buildingBaseX/Y`,
    `beamSprite`, `shootTime`); AS good; `RemoveBossData` at die end; Hold
    timing (R7).
  - `AI_Boss00_Descend.init` uses `findChild("UIBossHealthBar")` /
    `getControl()`; JS uses child names same; sets collision disabled and bars
    hidden/vulnerable false/fireInterval etc; matches JS order; `gAIData` target
    selection uses AS `InitBuildingList`/`IsBuildingTargeted` differences
    (R3/R10).
  - `AI_Boss00_PickAndMoveToBuilding`: logic matches JS including
    near-only/empty-spot/charge chance/phased movement; `mNode.onlyNearTargets`,
    `freeCount` scratch on node vs JS instance fields; verify `moveX` wrap,
    collision re-enable/vulnerable/bars reset, callback ordering.
  - `AI_Boss00_StartAttack/GrowBeam/Destroy/Shoot/RetractBeam/SaveBuilding/
    EndAttack/StartHold/OverBuilding/Interrupted`: logic matches JS; AS
    `GrowBeam` uses `beamSprite.getSize().w` vs JS `beamSprite.objData.size.w`;
    since scale reset to 1 before grow this is usually equivalent; verify.
    `AI_Boss00_Destroy` `Math.round` -> `int(x+0.5)` matches positive amp
    rounding; `prepare("die")` target ordering with R5/R10; `SetBossVulnerable`
    wrapper replaces direct field writes (engine cross-group query); keep or
    inline via data pointer logic.
  - All AI class/leaf names match JS; only helper method names/casing and
    state-location differences.

### A9 — Low/Medium: `game_defs.as` vs `gamedefs.js` + runstate constants
- All numeric values verified equal for the constants that exist in both.
- Naming mismatches:
  - AS uppercases JS `pixel_per_sec_100/200/300`, `passive_shooter_time`,
    `aggressive_shooter_time`, `destroy_building_shooter_time` as
    `PIXEL_PER_SEC_*`, `PASSIVE_SHOOTER_TIME`, etc.
  - AS renames JS `PLAYER_SHIP_TOP_SPEED` -> `PLAYER_SHIP_SPEED`,
    `PLAYER_SHIP_BOOST_TOP_SPEED` -> `PLAYER_SHIP_BOOST_SPEED`,
    `DEFAULT_SHIP_PROGRESS_BAR_VALUE` -> `PLAYER_HEALTH_MAX`,
    `DEFAULT_SHIP_BOOST_BAR_VALUE` -> `PLAYER_BOOST_MAX`,
    `DEFAULT_SHIP_SHIELD_BAR_VALUE` -> `PLAYER_SHIELD_MAX`; adds
    `HEALTH_CHARACTER`, `HEALTH_HELP`, etc. (some JS constants were local to
    runstate.js and moved into shared defs; okay but keep exact JS names).
  - Missing in AS: `RADAR_SCALE`, `GAME_START_MENU_DEFAULT_MSG`,
    `REWARD_FEATURE_*`, `MOVE_LEFT_RIGHT`, `TOUCH_*`; relocated/renamed as
    noted. Align names and add missing constants (except touch if out of
    scope) so scripts can use JS names directly.

### A10 — Verified data/wiring parity/adaptation notes
- `.ai` XML files byte-identical (diff clean) between JS and AS.
- `run/game_defs.as` values match JS; `building.loader` active node order
  matches `gBuildingTypeOrder` mapping (currently).
- Strategy XML differences observed:
  - `enemy.strategy`: AS removes `ai="true"` from AI script lines and adds
    `forceUpdate="true"` to the `explode` script; likely engine-required
    (verify/document in phase).
  - `playerShip.strategy`, `upper_hud.strategy`: AS uses `<filePath>` control
    files (`shieldbar.ctrl`, `boostbar.ctrl`, `healthbar.ctrl`,
    `runprogressbar.ctrl`) instead of inline spriteList/stencil; engine
    adaptation from Vulkan.
  - Extra strategy/loader layout: AS consolidates JS per-strategy loaders into
    `run.loader`/per-strategy loader files; `loaderListTable` group names use
    `-reload-` vs JS `-reloadrun-`. Verify order/behavior; align names if safe.
  - `runstate.js` loads AI XML before strategy loader; AS loads AI XML in
    `Run_RegisterAndLoadAI` at run init after startup load; verify.
- Sound IDs used in AS scripts all exist in AS sound lists; JS references
  `mini_boss_00_descend` and AS uses it; no missing sound name found.
- `Buildings`/`AIData` checks currently include targets not killed; see R3/R10.

---

## 4. Menu, Settings, and Key Binding Scripts (`data/scripts/*.as` vs `source/scripts/*menuscripts.js`)

### M1 — High: `menu.as` vs `menuscripts.js` structural/behavior differences
- JS uses script classes (`Control_OnActive`, `Control_OnSelect`,
  `Menu_TransIn`, `Menu_TransOut`, `Menu_Show`, `Menu_Hide`, `Control_Disabled`,
  `Control_Inactive`, `Control_Hidden`, `Base_Control_Active`,
  `Control_Active`, `Control_Solid_Active`, `Base_Control_Selected`,
  `Control_Selected_Dispatch_Exe`, `Control_Selected_Dispatch_Exe_Act`,
  `Control_Selected_Visible`, `Control_Solid_Selected_visible`,
  `Control_Selected`, `Control_Solid_Selected`, `Control_Selected_frame_highlight`,
  `Base_Control_Fast_Selected`, `Control_Fast_Face_Selected`,
  `Control_Fast_Face_Selected_Act`, `Control_Fast_Face_Selected_Exe_Act`,
  `Control_Fast_Selected`, `Control_Fast_Solid_Selected`,
  `Control_slider_btn_Selected`, `ConfirmBtn_execute`).
- AS `menu.as` uses coroutine/functions for many of these (engine script model);
  names mostly preserved:
  - Missing `Control_Fast_Face_Selected_Exe_Act` (`menuscripts.js:815-851`);
    AS has Face_Selected/Fast_Selected/etc but not Exe_Act. Check if any data
    references it (none currently in AS after diff; still missing JS function).
  - `Control_Fast_Selected` AS uses hiHSV `1.5` and `Control_Fast_Solid_Selected`
    uses `1.3` (`menu.as:296-312`); JS `Base_Control_Fast_Selected` always
    `1.7` (`menuscripts.js:742-950`). Fix to 1.7 for both, and add missing
    `Control_Fast_Face_Selected_Exe_Act` behavior (dispatch SELECT_EXECUTE +
    REACTIVATE after 80 ms, set default color).
  - `Menu_TransOut` (`menu.as:25-34`) sets `menu.setAlpha(1.f)` then fades to
    0 and sets `visible=false`; JS `menuscripts.js:112-148` sets visible true
    and fades from current alpha to 0, only dispatches `TRANS_OUT END` on
    complete (does not force alpha 1 or visible false in script). Align alpha
    start/visibility/dispatch behavior (check how JS menu manager hides after
    transition; engine may require visible false; test).
  - `Menu_Show/Menu_Hide` outcomes match; `Menu_TransIn` matches fade 250;
    `Control_Disabled/Inactive/Hidden` match visually.
  - `Control_Active`/`Control_Solid_Active`/`Selected` colors and timing match
    JS; `Control_Fast_*` uses `Hold(80)` coroutine vs JS timer 80 ms; verify
    timing; `Control_Fast_Face_Selected_Act` matches JS reactive dispatch.
  - `Control_OnActive/OnSelect` sound calls match; return behavior implicit in
    AS coroutine.
  - `GameOver_Ok_execute` is AS-only replacement for JS `action_event
    restart_game` control action (`game_over.menu`/`runstate.js:1088-1096`),
    because engine menu supports different action types; keep if engine
    limitation or add engine action support (Open Questions).
  - `Meter_OnStart/Stop/Clear` (`menu.as:323-349`) and `Ctrl_*` helpers are
    port/engine leftovers not in JS invaders scripts; request cleanup decision.
- `data/objects/2d/menu` differences affect menu scripts:
  - JS `key_binding_button_label.ctrl` has `<script changed="Control_Selected_Visible"/>`;
    AS label control lacks it, so AS `keybindbtn.as` cannot animate changed
    labels (and doesn't call `prepare`).
  - JS `key_binding_reset_button.ctrl` select scripts use
    `Control_Selected_Dispatch_Exe_Act`; AS uses `Control_Selected_Dispatch_Exe`
    (and different frame script) — verify intended selection behavior.
  - JS menu text/controls have no extra desktop resolution/fullscreen/apply/
    exit controls; AS adds them and extra control files. See M3/M4 and Open
    Questions.

### M2 — High: `confirmbtn.as` vs JS `ConfirmBtn_execute`/confirmation flow
- JS `menuscripts.js:955-998` `ConfirmBtn_execute`: sets
  `actionType = ECAT_BACK` default; for `Key_Binding_reset_btn` sets
  `actionType = ECAT_SCRIPT_EXECUTE` and `executionAction = 'keybindReset'`;
  confirmation yes button has JS custom script `keybindReset="Control_OnKeybindReset"`
  (`confirmation.menu:50`) and its own action defaults to back.
- AS `confirmbtn.as:8-32` handles both `exit_btn` (`actionType="quit_game"`)
  and `Key_Binding_reset_btn` (`actionType="back"`,
  `executionAction="keybind_reset"`), then `ConfirmYesBtn_execute` calls
  `KeyBindBtn_reset(control)` based on `getExecutionAction()`; confirmation
  data yes_btn has `execute="ConfirmYesBtn_execute"` and action `back`.
- Differences: action type/script-key mechanism (engine lacks
  `ECAT_SCRIPT_EXECUTE` action type in XML parser/control? JS library note in
  its AGENTS.md says supported in JS; AS engine C++ does not), naming
  `keybindReset` vs `keybind_reset`, extra exit confirmation handling, and
  `KeyBindBtn_reset` flow (also missing `EME_MENU_BACK_ACTION` dispatch because
  AS yes button action triggers back; verify event timing).
- Decide whether to add engine support for JS action types/script keys (more
  faithful) or keep documented AS workaround; align names/data if workaround
  kept.

### M3 — High: `keybindbtn.as` vs `keybindmenuscripts.js`
- Differences:
  - JS `KeyBindBtn_init` only disables each device label if nonconfigurable;
    AS additionally disables the whole `control` if every device is
    nonconfigurable (`keybindbtn.as:15-35`). JS does not; check menu nav
    behavior.
  - JS `bindButtonPress` ignores `Enter` and `Escape` (string codes,
    `keybindmenuscripts.js:125-127`); AS ignores only Escape on keyboard
    (`keybindbtn.as:80` checks `(deviceId != KEYBOARD) || (code != ESCAPE)`),
    so Enter can be bound in AS unlike JS. Align key filtering (including
    engine key code mapping for Enter/Return).
  - JS calls `labelCrtl.prepareSpriteScript('changed')` after updating a label
    and for unbound-action label (`keybindmenuscripts.js:136-154`); AS does not
    (and label control data lacks `changed` script). Add label data script and
    call equivalent if available; verify.
  - JS `KeyBindBtn_event` receives event object and tests keyboard/mouse/gamepad
    `instanceof` + event type; AS binding receives `(control, type, code)` and
    checks engine event constants; engine adaptation; verify key/mouse/gamepad
    codes and selected/action-gating match.
  - JS `Control_OnKeybindReset` dispatches `EME_MENU_BACK_ACTION` after
    resetting bindings and re-preparing each row; AS `KeyBindBtn_reset`
    (`keybindbtn.as:127-145`) resets and calls `KeyBindBtn_init` directly but
    does not dispatch back action (relies on confirmation `back` action) and
    is called from `ConfirmYesBtn_execute`; align if engine action flow
    permits, or document.
  - Data: `key_binding_button_label.ctrl` missing `changed` script;
    `key_binding_scroll_box.ctrl` missing `fullscreen_toggle` row; JS
    `controllerMapping.json` has `fullscreen_toggle` action, AS mapping does
    not (because AS added fullscreen checkbox). Decide UI parity (Open
    Questions).
  - `KeyBindBtn_init` uses `findControl` vs JS `findSubControlByName`,
    `getDeviceActionStr` out parameter vs array; engine binding adaptation;
    keep JS naming for script functions (already same).

### M4 — High: `menusettings.as`, `deadzoneslider.as`, `fullscreencheckbox.as`, `resolutionbtn.as`, `applybtn.as` vs `settingsmenuscripts.js`
- JS `settingsmenuscripts.js` implements classes:
  - `SoundCheckBox_InitStatus/execute`, `SoundEffectCheckBox_InitStatus/execute`,
    `SoundMusicCheckBox_InitStatus/execute`, `SoundDialogCheckBox_InitStatus/execute`;
    updates `settings.user` and localStorage, toggles menu control states,
    plays/stops music.
  - `DeadZoneSlider_InitStatus/execute`: mobile vs desktop branch; stores
    `touchDeadZone` or `stickDeadZone`; applies immediately on execute (script
    bound to control execute) and saves.
  - `LeftHandedCheckBox_InitStatus/execute` (mobile).
- AS `menusettings.as`: sound checkbox functions with same names, using
  `Settings.get*/set*`, `Settings.saveSettings()`, and `SoundMgr.setEnabled/
  setTypeEnabled/play/stopGroup`; equivalent behavior adapted to engine sound
  flags (JS sound.js reads settings.user on play; AS CSoundMgr keeps explicit
  flags). Check exact sequencing/naming.
- Dead zone:
  - AS `deadzoneslider.as` uses Vulkan-style `DeadZoneSlider_init/transIn/
    select/change` plus `CDeadZoneSlider` class, an Apply button enables when
    changed, and `ApplyBtn_execute` commits `Settings.setGamePadStickDeadZone`
    and `Settings.saveSettings` together with fullscreen/resolution. JS has no
    Apply button; `DeadZoneSlider_execute` commits immediately as an integer
    fraction conversion (`Math.trunc(curValue) * 0.01` stored as 0.00-0.70) and
    saves; JS `DeadZoneSlider_InitStatus` sets slider `*100`.
  - AS `fullscreencheckbox.as`, `resolutionbtn.as`, `applybtn.as` are port
    additions (Vulkan engine settings UI) with no JS invaders counterpart
    (except JS `fullscreen_toggle` key action and settings menu sound/deadzone
    controls). Behavior/UI differs: Apply flow, `Device.changeResolution`,
    `CSize` list, settings save; JS only has sound/deadzone controls in
    settings menu and fullscreen toggle key action.
  - Decision needed: keep engine desktop controls/scripts as documented port
    adaptation or align menus/settings to JS source (would remove extra
    controls/files; ask before deleting).
- Missing mobile `LeftHandedCheckBox_InitStatus/execute` and mobile branches
  (see R17/F7).

### M5 — Medium: `defs.as`, `uidefs.as`, `state_defs.as`
- AS `defs.as` defines `NEvents`, minimal `NKeyCodes` (`RETURN`, `ESCAPE`),
  `NDeviceId`, `NObjectParams`, unused `NActionPress`; JS library/definitions
  use different names/values for events/actions/menu events; script code uses
  engine enum names consistently (engine adaptation), but missing JS state
  events (F3) and key codes (Enter/Return handling in M3) affect script parity.
- AS `uidefs.as` duplicates `NMenuEvent` values/names (`NMenuEvent::TRANS_IN`,
  `TRANS_OUT`, `SELECT_EXECUTE`, `REACTIVATE`, etc.) and `NControlState`;
  compare numeric values with JS `menuDefs`/`uicontrolDefs` (values appear
  used consistently with engine, no gameplay issue). Ensure any new JS event
  constants added in F3 match `statedefs.js`.
- `NActionPress` duplicate in `defs.as` shadows/duplicates engine-registered
  `EActionPress`; unused; candidate cleanup.

---

## 5. Cross-Cutting Engine Adaptations (keep vs align)

These are not automatically bugs; they explain structural differences and
should be documented in `AGENTS.md` / code comments where retained:
1. **Script model**: JS classes with `execute()`/`recycle()` become AngelScript
   coroutine functions with `Suspend()` loops because the engine runs object
   scripts as contexts each frame. Preserve JS function names/order inside
   functions, but coroutine control flow differs (see F5/R5).
2. **Entity state**: JS attaches dynamic fields to sprites; ill-suited to AS
   wrappers, so AS uses typed data records/maps (`CWreck00Data`, `CPest00Data`,
   `CPest01Data`, `CMiniBossData`, `CBossData`) and `ScriptMgr` query/call
   helpers. Keep data records (engine need) but mirror JS field names and
   ownership/cleanup.
3. **Node pooling**: JS `strategy.recycle(node)` pools and resets nodes; AS
   `CStrategy::destroy(node)` destroys and creates new nodes. Scripts must
   not assume reset state unless explicitly reset in init; use destroy
   consistently and preserve JS state-reset logic on new spawn.
4. **Cross-group state**: `(main)` vs `(run)` script groups are separate
   modules; JS imports objects/functions directly, AS uses
   `ScriptMgr.call/callBool`, `DispatchEvent`, or `scriptCleanupCallback`.
   Current `Boss00_IsVulnerable`/`ApplyShotHit`, `Pest00_ApplyShotHit`,
   `Pest01_Killed`, `Wreck00_IsShaking`, `Run_*` helpers are the adaptation;
   keep helpers minimal and synchronous, document in `AGENTS.md`.
5. **Input/menu/audio managers**: C++ `PollEvents`, `CMenuMgr.handleEvent`,
   `CSoundMgr.update`, `CActionMgr` replace JS event/action/audio wiring;
   scripts must not duplicate them (per `AGENTS.md`). Sound uses `SoundMgr`
   direct group/ID APIs instead of JS `groupPlayer`, and `CMenuMgr` handles
   cursor/events. Align script calls/names and verify behavioral parity.
6. **Rendering**: Vulkan `Device`/`StrategyMgr`/`MenuMgr` replaces JS WebGL;
   AS renders design-space camera viewports (`Device.setViewport`) vs JS raw GL
   viewport. Keep engine adaptations; ensure render/transform order matches.
7. **Loading/threading**: engine load thread / main-thread sounds / script-group
   builds impose a different startup flow than JS promise `Promise.all`.
   Keep engine-required threading (documented in `AGENTS.md`) but align event
   names, timing windows, progress counts, and failure handling where possible.

---

## Suggestions
1. Treat `javajcript-webgl-game-engine/invaders/source/**` as the canonical
   source for all script logic/order/names. When an engine requirement forces
   a difference, add a short `// PORT:` comment in the AS file stating why (no
   broad refactor).
2. In each phase, before editing, diff the AS file against the JS file
   function-by-function and keep a checklist of function names/order. Prefer
   renaming/moving AS helpers back toward JS structure over adding new helpers;
   keep data records only where AngelScript requires them.
3. For JS constructor/recycle side effects that AS `prepare()` delays, add
   small synchronous helpers called at the same points as JS prepares (or ask
   for a library binding to execute state-only init immediately). Name helpers
   after the JS constructor/recycle behavior and keep call order identical.
4. For state maps in runstate/AI, move per-enemy fields (`hitCount`, `ramTime`,
   `targetBuilding`, `shakingBuilding`, `shoot_player_time`, etc.) into the
   owning enemy data record instead of parallel runstate arrays, matching JS
   ownership and automatically resetting on new nodes; clear data when nodes
   die. This reduces the number of cross-group helpers needed.
5. Fix the concrete behavior bugs first in a small phase (spin sign, missing
   thrust prime, random-int calls, Holds, shield/width, health target/free,
   prepare side effects) so later naming/structure phases don't hide behavior
   diffs.
6. Keep dead code/extra controls until Howard approves removal; list each
   candidate explicitly in the phase review.
7. For menu action types, prefer a small engine/library addition if Howard
   approves (support JS `ECAT_SCRIPT_EXECUTE`/`action_event` and custom script
   keys) so `menu.as`/`confirmbtn.as`/`keybindbtn.as` can follow JS directly;
   otherwise keep the documented engine workaround and align names only.
8. Use the existing smoke test plus targeted checks:
   - startup fade/load timing and log;
   - first-run and restart thrust/run sounds, music crossfade, boss music;
   - each enemy spawn/death/spin/score behavior (wreck00 passive/aggressive +
     building save, pest00 spin knockout/kill, pest01 scatter/regroup/last
     kill bonus, both mini-bosses, boss hit bar/health/death/interrupt);
   - health character spawn/pickup/shot (including occupied-building targeting),
     health Y offset on varied buildings;
   - building fall/game over with multiple falling buildings;
   - menu/settings/key binding flows (including Enter/Escape, reset
     confirmation, key highlight, slider save);
   - deterministic random-helper checks where practical.

---

## Resolved Decisions and Remaining Questions

### Resolved
- **OQ1:** Align function/method names, constants, and data-field names to JS;
  keep `C*` class names and current file grouping as the port convention.
- **OQ2:** Touch/mobile remains out of scope. No Phase 8 work; document the
  exclusion in AGENTS notes instead.
- **OQ3:** Keep port-added desktop settings/pause/game-over extra controls and
  scripts; align their behavior/names where practical without removing them.
- **OQ6:** Keep mutable `mGodMode` developer switch; document as port-only.
- **OQ8:** Keep `LOAD_FILE_COUNT = 184` and keep the existing 250 ms startup
  hold/fade behavior (do not remove it).

### OQ4 resolution: extend `library/gui` menu action support
Howard approved extending the library. Implementation outline for Phase 6:
1. **Action types in `CUIControl` (`library/gui/uicontrol.*`, `uidefs.h`):**
   - Add action types for JS `action_event` (`ECAT_ACTION_EVENT`) and script
     execution (`ECAT_SCRIPT_EXECUTE`).
   - Accept XML `actionType="action_event"` in `CUIControl::setActionType`
     (currently throws on unknown types) and accept script-set
     `"script_execute"` (or an enum/constant binding matching JS
     `ECAT_SCRIPT_EXECUTE`; keep JS scripts able to call `setActionType`).
   - Keep existing action types/behavior unchanged.
2. **Action execution (`CUIControl::onSelectExecute`):**
   - For `ACTION_EVENT`: dispatch the engine menu action event carrying the
     execution action (and control where useful), matching JS
     `EME_ACTION_EVENT` semantics. Use the engine's CRC16/event convention for
     action names (or add a helper/accessor) so `CRunState.handleEvent` can
     handle `restart_game` like JS `runstate.js:1088-1096`; add the menu event
     enum/name in `uidefs.h` and update `library/AGENTS.md`.
   - For `SCRIPT_EXECUTE`: prepare/run the named script key from
     `executionAction` on the control (`keybindReset` for the confirmation
     yes button), matching JS `uicontrol.js:403-406`. Ensure `CUIControl` can
     load and prepare an extra non-state script key declared on the control
     (e.g. `<script keybindReset="Control_OnKeybindReset"/>`); verify
     `loadScriptFromXML`/`CScriptTable` can resolve arbitrary keys and expose
     what is needed.
3. **Game/data updates:**
   - `game_over.menu`: change Ok button to JS
     `actionType="action_event" executionAction="restart_game"` and handle the
     action event in `CRunState.handleEvent`; `GameOver_Ok_execute` stays until
     that switch replaces it.
   - `confirmation.menu`/`confirmbtn.as`: restore JS `ConfirmBtn_execute`
     behavior (`ECAT_SCRIPT_EXECUTE` + `keybindReset`, `ECAT_BACK` default),
     add the `keybindReset` script key/control script (`Control_OnKeybindReset`
     / `KeyBindBtn_reset` flow); `ConfirmYesBtn_execute`/`keybind_reset` stay
     until that flow replaces them.
   - Update `library/AGENTS.md` and `scriptInvaders/AGENTS.md` menu/action
     notes; tests cover `action_event` restart, confirmation reset flow,
     normal menu actions, and existing menus.

### OQ5 dead assets — amended: remove non-future-phase dead items
Howard originally decided to keep all listed dead assets, then later approved
removing everything not needed by a future phase. Removed:
- Unused script functions: `PlaceholderEnemy_CheckForCollideWithPlayer`,
  `ClampValue`, `MakeNodeStateKey`, `NSpriteUtils::Play`, `Meter_OnStart`,
  `Meter_OnStop`, `Meter_OnClear`, and `Control_Fast_Face_Selected`.
- Unused defines in `defs.as`: `M_PI`..`M_SQRT1_2`, `NObjectParams`,
  `NActionPress`, `KEYCODE_UNKNOWN`, `KEYCODE_RETURN`.
- Unused fields in `runstate.as`: `mBuildingsbackStrategy`,
  `mBuildingsfrontStrategy`, `mPlayerDead`.
- Unreferenced AS-only menu control files: `button_capture_label.ctrl`,
  `button_interface_275x55.ctrl`, `button_spin_275x55.ctrl`,
  `meter_label.ctrl`.
- Unused template physics files: `data/objects/2d/physics/gamePhysics.cfg`,
  `physicsListTable.json`.

Removed with Phase 4:
- `destroyHealthCharacter` (`runstate.as`), replaced by per-node health
  pickup/shot behavior.

Retained because a future phase depends on them:
- `GameOver_Ok_execute`, `ConfirmYesBtn_execute`, and the `keybind_reset`
  workaround until Phase 6 adopted the JS menu action/script-key behavior;
  Phase 6 replaced and removed them.
- Used OQ3 desktop controls (`button_145x55.ctrl`, `button_list_275x55.ctrl`,
  `button_list_400x55.ctrl`, `check_box_200x55.ctrl`).

### OQ7 resolution: keep fixed building order mapping
Howard confirmed buildings will never be reordered or edited, so the existing
AS mapping is accepted as a non-issue:
- Keep `gBuildingTypeYOffset = {80,102,45,86,110,68,66,98}` and
  `gBuildingTypeOrder = {1,4,7,2,3,8,1,5,3,2,7,4,6,5}` with the parallel
  `gBuildingYOffset` array in `run/ai_data.as` (both updated to follow the
  building list while buildings fall).
- No data/engine change and no new assertion required; add a short comment/
  AGENTS note stating the order table depends on the fixed `buildings.loader`
  order (JS derives the same values from building node names).

### Remaining open items
- None. OQ1-OQ8 are resolved; OQ5 amended to remove dead items not needed by
  future phases.

---

## Phases

Each phase below ends with:
- build (`cmake --build .../scriptInvaders/build`),
- Xvfb smoke test (timeout exit 124, no script/runtime error),
- focused verification/play test listed,
- update of affected `AGENTS.md`/notes and code comments,
- Howard's review and commit before the next phase starts.

### Phase 1 — Naming, constants, and state-field alignment
**Scope:** Findings A1, A3-A9 naming/field parts, R11 naming/ownership, R14
constants, M5 defs/event naming, plus suggestions about port comments.
**Changes:**
- Rename AngelScript AI helper methods/fields to exact JS names:
  - Wreck00: `pickPathShape`, `pathOffset`, `hover`, `countLocks`,
    `getLegT`? (JS has no `GetLegT`, keep private helper only if needed and
    name neutrally), data fields `targetBuilding`, `shakingBuilding`,
    `shoot_player_time`/`shootTime`, `hitCount`, `ramTime`, etc.
  - Pest00: `CPest00Node` methods `shipDeltaX`, `faceAngle`, `approachSpeed`,
    `moveForward`, `bandAngle`, `avoidShip`, `weave`, `applyRot`,
    `spinTargetRate`, `spinStep`, `fireMissiles`, `steerToStopPoint`, `inView`,
    `pickWaypoint`, `avoidPlayer`, `newSwoop`, `findShot`, `fleeHeading`;
    add/move `ramTime` appropriately.
  - Pest01: `setRoamMode`, `CPest01Node` methods `shipDeltaX`, `inView`,
    `face`, `faceToward`, `moveByVelocity`, `turnIntoBand`, `wrapX`,
    `separate`, `avoidShip`, `steerVelocity`, `arriveAt`, `shoot`, `flock`;
    group fields `_dx/_dy/_turnRate/_jink/_shipDx/_chased` or documented
    equivalent; add/align data cleanup naming.
  - Boss00: `setBarsVisible`, `shootPlayer`, `restoreBuilding`, `wrapDistX`,
    `wrapDeltaX`, `gatherTargets`, `selectDescendBuilding`,
    `selectNextBuilding`, `pickSpotX`, `isSpotClear`, `stepBeam`
    (if kept as helper), `shakeBuilding`.
  - MiniBoss helpers (`MiniBossTriangleArea`/`randomPointOnShip` naming) and
    any PascalCase leaf helpers; keep class names/engine factory names required
    by `AIMgr.register*`.
- Align constants to exact JS names (`pixel_per_sec_100`, etc.,
  `PLAYER_SHIP_TOP_SPEED`, `DEFAULT_SHIP_*`, `RADAR_SCALE`,
  `GAME_START_MENU_DEFAULT_MSG`, `REWARD_FEATURE_*`), moving/aliasing shared
  constants as needed for `(main)`/`(run)` script groups; add JS touch
  constants only if Q2 in scope.
- Align data struct field names with JS (`targetBuilding`, `shakingBuilding`,
  `shoot_player_time`, `hitCount`, `ramTime`, etc.) without moving state yet
  (ownership/move in Phase 4/5).
- Rename `InitAIData`/`ClearAIData`/`InitBuildingList` etc to `initAIData`/
  `clearAIData`/`initBuildingList`, and `RandomInt` usage/location toward
  `genFunc.randomInt` equivalent name if appropriate (keep cross-group shared).
- Rename script functions/helpers added by port to JS names where they replace
  JS functions (`Menu_Trans*` etc already same); record port-only helpers with
  `// PORT:` comments.
- Update `AGENTS.md` only where it names touched functions/constants.
**Testing:** build; smoke; grep confirms JS function/method names present and
no old PascalCase duplicates; load all levels/menus/AI trees without script
errors; play a short run verifying enemies/menus still work.
**Review/commit:** Howard reviews naming diff and commits.

### Phase 2 — Game loop, state events, fades, startup/load parity
**Scope:** Findings F1-F6, M1/M5 state/event definitions as they affect startup
and run state transitions.
**Changes:**
- Add `restartTimer`/`HighResTimer.restart()` behavior in `main.as`/`game.as`
  matching JS (`game.js:32-34,75-81,120-137`).
- Match JS state-change frame semantics (`doStateChange` return and skip
  update/render frame) and verify fade/state timing.
- Expand `state_defs.as` with JS state events and use JS naming:
  `ESE_FADE_GAME_STATE_CHANGE`, `ESE_FADE_IN_START`, `ESE_FADE_OUT_START`,
  `ESE_FADE_IN_COMPLETE`, `ESE_FADE_OUT_COMPLETE`, `ESE_ASSET_LOAD_COMPLETE`,
  `ESE_SHOW_GAME_OVER_MENU`, `ESE_GAME_RELOAD`; align/retire
  `ESE_THREAD_LOAD_COMPLETE` (decide mapping to `ESE_ASSET_LOAD_COMPLETE`).
- Align `state.as` fades with JS `ScreenFade`: start events with fade type,
  complete events with fade type, keep the existing 250 ms startup hold per Q8,
  keep equivalent `CVisual` additive updates.
- Align `startupstate.as` load/event flow: thread load logs real count (keep
  `LOAD_FILE_COUNT = 184` per Q8), post-load hold/min-time calculation from
  all-load completion, sound/menu loading sequence equivalent to JS `assetLoad`,
  `ESE_ASSET_LOAD_COMPLETE`/fade-out scheduling, and `CStartUpState.render()`
  only rendering strategies like JS (override render if needed).
- Document engine-required host/load-thread/audio differences in comments/
  `AGENTS.md`.
**Testing:** build; smoke; verify startup logo/fade-in duration retains the
250 ms hold per Q8, startup-to-run fade/state switch, first run update after
state change has sane elapsed time (`HighResTimer`), restart fade timing, no
script errors/validation errors; check startup log count.
**Review/commit:** Howard reviews/tests/commits.

### Phase 3 — Run initialization, input/audio, HUD/rewards, restart flow
**Scope:** Findings R1, R2, R12, R14, R15, R16, R18; R17 remains out of scope
per OQ2.
**Changes:**
- Prime `player_thrust` in initial run init (play looping then pause) exactly
  like JS constructor; keep restart priming; verify run sounds/music channel
  initialization order.
- Rewrite `runstate.handleEvent` gameplay input to match JS order/gating:
  always process shoot/shield releases; use ship alive/collision-enabled gate
  and menu-active branch exactly like JS; preserve JS shoot/boost/shield
  ordering and `else if` structure; verify fire-tail visible/pause behavior.
- Fix `updateHudProgress`: preserve JS numeric addition (no unintended int
  truncation) and JS threshold check order (mini-boss, pest, health, wreck).
- Replace hardcoded radar/train values with JS-equivalent constants
  (`RADAR_SCALE`, `Settings.getDeviceSizeHalf().w` where JS uses
  `settings.deviceRes_half`), align `setStrategyFrame` semantics/document
  frame guard.
- Align `setupRewards` reward feature constants/names and slow-heal timer
  reset semantics; keep mutable `mGodMode` per OQ6 and document it.
- Align `restartGame`/`runRestartFade` order to JS: stop sounds/re-prime
  thrust, reset music, clear AI state/groups, delete/reload strategies in JS
  order, activate buildings, init health offsets/enemy/player/misc, sort,
  cameras, reset movement/HUD/easing, setup rewards, clear last device,
  close game-over/display game-start, fade in; move `scriptCleanupCallback`
  call into `restartGame` at JS cleanup point; verify player strategy active
  list/pre-update behavior; retain engine camera reset/screen fade adaptation
  with comments.
- Align menu pause/resume/pre-update timing as far as engine events allow, or
  document polling equivalence and verify edge cases.
**Testing:** build; smoke; verify first-run thrust sound works; movement/
shoot/boost/shield release order with menus and death; run-up score/level
thresholds; Rapid Fire/train spawn; restart from game over with reward/battle
time; boss music/music rotation; timers pause/resume through menus; all sound
names/levels; no script errors.
**Review/commit:** Howard reviews/tests/commits.

### Phase 4 — Collision, death/spawn timing, health/building state, random helpers
**Scope:** Findings R3-R11, R13, A2/A3/A4/A6/A7/A8 behavior items; R17 remains
out of scope per OQ2.
**Changes:**
- Fix spin sign in `Wreck00Ship_Die`, `Pest00Ship_Die`, `Pest01Ship_Die`
  (R6).
- Remove extra `Hold(500)` in `MiniBoss00Ship_Die`/`Boss00Ship_Die` (R7);
  if explosion follow needs ship lifetime, fix `Explode_animation` follow
  instead.
- Fix random helpers at all listed sites (`Building_Die`, mini-boss burst/
  mine scatter/mine interval, train direction) and audit all `RandomArbitrary`
  vs `RandomInt` against JS `Math.random`/`randomInt` (R8).
- Fix shot width/shield consistency (R9): use `Settings.getDeviceSize().w`
  in Wreck00 shot, use JS-equivalent shield/checkChildren in all shot scripts.
- Health state/free checks (R3, R4): register/clear health `targetBuilding`
  data; include health targets in `IsBuildingTargeted`/`isBuildingFree`;
  spawn/pickup/shot operate on specific health/help nodes like JS; align
  `HealthCharacter_Hit` execution; remove health-specific explosion branch
  after verifying node lifetime.
- Implement JS-equivalent prepare-time side effects for die/building scripts
  (R5): synchronous helpers at the same call sites as JS prepareScript for
  AI removal, building restore/target release/shaking clear, pest swarm
  flags/member removal, mini-boss alive flag, building destroyed/falling
  state; verify AI/active counts and collision-to-update behavior order.
- Building destroyed model (R10): align destroyed/falling state checks,
  random selection/free checks, and game-over detection; keep event payload
  only if documented engine adaptation, ensure exact count semantics.
- Per-enemy state cleanup/ownership (R11): add missing data cleanup
  (`RemovePest01Data`, mini-boss data cleanup or reuse-safe reset), remove/clear
  runstate hit/ram map entries on death or move fields into data records like
  JS; ensure every spawn resets JS `init()` fields (including pest00 ram);
  keep wall-clock ram semantics.
- Health Y offsets (R13): per OQ7 keep the existing fixed table/array; add a
  short comment/AGENTS note that it depends on the fixed `buildings.loader`
  order and verify all eight building types still spawn at the correct Y
  values.
- Update AGENTS notes for any retained engine adaptations.
**Testing:** build; smoke; focused tests: each enemy hit/death spin direction,
mini-boss/boss death lifetime, health spawn on occupied/unoccupied buildings,
health pickup/shot only removes its pair, wreck/boss targeting health building
excluded, building fall/game-over with multiple simultaneous falls, score and
timer resets, random helper audit, shot wrap/shield behavior, restart cleanup
with no stale state/maps; play full run cycle.
**Review/commit:** Howard reviews/tests/commits.

### Phase 5 — Sprite/AI script structure and remaining behavior parity
**Scope:** Findings A1-A8 structure/logic items, F5 utility scripts, A9/A10
wiring notes; OQ1 resolved to align function/method/constant/data-field names
while keeping C* class names and current file grouping; OQ5 amended (dead code
not needed by future phases already removed); OQ4 menu engine changes are in
Phase 6.
**Changes:**
- Keep current AS class names/file grouping per OQ1; rename/move functions so
  JS classes/functions map to AS script functions/classes with JS names and
  order; ensure `runscripts.as`/`playership.as`/`health_character.as`/
  `enemy_shared.as`/`ai_data.as` contain JS-equivalent sections; `PlayAnim`
  signature/fields match JS (`init(fps, loop, sprite)` defaults as AS permits);
  keep only unused items needed by a future phase (OQ5 amended; other dead
  code was already removed).
- `Explode_animation`: match JS position/follow math/order, remove extra
  health branch, preserve JS differences (`PLAYER_SHOT_ID`, offsets); align
  recycle/destroy adaptation comments; verify `forceUpdate` timing.
- `Building_Die`, `EnemyShip_CheckForCollideWithPlayer`: align JS logic
  order/return semantics while retaining engine strategy/collision bindings;
  fix `HealthCharacter_Hit` timing/recycle behavior.
- `PlayerShip_ShootLazer/Hit/Die/FireTailAnim`: align JS fields/names/order;
  decide fire-tail pause-flag analogue vs visibility (document); verify sound/
  event dispatch.
- `Wreck00`, `MiniBoss00`, `MiniBoss01`, `Pest00`, `Pest01`, `Boss00` ship and
  AI files: finish logic-order/state-field/helper nesting alignment; keep
  engine data records/helpers only where needed; ensure every function body
  follows JS line-for-line in order, with JS method names.
- `Wreck00Shot_Hit`/`Boss00Shot_Hit` lifetime alignment per engine pool
  options; document if destroy-on-out-of-view is retained.
- Keep dead code only where a future phase still needs it (OQ5 amended);
  update AGENTS.
**Testing:** build; smoke; full enemy-by-enemy playthrough/debug verification
(spawn, AI path, hits, death, scores, sounds); verify explosions follow ships
and health hit explosion; verify fire tail animation 24 fps; verify utility
fade/menu animations; grep function names against JS source.
**Review/commit:** Howard reviews/tests/commits.

**Phase 5 implementation notes (working tree):**
- F5: `PlayAnim` in `runscripts.as` (file grouping retained per OQ1) now has
  the JS fields (`sprite`, `frameCount`, `time`, `fps`, `counter`, `loop`),
  constructor, and `init(fps, loop = false, sprite = null)` defaults; null
  `sprite` keeps the old one. `ScreenFade`, `NVisualUtils::ColorTo`, and
  `NSpriteUtils::ColorTo`/`AlphaTo` remain coroutines (engine script model,
  not script objects) and now perform the JS per-frame step order and set the
  final value before returning without an extra suspend. Dead duplicate
  utilities remain removed per amended OQ5.
- A2: `Explode_animation` runs its JS constructor/recycle placement under
  `forceUpdate`, then `Suspend()`s before the follow/animation loop so the
  first animation step runs on the explosion's next update; it keeps the JS
  offset/follow math, active-node lookup by unique id (last position if the
  ship node is gone), treats the health character as an ordinary enemy, and
  documents destroy-vs-recycle. `EnemyShip_CheckForCollideWithPlayer` caches
  player strategy/camera/shield at coroutine start, checks camera first,
  calls `checkForCollision` every frame (engine returns null while disabled),
  and exits when a hit disables the sprite (JS `return true`); shield child
  visibility stays the `shieldOn` analog. `HealthCharacter_Hit`'s prepare
  side effects remain in `collisionCallBack()` and its queued script
  recycles the specific health/help pair. `PlayerShip_Die` precedes
  `PlayerShip_Hit` as in JS; `PlayerShip_FireTailAnim` uses visibility as the
  JS `pause`-flag analog. `Wreck00Shot_Hit`/`Boss00Shot_Hit` hide the shot
  until its flight script destroys it out of view or at lifetime end (engine
  has no node pool; documented in code/AGENTS).
- A1/A3-A8: AI helper method names are the JS camelCase names (on `C*Node`
  wrappers/data records where AS cannot put fields on sprites); Wreck00
  `pathOffset()` uses tracked `mElapsed`/`mTime`, `countLocks()` filters
  `WRECK00_SHIP_ID`, lock checks nest as in JS, `mShakeRun` uses the JS array
  literal; MiniBoss00 random-point fallback / `Math.sign(0)` mine drop and
  MiniBoss01 alive-helper notes match JS; Pest00/Pest01 helpers and swarm
  start order match JS (`memberDied` only clears a destroyed node slot);
  Boss00 `Boss00_PrepareDie` looks up `boss00_beam` at die time and the
  `AI_Boss00_GrowBeam`/`RetractBeam` inlined `stepBeam` step is documented
  because AS rejects passing a `CEasing` value by `&inout` (and `&out`
  requires an unavailable opAssign). Zero-frame-time guards and `pow` for
  `Math.exp` are documented at their sites. `AI_Enemy_Head` is a plain head
  callback class over global `gAIData`; `initAIData`/`clearAIData` keep JS
  names and the building arrays track JS per-sprite building fields.
- A9/A10: `game_defs.as` keeps the JS constant names/values plus the used
  port constants (`EGE_RESTART`, `HEALTH_HELP`, `MINI_BOSS_RAM_COOLDOWN`);
  local runstate constants stay in `runstate.as` and `TOUCH_*` remain out of
  scope (OQ2). `.ai` XML files remain byte-identical. Strategy XML
  differences (removed `ai="true"`, `forceUpdate="true"` on explode,
  `filePath` controls), loader group/order naming (`-reload-` vs
  `-reloadrun-`), and AI load timing at run init remain documented
  engine/wiring items for Phase 7 unless verified safe later.

### Phase 6 — Menu, settings, key binding scripts and wiring parity
**Scope:** Findings M1-M5, plus menu data wiring changes required by them and
the approved `library/gui` action support (OQ4). Per OQ3 keep the port-added
desktop settings/pause/game-over extra controls and scripts; mobile/touch
remains out of scope per OQ2; OQ5 amended (non-future-phase dead items are
already removed; only future-phase workarounds remain).
**Changes:**
- **Library (`library/gui/uicontrol.*`, `uidefs.h`, related menu/script
  bindings):** implement OQ4 changes above (`action_event`/`ECAT_ACTION_EVENT`
  dispatch and `ECAT_SCRIPT_EXECUTE` arbitrary script-key preparation, XML/
  script action-type acceptance, menu event enum, `library/AGENTS.md` notes,
  tests); keep existing menu behavior unchanged.
- `menu.as`: add missing `Control_Fast_Face_Selected_Exe_Act`; fix
  `Control_Fast_Selected`/`Control_Fast_Solid_Selected` hiHSV to JS values
  (1.7); align `Menu_TransOut` alpha/visibility/event behavior; align `Menu_Show/
  Hide/TransIn`, `Control_*` color/script behavior and event names; change
  game-over menu Ok to JS `action_event` (`restart_game`) via the new engine
  support; `GameOver_Ok_execute` remains until that switch replaces it.
- `confirmbtn.as`: align `ConfirmBtn_execute` logic/action types/names with JS
  (`ECAT_SCRIPT_EXECUTE`/`keybindReset`) using the new engine support; add JS
  `Control_OnKeybindReset`/script-key flow; `ConfirmYesBtn_execute`/
  `keybind_reset` remain until that flow replaces them; keep exit button
  handling per OQ3.
- `keybindbtn.as`: align Enter/Escape filtering, label `changed` script and
  prepare calls, parent disable behavior, reset flow/back dispatch, event
  mapping; fix `key_binding_button_label.ctrl` / `key_binding_reset_button.ctrl`
  scripts; keep port-added desktop controls per OQ3 (including fullscreen
  checkbox; decide whether controller mapping keybind row remains absent or
  keeps its desktop alternative).
- `menusettings.as`/`deadzoneslider.as`/`fullscreencheckbox.as`/`resolutionbtn.as`/
  `applybtn.as`: align sound checkbox behavior/order with JS (including engine
  SoundMgr calls); keep port-added resolution/fullscreen/apply controls per
  OQ3 while aligning script behavior/names (`DeadZoneSlider_InitStatus/execute`,
  etc.) where practical; remove any mobile LeftHanded requirement per OQ2.
- `defs.as`/`uidefs.as`/`state_defs.as`: align event/state names/values used
  by menus with JS/engine; update `AGENTS.md` menu notes.
- Data/wiring fixes: extra/missing menu controls/scripts, confirmation yes
  script, pause/game-over/settings controls per OQ3, settings text `%d%%` vs
  `%d%` (verify engine formatting), fullscreen action/mapping.
**Testing:** build; smoke; exercise pause/settings/key bindings/confirmation/
game start/game over menus: navigation, sounds, animations, crossfades,
keybind capture (Enter/Escape, mouse, gamepad), unbound-action update, reset
confirmation, deadzone/fullscreen/resolution controls (if kept), menu return
flows; verify menu `Menu_TransOut` visuals and no stuck alpha/visibility.
**Review/commit:** Howard reviews/tests/commits.

**Phase 6 implementation notes (working tree):**
- Library (`library/gui`): `EControlActionType` adds `ACTION_EVENT` and
  `SCRIPT_EXECUTE`; XML accepts `actionType="action_event"` and script-set
  `"script_execute"`; `onSelectExecute` dispatches `NMenuEvent::ACTION_EVENT`
  (0x801B: code CRC16 of `executionAction`, data1 control) and `SCRIPT_EXECUTE`
  prepares `executionAction` as an arbitrary control script key.
  `uiControl.prepareSpriteScript(string)` prepares a non-state sprite key such
  as `changed`; the global `CalcCRC16(string)` exposes the existing CRC16.
  `CMenuMgr` forwards the new menu events. Modal menus check the top menu's
  idle state (not just the tree state), matching JS so a control's own Back
  action still closes a modal menu while idle user Back/Escape/Toggle are
  blocked. `CUISlider` prepares its execute script on left/right action
  release, mouse release after a drag, deactivation, and reset for JS slider
  parity. `library/AGENTS.md` updated.
- `menu.as`: added `Control_Fast_Face_Selected_Exe_Act`; fast-selected scripts
  use HSV 1.7 and a frame-exact 80 ms wait (not the extra-frame `Hold`);
  `Ctrl_Active`/`Ctrl_Selected` match the JS completion-frame timing;
  `Menu_TransOut` keeps visible true, fades from the current alpha to 0, and
  dispatches `TRANS_OUT END` only on completion; `AlphaTo` sets the final
  value without an extra suspend; `GameOver_Ok_execute` removed.
- `confirmbtn.as`/`confirmation.menu`: confirmation is modal; JS
  `ConfirmBtn_execute` defaults to `back` and sets `script_execute`/
  `keybindReset` for `Key_Binding_reset_btn` (port exit buttons keep
  `quit_game`); Yes loads `keybindReset="Control_OnKeybindReset"`.
  `ConfirmYesBtn_execute`/`keybind_reset` removed. `keybindbtn.as` removes the
  whole-row disable, filters keyboard Enter and Escape capture
  (`KEYCODE_RETURN` restored in `defs.as`), prepares label `changed` scripts
  for updated and unbound rows, and implements `Control_OnKeybindReset`
  (reset/save, re-init `key_binding_btn` rows, dispatch `BACK_ACTION`).
  `key_binding_button_label.ctrl`, `key_binding_reset_button.ctrl`, and
  `button_arrow.ctrl` scripts align with JS.
- `runstate.as`/`game_over.menu`/`game_defs.as`/`scriptListTable.lst`: Ok
  button uses `action_event`/`restart_game`; `CRunState` matches
  `NMenuEvent::ACTION_EVENT` with `CalcCRC16("restart_game")` and the existing
  `mRestartPicked` guard (`uidefs.as` added to `(main)`); `EGE_RESTART` and
  the old Ok execute removed.
- Settings: `deadzoneslider.as` uses JS `DeadZoneSlider_InitStatus`/`execute`
  names and immediately saves the truncated 0-70 percent setting (engine
  Settings representation; JS stores the 0-1 fraction) while Apply remains
  for resolution/fullscreen; `settings.menu` uses `dead_zone_slider`, JS
  script wiring, and the printf-safe `%d%%` label; `menusettings.as` keeps the
  JS control-state/music order with engine `SoundMgr.setEnabled`/
  `setTypeEnabled`. Port-added resolution/fullscreen/apply controls remain per
  OQ3; JS `fullscreen_toggle` key row/action remain intentionally omitted in
  favor of the desktop fullscreen checkbox.
- Tests: build; Xvfb smoke; focused Xvfb tests covered menu alpha/visibility
  transitions, game start/pause/settings/key bindings/confirmation/game over,
  action_event restart, modal confirmation Escape/No/Yes, key capture
  Enter/Escape cancel, binding and unbound-row updates, reset confirmation,
  mouse/gamepad binding, deadzone save/Apply state, sound checkbox states,
  fullscreen apply off/on, and exit-confirmation quit.

### Phase 7 — Final wiring, documentation, and verification
**Scope:** A10 wiring alignment, final documentation, and verification. All
OQ1-OQ8 are resolved; OQ5 amended (dead code not needed by a future phase is
already removed).
**Changes:**
- Keep list tables/loader lists/menu files/tests updated only for required
  parity wiring; keep only dead items still required by a future phase.
- Align loader group naming/order where safe (`-reloadrun-` vs `-reload-`,
  `run.loader` strategy order vs JS `-run-`, AI load order before strategies
  where engine permits) and document engine-required `ai="true"`/
  `forceUpdate` differences.
- Confirm health Y offset fixed-order table stays documented (OQ7 no change).
- Keep documented exclusions/decisions: touch/mobile out of scope (OQ2), kept
  desktop extra controls (OQ3), mutable `mGodMode` documented (OQ6), startup
  count 184 and 250 ms hold kept (OQ8).
- Update `scriptInvaders/AGENTS.md` and any library notes to describe all
  retained engine adaptations and the parity conventions; no doc-only phase
  (fold into code changes above).
**Testing:** full build; Xvfb smoke; complete playthrough (startup, gameplay,
all enemy types, rewards, restart, menus/settings/keybindings, quit), script
error/validation check, grep audit for stale names/dead references.
**Review/commit:** Howard reviews/tests/commits.

**Phase 7 implementation notes (working tree):**
- Wiring/data: renamed the reload loader group from `-reload-` to the JS name
  `-reloadrun-` in `loaderListTable.json`, `runstate.as`, and loader comments;
  reordered the `-run-` loader list (`run.loader`, `buildings`, `enemy`,
  `enemyshot`, `playership`, `train`) and `run.loader`'s strategies (lower HUD
  before upper HUD) to follow JS strategy order as closely as the bundled
  non-reloaded loader allows; aligned `strategyListTable.json` order and
  documented the remaining bundled-loader adaptation. `CRunState.init()` now
  calls `Run_RegisterAndLoadAI` synchronously on the main thread before
  strategy activation (JS loads AI XML before the strategy loader; the startup
  load thread and startup load count OQ8 cannot register AI there).
- Final cleanup: restored `mGodMode = false` (OQ6 default documented in AGENTS;
  the Phase 5 commit had left it true), used `MOVE_LEFT_RIGHT` for the
  left/right movement check, removed the unused `HEALTH_HELP` and
  `ESE_USER_EVENTS` constants, and corrected AGENTS load notes (no light list
  load; OQ8 load count wording). `Control_Fast_Face_Selected_Exe_Act` remains
  as an intentionally unused JS-parity menu script function.
- Docs: `scriptInvaders/AGENTS.md` now documents the loader layout/order, AI
  main-thread load order, engine-required strategy XML differences (omitted
  `ai="true"` option, `forceUpdate` explode setup, `filePath` progress-bar
  controls), all OQ2/OQ3/OQ6/OQ7/OQ8 exclusions/decisions, and retained engine
  adaptations; `library/AGENTS.md` notes that the script table has no `ai`
  option and AI scripts create trees through `AIMgr`.
- Verification: debug build succeeded; Xvfb smoke passed (timeout exit 124, no
  script/runtime errors); the focused playthrough test covered startup, start
  menu, gameplay movement/shoot/boost/shield input, all enemy types (wreck00,
  pest00, pest01 swarm, mini-boss 00/01, boss00, health character), game-over
  Rapid Fire/Night reward selection, restart applying rewards/train/background
  frames, second run start, pause/exit confirmation and clean quit. The Phase
  6 menu/key-binding/settings focused tests were rerun and passed. Script
  compile/load, loader/strategy reference, and stale-name/dead-constant grep
  audits passed (only intentional historical plan references and the retained
  JS-parity function remain).

### Excluded from this plan — Touch/mobile parity (OQ2 resolved: out of scope)
JS touch callbacks/fields, mobile startup menus/counts, `TOUCH_*` constants,
`LeftHandedCheckBox`, and mobile settings branches remain out of scope and
will be documented as an engine limitation/exclusion.
