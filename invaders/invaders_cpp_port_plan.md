# Plan: Port JavaScript Invaders to the C++ Invaders Workspace

## Goal

Port the JavaScript Invaders game at
`~/Development/javajcript-webgl-game-engine/invaders/` (read-only) into this
workspace (`Vulkan-Game-Engine/invaders/`):

- **Game and states are C++**, like the current `invaders` template and
  `SDL3-Vulkan-Game-Engine/gameTemplate`: `CGame`, `iGameState`,
  `CStartUpState`, `CRunState`, `statedefs.h`, `gamedefs.h`, and the same game
  loop / state lifecycle.
- **JavaScript scripts use AngelScript where they apply**, and **AI is coded
  in C++** (OQ4): menu control/transition scripts, run sprite/entity scripts,
  and script utility helpers become AngelScript in `data/scripts/` (grouped
  as `(state)`, `(menu)`, `(run)`). The JavaScript AI behavior-tree logic
  (`aidata.js`, `*aiscripts.js`) becomes C++ game code using the library AI
  manager and C++ behavior classes; `.ai` XML trees stay data. The C++ side
  drives C++ AI, AngelScript scripts, collision callbacks, and events.
- **Use the converted data in `../scriptInvaders/data` exclusively** for
  textures, sounds, fonts, shaders, object data, strategy/loader XML, menus,
  controls/`.ctrl` files, AI `.ai` trees, desktop settings, script keys/data,
  and desktop script support functions. Differences from the JavaScript
  browser data are intentional desktop adaptations (OQ6 resolved); do not
  reconcile them back to browser JS data/names.
- **Keep JavaScript behavior, code order, logic, functions, and naming.**
  Do not refactor and do not copy the script-only port's semantic renames.
  Only change what the engine needs; ask before making a logic change.
- Desktop only: no mobile/touch code or mobile menus. No portal SDKs or ads.
  Keep the normal non-ad game over menu with its reward feature and battle
  time selectors.

References (read-only):

- `~/Development/javajcript-webgl-game-engine/invaders/` — behavior and
  naming source of truth.
- `~/Development/SDL3-Vulkan-Game-Engine/gameTemplate/` — C++ states plus
  AngelScript game/control script pattern.
- `../scriptInvaders/data` — already-converted desktop data/assets/scripts
  used exclusively for data/menus/controls/desktop script support; its
  renamed/full-script state logic is not copied (states remain C++ per the
  plan).
- `../library/AGENTS.md`, `../invaders/AGENTS.md` — engine rules and
  conventions. The `library/AGENTS.md` rules (never commit, never delete
  without asking, plan/phase/review rules) apply to all phases.

## Decisions from the prompt and engine needs

### Split and naming

- `source/game/game.js`, `source/game/main.js`, and `source/state/*.js`
  become C++ (`source/game`, `source/state`).
- `source/scripts/*.js` split as follows (OQ4: AI in C++; AngelScript where
  it applies):
  - **AngelScript under `data/scripts/`**:
    - `menuscripts.js`, `settingsmenuscripts.js`, `keybindmenuscripts.js` ->
      `(menu)` group scripts (and existing template menu scripts reused/ported
      where they match JS).
    - `utilityscripts.js`, `runscripts.js`, `playershipscripts.js`,
      `wreck00scripts.js`, `pest00scripts.js`, `pest01scripts.js`,
      `miniboss00scripts.js`, `miniboss01scripts.js`, `boss00scripts.js` ->
      `(run)` / shared/state script files.
  - **C++ game code** (same JavaScript names):
    - `aidata.js`, `wreck00aiscripts.js`, `pest00aiscripts.js`,
      `pest01aiscripts.js`, `miniboss00aiscripts.js`,
      `miniboss01aiscripts.js`, `boss00aiscripts.js` -> C++ AI behavior
      classes/helpers registered with the library AI manager and loaded from
      the `.ai` tree data (see Source mapping).
- **Naming (OQ2 resolved):** keep exact JavaScript camelCase method and member
  names in C++ (e.g. `gameLoop`, `pollEvents`, `handleEvent`, `doStateChange`,
  `collisionCallBack`, `handleEnemySpawn`, `spawnSwarm`, `pest01Killed`,
  `m_...` only if matching JS field name spelling; no PascalCase renaming of
  JS members). Keep variables, constants, class names, script keys, XML
  node/object/strategy names verbatim. C++ class type prefixes (`CGame`,
  `iGameState`, `CStartUpState`, `CRunState`) and engine-mandated interface
  names are the only technical naming additions. In particular do **not**
  carry over the scriptInvaders renames/restructures such as
  `HandleCollision`/`Run_CollisionCallback` for `collisionCallBack`,
  `ApplyRewards`/`ApplyBattleTime` for `setupRewards`/`setBattleTime`,
  `InitLevel`/`ResetLevelState` for `initMiscObjects`/`restartGame`, or
  dropping `wreck00Hit`/`buildingSaveBonus`/`handleEnemySpawn`/`spawnSwarm`/
  `pest01Killed`/`startBossMusic`/`endBossMusic`/`handleShipMovement`/
  `handleBossScreenLock`, etc.
