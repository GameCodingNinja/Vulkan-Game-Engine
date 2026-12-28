# Plan: Port JavaScript Invaders to C++ States + AngelScript (`invaders/`)

## Goal

Port the game in `~/Development/javajcript-webgl-game-engine/invaders/`
(read-only) to the C++ Game Invaders workspace at
`/home/howie/Development/Vulkan-Game-Engine/invaders/`.

- **Game and states are C++**, following `gameTemplate` and the JavaScript
  `source/game/` and `source/state/` structure: `CGame`, `iGameState`,
  `CStartUpState`, `CRunState`, `statedefs.h`, `gamedefs.h`, and the same
  frame/state lifecycle.
- **Where JavaScript uses scripts, use AngelScript** under
  `invaders/data/scripts/`: menu scripts, run sprite/entity scripts, the
  utility/fade scripts, and the behavior-tree AI scripts (`aidata`,
  `*aiscripts` and their data). The library already has script AI support and
  `scriptInvaders` proves it works.
- **JavaScript is the source of truth for behavior, code order, functions,
  and naming.** `scriptInvaders/data/scripts/runstate.as` is a worked example
  of porting JS logic to C-style engine calls, not a source for renamed state
  code. Do not copy its semantic renames (`initLevel`, `initHud`,
  `resetLevelState`, `releaseLevelHandles`, etc.) or its all-script state
  layout.
- **Reuse the already-converted desktop runtime data from
  `../scriptInvaders/data`**: textures, sounds, fonts, shaders, settings,
  object data, strategy/loader XML, AI `.ai` trees, menus, controls, and
  script data. Keep desktop conversions where the JS browser data needs the
  engine format; audit and restore JS script/function names where the
  script-only port renamed them unnecessarily.
- **Desktop only:** omit `isMobile()` branches, touch input/callbacks,
  left-handed touch settings, mobile menus/data, and touch constants. There
  are no portal SDKs or ads; keep the normal non-ad game over menu with its
  reward selector and battle-time selector.
- **Do not refactor beyond what the engine requires.** Keep JS logic and
  update order; ask Howard before making any logic change.

This plan is for approval only. No game code has been changed yet.

## Repository/workspace context

- Target workspace: `Vulkan-Game-Engine/invaders/`. It currently contains the
  `gameTemplate` C++ host, C++ startup/run states, template menu data, and a
  placeholder run script (`data/scripts/run.as`). Its `AGENTS.md` describes the
  template; update it in each phase whose changes it describes.
- Shared engine: `Vulkan-Game-Engine/library/`. Follow its `AGENTS.md`,
  including the performance, AngelScript, loading-thread, style, and
  never-commit/never-delete rules.
- Reference implementation: `javajcript-webgl-game-engine/invaders/source/`.
  Read-only.
- Converted desktop data and porting examples:
  `Vulkan-Game-Engine/scriptInvaders/data/`. Read-only.

## Conversion rules

### Naming

- Keep the JavaScript method/function names in C++ and AngelScript:
  `handleEvent`, `update`, `transform`, `render`, `initPlayerShip`,
  `initMiscObjects`, `restartGame`, `playerHitEffect`, `damagePlayer`,
  `wreck00Hit`, `collisionCallBack`, `setupRewards`, `setBattleTime`,
  `displayGameStartMenu`, `pauseGameTimers`, `resumeGameTimers`, `setShield`,
  `firePlayerShot`, `handleBoostRelease`, `handleBoostActivation`,
  `buildingSaveBonus`, `updateHudProgress`, `handleMusicChange`,
  `getRotationMusic`, `startBossMusic`, `endBossMusic`, `handleShipMovement`,
  `easeToCruiseSpeed`, `handleEnemySpawn`, `isBuildingFree`, `countPests`,
  `countPest01`, `spawnSwarm`, `pest01Killed`, `isMiniBossActive`,
  `spawnBoss`, `startCameraEasing`, `handleBossScreenLock`, `startBossBrake`,
  `endBossScreenLock`, `handleTrainSpawn`, `handleCloudMovement`,
  `handleRadarMovement`, etc.
- Keep JavaScript constants and their spelling/values, including the
  lowercase ones (`pixel_per_sec_100`, `passive_shooter_time`,
  `destroy_building_shooter_time`) and `PLAYER_SHIP_TOP_SPEED`,
  `DEFAULT_SHIP_PROGRESS_BAR_VALUE`, `DEFAULT_SHIP_BOOST_BAR_VALUE`,
  `DEFAULT_SHIP_SHIELD_BAR_VALUE`, etc. C++ class prefixes (`CGame`,
  `iGameState`, `CStartUpState`, `CRunState`) and `m_` data-member prefixes
  are the only C++ additions; keep the JS field spelling after `m_`
  (`m_shootHeld`, `m_restartPicked`, ...).
- Keep JS script keys and script class/function names (`PlayAnim`,
  `ScreenFade`, `Explode_animation`, `PlayerShip_ShootLazer`,
  `Wreck00Ship_Hit`, `AI_Wreck00_Shoot`, `AI_Pest01_Group`, menu scripts,
  etc.). AngelScript scripts attached through XML are global functions with
  the JS script name; persistent per-instance JS state becomes script class
  fields/global per-node data that survives `Suspend()`.
- Do not carry over unnecessary `scriptInvaders` renames. Where converted
  data/scripts added a script-only key or helper (for example
  `DeathBurst_animation` or helper entry points), keep the JS behavior and
  restore JS naming where the engine data permits; list any remaining
  data-format adaptation in that phase's review.

### JavaScript objects with added members

JavaScript adds fields freely to objects (`playerShip.progressBar`,
`sprite.hitCount`, `bossHealth`, etc.). Do not add a generic property system
to the library. Use ordinary C++ state fields, local structs (for example a
`PlayerShip` state struct for the object JS builds on `this.playerShip`), and
script-side per-node classes/arrays for fields owned by AI scripts. Keep the
field names the same so both code bases read side by side.

### C++ / AngelScript boundary

- **C++ owns** `CGame`, `iGameState`, startup/run states, game loop order,
  loading, camera/strategy/render orchestration, input/action checks, sound
  and menu manager calls, collision callback, scoring/spawning/timers, and
  the JS run-state logic. `CRunState::Load()` corresponds to JS
  `runstate.js`'s exported `load()`.