- JavaScript script classes map to AngelScript as follows:
  - A script attached by XML uses a global AngelScript function with the
    JavaScript script name (e.g. `Wreck00Ship_Hit`, `Explode_animation`,
    `PlayerShip_FireTailAnim`, `Control_Active`). The function keeps the
    JavaScript construction/recycle setup and per-frame `execute()` logic in
    order; per-frame state persists across `Suspend()` (or in a script class
    where needed).
  - Helper methods used by a script stay as helper functions/classes with the
    same names where AngelScript allows.
  - JavaScript's `scriptManager.set`/`loadScripts()` registration is replaced
    by the engine's script list table and XML `<scriptList>` (`CScriptTable`).
    Scripts are loaded in groups before the data that names them.
  - JavaScript's `prepareScript(key, args...)` maps to `CObject::prepare(key,
    args...)` / `CSprite::prepare` (engine overloads accept no args, one/two
    sprites, float, sprite+float, two sprites+two floats, etc.). The C++ state
    uses the same parameter shapes through `CScriptParam`.
- JavaScript AI classes/functions map to C++ classes/functions with the same
  names, extending a new library C++ AI behavior protocol (same lifecycle:
  head/group/leaf/condition constructors with `AINodeData`, `AIHead`,
  `CSprite`; `init`, `reset`, `abort`, `respawn`, `evaluate`, `check`, group
  `update`/`clear`). The `.ai` XML trees are still loaded by the library AI
  manager; C++ registers behavior implementations under the same names as the
  JS `scriptManager` scripts. This removes the script-context requirement from
  AI registration/loading (OQ4).

### Desktop-only and non-ad omissions

- Omit `isMobile()` branches, touch event listeners, `onLeftTouch`,
  `onLeftTouchEnd`, `onRightTouch`, `onRightTouchEnd`, touch constants
  (`TOUCH_*`), `touchShieldHeld`, left-handed touch settings/checkbox,
  `(menu_mobile)`/`setup mobile` menu files (`main_menu_mobile.cfg`,
  `*_mobile.menu`), and touch-related menu controls.
- Omit `platform.*` calls, CrazyGames/GameMonetize/YouTube hooks,
  `localStorage` (use `CSettings` and the save file
  `data/settings/usersettings.json`), sitelock/rewarded-ad request code and
  callbacks (`startAd`, `rewardedAdCallbacks`, `gAd*` ad state,
  `ESE_GAME_AD_START`, `ESE_GAME_AD_FINISHED`, `game_over_ad_tree`,
  `game_over_ad.menu`, `game_over_menu_ad`, `restart_game_with_ad` menu action).
- Keep `game_over.menu` / `game_over_tree` with `feature_btn_lst` and
  `battle_time_btn_lst`; `setupRewards()` keeps its non-ad behavior (feature
  selected in the game over menu applies on restart, battle time applies to
  the world and HUD), and `setBattleTime()` keeps its behavior.

### Engine technical adaptations (not logic changes)

- **Events:** keep JavaScript event names and meanings. Engine state/game
  event numeric IDs live in the engine's user event ranges (state events from
  `0x9000`, game events from `0x9100`, with menu events at `0x8000`) because
  lower values collide with engine input/window event types. Fade-type values
  (`ESE_FADE_GAME_STATE_CHANGE`, `ESE_GAME_RELOAD`) travel in the event's
  `user.code` with the fade event type; `CMenu *` transition payloads use the
  engine's `NMenuEvent` data1. `state_defs.h` and `data/scripts/state_defs.as`
  mirror each other; `gamedefs.h` and `data/scripts/run/game_defs.as` mirror
  the shared constants.
- **Timers:** JavaScript `Timer` semantics (elapsed-time accumulation,
  `pause()`, `resume()`, `disable()`, `disableValue`, `reset(interval)`,
  `set(interval)`, `expired(resetOnExpire, disableOnExpire)`, `timeInterval`)
  are implemented in a small C++ game-side `Timer` class (or the reviewed
  equivalent) because the library `CTimer` lacks pause/resume and interval
  getters. Scripts that currently use timers (`CEasing` and
  `HighResTimer.getElapsedTime()` in the current JS scripts) keep using the
  existing `CEasing`/timer bindings.
- **Shared runtime fields between C++ state/AI and AngelScript scripts
  (OQ3 resolved):** `CNode` owns an optional game user-data object via a
  type-erased `std::unique_ptr<void, void (*)(void *)>` (null in the
  constructor, automatically freed/replaced in `CNode`'s destructor, no
  string keys or per-frame map lookups). The public API is templated and
  typed: `template<typename T> void setUserData(std::unique_ptr<T>)` and
  `template<typename T> T * getUserData() const`, plus `clearUserData()`; game
  code never touches `void *`. The game/level C++ code defines per-entity
  data structs (fields named as in JS: `hitCount`, `targetBuilding`,
  `shakingBuilding`, `bossHealth`, `bossHitBar`, `vulnerable`, etc.),
  allocates them with `std::make_unique`, attaches them with
  `setUserData(...)`, and the node frees them automatically in its destructor.
  C++ state and C++ AI access the structs directly with zero lookup overhead.
  For the few AngelScript sprite scripts that need shared fields
  (hit/die/explosion/etc.), expose only those needed fields/operations through
  narrow game-specific C++ script bindings/helpers (or the script-facing data
  class registered for those structs), so no generic per-object map or
  generic script data store is added. Scripts that need no shared state
  (shots, animation, collision check, menus) stay pure AngelScript with no
  bridge calls.
- **AI (OQ4 resolved: C++):** use the library's AI behavior-tree system with
  C++ game behavior classes. Extend `CAIMgr` with C++ behavior registration
  (head/leaf/condition/group factories or interfaces) so `.ai` XML trees load
  with C++ classes registered under the same JS names; no AngelScript AI
  classes or script-context requirement. Register C++ AI behaviors before
  loading `.ai` trees in `CRunState::Load()` on the startup load thread, so AI
  tree files count during startup loading as in JS. C++ state owns/attaches
  each enemy's AI head and runs it in the JS order/place (per sprite/node
  update), with `AIMgr` tick/group/debug behavior preserved. The `gAIData`
  shared data becomes C++ state/AI data; `AI_*_Group` classes become C++
  group classes; enemy die scripts (AngelScript) stop their AI through a small
  C++ helper/shared-data stop flag matching JS
  `scriptComponent.remove('AI_...')`.
- **C++ <-> script calls:** the C++ state prepares sprite scripts on sprites
  with arguments through `CScriptParam`; scripts dispatch events and use the
  narrow game-specific helpers/typed node data only where they share state
  with C++; C++ exposes small helpers where AS scripts must stop C++ AI or
  query state (`RemoveAI`/shared stop flag equivalents). C++ AI groups are
  called directly in C++ (`startSwarm`, `addMember`, `disturbSwarm`, `clear`,
  etc.).
- **Input:** C++ states cache action IDs with `CActionMgr::getActionId()` once
  (`left`, `right`, `up`, `down`, `shoot`, `boost`, `shield`) and test events
  with `CActionMgr::wasAction(id, press)`; `CGame` calls
  `CActionMgr::handleEvent(event)` before the state's `HandleEvent`.
  `CActionMgr::resetLastUsedDevice()` replaces `clearLastDeviceUsed()`.
- **Menu integration:** C++ state calls `CMenuMgr::handleEvent` in its
  `HandleEvent` in the same order/conditions as JS `RunState.handleEvent`.
  Engine `NMenuEvent::TRANS_IN`/`TRANS_OUT` BEGIN/END events replace JS
  `EME_MENU_TRANS_IN`/`OUT` generic events; menu pointer payloads are compared
  by `CMenu::getName()`; menu actions and control execution use the engine's
  menu schema and converted data, with AS execution scripts dispatching game
  events (e.g. restart) where JS used `action_event` strings.
- **Sound:** no `createGroupPlayer` binding exists; map `groupPlayer` operations
  in C++ state/scripts to `CSoundMgr` calls with the `(run)` group (or a tiny
  game-side group helper retaining the JS call shape). Converted sound lists
  and playlists from `../scriptInvaders/data` are used (`playlists`, channels,
  fades). `SoundMgr`/`CSettings` sound switches persist in
  `data/settings/usersettings.json`.
- **Rendering / radar:** C++ `CRunState` performs the JS render passes:
  strategies, wrap-around passes, enemies, player, radar strip with the
  design-space viewport, HUD, then menus. Add/expose a C++ design-space
  viewport helper (same conversion as `scriptDevice.cpp`'s
  `Device.setViewport`) so the radar pass maps through the aspect-locked 2D
  display rect. `CStrategy::render(camera)` supports the extra camera passes;
  `CVulkanRender::setViewport/clearViewport` are already in the library.
- **Recycling / nodes:** JavaScript `strategy.recycle(node)` maps to
  `CStrategy::destroy(node)`; `strategy.recycle(name)`/node-name comparisons
  map to named instances, node ids/userIds, CRC16 comparisons, or the active
  node list as appropriate. `nodeAry` maps to `CStrategy::getActiveNodes()` /
  `getActiveNode(index)`; account for nodes queued for removal at end of a
  strategy update so references stay valid until the JS lifetime point.
  Retrieving nodes by template instance uses converted loader `instance`
  names. Nodes dynamically created without names are tracked by id/state or
  active-node scan.
- **Screen fades / startup events (OQ5 resolved):** port JavaScript
  `ScreenFade` behavior (with `ESE_FADE_IN_START` / `ESE_FADE_IN_COMPLETE` /
  `ESE_FADE_OUT_START` / `ESE_FADE_OUT_COMPLETE` and fade type code) and use
  it from the C++ states through a `CScriptComponent`/`ScreenFade` AS script
  rather than the template's extra `Hold(250)` startup delay. Match the JS
  startup timing: 500 ms `ScreenFade` and `MIN_LOAD_TIME` (1500 ms) minimum
  before fade-out (including the JS post-load progress wait).
- **Settings persistence / UI text:** JS menu scripts use `settings.user.*`
  and `localStorage`; AngelScript menu scripts use the converted
  `CSettings` bool getters/setters and `saveSettings()` (the script-only
  port's conversions are reused; verify names match the JS behavior).
- Do not use JavaScript generators/promises in AngelScript where the current
  JS uses timer/state-machine `execute()` methods; port the current JS logic
  with `Suspend()`/script update loops and keep the same state transitions.
- Do not add mobile/touch/portal/ads logic anywhere.

## Source mapping (target files)

### C++ (`source/`)

- `source/game/main.cpp` — entry point, already present; keep window/title
  behavior.
- `source/game/game.h/.cpp` — `CGame` port of `source/game/game.js`:
  `init`/`Create`, `doStateChange`, `pollEvents`, `handleEvent`, `gameLoop`,
  `restartTimer`, `physics`, `update`, `transform`, `render`, stat counter,
  cleanup. Keep engine window/resize/focus/gamepad/sound pause handling in
  `CGame` as the template does; no touch/portal code.
- `source/state/igamestate.h` — `iGameState` port of `gamestate.js`
  (`cleanUp`, `handleEvent`, `doStateChange`, `physics`, `update`, `transform`,
  `render`; constructor/Init lifecycle fits the C++ host).
- `source/state/startupstate.h/.cpp` — `CStartUpState` port of
  `startupstate.js`: startup assets, fade, load thread, list tables, script
  groups, run asset load (`CRunState::Load`), menus, sounds on main thread,
  progress bar/load count, error rethrow, cleanup.
- `source/state/runstate.h/.cpp` — `CRunState` port of `runstate.js`, every
  non-mobile/non-ad field and method in JS order, including all helpers listed
  above, `collisionCallBack`, `setupRewards`, `setBattleTime`,
  `handleBossScreenLock`, restart/reload, update/transform/render passes.
  `CRunState::Load()` ports the exported `load()` function.
- `source/state/statedefs.h`, `source/state/gamedefs.h` — state and game
  event IDs/constants, mirrored in `data/scripts/state_defs.as` and
  `data/scripts/run/game_defs.as`.
- `source/run/` — C++ AI game code from the JS AI files (exact class/function
  names): `aidata.h/.cpp`, `wreck00ai.h/.cpp`, `pest00ai.h/.cpp`,
  `pest01ai.h/.cpp`, `miniboss00ai.h/.cpp`, `miniboss01ai.h/.cpp`,
  `boss00ai.h/.cpp`, registered with the library AI manager; `.ai` XML trees
  stay in `data/objects/ai/`.
- `source/game/` or `source/state/` timer helper — JS-compatible `Timer`
  (or library extension if approved).
- `source/CMakeLists.txt` — add new state/game/AI files; keep target `invaders`
  and Windows link libraries (GCC ignores `#pragma comment(lib, ...)`).

### AngelScript (`data/scripts/`)

Target files mirror the JS scripts (exact function/class names inside):

- Shared/state: `state_defs.as`, `shared_utilities.as`,
  `shared_sprite_utilities.as`, `shared_visual_utilities.as`,
  `utilityscripts.as` (`PlayAnim`, `FadeTo`, `ColorTo`, `ScreenFade` helpers),
  `state.as` (`ScreenFade` entry/fade helpers).
- `(menu)`: `defs.as`, `uidefs.as`, `menu.as`, `menusettings.as`,
  `confirmbtn.as`, `deadzoneslider.as`, `fullscreencheckbox.as`,
  `resolutionbtn.as`, `applybtn.as`, `keybindbtn.as` (use the converted
  desktop menu scripts/data from `../scriptInvaders/data` exclusively,
  OQ6; keep JS/desktop class and function names where matching script logic
  is ported, with no browser/mobile branches).
- `(run)` under `data/scripts/run/`:
  `game_defs.as`, `utilityscripts` helpers where shared,
  `runscripts.as` (`Explode_animation`, `Building_Die`,
  `EnemyShip_CheckForCollideWithPlayer`, `HealthCharacter_Animation`,
  `HealthCharacter_Hit`), `playershipscripts.as`, `wreck00scripts.as`,
  `pest00scripts.as`, `pest01scripts.as`, `miniboss00scripts.as`,
  `miniboss01scripts.as`, `boss00scripts.as`, plus small game-side bridge
  helpers only where AS scripts need C++ AI/state operations (e.g. stopping
  the C++ AI tree in a die script). AI files (`aidata.js`, `*aiscripts.js`)
  are C++ (`source/run/`), not AngelScript (OQ4).
  File split matches JS file names and keeps functions in their JS source
  file so both codebases can be compared side by side.
- `scriptListTable.lst` lists the files per group in dependency order; build
  order includes shared utilities where used.

### Data (`data/`)

- Import from `../scriptInvaders/data` exclusively: textures, sounds
  (`sound/*.lst` with playlists/channels/fades), fonts (`font.json`),
  `settings/controllerMapping.json`, `settings/settings.json`,
  `settings/gamecontrollerdb.txt`, shaders (desktop + `pi5/` shader set and
  CMake), object data lists (`runDataList.lst`, `runSpriteSheetDataList.lst`,
  menu lists, startup list), menus/controls/`.ctrl` files, strategy templates,
  loaders, `.ai` trees, camera list, converted menu/script data.
- Use `scriptInvaders` data names/keys/layouts as the desktop source of truth
  (OQ6 resolved): keep `scriptInvaders` HUD/level names (`level_*` object/
  node/instance names, "Level 1"/"Level N" text, `level_up` sound id,
  `levelCamera` camera id, `-reload-` reload loader group), script keys/data
  (`Pest00Ship_Hit`/`Pest01Ship_Hit`, `DeathBurst_animation`, `fireTailAnim`,
  etc.), desktop menus/settings controls (resolution/fullscreen/apply/
  deadzone/sound checkboxes), game over **Exit Game** button and
  `GameOver_Ok_execute`/confirmation hooks, button-list sizes and `.ctrl`
  files, converter XML conventions (shader names `tintAlphaBlend`/
  `solidAlphaBlend`, lowercase filters, `%d` texture paths, `<filePath>`/
  `.ctrl`, `<spriteList>`, loader format, no `ai="true"` script attribute,
  no `<?xml?>` where engine rejects it, no `<interfaceTree>`, no ad/mobile
  menu trees).
- Do not reconcile these back to current JS browser data/names (the JS is a
  browser game; `scriptInvaders` and this workspace are desktop apps). C++
  code uses JS method/function/member names per OQ2, while data lookups/keys
  use `scriptInvaders` names where the converted data defines them. AI tree
  attachment (`ai_enemy`/`ai_boss`) is handled by C++ AI heads (OQ4); remove
  those script entries or map them to C++ AI attachment while keeping the
  `.ai` tree names/data and `scriptInvaders` node names/ids.
- Keep `data/settings/settings.json` desktop values from `scriptInvaders`
  (1280x720 design, display resolution, dialog channels 4, cursor developer
  defaults).
- Verify sound tables/ids and playlists used by scripts (boss music
  `boss_battle_start`/`boss_battle_end`, looping alarm/mini-boss loops,
  `level_up`, etc.) and font names in `font.json` match the `scriptInvaders`
  data/scripts.
- Enforce OQ1: keep only assets used by the ported game in this workspace;
  unused files in the current workspace were already deleted before port
  changes (see "Resolved decisions"), and any remaining template files are
  replaced by the matching `scriptInvaders` data in the phase that loads
  them; list replacements/removals during the phase review.

## Cross-language architecture

- **Shared sprite/node data (OQ3 resolved):** C++ state/AI structs per entity
  live on the node's typed user data (`setUserData(std::unique_ptr<T>)` /
  `getUserData<T>()`, owned and freed automatically by `CNode`); C++ accesses
  them directly with no map/string lookups. Only narrow game-specific script
  helpers/typed fields are exposed to AngelScript for the few scripts that
  share state. Static state only C++ uses stays as `CRunState` fields; no
  generic property store in the library.
- **Events:** state/game progression stays event driven as in JS. AS scripts
  dispatch `DispatchEvent(type, code)`; C++ `CGame::PollEvents` dequeues events
  through `CEventQueue` and calls `CGame::HandleEvent` → `CActionMgr` →
  `iGameState::HandleEvent`; menu events flow through `CMenuMgr`. Keep JS
  event names and ordering; accept one-frame queue delivery where the engine
  queues events; raise any specific behavior difference before changing it
  (OQ7).
- **AI (OQ4):** C++ `source/run/` implements the JS AI classes/functions
  (`aidata.js`, `*aiscripts.js`) against a library C++ AI behavior API;
  `AIMgr` owns loaded `.ai` trees, instances, groups, debug; C++ registers
  behaviors and loads trees during startup `CRunState::Load()`; enemy AI heads
  are attached/run in the JS node/strategy order; die scripts stop their C++
  AI head through the small helper/stop-data equivalent of
  `scriptComponent.remove('AI_...')`; restart clears AI data/groups/heads as
  JS does.
- **Collision:** `CRunState::Init()` installs the engine C++ collision signal
  on `CCollisionComponent2D` pointing at `CRunState::collisionCallBack` (with
  an empty clear on destroy), matching JS `signalManager.connect_collisionSignal`.
  `EnemyShip_CheckForCollideWithPlayer` remains an AS sprite script using
  `checkForCollision(strategy, ...)`; the shield's filter mask/children rules
  are preserved from JS (head mask 0 when shield up, shield child collision).
- **Menu scripts:** AS scripts for control states, transitions, settings
  controls, key binding capture, confirmation and game over buttons use the
  existing engine menu script hooks/events; use the converted menu XML,
  `defs.as`/`uidefs.as`, desktop settings controls, Exit Game flow and script
  hooks from `scriptInvaders/data` exclusively (OQ6).
- **State loading and cleanup:** `CStartUpState::Init()` shows `_startup_`,
  registers only fade/startup script bindings, loads `(state)` group, and
  prepares the fade. Its `AssetLoad()` thread loads fonts, controller mapping,
  script list/table/group builds, object data groups, `CRunState::Load()`
  (loading strategies, data, menus, AI trees as applicable), and catches
  errors for main-thread rethrow. Main thread on thread completion loads sound
  groups (`(menu)`, `(music)`, `(run)`), enables actions, logs
  `"StartUp State load complete!: N files"`, updates `LOAD_FILE_COUNT` to the
  real count, and fades out. `~CGame` waits for threads and frees state,
  strategies, menus, physics worlds before `CScriptMgr::cleanup()`, then
  sound/gamepads/Vulkan. Menu controls and scripts load/init on the load
  thread per DNL/engine rule; a `prepareOnInit`+`forceUpdate` script there
  must not touch main-thread state.

## Phases

Each phase ends with a build, focused testing, documentation notes folded
into the phase, and Howard's code review; Howard commits before the next
phase starts. No phase is documentation-only. If a phase exposes a behavior
difference from JS, stop and ask before changing logic.

### Phase 1 — Engine bridge for C++ states + AngelScript scripts

**Scope:** `library/` additions needed by the hybrid game, plus tests proving
them; no Invaders game code yet (except a temporary test script/path).

Implementation:

1. Add the typed node user-data API to `CNode`: an internal type-erased
   `std::unique_ptr<void, void (*)(void *)>` (null in the constructor,
   automatically freed/replaced in the destructor), public
   `template<typename T> void setUserData(std::unique_ptr<T>)`,
   `template<typename T> T * getUserData() const`, and `clearUserData()`.
   Game code allocates its own typed structs via `std::make_unique`; no
   `void *` in the public API and no generic property map/store. Document
   node ownership/cleanup in `library/AGENTS.md`. Also add the small
   game-side script-binding pattern needed to expose only the two or three
   shared operations/fields that AngelScript sprite scripts require.
2. Add C++ convenience to prepare scripts with sprite/handle parameters:
   `CScriptParam` factories/wrappers or `CObject::prepare` overloads mirroring
   the script-side `prepare` overloads so `CRunState` can call
   `sprite.prepare("hit", otherSprite)` / `prepare("explode", a, b, offsetX,
   offsetY)` etc. safely (correct counted-proxy argument passing and
   lifetime). Test a script receiving `CSprite&` parameters from C++.
3. Add C++ AI behavior support to the library AI manager (OQ4): allow C++
   game classes to register as head/leaf/condition/group behaviors under the
   names used by `.ai` XML trees, with the same lifecycle hooks and
   `AINodeData`/`AIHead`/`CSprite` access as script behaviors, plus C++ access
   to tree loading, instances, groups, tick/group update, cleanup, and debug
   trace. Verify `.ai` trees can be loaded and evaluated with C++ behaviors
   (no script context required), including group `update`/`clear`, head
   init/reset/abort/respawn, and cleanup/restart.