- **AngelScript owns** menu/control/transition scripts, `PlayAnim`/fade
  helpers, run sprite scripts, and all enemy AI scripts/classes. The AI
  scripts use the existing `CAIMgr` registration and `.ai` trees; keep JS AI
  class, method, and tree names.
- **Shared state between C++ and script AI:** keep the working pattern from
  `scriptInvaders`: AI-owned data lives in `(run)` script classes keyed by
  node unique id; C++ state calls narrow synchronous `(run)` helper
  functions through `CScriptMgr::call()`/`callBool()` at the places where JS
  state read or modified script fields (`Wreck00_IsShaking`,
  `Pest00_ApplyShotHit`, `Pest01_Killed`, `Boss00_IsVulnerable`,
  `Boss00_ApplyShotHit`, spawn/AI registration/cleanup helpers). Keep
  C++-owned counters in C++ keyed by `CNode::getUniqueId()` (the JS per-sprite
  fields). Where a pure sprite script needs a small shared value (for
  example a destroyed-building flag or health target), expose only the
  needed game-specific operation/helper. Do not add a generic property store
  unless review decides otherwise.
- C++ calls sprite scripts through `CObject::prepare(key, CScriptParam...)`
  using the existing parameter support and counted script proxies. Existing
  `Prepare` overloads map to the JS `prepareScript(key, args...)` calls.
- Use `CScriptCleanup` (or the existing synchronous cleanup call) for the
  cross-module `(run)` cleanup on restart, as in `scriptInvaders`.

### Events, menus, and input

- Keep JS event names and meanings. Use the engine user-event ranges
  (`0x9000+` for state events, `0x9100+` for game events; menu events are
  `NMenuEvent` at `0x8000+`) with matching constants in C++ headers and
  `state_defs.as`/`game_defs.as`. `CUserEvent` carries an integer code and
  data pointers, not strings; fade type (`ESE_FADE_GAME_STATE_CHANGE`,
  `ESE_GAME_RELOAD`) travels in `user.code`; menu transition events use
  `NMenuEvent::TRANS_IN`/`TRANS_OUT` and the `CMenu *` payload.
- Keep JS event dispatch points and conditions. Script-dispatched events go
  through the engine event queue; where that differs from JS synchronous
  event delivery, verify the same frame result or stop and ask before
  changing logic.
- `CRunState::HandleEvent()` calls `CMenuMgr::handleEvent()` and processes
  menu transition events, game-over/restart/boss/building events, and
  gameplay input in JS order. `CGame` calls `CActionMgr::handleEvent()`
  before the state sees the event. Cache action ids once with
  `getActionId()` (`left`, `right`, `up`, `down`, `shoot`, `boost`,
  `shield`) and use `wasAction(id, press)`.
- Menus use the converted engine menu schema/data from
  `../scriptInvaders/data`. The game over Ok script dispatches the restart
  event/action because the engine menu schema has no JS `action_event`
  string callback; keep the JS restart and reward/battle-time behavior.
- `CMenuMgr::update()` handles cursor hiding/locking from `settings.json`;
  keep the converted desktop cursor defaults.

### Loading, fades, and timing

- Port JS startup timing and flow to the engine's load-thread model:
  startup assets and `_startup_` screen, 250 ms black hold + 500 ms fade in
  (or JS `ScreenFade(0,1,500,ESE_FADE_GAME_STATE_CHANGE)` semantics as
  applicable), load thread, JS's `MIN_LOAD_TIME` 1500 ms minimum before
  fade-out, 500 ms fade out, then state change. Port the JS `ScreenFade`
  events (`ESE_FADE_IN_START`, `ESE_FADE_OUT_START`,
  `ESE_FADE_IN_COMPLETE`, `ESE_FADE_OUT_COMPLETE`) and fade type through a
  `CScriptComponent` script instead of the template's extra startup Hold.
- The load thread must only load what the main thread does not read: fonts,
  bindings, list tables, script groups, object data, lights, menus, and
  strategies that are not activated. Build script groups before data naming
  them. Load sounds on the main thread after the thread finishes
  (`(menu)`, `(music)`, `(run)`).
- Load menus and initialize controls on the load thread; `prepareOnInit` +
  `forceUpdate` scripts must not play sounds or touch main-thread state.
- Compute the real loaded file count, log
  `"StartUp State load complete!: N files"`, and set `LOAD_FILE_COUNT` to
  the actual count in each phase as assets grow.
- `CTimer` already matches JS `Timer` semantics; use it for all JS timers
  (pause/resume/disable/interval/reset/expired). `CEasing` matches JS easing;
  use JS curve choices and arguments exactly.

### Data reuse

- Use `../scriptInvaders/data` as the desktop data source:
  - `data/textures/` (including fonts and `font.json`), `data/sound/` (all
    groups, playlists, `soundListTable.json`), `data/shaders/` (including
    `pi5/` if the target keeps the Pi 5 option), `data/settings/`
    (`controllerMapping.json`, `gamecontrollerdb.txt`, `settings.json` with
    1280x720 design, dialog channels 4, cursor developer defaults),
    `data/objects/camera.lst`.
  - `data/objects/ai/*.ai`; `data/objects/2d/objectDataList/`,
    `data/objects/2d/run/`, `data/objects/2d/mesh/run/`,
    `data/objects/2d/menu/` (pause, settings, key bindings, confirmation,
    modal `game_start.menu`, modal `game_over.menu`, control `.ctrl` files,
    `main_menu.cfg`, `menu_action.json`), `data/objects/2d/startup/`,
    `data/objects/strategy/state/`, `data/objects/strategy/run/` and the
    strategy/loader list tables.
- Keep converted data names/keys/layouts used by that data (`run_*` HUD/
  camera/node names and `Run N` text, `run_up`, `runCamera`, `-run-`,
  `-reload-`, desktop settings controls, game over **Exit Game** flow and
  confirmation). Current JS run naming matches the converted `run_*` naming.
- Do not delete template assets/scripts that become unused without first
  listing them and getting Howard's approval.

## Source mapping