4. Add/expose a C++ design-space viewport helper (move the conversion in
   `scriptDevice.cpp` `SetViewport` into reusable C++ API, e.g.
   `CDevice::SetViewport(x,y,w,h)`/`ClearViewport`, keep the script binding
   working) for the radar strip.
5. Add the C++ JS-compatible `Timer` helper (or extend library `CTimer` if
   review prefers; preserve `pause/resume/disable/disableValue/reset(interval)/
   expired(resetOnExpire, disableOnExpire)` semantics) in the game or library
   as agreed.
6. Check any missing C++ accessors needed by the state/scripts and add them
   generically if required: e.g. camera projection setter/rebuild for the
   radar cameras if the JS runtime `projHeight` assignment is kept, and any
   needed `CStrategy`/`CSoundMgr`/`CMenuMgr` C++ accessor. Do not add game
   fields to `CSprite`/`CNode`.
7. Add a small test scene/script (or temporary branch in the existing run
   state) exercising node user data from C++ and the narrow script access,
   dynamic prepare with arguments, C++ AI tree loading/evaluation/group calls/
   cleanup, radar viewport, and Timer pause/resume.

Testing: configure/build Debug on Linux; launch under Xvfb; confirm no
AngelScript errors, validation clean, node user-data attachment/access/free
works across C++ and AS, dynamic prepare behavior matches script-side prepare,
C++ AI tree behaviors/groups load and run without script contexts, and
script-only gameTemplate/Invaders still build if the library API changed.

Review: approve exact API shapes, the node user-data pointer and script-binding
pattern, and the C++ AI behavior API before game port phases depend on them.

### Phase 2 — Data import, C++ host, state framework, startup, fades, shared scripts

**Scope:** `invaders/` C++ host/states infrastructure and data base import;
game loop order and state lifecycle; startup screen and load flow; shared
AngelScript utilities, state defs, game defs, and screen fade script. Menus
and run gameplay loaders are wired fully in later phases (startup can load
what exists; the run state shell shows the menus/placeholder as available).

Implementation:

1. Import data from `../scriptInvaders/data` exclusively as described in
   Data above: copy textures/sounds/fonts/shaders/object data/menus/controls/
   AI trees/settings/desktop script support as-is; create
   `data/scripts/scriptListTable.lst` for the groups/scripts present; keep/
   update `invaders/CMakeLists.txt` shader compilation including Pi 5 folder
   if kept; update load tables and OQ1 workspace-only asset list.
2. Add `source/state/statedefs.h` and `source/state/gamedefs.h` with JS names
   and engine-range values; mirror them in `data/scripts/state_defs.as` and
   `data/scripts/run/game_defs.as`. Keep JS constants (`MOVE_*`, camera
   easing, reward features, all gameplay constants) in the same files/values
   so C++ and scripts match; add a compile/load-time consistency test or
   script assert for duplicated event values.
3. Implement `source/state/igamestate.h` matching `gamestate.js` (`cleanUp`,
   `handleEvent`, `doStateChange`, `physics`, `update`, `transform`, `render`;
   `Init` for construction-time setup) and update `CGame` to port `game.js`:
   `Create` init order (settings, cameras, sound, thread pool, device,
   gamepads), `Init`, `DoStateChange` calling `cleanUp` and creating run
   state, `restartTimer` with `CHighResTimer::Restart()` after startup/state
   changes, `GameLoop` order (`doStateChange` skip frame on change,
   `PollEvents`, timer restart/calc, `physics`, `update`, `transform`,
   `render` frame begin/state render/end, `StatCounter::IncCycle`), event
   handling (window resize/focus/gamepad/quit/action manager), cleanup order
   with `waitForThreads`/state destroy. Remove template-only
   `ReactToCollision`/unused hooks where the JS state interface replaces them
   (fold changes into this phase; OQ1 scope: this workspace only, list exact
   files replaced/removed in the phase review).
4. Implement `CStartUpState` porting `startupstate.js` adapted to the
   template load thread:
   - `Init()`: settings/camera already loaded by CGame; load `(startup)`
     object data list table/group, strategy/loader list tables, script engine
     init + startup bindings, load `(state)` group, load `startup.loader`,
     find `loading_bar` progress bar, set max `STARTUP_ASSET_COUNT`
     (desktop value, no mobile), actions off, record `GetLoadCount()` baseline,
     prepare `ScreenFade(0,1,500,ESE_FADE_GAME_STATE_CHANGE)`, reset timer.
   - `HandleEvent`: on fade-in complete with game-state-change code start
     `AssetLoad()` thread; on `ESE_ASSET_LOAD_COMPLETE`/thread-complete match
     JS startup timing (OQ5: `MIN_LOAD_TIME` 1500 ms minimum wait and JS
     post-load progress wait), log real load count, load sound list
     table/groups `(menu)`,`(music)`,`(run)` on main thread, enable actions,
     start fade out; on fade-out complete set state change flag.
   - `AssetLoad` thread: fonts, controller mapping, remaining script bindings
     in dependency order (as template/scriptInvaders), object data/light/menu
     list tables as needed, script groups `(menu)`/`(run)` (files as they are
     added), `CRunState::Load()`, menu actions/menus (as available), catch all
     errors for main-thread rethrow, dispatch `ESE_THREAD_LOAD_COMPLETE`,
     `asThreadCleanup()`. No strategy activation or main-thread reads on the
     thread.
   - `Update`/`Transform`/`Render`/`DoStateChange`/`cleanUp`/destructor join
     thread and free `_startup_`/`(startup)` appropriately; quit during load
     skips unsafe frees and lets `~CGame` wait, matching template/scriptInvaders.
5. Port JS utility scripts needed by states/menus to AS (`utilityscripts.js`:
   `PlayAnim`, `FadeTo`, `ColorTo`, `ScreenFade` and any shared helpers;
   existing converted `shared_utilities.as`, `shared_sprite_utilities.as`,
   `shared_visual_utilities.as` reused/updated with JS names where they
   correspond), and `state.as` fade entry if retained; replace template
   `State_StartUpFadeIn` extra Hold with JS ScreenFade timing (OQ5 resolved:
   match JS 500 ms `ScreenFade` and `MIN_LOAD_TIME` 1500 ms wait).
6. Create a minimal `CRunState` shell/wiring for the state transition (full
   world in Phase 4; menu flow in Phase 3) so startup can transition; verify
   `CGame` state change/cleanup and clean quit.
7. Update `invaders/AGENTS.md` architecture/load notes and `LOAD_FILE_COUNT`
   as assets are imported (fold into phase).

Testing: Debug build on Linux; launch under Xvfb; startup logo/progress bar
advances with file load count; log reports real count matching
`LOAD_FILE_COUNT`; fade in/out and state change work; quit during load and
after load clean; no validation errors; resize/focus events work; no script
errors.

Review: confirm data import, C++ state/loop structure, and startup flow
before porting menus/gameplay.

### Phase 3 — Menus, settings, key bindings, game start/game over flow

**Scope:** all Invaders desktop menu data/scripts and the C++ state menu
handling, settings persistence, key rebinding, confirmation, game start and
game over menu UI (non-ad), modal trees.

Implementation:

1. Reuse/port menu scripts in `data/scripts/`:
   - `menuscripts.js` -> AS menu transition/control scripts preserving class
     names/keys and timing (`Menu_TransIn`, `Menu_TransOut`, `Menu_Show`,
     `Menu_Hide`, `Control_OnActive`, `Control_OnSelect`, `Control_Disabled`,
     `Control_Inactive`, `Control_Hidden`, `Control_Active`,
     `Control_Solid_Active`, selected/fast variants, `ConfirmBtn_execute`,
     etc.). Convert JS `eventManager.dispatchEvent(menuDefs.EME_MENU_*)` to
     engine `DispatchEvent(NMenuEvent::...)`/control state behavior.
   - `settingsmenuscripts.js` desktop scripts -> AS `SoundCheckBox_*`,
     `SoundEffectCheckBox_*`, `SoundMusicCheckBox_*`, `SoundDialogCheckBox_*`
     using `CSettings` bool getters/setters, `saveSettings()`, `CSoundMgr`
     type enable/stop/play playlists (use the converted `scriptInvaders`
     desktop playlists/data and `menusettings.as`); omit mobile
     `LeftHandedCheckBox_*`.
   - `keybindmenuscripts.js` -> AS `KeyBindBtn_init`/`_execute`/`_event`,
     `Control_OnKeybindReset`/engine action capture behavior; use the
     `scriptInvaders` `controllerMapping.json` key names/actions and scroll box
     rows matching its `playerVisible` actions; key binding reset/confirmation
     saves via `CActionMgr::saveToFile()`/`resetKeyBindingsToDefault()`.
   - Settings menu scripts (`deadzoneslider.as`, `resolutionbtn.as`,
     `fullscreencheckbox.as`, `applybtn.as`, `menusettings.as`) used from the
     converted `scriptInvaders` desktop data/scripts; keep the
     `scriptInvaders` resolution/fullscreen/apply flow and usersettings save
     (OQ6).
   - Engine menu data files (`defs.as`, `uidefs.as`) use the converted
     `scriptInvaders` desktop data/defs; `ConfirmBtn_execute`/
     `ConfirmYesBtn_execute` and menu execute scripts use engine control
     action types (e.g. game over OK dispatches the game restart event rather
     than JS `action_event` string; Exit Game opens the converted
     confirmation flow). Preserve the `scriptInvaders` desktop confirmation
     messages/flow.
2. Reuse menu data from `../scriptInvaders/data` exclusively (OQ6):
   `main_menu.cfg` three trees (`pause_tree` with pause/settings/key
   bindings/confirmation, `game_start_tree`, `game_over_tree`), modal
   `game_start.menu`/`game_over.menu`, settings/key bindings/confirmation
   controls and `.ctrl` files, game over reward feature/battle-time button
   lists and **Exit Game** button/confirmation flow, desktop settings
   resolution/fullscreen/apply/deadzone/sound controls, removed ad/mobile
   trees/controls. Verify `<spriteList>`, shader names, control actions,
   fonts, sound checkbox controls, modal menu attributes against the
   converted engine data.
3. Wire `CRunState` menu handling matching JS `RunState.handleEvent` non-ad:
   collision signal setup later in Phase 4; prepare `ScreenFade` in
   constructor/init; clear event queue; `resetLastUsedDevice`; activate trees
   (`pause_tree`, `game_start_tree`, `game_over_tree`), transition
   `game_start_tree`, `allow()`; `handleEvent` calls `CMenuMgr::handleEvent`
   under JS conditions, handles:
   - `ESE_FADE_IN_START` game state change (pre-update strategies in later
     phases; Phase 3 handles menu/game-ready state);
   - `NMenuEvent::TRANS_IN`/`TRANS_OUT` BEGIN/END mapping (`EME_MENU_TRANS_IN`
     START/END, `EME_MENU_TRANS_OUT` END), including music crossfade between
     menu ambient and gameplay channel (when current sound/music enabled),
     `gameStartStopToggle` reset, `pauseGameTimers`/`resumeGameTimers`
     (methods wired with state timers in Phase 4), `pauseLoopingSounds`/
     `resumeLoopingSounds` for `(run)`;
   - `ESE_SHOW_GAME_OVER_MENU`: reset `restartPicked`, clear event queue/
     reset last device, transition game over tree, crossfade music, fade loop
     sounds (mini-boss loops/boss alarm);
   - game restart action event (from game over OK AS script): set
     `restartPicked`, prepare `ScreenFade(1,0,500,ESE_GAME_RELOAD)` only once;
   - `ESE_FADE_OUT_COMPLETE` with `ESE_GAME_RELOAD`: transition game over tree,
     call `restartGame()` (full restart wired in Phase 4/5; Phase 3 can
     transition/placeholder);
   - `EVENT_WINDOW_FOCUS_LOST`: open pause tree only if game ready and no menu
     active (JS focus-lost condition); state also forwards events to
     `CMenuMgr`.
   - `setupRewards()`/`setBattleTime()`/`displayGameStartMenu()`/
     `getGameOverTree()` ported (non-ad branch; default message strings;
     reading `feature_btn_lst`/`battle_time_btn_lst` active indices; applying
     selected feature/battle time on restart; remove ad-only branches/callback
     state). Keep JS function names/constants (`REWARD_FEATURE_*`,
     `GAME_START_MENU_*`, `RADAR_SCALE` etc.).
4. Startup state loads menu actions and `(menu)` menus on load thread;
   startup event flow enables actions and menu interaction; game start menu
   appears over the run state; menu scripts prepare on load thread safely
   (no sound/main-thread state in `prepareOnInit` scripts).
5. Update docs for menu behavior/settings save/load count.

Testing: Debug build Linux; startup -> game start menu; keyboard/mouse/
gamepad navigation, hover/select/active sounds; pause/resume, settings
resolution/fullscreen/deadzone/apply/back/close, sound checkboxes save and
reload (`usersettings.json`), key binding capture/refuse/reset/save, scroll
box wheel/rows; confirmation menus; game start/game over modal Escape/toggle
behavior; game over feature/battle time selection applied after restart;
focus-loss opens pause; quit during load/menu; resize; validation clean;
no touch/ad/mobile controls; load count updated.

Review: confirm menu data/script parity and non-ad reward/battle-time flow.

### Phase 4 — Run state world shell: strategies, cameras, HUD, radar, clouds/train, effects scripts

**Scope:** `CRunState` setup/update/transform/render structure and world
rendering; load `-run-` assets that do not need enemy/player scripts yet;
port the run helper scripts (`utilityscripts`, `runscripts`); menus are
already wired in Phase 3; gameplay entities start in Phase 5/6.

Implementation:

1. Port `CRunState::Load()`: object data groups `(run)`/`(menu)` (menu data
   maybe already loaded), load `-run-` loader group (expanded each phase as
   scripts exist; include loaders for background, buildingsback/front,
   buildings, foreground, HUDs, train), load `.ai` trees per phase; sound
   groups on main thread.
2. Implement `CRunState` constructor/init/destroy fields and helpers in JS
   order:
   - connect collision signal callback (C++ `CCollisionComponent2D::setSignal`);
     clear on cleanup; prepare `ScreenFade(0,1,500,ESE_FADE_GAME_STATE_CHANGE)`;
     clear event queue; `resetLastUsedDevice`; menu trees/transition/allow;
     activate world strategies (`_background_`, `_buildingsback_`,
     `_buildingsfront_`, `_buildings_`, `_forground_` — manager-active);
     acquire strategies normally updated manually in state (upper/lower HUD,
     enemy, enemy shot, player ship);
   - `initHealthCharYOffsets` (building type Y offsets from building names/ids
     in `healthCharYOffsetAry`; preserve JS values `[80,102,45,86,110,68,66,98]`);
   - `initPlayerShip` setup (ship node sprite/object/controls/firetail/shield;
     initial bar values/max/visibility; collision enable; player state fields);
   - `initMiscObjects` setup (all timers with `Timer` JS semantics, spawn
     timers disabled/paused initially, boss/battle state, health/swarm fields,
     train timer/fields, `allowMiniBoss`, `swarmActive`, `pauseGameTimers()`);
   - clouds random placement/speeds/rotations (`init` clouds), HUD colors,
     camera refs/`initFromXml` reset, camera transform list, radar camera
     projHeight (`device height * RADAR_SCALE`) and setup, radar array;
     `_buildings_` active list availability; player/hud/music initialization
     (music shuffle/rotation in Phase 6 or now as helper if no enemy deps);
   - `setYTGameScore` no-op/platform-free; ad code removed.
3. Implement `update()`/`transform()`/`render()` world portions in JS order:
   - update: script component (screen fades) first matching JS `super.update`;
     menus update; cursor handling is `CMenuMgr::update()`; when no menu and
     game ready: easings execute, camera brake math, boss screen lock hook
     placeholder, `handleEnemySpawn` placeholder, rapid fire/train/cloud/radar
     movement/music change/slow heal/boost/shield bars (where applicable),
     camera increments/wrap, `wrapAroundCamera` positioning, vertical stop,
     ship position/clamp/wrap, manual strategy updates; call `strategyManager`
     manager update for active world strategies at the JS point (plus manual
     hud/enemy/player strategy updates);
   - transform: menus then cameras then strategies (matching JS order) and
     `gameReady` condition;
   - render: if gameReady: menus? JS `super.render()` in state draws
     strategies then menus; but `render()` calls `super.render()` (GameState
     empty? In JS GameState.render is empty; RunState.render then draws all
     strategies, radar, HUD, then `menuManager.render()`). Port exact order:
     draw world strategies through manager, wrap passes for buildings/
     foreground/train with cameras, enemy/wrap bands (later phases), player,
     lower HUD, radar strip viewport + 4 strategy renders for radar cameras,
     clear viewport, upper HUD, then menus. Use `CDevice`/viewport helper.
   - `handleTrainSpawn`, `handleCloudMovement`, `handleRadarMovement` ported
     exactly (including radar camera swap and wrap distances).
4. Port shared/run scripts needed by world:
   - `utilityscripts.js` helpers (`PlayAnim`, `FadeTo`, `ColorTo`, etc. as
     needed by run scripts/state; preserve names/logic);
   - `runscripts.js`: `Explode_animation` (including `offsetX/offsetY` and
     wrap/position math), `Building_Die` (building destroyed flag/data,
     falling/rotation, event `EGE_BUILDING_DESTROYED`), health
     `HealthCharacter_Animation`/`HealthCharacter_Hit`, and
     `EnemyShip_CheckForCollideWithPlayer` (camera in-view + collision check
     against player strategy); use C++ node user-data structs with narrow
     script helpers/fields for building/health shared state (`destroyed`,
     `toBeDeleted`, `targetBuilding`, `healthCharYOffset`, etc.).
   - decide how `recycle`/active node destruction maps for building die/help/
     health nodes (engine `destroy`; node lifetime careful with explosion
     references); ask if any behavior change is needed.
5. Reach a runnable world behind the game start menu with clouds, buildings,
   foreground, HUD, train and placeholder/initial player; ensure restart
   scaffolding (`restartGame` structure, `initLevel`/reset state) can be
   filled by Phase 5/6 and reload loader group updated when entities exist.
6. Update load count/AGENTS docs for world/assets/scripts added.