| JavaScript source | Target |
| --- | --- |
| `source/game/main.js`, `game.js` | `invaders/source/game/main.cpp`, `game.h/.cpp` |
| `source/state/gamestate.js` | `source/state/igamestate.h` (plus any `gamestate.*` helper if needed) |
| `source/state/startupstate.js` | `source/state/startupstate.h/.cpp` |
| `source/state/runstate.js` + exported `load()` | `source/state/runstate.h/.cpp` (`CRunState::Load()`) |
| `source/state/statedefs.js` | `source/state/statedefs.h` + `data/scripts/state_defs.as` |
| `source/state/gamedefs.js` | `source/state/gamedefs.h` + `data/scripts/run/game_defs.as` (or shared defs script) |
| `source/scripts/utilityscripts.js` | shared/state AngelScript (`PlayAnim`, `FadeTo`, `ColorTo`, `ScreenFade`/fade scripts) |
| `source/scripts/menuscripts.js`, `settingsmenuscripts.js`, `keybindmenuscripts.js` + converted menu scripts | `(menu)` AngelScript under `data/scripts/` |
| `source/scripts/runscripts.js`, `playershipscripts.js` | `(run)` AngelScript: run helper and player ship scripts |
| `source/scripts/wreck00scripts.js`, `pest00scripts.js`, `pest01scripts.js`, `miniboss00scripts.js`, `miniboss01scripts.js`, `boss00scripts.js` | `(run)` AngelScript sprite/entity scripts |
| `source/scripts/aidata.js`, `wreck00aiscripts.js`, `pest00aiscripts.js`, `pest01aiscripts.js`, `miniboss00aiscripts.js`, `miniboss01aiscripts.js`, `boss00aiscripts.js` | `(run)` AngelScript AI classes/data/registration; `.ai` XML data reused |
| `data/**` | Desktop assets/data copied/adapted from `../scriptInvaders/data` |

## Phases

Each phase ends with a Linux Debug build, focused Xvfb/play testing,
documentation notes folded into the phase, and Howard's code review. Howard
commits each phase before the next one starts. No phase is documentation-only.
If a phase exposes a behavior difference requiring a logic change, stop and
ask Howard first.

### Phase 1 — Move all event IDs above `EVENT_USER` across the three repos

**Scope:** Make the C++ engine repositories and the JavaScript reference
repository use one event-ID range convention before the Invaders port builds
on it:

- `Vulkan-Game-Engine` (`library`, `gameTemplate`, `scriptGameTemplate`,
  `scriptInvaders`, `invaders`)
- `javajcript-webgl-game-engine` (`library`, `gameTemplate`,
  `gameTemplateSimple`, `invaders`)
- `SoftwareRenderingEngine` (`library`, `gameTemplate`,
  `scriptGameTemplate`)

This phase changes the odd-looking low event numbers (JavaScript game,
state, menu, and control event IDs below `0x8000`). It does not change event
names, event meanings, dispatch points, or gameplay logic.

Implementation:

1. Define/document `EVENT_USER = 0x8000` as the boundary in the JavaScript
   library's shared event definitions (or the appropriate shared defs file),
   matching the C++ `EVENT_USER` in `library/system/event.h`. All custom
   numerical event types must be at or above it.
2. Normalize the JavaScript library event IDs to the C++ menu-event layout:
   - `EME_MENU_TRANS_IN` `100` → `0x8002`, `TRANS_OUT` `101` → `0x8003`,
     `ESCAPE_ACTION` → `0x8004`, `TOGGLE_ACTION` → `0x8005`,
     `BACK_ACTION` → `0x8006`, `TO_TREE` → `0x8007`, `TO_MENU` → `0x8008`,
     `GAME_STATE_CHANGE` → `0x8009`, `UP/DOWN/LEFT/RIGHT_ACTION` →
     `0x800A–0x800D`, `CONTROL_STATE_CHANGE` → `0x800E`,
     `SELECT_ACTION` → `0x800F`, `SELECT_EXECUTE` → `0x8010`,
     `SET_ACTIVE_CONTROL` → `0x8011`, `REACTIVATE` → `0x8012`,
     `SCROLL_UP/DOWN/LEFT/RIGHT` → `0x8013–0x8016`,
     `TAB_LEFT/RIGHT` → `0x8017–0x8018`.
   - Give the JavaScript-only focus events `EME_USER_FOCUS_LOST` and
     `EME_USER_FOCUS_GAINED` the next menu slots (`0x8019`/`0x801A`).
   - Separate `ECAT_ACTION_EVENT`'s control-action value (`9`) from its use
     as an event type: add a menu event constant (for example
     `EME_ACTION_EVENT = 0x801B`), dispatch/compare that for the action event
     in `uicontrol.js`/`invaders` run state, and keep `ECAT_ACTION_EVENT` as
     the control action type.
3. Normalize all JavaScript game/state event IDs to canonical engine values,
   shared by every affected project:
   - Base `ESE_USER_EVENTS` / `ESE_STATE_EVENTS` = `0x9000`.
   - `ESE_FADE_IN_COMPLETE = 0x9001`, `ESE_FADE_OUT_COMPLETE = 0x9002`,
     `ESE_THREAD_LOAD_COMPLETE = 0x9003` (C++/AS templates and script-only
     projects where present), `ESE_SHOW_GAME_OVER_MENU = 0x9004`,
     `ESE_FADE_IN_START = 0x9005`, `ESE_FADE_OUT_START = 0x9006`,
     `ESE_ASSET_LOAD_COMPLETE = 0x9007`,
     `ESE_FADE_GAME_STATE_CHANGE = 0x9008`,
     `ESE_GAME_RELOAD = 0x9009`.
   - Game events: `EGE_BUILDING_DESTROYED = 0x9100`,
     `EGE_RESTART = 0x9101` (where present), `EGE_BOSS_DEFEATED = 0x9106`
     (keep the existing `scriptInvaders` values).
   - Update `gameTemplate/source/state/statedefs.js`,
     `gameTemplateSimple/source/state/statedefs.js`,
     `invaders/source/state/statedefs.js`, and
     `invaders/source/state/gamedefs.js`; keep names/order and update comments
     that document numeric ranges. Fade-type constants remain payload values
     but also live in the user range.
4. Align C++ and AngelScript constants with the same canonical table wherever
   they are already present:
   - Check/align `library/gui/uidefs.h` `NMenuEvent`, `library/system/event.h`
     `EVENT_USER`, `gameTemplate/source/state/statedefs.h`,
     `scriptGameTemplate/data/scripts/state_defs.as`,
     `scriptInvaders/data/scripts/state_defs.as` and
     `scriptInvaders/data/scripts/run/game_defs.as`, and the current
     `invaders` template state defs.
   - Add any missing state/game constants only in the phase where they are
     first used (the Invaders port phases), so this phase stays an ID-range
     normalization, not a gameplay change.
   - Check the same files in `SoftwareRenderingEngine`; its library and
     templates already use `0x8000`/`0x9000` event ranges, so align comments/
     values only if the audit finds drift.