Testing: Debug Linux; startup -> game start -> world visible behind menu;
backgrounds/parallax/buildings/foreground/cloud drift/train spawn and exit/
HUD/radar strip alignment on resize and letterboxing; building die animation/
event/game-over trigger placeholder; world update/transform/render order;
menu pause stops world updates; no script errors/validation; load count
matches.

Review: confirm world/camera/render order and helper script lifetime rules.

### Phase 5 — Player ship, input, shots, collision callback, HUD, rewards

**Scope:** full `PlayerShip_*` scripts and player/run core gameplay; player
movement/boost/shield/easing/camera brake/edge bounds; firing/shots; player
collision branches; HUD/score/level progress; rewards/battle-time application;
game over trigger/restart flow; player sound/animations.

Implementation:

1. Port `playershipscripts.js` to AS scripts: `PlayerShip_FireTailAnim`,
   `PlayerShip_ShootLazer`, `PlayerShip_Hit`, `PlayerShip_Die` preserving
   names/logic/timing/types (sweep collision, wrap checks, explosion prepare
   arguments, game-over event, fall/rotation/easing, sound, etc.); use the
   converted `scriptInvaders` `playerShip.strategy`/object data/loader and
   desktop node/control names as-is (OQ6); use C++ node user-data fields and
   narrow script helpers only where state/scripts share fields
   (`fireTailScript.pause` can map to script control/data).
2. `CRunState` player methods/fields in JS order:
   `initPlayerShip`, `handleShipMovement`, `easeToCruiseSpeed`,
   `firePlayerShot`, `handleBoostActivation`, `handleBoostRelease`,
   `setShield`, `handleEvent` gameplay input branches (shoot/shield release
   even while paused, movement/boost/shoot/shield press conditions, rapid fire
   timing, `bossBrake` guards, desktop only), bar drain/recharge semantics
   (boost/shield EAP_UP/IDLE states), player easing/camera easing brake
   (`CAMERA_EASING_SOFT_LIMIT`, `CAMERA_EASING_BRAKE_DIST`,
   `CAMERA_EASING_BRAKE_ACCEL`, ship screen clamp `PLAYER_SCREEN_EDGE`,
   `BOSS00_SCREEN_LOCK_EDGE` when locked), vertical edge clamp/easing reset,
   wrap player strategy/camera, firing shot node creation/preparation,
   player animation/firetail visibility/sound.
3. Implement the full `collisionCallBack` structure in C++ matching JS order,
   starting with player-involved branches and any available enemy branches
   (helpers `playerHitEffect`, `damagePlayer`, `wreck00Hit`, `buildingSaveBonus`,
   `pest01Killed`, `updateHudProgress` etc. ported with JS names; branches for
   enemies added in their phases in the same order as JS); shield handling
   (`shieldHit`, comparing player shield sprite; damage/hit effects/sound;
   shot scripts prepare; player death hides bars/firetail, disables collision,
   plays die script; `GOD_MODE` constant behavior as JS).
4. Port HUD/score/progression methods from JS: `updateHudProgress` (bar max/
   playerRun/level font/sound `level_up`/mini-boss/pest/health/spawn speed
   thresholds 5/10/20/40 with exact timers, using `scriptInvaders` `level_*`
   data/`Level N` text), `setShield`, health/boost/shield bars, `setupRewards`
   non-ad feature selection (unlimited boost, double health, slow heal timer,
   rapid fire, shield overdrive) and `setBattleTime` (world frames/colors/
   train frame; strategy frame setter including inactive train handling as
   JS), `initPlayerShip` restart state, `setYTGameScore` no-op,
   `startCameraEasing`/`handleBossScreenLock`/`startBossBrake`/
   `endBossScreenLock` ported (boss hooks ready for Phase 9), `handleTrainSpawn`
   etc. if not already.
5. Wire `RunState` restart flow (`restartGame`, `ESE_GAME_RELOAD` fade,
   transition game over tree, stop run sounds/prime thrust, music channel reset,
   clear `gAIData`/AI groups, delete/reload five strategies via `-reload-`,
   resets/activations, sort, camera reset, input state reset, fade in, game
   start menu display) for available strategies; enemy loaders added in later
   phases.
6. Port relevant sound/music channel calls for player: thrust loop
   play/pause/resume, player gun/hit/explosion, `level_up`, menu music
   crossfades hooks; verify loaded sound groups (`(menu)`,`(music)`,`(run)`).

Testing: full player ship play test without enemies: movement both directions,
vertical bounds, camera easing/brake stopping at soft limit and ship clamp,
boost drain/charge/hide and boost lockout, shield visual/collision/mask/drain/
charge, firing/shot sweep/collision/wrap/despawn, firetail animation/pause,
player hit/death/game over menu/restart loop, rewards features applied on
restart (all 5) and battle time change (backgrounds/train/HUD colors/frame),
music rotation/crossfades, pause stops update/timers, focus loss, resize;
validation clean; load count updated.

Review: confirm player/collision/restart behavior against JS and sound/music
channel behavior.

### Phase 6 — Core enemies: C++ AI infrastructure, wreck00, health character, shots, spawn timers, scoring, music

**Scope:** port `aidata.js` and `wreck00aiscripts.js` to C++ AI code,
`wreck00scripts.js` to AngelScript, health character scripts/spawn,
`enemy.strategy` enemy templates and enemy shot templates/scripts
(`wreck00_shot`), C++ AI registration/load/cleanup, `handleEnemySpawn`,
levels/timers/score/wreck/game-over building destruction, music rotation/level
soundtrack behavior, collision branches for these entities.

Implementation:

1. Port `aidata.js` to C++ (`source/run/aidata.h/.cpp`): `gAIData` fields
   (`playerShipStrategy`, `playerShipSprite`, `camera`, `buildings`, `minX`,
   `maxX`, `enemyStrategy`, `enemy`, `enemyShotStrategy`, `groupPlayer`),
   `initAIData()`/`clearAIData()` using engine strategies/active nodes,
   `AI_Enemy_Head` class/behavior (exact name) filling data on `init`; map
   `groupPlayer` to `CSoundMgr`/helper. Provide `clearAIData`, AI head
   cleanup, and `AIMgr.clearGroups` hooks called from `CRunState`
   restart/destroy.
2. Register and load AI in C++ (OQ4): register `AI_Wreck00_Group`/leaves/
   conditions and other AI behaviors with the library C++ AI behavior API;
   load `.ai` trees in `CRunState::Load()` on the startup load thread in JS
   `load()` order (no script context; counted in load total). C++ state owns
   each enemy's `AIHead` (created with the node/algorithm at the JS
   `prepareOnInit` point, executed each frame in enemy node/strategy order,
   destroyed when the enemy/node dies). Enemy die scripts (AS) stop their C++
   AI head through the small C++ helper/stop-data equivalent of
   `scriptComponent.remove('AI_...')`; no AI tree code in AngelScript.
3. Port `wreck00aiscripts.js` to C++ classes/functions with exact JS names
   (`source/run/wreck00ai.h/.cpp`): `AI_Wreck00_Group` (`capReached`,
   `lockCooldown`, `update`, `clear`, `countLocks`, `canLock`),
   `AI_Wreck00_base`, `Shoot`, `Descend`, `Roam` (leg speed/path shape/
   overshoot/settle/hover/building-free checks), `DescendToBuilding`,
   `DestroyBuilding` (shake timing/steps, building save state), preserving
   JS order/constants/easing; use C++ state/AI data plus typed node user-data
   structs and narrow script helpers for fields read by AS scripts.
4. Port `wreck00scripts.js` to AS scripts: `Wreck00Ship_Shoot`,
   `Wreck00Shot_Hit`, `Wreck00Ship_Hit`, `Wreck00Ship_Die` preserving hit/
   explosion/shake reset/building restore/fall rotation/easing/recycle logic;
   include `scriptInvaders` desktop script entries/data (`DeathBurst_animation`,
   `Pest00Ship_Hit`/`Pest01Ship_Hit`, etc.) where the converted
   `scriptInvaders` strategy/AI data references them. Map
   `scriptComponent.remove('AI_Wreck00')`/`recycle` to C++ AI stop and engine
   destroy, keeping node lifetime/explosion references valid.
5. Port health character scripts/spawn: `HealthCharacter_Animation`,
   `HealthCharacter_Hit`, health spawn logic in `CRunState::handleEnemySpawn`
   (random free building, `healthCharYOffset`, help/marker node creation/
   tracking, `health_char_spawn` sound, `healthSpawnTimer` reset/disable,
   `EGE_HEALTH_SPAWNED` event if used), pickup collision heal + sound +
   `targetBuilding` clear, shot collision hit/recycle/help removal/sounds/
   health timer reset; adapt `recycle('help')`/health node tracking to engine
   destruction/active scan.
6. Implement enemy spawn framework and `handleEnemySpawn` in C++ JS order:
   swarm-gone pest timer reset (pest fields present; pests spawn Phase 8),
   pest timer block (placeholder/no spawn until Phase 8 or port timer setup
   fields now), wreck00 timer block (`wreck00SpawnTimer.expired(true)`,
   min(buildings/pests count) < `wreck00Max`, boss slowdown tick, spawn
   `wreck00_ship` above screen at `settings.deviceRes.h` equivalent design
   height, `wreck00MaxTimer.expired(true)` max increment up to `MAX_WRECK00`),
   `else if` mini-boss timer block (Phase 7/9 hook), `else if` health timer
   block; implement `isBuildingFree`, `countPests`, `countPest01`,
   `isMiniBossActive`, spawn helpers (`spawnSwarm` placeholder) and levels/
   score/timers wiring (`Timer` instances with JS intervals, pause/resume
   points, `wreck00Hit`, `buildingSaveBonus`, `updateHudProgress` timers:
   mini-boss/pest/health enable thresholds, wreck timer 5/10/20/40 thresholds).
7. Port enemy shot strategy/node/scripts `Wreck00Ship_Shoot` +
   `Wreck00Shot_Hit`, prepare `shoot`/`hit`, collision callback branches for
   wreck00 shot/mini-boss mine/boss shot placeholders as empty until phases,
   health character, wreck00 ram/shot, player shot vs wreck00 (hit counts
   passive/aggressive, score, building save heals/bonus, collision disable,
   die script, sounds, explosion), player death check.
8. Port music/level methods (`initMusic`, `handleMusicChange`,
   `getRotationMusic`, `handleBossMusic` later, music channel set/clear,
   menu ambient crossfade hooks) and `level_up`/level font `Level N`
   (`scriptInvaders` data) behavior; health/mini-boss/pest spawn timers paused
   via `pauseGameTimers`/`resumeGameTimers`.
9. Wire `CRunState::Load`/loaders for `enemy.loader`, `enemyshot.loader` and
   strategy tables; register C++ AI behaviors and load the `.ai` trees on the
   load thread in JS `load()` order; use `scriptInvaders` converted data/keys
   exclusively (AI attached by C++ heads, not AS scripts); handle game over
   when last building destroyed (`EGE_BUILDING_DESTROYED` event all buildings
   toBeDeleted/destroyed); `restartGame` reloads five strategies/cleanup AI;
   update event constants.
10. Test: AI debug trace option? Keep JS debug comments/notes minimal; verify
    spawn timings/caps (use debug logs or accelerated test), wreck movement/
    shooting/building attacks/save bonus/heal/score/levels, health spawn/
    pickup/hit/help marker, game over when buildings fall, full restart,
    sound loops/playlists, pause timers/loops, validation; load count/docs.

Review: confirm core loop parity and AI/cleanup lifetime behavior.

### Phase 7 — Mini-bosses 00 and 01

**Scope:** port `miniboss00aiscripts.js` and `miniboss01aiscripts.js` to C++,
`miniboss00scripts.js` and `miniboss01scripts.js` to AngelScript,
`mini_boss_00.ai`, `mini_boss_01.ai`, their data/strategies/object data,
collision branches, spawn logic, sounds.

Implementation:

- Port AI classes to C++ (`source/run/miniboss00ai.*`,
  `miniboss01ai.*`) exactly (`AI_MiniBoss00_Descend`, `_Go`, `_DropMines`;
  `AI_MiniBoss01_Descend`, `_Seek_and_Destroy`), helpers/constants/state
  fields; register C++ behaviors and load the `.ai` trees in
  `CRunState::Load()`; port hit/die/mine sprite scripts to AS keeping names/
  logic (death bursts inside collision polygons with matrix transform/point
  math, sounds/fades/loops).
- Add mini-boss spawn block in `handleEnemySpawn` after existing JS order;
  mini-boss type rotation/streak/run thresholds, `foughtMiniBoss00/01`,
  `allowMiniBoss`, `miniBossSpawnTimer` disable/reset/interval, hit count
  scaling (`MINI_BOSS_*_INITIAL/MAX/INC`), spawn positioning above screen/
  rotation flip, boss placeholder hook when both fought (Phase 9).
- Add collision branches in JS order: player ram (shared
  `playerShip.collisionTimer` 1s cooldown, damage/effect), player shot vs
  mini-boss (hit count/score/die/loop fade/sounds/timer reset/hit count
  increment), mines player collision; `EnemyShip_CheckForCollideWithPlayer`/
  projectile behavior.
- Add `mini_boss_00_mine` enemy shot template/script, `enemy.strategy` nodes
  and loader/table entries; update `restartGame`/AI cleanup (mini-boss data).
- Test both mini-boss runs/attacks, mine dynamics/collision, death bursts/
  score/timers/loops/fades, ram cooldown interactions, restart.

Review: verify behavior/balance constants against JS and sound cleanup.

### Phase 8 — Pests 00 and 01

**Scope:** port `pest00aiscripts.js` and `pest01aiscripts.js` to C++,
`pest00scripts.js` and `pest01scripts.js` to AngelScript, `pest00.ai`,
`pest01.ai`, `pest00_shot`/`pest01_shot`/`pest01_ship` data/scripts, Pest
spawn timer and swarm group, collision/spawn/score logic, sounds.

Implementation:

- Port `AI_Pest00_*` classes to C++ (`source/run/pest00ai.*`) exactly
  (`AI_Pest00_base`, `Descend`, `Roam`, `Charge`, `Spin`, `Flee`,
  `SpinControl`, `Volley`, `CaughtUp`/`NotCaughtUp`/`NotKnockedOut`
  conditions), register with the C++ AI manager and load `pest00.ai`; port
  `Pest00Shot_Fire`, `Pest00Ship_Die`, `Pest00Ship_Hit` and shared
  `Wreck00Ship_Hit` as used by the `scriptInvaders` strategy data to AS
  scripts with exact movement/band/wave/loop/swoop/dodge/missile logic fields
  shared with C++ state/AI.
- Port `AI_Pest01_Group` (swarm center/members/wander/roam/hover/flock/
  scatter/regroup/hunt/attack run/evade/zigzag/shoot logic) and
  `AI_Pest01_*` classes/conditions/leaves (`Spawn`, `Flock`, `Scatter`,
  `Regroup`, `Shoot`, `Calm`) to C++ (`source/run/pest01ai.*`), register/
  load `pest01.ai`, and port `Pest01Shot_Fire`, `Pest01Ship_Die`,
  `Pest01Ship_Hit` as used by `scriptInvaders` strategy data to AS; C++ state
  calls the C++ group methods directly (`startSwarm`, `addMember`,
  `disturbSwarm`, `clear`) and data fields (`slot`, `swarmAlive`, `vx/vy`,
  `regrouped`, `spinning`, etc.) use C++ state/AI and typed node user data
  with narrow script helpers as needed.
- Implement Pest spawn timer/shared selection logic in C++ `handleEnemySpawn`
  exactly (swarm-gone reset, random type with streak, `PEST_RUN_THRESHOLD`,
  `PEST_BATTLE_SPAWN_RUN`, mini-boss/boss condition, `countPests` subtracts
  from wreck slots, spawn positions above screen/off-screen wrap), `spawnSwarm`
  creating `pest01_ship` members/addMember/`swarmActive`, `pest01Killed`
  disturbing group/killing/score bonus/collision disable, pests shooting
  effects; collision branches for pest00/pest01 ships/shots/ram (pest ram
  damage only, pest00 spinning/knockedOut/spinHitCount/hitCount, sounds).
- Add enemy strategy templates/nodes and loaders; update restart cleanup
  (swarm group clear, pest data, spawn fields); test both Pest types/swarm
  cycles/levelling/restart/audio/pause.

Review: verify Pest AI parity and group cleanup/restart stability.

### Phase 9 — Boss 00

**Scope:** port `boss00aiscripts.js` to C++, `boss00scripts.js` to
AngelScript, `boss00.ai`, `boss00_shot`/`boss00_ship`/beam/progress bars/data,
boss battle music playlists, boss spawn/rotation, collision branches, screen
lock/brake, death/game-over behavior.

Implementation:

- Port `AI_Boss00_*` classes to C++ (`source/run/boss00ai.*`) preserving JS
  logic/constants/timing/building selection/empty spot/charge/travel/beam/
  progress bars/missile firing (`AI_Boss00_base`, `Descend`,
  `PickAndMoveToBuilding`, `StartAttack`, `GrowBeam`, `Destroy`, `Shoot`,
  `RetractBeam`, `SaveBuilding`, `EndAttack`, `StartHold`, `OverBuilding`,
  `Interrupted`), register with C++ AI manager and load `boss00.ai`; port
  `Boss00Ship_Hit`, `Boss00Ship_Die` (bursts, building restore, beam/bars
  hide, boss defeat event, fall/rotation/easing), `Boss00Shot_Fire`/
  `Boss00Shot_Hit` homing/flight/animation/lock logic to AS; use typed node
  user-data structs and narrow script helpers for fields shared with the C++
  collision handler and `bossHitBar`/`healthBarCtrl` handles.
- Add boss spawn logic in `handleEnemySpawn`/`spawnBoss` when both mini-bosses
  fought, boss battle active state, wreck spawn slowdown tick; boss
  placeholder/hook from earlier phases completed.
- Implement `collisionCallBack` boss branches (player ram with shared
  `collisionTimer`, boss missile hit, player shot when `vulnerable` drains
  `bossHitBar`, interrupt/health decrement/step fire interval/die/score/
  sounds/hit effects) preserving JS order/conditions.
- Implement `setupRewards`/boss state integration, `startBossMusic`/
  `endBossMusic`/`EGE_BOSS_DEFEATED` handler, boss timer resets/allow mini
  bosses again; `handleBossScreenLock`, `startBossBrake`,
  `endBossScreenLock`, input/walking guards during `bossBrake`, camera
  easing speed/ramp differences, direction logic; `setBattleTime`/restart
  reset; boss death bursts/explosion/audio; converted boss `.ctrl`/strategy/
  data from `../scriptInvaders/data` exclusively (no JS browser reconciliation;
  OQ6).