5. Rebuild generated JavaScript bundles (`gameTemplate`, `gameTemplateSimple`,
   `invaders`) rather than hand-editing `bundle.js`. Update event-range notes
   in the affected AGENTS/docs files as part of this phase.

Testing: audit with grep that no custom event type constant in the affected
JS/C++/AS files is below `0x8000`; build each JavaScript project with its
existing webpack setup and smoke-test menu/state transitions/startup/game
over flow; build/run the C++ `gameTemplate`, `scriptGameTemplate`, and
`scriptInvaders` (and SoftwareRenderingEngine's templates) under Linux Debug
and Xvfb to confirm menu/state/fade events still work. Confirm no old
`100–124`, `1001–1008`, `2000–2001`, or `ECAT_ACTION_EVENT`-as-event-type
references remain. Howard reviews and commits the coordinated changes in
each affected repository.

### Phase 2 — C++ host/states, startup loading, fades, shared scripts and data base

**Scope:** Replace the template's host/state foundation with the JS-order
C++ structure, import the shared runtime data, and get startup → state
transition working.

Implementation:

1. Port `CGame` (`game.js` order): settings/cameras/sound/thread pool/device/
   gamepads initialization, black frame, event polling (`PollEvents` clears
   action queue, polls window/gamepads, resize/focus handling, action manager,
   menu manager, sound update), `doStateChange`, `restartTimer`, timer calc,
   `physics`, `update` (`CSoundMgr::update`, `CScriptMgr::update`, state
   update), `transform`, `render` (`beginFrame` → state render → `endFrame`),
   `StatCounter::incCycle`, cleanup order (`~CGame` waits for load threads,
   frees states/strategies/menus/worlds before `CScriptMgr::cleanup()`, then
   sound/gamepads/Vulkan).
2. Make `iGameState`/state base match JS `GameState` (`cleanUp`, `handleEvent`,
   `doStateChange`, `physics`, `update`, `transform`, `render`; keep the
   engine `Init()` call after construction). Remove template-only hooks where
   they conflict; add `gamedefs.h` and `statedefs.h` with JS names and
   engine-range event ids mirrored in `state_defs.as`/`game_defs.as`.
3. Port `CStartUpState` (`startupstate.js`): load `(startup)` data and loader,
   create/init startup bindings, build script groups as they exist, set
   progress bar max (`STARTUP_ASSET_COUNT`/actual desktop count), disable
   actions until bindings load, start JS-timed fade in, run `AssetLoad()` on
   the template load thread (fonts, controller mapping, remaining bindings,
   list tables, script groups, menu/run load hooks as available), rethrow
   thread errors on the main thread, log real load count, load sound groups
   on the main thread, enable actions, match JS 1500 ms minimum + fades,
   join/free startup assets on destruction (quit-during-load safe).
4. Ensure the JavaScript **`MIN_LOAD_TIME`** logo-display logic exists in
   every project, adding it where missing:
   - **JavaScript repo (already present; keep unchanged):**
     `source/state/startupstate.js` in `gameTemplate`,
     `gameTemplateSimple`, and `invaders` has `MIN_LOAD_TIME = 1500` plus the
     500 ms post-load progress wait; `gameTemplate/source/state/loadstate.js`
     has `MIN_LOAD_TIME = 1000` plus the same 500 ms wait. Match this logic,
     not just fade duration.
   - **Vulkan-Game-Engine repo (missing; add in this phase):**
     `gameTemplate/source/state/startupstate.cpp`,
     `scriptGameTemplate/data/scripts/startupstate.as`,
     `scriptInvaders/data/scripts/startupstate.as`, and the target
     `invaders/source/state/startupstate.cpp` (via the Phase 2 port). The
     C++/AS workspaces have no separate load state, so only the startup
     states need the change.
   - **SoftwareRenderingEngine repo (missing; add in this phase):**
     `gameTemplate/source/state/startupstate.cpp` and
     `scriptGameTemplate/data/objects/scripts/startupstate.as`.
   - Port the exact behavior: record the asset-load start time when fade-in
     completes and loading begins (JS `highResTimer.timerStart()`); keep a
     500 ms post-load hold so the finished progress bar remains visible;
     when the load event arrives compute elapsed load time
     (`timerStop()` equivalent) and only start the 500 ms fade-out once
     `MIN_LOAD_TIME` (1500 ms) has elapsed. If loading finishes early, wait
     the remaining `MIN_LOAD_TIME - loadTime` without blocking the main
     thread, so the logo and loading bar keep updating/drawing; if loading is
     already longer than `MIN_LOAD_TIME`, fade out after the post-load hold.
     Use `CHighResTimer::GetTime()` / `HighResTimer.getTime()` (or an
     equivalent frame-safe timer), not a blocking sleep. Keep error handling,
     sound/action loading, quit-during-load, and state-change behavior
     intact.
5. Port shared/utility AngelScript: `state_defs.as`, shared utilities needed
   by states (`WrapDelta`, random helpers, etc.), state fade scripts/
   `ScreenFade` behavior, `PlayAnim`, and shared visual helpers, keeping JS
   names/logic. Script list table groups `(state)`, `(menu)`, `(run)`.
6. Import the base desktop data from `../scriptInvaders/data`: settings,
   camera, fonts, shaders, textures, sounds/playlists, startup data, and
   object data/strategy/loader files as needed for startup; update
   `source/CMakeLists.txt` only as required. Add a minimal `CRunState` shell
   so startup can change state and clean up.
7. Update `invaders/AGENTS.md` and `LOAD_FILE_COUNT` for this phase.

Testing: Debug build; Xvfb smoke run; startup logo/loading bar advances from
file-load count; log matches `LOAD_FILE_COUNT`; 500 ms fades and 1500 ms
minimum load behavior; state change; quit during load and after load; resize,
focus loss/gain, gamepad/window polling; no script errors or validation
errors. For Phase 2's `MIN_LOAD_TIME` work, verify each changed project/state
keeps the logo/loading bar on screen for at least 1500 ms from load start
even when loading finishes early, keeps the completed bar visible for the
500 ms post-load hold, starts fade-out immediately after the hold when a load
already exceeds 1500 ms, and continues animating/drawing while waiting
instead of blocking the main thread.

Review: approved state/host shape, loading-thread safety, fade/event timing,
and imported data list.

### Phase 3 — Menus, settings, key bindings, game start/game over flow

**Scope:** All desktop Invaders menu data/scripts and the run state's menu
handling, settings persistence, key rebinding, confirmation, rewards/battle
time selectors, and modal game start/game over trees.

Implementation:

1. Import converted menu data from `../scriptInvaders/data`: `main_menu.cfg`
   with `pause_tree`, `game_start_tree`, `game_over_tree`; pause/settings/
   key bindings/confirmation/game start/game over menus and `.ctrl` files;
   menu list table, menu actions, menu object data/backgrounds/buttons/
   fonts; remove no template files without approval (list unused files).
2. Port/reuse `(menu)` AngelScript with JS/engine names and behavior:
   `Menu_TransIn`/`Menu_TransOut`/`Menu_Show`/`Menu_Hide`,
   `Control_OnActive`/`Control_OnSelect`/`Control_Disabled`/`Control_Inactive`/
   `Control_Hidden`/`Control_Active`/`Control_Solid_Active` and selected/fast
   variants, `ConfirmBtn_execute`, `ConfirmYesBtn_execute`,
   `GameOver_Ok_execute`; settings scripts (`Sound*CheckBox_*`,
   `DeadZoneSlider_*`, `ResolutionBtn_*`, `FullScreenCheckbox_*`,
   `ApplyBtn_*`, `Menu_TransIn/Out` etc. as present in JS/converted data);
   key binding scripts (`KeyBindBtn_init/_execute/_event`,
   `Control_OnKeybindReset`). Omit left-handed/mobile scripts. Use
   `CSettings` bool getters/setters, `saveSettings()`,
   `CActionMgr::saveToFile()`/`resetKeyBindingsToDefault()`,
   `CSoundMgr` calls, and the converted desktop data/playlists.
3. Wire `CRunState::HandleEvent` and menu flow in JS order (non-ad):
   `CMenuMgr::handleEvent`; tree activation (`pause_tree`,
   `game_start_tree`, `game_over_tree`), starting game start transition and
   `CMenuMgr::allow()`; `resetLastUsedDevice()`; `ESE_FADE_IN_START` game
   state change pre-update; `NMenuEvent::TRANS_IN` BEGIN / `TRANS_OUT` END
   handling (ambient/game music crossfades under JS conditions, shoot/shield
   release reset, `pauseGameTimers`/`resumeGameTimers`,
   `pauseLoopingSounds`/`resumeLoopingSounds`); `ESE_SHOW_GAME_OVER_MENU`
   (restart guard, clear queue, reset device, transition game over tree,
   music crossfade, fade mini-boss loops/boss alarm); restart action/event
   with `restartPicked` guard and `ESE_GAME_RELOAD` fade; focus-loss pause
   opening `pause_tree` only when no menu is active; window/event ordering
   matching JS.
4. Port `setupRewards()`, `setBattleTime()`, `displayGameStartMenu()` and
   the restart/menu skeleton in `CRunState` (world reload details filled in
   Phase 4): reward feature constants 0–5, double health scaling, slow heal
   timer, rapid fire, shield overdrive, unlimited boost; battle time frames
   for world strategies/train and HUD colors; game start menu text reset;
   `getMenu(...).getControl(...)` active indices; `ActionMgr.resetLastUsedDevice()`.
5. Update `AGENTS.md` and load count for menus/assets.

Testing: startup → game start menu over the run shell; keyboard/mouse/
gamepad navigation and sounds; pause/resume; settings resolution/fullscreen/
deadzone/apply/back/close and save persistence (`usersettings.json`); all
sound toggles; key binding capture/refuse/reset/save/scroll; confirmation
Exit Game flow; modal Escape/Toggle behavior on game start/game over; rewards
and battle time selections applied after a test restart; focus-loss pause;
quit during load/menus; resize; validation clean; no mobile/touch/ad UI.

Review: menu data/script parity, settings/save behavior, menu event flow and
restart guard.

### Phase 4 — Run world shell, player ship, input, rendering, rewards/restart

**Scope:** Load and run the world/player strategies, the run state's full
non-enemy structure, player movement/boost/shield/firing, HUD/score basics,
radar/clouds/train, reward/battle-time/restart flow, helper/player scripts,
and the player collision branches. Enemies start in Phase 5.

Implementation:

1. Import/activate run data for background, buildingsback/front, buildings,
   foreground, upper/lower HUD, train, player ship, and explosions
   (`run.loader`/strategies/loaders/object data/control files/run meshes,
   run textures/sounds already copied; strategy/loader tables). Delay the
   enemy/enemy-shot loader entries until Phase 5 when their scripts exist.
2. Port `CRunState::Load()` (JS exported `load()`): load `(run)`/`(menu)`
   object data, strategies (`-run-` group as available), lights if used, and
   menu/runtime data. Keep load-thread safety; activation stays in `Init()`.
3. Port run state fields/setup in JS constructor order (into C++ constructor/
   `Init()` where node access happens after load): collision signal to
   `CRunState::collisionCallBack` (`CCollisionComponent2D::setSignal`),
   fade prepare, clear queue, non-mobile menu tree activation/transition/
   allow, activate `_background_`/`_buildingsback_`/`_buildingsfront_`/
   `_buildings_`/`_forground_`, acquire manually-updated strategies
   (`_lower_hud_`, `_upper_hud_`, `_enemy_`, `_enemy_shot_`, `_player_ship_`),
   HUD font/progress bar, health Y-offset array/init, clouds random placement
   (`MAX_CLOUDS`, speeds, positions/scales/rotations), HUD colors, camera
   refs/reset (`initFromXml` equivalent), camera transform list, radar
   `projHeight = device height * RADAR_SCALE` and radar array, buildings
   active-list setup, `initPlayerShip()`, `initMiscObjects()`, HUD progress/
   `playerRun = 1`, movement easing/action arrays, rewards defaults,
   `groupPlayer`/run sound priming, `displayGameStartMenu`/fades, music
   rotation shuffle/channel setup (using `CSoundMgr`; no `groupPlayer` API).
   Replace JS-added object members with a `PlayerShip` state struct (strategy,
   node, object, sprite, `progressBar`, `boostBar`, `shieldBar`,
   `shieldSprite`, `fireTailSprite`, `fireTailScript` pause state, speed/
   boost/shield fields, collision timer).
4. Port these JS run methods in order: `initHealthCharYOffsets` (building
   type order/offsets), `initPlayerShip`, `initMiscObjects` (timers,
   mini-boss/boss/pest/health/train/music fields, `pauseGameTimers()`),
   `restartGame` (sound stop/prime, music reset, clear AI callback hook,
   delete/reload five strategies `-reload-`, activation, `initPlayerShip`,
   `initMiscObjects`, sort, camera reset, input/easing reset, HUD/playerRun
   reset, `setupRewards`, `resetLastUsedDevice`, close game over tree,
   `displayGameStartMenu`, fade reload), `setupRewards`, `setBattleTime`,
   `displayGameStartMenu`, `pauseGameTimers`/`resumeGameTimers`, `setShield`,
   `firePlayerShot`, `handleBoostRelease`, `handleBoostActivation`,
   `updateHudProgress` (bar/run text `Run N`, `run_up`, thresholds/timers),
   `handleMusicChange`, `getRotationMusic`, `startBossMusic`/`endBossMusic`
   hooks, `handleShipMovement`, `easeToCruiseSpeed`,
   `handleTrainSpawn`/`handleCloudMovement`/`handleRadarMovement`,
   `startCameraEasing`/boss lock hooks (ready for Phase 8),
   `handleEnemySpawn` scaffold extended in enemy phases, `update`/`transform`/
   `render` in exact JS order (menus, cursor via MenuMgr, gameplay condition
   `!menuManager.active`, easings, camera brake math, boss lock hook, spawn
   hook, rapid fire, train, clouds, radar, music, slow heal, boost/shield
   bars, camera increments/background wraps, wrap-around camera, vertical
   stop, ship move, X clamp, player wrap, manual strategy updates; render
   world, wrap passes for buildings/foreground/train, radar strip with
   `CDevice`/viewport helper, lower/upper HUD, menus).
5. Port `PlayerShip_*` and run helper scripts as AngelScript keeping JS
   names/logic: `PlayAnim`, `Explode_animation` (including optional offset
   arguments/wrap/position math), `Building_Die` (falling/destroyed track,
   `EGE_BUILDING_DESTROYED` timing), `EnemyShip_CheckForCollideWithPlayer`,
   `PlayerShip_FireTailAnim` (24 fps loop, visibility/pause behavior),
   `PlayerShip_ShootLazer` (sweep/collision/wrap), `PlayerShip_Hit`,
   `PlayerShip_Die` (fall, `ESE_SHOW_GAME_OVER_MENU`, sound).
6. Port player collision handling and helpers in JS order:
   `collisionCallBack` framework and all player-involved branches for
   existing types (wreck shot/ram, boss missile, mine, pest shots/ships,
   mini-boss ram, boss ram, health pickup, player death/bar hiding/firetail
   pause/die; player shot vs wreck/pest/mini-boss/boss/health branches staged
   as types are added), `playerHitEffect`, `damagePlayer`, `wreck00Hit`,
   `buildingSaveBonus`, `updateHudProgress`, `setShield` shield/head mask
   behavior, ram cooldown timers (`playerShip.collisionTimer`, per-enemy
   `ramTime` in C++/script state), `GOD_MODE` developer switch behavior
   (false by default, unlimited boost when true).
7. Add a reusable C++ design-space viewport helper in `CDevice` (move/share
   `scriptDevice.cpp` viewport conversion; keep script binding) for radar
   rendering. Use existing `CVulkanRender`/`CDevice` APIs.
8. Update `AGENTS.md` and load count.

Testing: startup → game start menu → visible world behind menus; backgrounds/
buildings/foreground/cloud drift/train spawn-exit/HUD/radar strip at 1280x720
and resized/letterboxed windows; pause/focus stops updates/timers/sounds;
player movement both facing directions, Y bounds, camera easing brake at
400 px soft limit and 90 px edge (60 locked later), wraps; boost drain/
recharge/hide/lockout and unlimited reward; shield visual/collision mask/
drain/recharge/lockout/overdrive; firing/wrap/despawn; fire tail animation;
slow heal; music rotation; game over on death and restart loop; all reward
features and battle times; pause/timers/looping sounds; validation clean.

Review: world/render order, player fit, collision/restart behavior, reward/
battle-time data parity.

### Phase 5 — Enemy AI foundation, wreck00, health character, spawn/score/music

**Scope:** AngelScript AI infrastructure/register/cleanup, wreck00 AI and
scripts, health character scripts/spawn, enemy/enemy-shot data, spawn timers,
score/run progression, building destruction/game over, and remaining player
collision branches for these entities.

Implementation:

1. Port `aidata.js` to `(run)` AngelScript (`AIData`, `initAIData`,
   `clearAIData`, `AI_Enemy_Head`, building list/Y offsets/falling count or
   equivalent C++ helper access) with JS names and shared references
   (`playerShipStrategy`, `playerShipSprite`, `camera`, `buildings`, `minX`,
   `maxX`, `enemyStrategy`, `enemy`, `enemyShotStrategy`, `groupPlayer`/
   sound calls). Register the AI head and load the `.ai` trees using the
   existing `CAIMgr`; preserve JS registration/tree names. Because script AI
   registration needs the `(run)` module context, run registration/load via a
   main-thread script/cleanup path like `scriptInvaders` (document the
   engine-required timing difference from JS's load()).
2. Port `wreck00aiscripts.js`: `AI_Wreck00_Group` (`capReached`,
   `lockCooldown`, `update`, `clear`, `countLocks`, `canLock`),
   `AI_Wreck00_base`, `AI_Wreck00_Shoot`, `AI_Wreck00_Descend`,
   `AI_Wreck00_Roam`, `AI_Wreck00_DescendToBuilding`,
   `AI_Wreck00_DestroyBuilding` with exact JS logic, names, constants,
   easing, building lock/shake/save state. Use `(run)` per-node data classes
   keyed by node unique id for fields JS kept on the sprite
   (`targetBuilding`, `shakingBuilding`, `shootTime`, `shoot_player_time`,
   `hitCount`, `ramTime`, `buildingBaseX/Y`), and add narrow helper functions
   where C++ state needs them (`Wreck00_IsShaking`, building-target queries).
3. Port `wreck00scripts.js`: `Wreck00Ship_Shoot`, `Wreck00Shot_Hit`,
   `Wreck00Ship_Hit`, `Wreck00Ship_Die` (plus `DeathBurst`/offset explosion
   behavior as JS uses it) preserving JS names/logic; hide shot/remove on
   destroy, restore building, fall/spin/easing, cleanup.
4. Port health character scripts (`HealthCharacter_Animation`,
   `HealthCharacter_Hit`, pickup/hit help-node cleanup) and implement
   `handleEnemySpawn` health block, `isBuildingFree`, health Y offsets during
   spawn, `health_char_spawn`/pickup/hit sounds, timer disable/reset,
   target/help tracking and collision branches (`HEALTH_CHARACTER` pickup
   heal and shot), preserving JS order.
5. Import enemy/enemy-shot data/loaders/strategy entries and AI `.ai` trees
   (`enemy.strategy`, `enemyshot.strategy`, `wreck00_ai`/etc., health/help
   nodes), enemy sound data, and extend `CRunState::Load()`/strategy tables.
6. Port C++ `CRunState` spawn/score/music/event pieces in JS order:
   `handleEnemySpawn` swarm-gone/pest timer scaffold (actual Pest spawn
   added Phase 7; keep timer state/timing), wreck00 timer/max-timer/spawn/
   boss slowdown tick, mini-boss/health else-if chain (mini-boss/hook added
   Phase 6), `wreck00Hit` passive/aggressive hit counting/scoring,
   `buildingSaveBonus`, `updateHudProgress` thresholds/timer changes,
   `collisionCallBack` wreck shot/ram and player-shot-vs-wreck branches,
   health branches, `isMiniBossActive`/count helpers, per-node hit/ram state
   by unique id, building destroyed tracking and game-over event when all
   buildings are gone, `initMusic`/`handleMusicChange` and run sounds.
   `EGE_BUILDING_DESTROYED`/building tracking must keep JS timing (destroyed
   flag at fall start, game over after all are marked gone/falling finished).
7. Update `AGENTS.md`, script list table, load count, restart cleanup.

Testing: wreck00 spawn/cap/timer/roam/descend/lock/attack/destroy/save-bonus/
heal/hit/death/scoring; passive/aggressive frames and shot damage; health
character spawn on free building/help marker/pickup heal/shot kill/sound;
building destruction/game over when all buildings fall; restart with AI
cleanup; run thresholds/timers; music/sounds; validation and no stale script
handles.

Review: AI script parity and cleanup, scoring/level progression, building/
game-over timing, collision order.

### Phase 6 — Mini-bosses 00 and 01

**Scope:** Port both mini-boss AI and entity scripts, spawn/rotation logic,
mines/death bursts, collision branches, sounds/loops/fades.

Implementation:

- Port `miniboss00aiscripts.js`/`miniboss01aiscripts.js` (`AI_MiniBoss00_Descend`,
  `AI_MiniBoss00_Go`, `AI_MiniBoss00_DropMines`; `AI_MiniBoss01_Descend`,
  `AI_MiniBoss01_Seek_and_Destroy`) with JS names/logic/easing/state in
  `(run)` AngelScript per-node data classes.
- Port `miniboss00scripts.js`/`miniboss01scripts.js` (`MiniBoss00Ship_Hit`,
  `MiniBoss00Ship_Die` with random-point-on-ship death bursts, mine drop,
  `MiniBoss01Ship_Hit`/`DeathBurst_animation`, hit/die, sounds/fall/spin,
  cleanup) preserving JS names/behavior and converted data script keys.
- Add mini-boss spawn logic in `handleEnemySpawn` in JS order and conditions:
  type rotation/streak/run thresholds, `foughtMiniBoss00/01`, `allowMiniBoss`,
  timer disable/reset/interval, hit-count growth constants, spawn X/rotation,
  and boss hook when both fought (Phase 8).
- Add collision branches for player ram (shared 1 s `playerShip` cooldown),
  player shot vs each mini-boss (hit count, death score, loop fade, timer
  reset, hit count increment, sounds/explosions), mines vs player; add
  enemy shots/mines data already in converted `enemyshot.strategy`; update
  restart/AI cleanup.
- Update docs/load count.

Testing: each mini-boss spawn/rotation/descent/crossing/mines/death bursts;
hit-count scaling across runs; ram cooldown; loop sounds/fades; restart
cleanup; validation.

Review: parity of AI behavior/data, collision, and sound cleanup.

### Phase 7 — Pests 00 and 01

**Scope:** Port pest00 and pest01 AI/entity scripts and swarm group,
shared Pest timer/selection/spawn logic, collision branches.

Implementation:

- Port `pest00aiscripts.js` (`AI_Pest00_*`: Descend, Roam, Charge, Spin, Flee,
  SpinControl, Volley, conditions CaughtUp/NotCaughtUp/NotKnockedOut and
  data fields) to `(run)` AngelScript with JS names/logic/constants; helpers
  `Pest00_ApplyShotHit`/data lookup and `Pest00Shot_Fire`, `Pest00Ship_Die`.
- Port `pest01aiscripts.js` (`AI_Pest01_Group`, Spawn/Flock/Scatter/Regroup/
  Shoot/Calm and conditions) plus `Pest01Shot_Fire`, `Pest01Ship_Die`;
  implement `spawnSwarm` (group start, create `pest01_ship` members, add
  members), `pest01Killed`/`Pest01_Killed` (disturb swarm, member removed,
  death, score bonus for last member); preserve JS data sharing and cleanup.
- Add `handleEnemySpawn` Pest timer block at the JS position (swarm-gone reset,
  random type/streak, `PEST_RUN_THRESHOLD`, `PEST_BATTLE_SPAWN_RUN`,
  mini-boss/boss busy check, `countPests()==0`, create positions) and
  `countPests`/`countPest01` scans by node id/collision enabled.
- Add collision branches for pest00 shot/ship ram, pest01 shot/ship ram;
  spinning/knockedOut/hitCount behavior through script helpers; spawn timer
  reset on pest00 death; sounds; update restart cleanup.
- Update docs/load count.

Testing: pest00 descend/roam/charge/spin/flee/missile volleys/spin-hit
knockout/death/timer reset; pest01 spawn/flock/scatter/regroup/hunt/attack
run/evade/bolts/group cleanup; shared timer/streak/battle-run rules;
collision/scoring/swarm bonus; restart/pause; validation.

Review: Pest AI/group parity and cleanup, timer/spawn ordering.

### Phase 8 — Boss 00

**Scope:** Port boss00 AI/entity scripts, boss battle state/music, collision
branches, screen lock/brake/camera behavior, defeat/restart.

Implementation:

- Port `boss00aiscripts.js` to `(run)` AngelScript with JS class/condition
  names (`AI_Boss00_Descend`, `_PickAndMoveToBuilding`, `_StartHold`,
  `_OverBuilding`, `_StartAttack`, `_GrowBeam`, `_Destroy`, `_Shoot`,
  `_RetractBeam`, `_SaveBuilding`, `_EndAttack`, `_Interrupted`) and per-node
  data (`bossHealth`, `bossHitBar`, `fireInterval`, `vulnerable`,
  `interrupted`, `targetBuilding`, beam/progress-bar handles, timings);
  port `Boss00_IsVulnerable`/`Boss00_ApplyShotHit` helpers and
  `boss00scripts.js` (`Boss00Ship_Hit`, `Boss00Ship_Die` death bursts/restore
  building/beam+bars hide/`EGE_BOSS_DEFEATED`/crash/fall, `Boss00Shot_Fire`
  homing/loop/lock/animation/lifetime, `Boss00Shot_Hit`).
- Add boss spawn turn in `handleEnemySpawn` after both mini-bosses
  (`spawnBoss`, `startBossMusic`, boss battle state), wreck00 spawn slowdown
  tick, boss music playlists (`boss_battle_start`/`end`), `handleEvent`
  `EGE_BOSS_DEFEATED` (music end, boss sprite null, reset mini-boss timer/
  fought flags), `collisionCallBack` boss ram/missile/player-shot-vulnerable
  branches (hit bar drain/bar ctrl, interrupt, fire interval, health/health
  bar, death/score/sounds/explosions) in exact JS order.
- Port `handleBossScreenLock`, `startBossBrake`, `endBossScreenLock`,
  camera-easing speed/ramp rules and `bossBrake`/`bossScreenLock` guards in
  input/update (`easingVal = 0`, ship 60 px edge, boost ignored/reapplied,
  brake release), boss battle music interactions, restart cleanup.
- Update docs/load count.

Testing: full boss appearance after both mini-bosses, descent/building
selection/charge/travel/beam grow/destroy/retract/save/interrupt/health+hit
bars/missiles/empty-spot hold/attack loop/death bursts/defeat; screen lock/
brake/ship bounds/camera speed/world scroll stop; boss music/loop fades;
pause/focus/restart; validation/cleanup.

Review: full boss parity, collision/health/hit-bar behavior, and restart.

### Phase 9 — Parity audit, cleanup, and full playtests

**Scope:** Final JS comparison, data/reference audit, no-logic-change
cleanup, and full desktop playtest.

Implementation:

- Compare every C++ run state method and AngelScript script against current
  JS source: constants, values, branch order, timer intervals, spawn
  probabilities/streaks, AI trees, easing, render/update order, event names/
  handlers, sound ids/playlists, menu text/actions. List intentional engine
  adaptations (event ranges/queue, script-side data helpers, loading thread,
  desktop data conversions, no mobile/touch/ads).
- Audit all `data/` references against tables/scripts; ensure `LOAD_FILE_COUNT`
  equals the real startup load count. Identify unused template assets/scripts
  and request Howard's approval with an exact file list before deleting any.
- Update `invaders/AGENTS.md` (and `library/AGENTS.md` only if a reusable
  engine API was added) with final architecture, groups, load count, run
  behavior, and engine differences.
- Full Linux Debug validation playtests: startup/load/quit-during-load;
  menu/settings/key bindings/confirmation/save; start game; player mechanics;
  all enemy types and boss; rewards/battle time/restarts; game over; pause/
  focus; resize/letterbox/radar; repeated restarts for handle/AI/context
  cleanup. Run MinGW/Proton smoke test if requested.
- Review: Howard's final acceptance playtest and approval.

## Suggestions

- Work one phase at a time and keep the game buildable/runnable at every
  boundary. Expand `scriptListTable.lst` and loader lists as the scripts
  those data files name come online; update `LOAD_FILE_COUNT` in the same
  phase that adds loadable content.
- Write C++ and AngelScript alongside the JS file being ported, matching JS
  method order and comments. Use `scriptInvaders`' converted files as a
  lookup for engine API equivalents and tricky JS-to-engine conversions, but
  re-check every name against JS before writing.
- Prefer existing engine APIs: `CTimer`, `CEasing`, `CScriptMgr::call`/
  `callBool`, `CScriptCleanup`, `CCollisionComponent2D::setSignal`,
  `CAIMgr`, `CSoundMgr`, `CMenuMgr`, `CSettings`/`CActionMgr`, `CStrategy`
  create/destroy/active node scans. Avoid adding game fields to library
  classes.
- Track transient entities by `CNode::getUniqueId()` across C++ state and
  script helpers; clear all such maps and `(run)` data on restart/destroy.
  Verify node lifetimes when a die/explosion script still references a node
  being destroyed; ask before changing recycle/destroy timing.
- Keep `settings.json` static and player choices in `usersettings.json`
  through `CSettings`/action save. Do not introduce a generic property store,
  mobile branches, ads, or portal hooks.
- Treat the converted `scriptInvaders/data` desktop layout as the data source
  of truth, but restore JS script/function naming where the script-only port
  only renamed for its own refactoring; report every data or API adaptation
  in the phase review.

## Open questions

1. **AI language — resolved:** Keep AI in AngelScript with the JS class and
   tree names. No native C++ AI behavior API is added.
2. **Shared C++/script state — resolved (Option A):** Keep per-node state in
   `(run)` AngelScript data classes keyed by node unique id for AI/script
   state, C++ state fields/maps for state-owned data, and narrow synchronous
   `(run)` helper calls across the boundary. Do not add typed node user data
   or a generic property store to the library.
3. **Event numbers — resolved:** Move all state and game event IDs/constants
   above `EVENT_USER` into the engine ranges (state events `0x9000+`, game
   events `0x9100+`; menu events stay in `NMenuEvent`'s `0x8000+` block),
   including the fade-type constants used in `CEvent.user.code`. Keep the
   JavaScript event names and meanings. Apply this across all affected
   projects in `Vulkan-Game-Engine`, `javajcript-webgl-game-engine`, and
   `SoftwareRenderingEngine` in Phase 1.

All open questions are resolved.