- Test full boss battle: spawn after both mini-bosses, descend/selection/
  travel/charge/beam/attack interrupt/save building/empty-spot hold/missiles/
  health+hit bars/death/boss music playlists/defeat/restart; screen lock/
  brake/camera speed/world scroll stop/ship bounds; pause during boss music;
  boss game over/restart; sounds/cleanup; validation; `AGENTS` update.

Review: verify boss parity, balance constants, and play through.

### Phase 10 — Parity audit, cleanup, documentation, and full playtests

**Scope:** verify every JS behavior/constant/data item, remove dead
template/port leftovers with approval, final docs, full desktop/optional
MinGW testing.

Implementation:

- Compare JS constants/values, spawn rules, anim frames, score/damage/loot
  timings, event/order behavior and AI tree logic against the JS source; audit
  sounds/playlists, menu strings/controls, object/strategy data, `.ai` data and
  settings against `../scriptInvaders/data` as the exclusive desktop source of
  truth (OQ6). Document any intentional desktop/engine adaptations (no
  mobile/touch/ads/portal, event number ranges/queue, script registration,
  load count, timer/input/action names, node id/name lookup replacements,
  desktop menu/Exit Game/DeathBurst/pest hit keys, etc.). Do not quietly change
  logic; ask Howard for any remaining differences.
- Audit `data/` against loaded tables/references: remove unused converted
  assets only after listing exact files and Howard's approval (workspace-only
  deletion rule from OQ1); verify `LOAD_FILE_COUNT` equals the logged
  `"StartUp State load complete!: N files"`.
- Update `invaders/AGENTS.md` (and `library/AGENTS.md` if Phase 1 added generic
  APIs) to describe the final architecture, script groups, state/menu/run
  behavior, data, load count, and engine differences.
- Run full Linux Debug validation playtests from startup through game start,
  all enemy types/boss, rewards/battle time, game over/restart, settings/key
  bindings, pause/focus loss, resize/letterbox/radar, quit during load/play,
  repeated restarts; check no script/validation errors/leaks; check performance
  hot paths/context counts; if requested run MinGW/Proton smoke test.
- Review: Howard's final acceptance playtest.

## Suggestions

- Use `../scriptInvaders/data` exclusively as the desktop data source
  (assets, XML/object/strategy data, `.ai` trees, menus/controls, shaders,
  settings, sound/music lists and desktop script support). Do not reconcile
  it back to browser JS data/names (OQ6): keep `scriptInvaders`' `level_*`
  names/`Level N` text, `level_up`, `levelCamera`, `-reload-`,
  `DeathBurst_animation`, `Pest00Ship_Hit`/`Pest01Ship_Hit`, Exit Game flow
  and desktop settings controls. JS remains the behavior/code-order/naming
  source for C++ state/loop methods and AI/script logic.
- Write the AS scripts from the current JS files with the same file names
  and function/class/method names (excluding mobile/touch/ad branches and
  using the `scriptInvaders` desktop menu/script support where already
  converted); write the C++ AI from the current JS AI files with the same
  class/method/field names so both codebases can be diffed side by side.
  Keep shared data field names identical to JS, while data lookups/keys follow
  the `scriptInvaders` desktop data names.
- Keep C++ `CRunState` free of game-specific script internals; use the node
  user-data pointer with game C++ structs, events, script prepare, and small
  script helpers. AI behavior stays in C++ (`source/run/`) with the library AI
  manager as decided in OQ4; sprite/menu/fade behaviors stay in AngelScript.
- Keep phase commits small and focused as in the scriptInvaders work; avoid
  combining an engine API change and gameplay port in one phase.
- Use the existing `build/` tree for incremental Debug builds after Phase 2;
  scripts load at startup so script-only changes need no rebuild.
- Keep `usersettings.json`/save behavior through `CSettings`,
  `CActionMgr::saveToFile()`, and `saveSettings()`; never put player choices
  in `settings.json`.
- For AI/entity node lifetimes, prefer tracking by unique id/active-node scan
  and using `CStrategy::destroy` at the same point as JS `recycle`; verify
  explosion/die scripts do not dereference nodes destroyed earlier in the
  frame. Report any lifetime rule that would require a logic adjustment.
- Use `scriptInvaders`' `.ctrl` files and converted XML/data conventions
  exclusively (progress bar `.ctrl` files, shader names, filters, `%d` texture
  paths, loader format, menu schema, desktop settings); do not reintroduce JS
  browser/WebGL data conventions (OQ6).

## Resolved decisions (from Howard's answers)

1. **Unused assets (OQ1):** delete only unused assets in this workspace only,
   and do it before making port changes. Audited the current `invaders/data`
   for files not referenced by any loaded table, menu/control, script, sound
   list, font list, or source path and deleted these 52 files (no files from
   other workspaces, `invaders/js/` empty folders, or `prompt.txt`):
   - menu controls: `data/objects/2d/menu/control/button_capture_label.ctrl`,
     `button_interface_275x55.ctrl`, `button_spin_275x55.ctrl`,
     `meter_label.ctrl`
   - physics example data: `data/objects/2d/physics/gamePhysics.cfg`,
     `physicsListTable.json`
   - 3D data: `data/objects/3d/mesh/cube.obj`,
     `data/objects/3d/objectDataList/dataListTable.lst`,
     `data/objects/3d/objectDataList/runData.lst`,
     `data/objects/strategy/run/run3d.strategy`
   - texture: `data/textures/3d/cube.png`
   - sound: `data/sound/level/enemy/ALARM_Military_Large_Echo_Bounce_loop_stereo.ogg`
   - 20 unlisted font pairs (`.fnt` and `.png` for each):
     `arial_black_170`, `arial_reg_45`, `arial_reg_55`,
     `dejavu_sans_bold_55`, `dejavu_sans_bold_60`, `dejavu_sans_bold_65`,
     `dejavu_sans_cond_24`, `dejavu_sans_cond_28`, `dejavu_sans_cond_50`,
     `dejavu_sans_cond_55`, `dejavu_sans_cond_60`,
     `dejavu_sans_cond_outline_25`, `dejavu_sans_reg_28`,
     `dejavu_sans_reg_50`, `dejavu_sans_reg_55`, `dejavu_sans_reg_60`,
     `dejavu_sans_reg_65`, `dejavu_sans_reg_70`,
     `dejavu_sans_reg_bold_14`, `dejavu_sans_reg_outline_24`.

   Kept files still referenced/loaded by the current workspace (e.g. fonts
   listed in `font.json`, `runData.lst`/`title_background`, `button_list.ctrl`
   used by `settings.menu`, shaders, settings). Later phases replace remaining
   template data with the `../scriptInvaders/data` desktop data; list exact
   changes in each phase review, delete only in this workspace, and ask before
   any other deletion.

2. **Naming (OQ2):** keep exact JavaScript camelCase method/member names in
   C++ and keep script names/exports verbatim. Only C++ class prefixes and
   engine-mandated interface names are technical additions.

3. **Shared runtime fields (OQ3):** use a type-erased `std::unique_ptr` on
   `CNode` (`setUserData(std::unique_ptr<T>)` / `getUserData<T>()`), null in
   the constructor, freed/replaced automatically in the destructor; game C++
   defines/allocates its data structs and accesses fields directly (no
   map/string lookups). AngelScript scripts get narrow game-specific
   helpers/typed fields for the few operations they need. No generic property
   store in the library.

4. **AI (OQ4):** code AI in C++ and use AngelScript where it applies. Port
   `aidata.js` and `*aiscripts.js` to C++ behavior classes/functions in
   `source/run/`, registered with a C++ AI behavior API in the library AI
   manager; keep `.ai` XML trees as data loaded during startup load. Keep
   menu, sprite/entity, utility and fade scripts in AngelScript.

5. **Startup timing (OQ5):** match JavaScript startup timing: 500 ms
   `ScreenFade` and `MIN_LOAD_TIME` 1500 ms minimum wait before fade-out
   (including the JS post-load progress wait).

6. **Other logic differences (OQ7):** agreed. Any engine behavior difference
   that would require a logic change (event queue timing, timer edges,
   recycle/destroy lifetime ordering, sound playlist differences, etc.) will
   be raised before changing it; no logic changes are planned otherwise.

7. **Desktop data source (OQ6):** use `../scriptInvaders/data` exclusively for
   data/assets/XML/menus/controls, `.ai` trees, shaders, settings, sounds,
   scripts data/desktop script support, script keys and desktop menu/UI
   behavior. The differences from the browser JS game are intentional because
   `scriptInvaders` and this workspace are desktop apps: keep the Exit Game
   button and confirmation flow, `DeathBurst_animation`, `Pest00Ship_Hit`/
   `Pest01Ship_Hit`, `level_*` names/`Level N` text, `level_up`, `levelCamera`,
   `-reload-`, desktop settings controls/layouts and converted XML conventions.
   Do not reconcile them back to browser JS data/names. JS stays the source
   for game behavior, code order and C++/AS function/member naming (OQ2/OQ4).

## Open questions

None. All questions (OQ1–OQ7) are resolved.
