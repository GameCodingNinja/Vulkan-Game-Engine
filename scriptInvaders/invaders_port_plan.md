# Plan: Port JavaScript Invaders to the Script Vulkan Engine

## Goal
Port `~/Development/javajcript-webgl-game-engine/invaders/` to this workspace as a
script-only Vulkan game. The C++ host stays small, as in `scriptGameTemplate`; all
game states, level logic, enemy behavior, menus, and gameplay are written in
AngelScript and XML data in this workspace.

The reference JavaScript invaders project is read-only. Keep its gameplay,
balance, timing, data, and presentation, but use this engine's conventions and
remove browser-only platform code.

## Decisions
- Desktop only: keyboard, mouse, and gamepad. No touch controls, mobile menus, or
  left-handed touch settings.
- Remove all portal/advertising code: no CrazyGames/GameMonetize/YouTube hooks,
  ad requests, ad callbacks, or ad-reward game-over tree. Keep the non-ad
  `game_over_menu` path (feature and battle-time selection applying on restart,
  as JavaScript does when rewarded ads are unavailable).
- AI behavior-tree code goes in the shared library as reusable, non-game-specific
  C++ with script bindings. Game leaf/condition/head/group behaviors stay in
  AngelScript.
- Persist the master and per-type sound enabled flags in `data/settings/usersettings.json`.
- Clean up unused template assets as part of the port, naming the exact files to
  remove during the asset phase's review.
- Keep the window title/project name `invaders` and the fixed 1280x720 design
  resolution.
- Radar viewport is a game-specific new renderer script binding. It takes
  design-space (1280x720) coordinates and maps them through the 2D display rect
  (scale plus letterbox offset) so the radar strip stays aligned when the window
  is stretched or shrunk.
- All scope and API-direction decisions are settled. Engine script API names and
  signatures follow existing engine conventions: dynamic script prepare overloads
  for the existing `CScriptParam` support, per-strategy `update`/`transform`/
  `render`/`getCamera` bindings, node radius/unique id, sprite/object
  `getTransPos`/`transform`/`forceTransform`/`getSize`, collision filter and
  polygon/matrix accessors, camera view queries and reset, frame begin/end and
  menu render, radar viewport, timing helpers, save-file sound settings, and the
  reusable library AI script callback API. Each library phase reviews the exact
  binding signatures before game code depends on them.

## Current state
- This workspace is the Invaders port: the `scriptGameTemplate` host, the
  `(main)`, `(menu)`, and `(run)` script groups, a startup load thread, the
  Invaders menus, and the level (run) state with its player ship, HUD,
  radar, wreck00 enemies, mini-bosses, pests, and the boss. The template
  3D test scene is gone.
- Progress: Phases 1 to 10 are complete and committed. Phase 11 (parity,
  polish, and documentation) is in progress: the constant audit, the
  AGENTS notes, and the validation play tests are done. The final
  acceptance play test remains.
  - Done in Phase 7: AI script registration and tree loading at level
    start (`Run_RegisterAndLoadAI` in the `(run)` group), the shared AI
    data, the wreck00 head/group/leaves (descend, roam, shoot, lock onto a
    building, attack and destroy it), the wreck00 ship and shot scripts,
    the wreck00 enemy and enemy-shot strategies, the enemy spawn timer,
    collision scoring, and the collision-signal handling. Also the health
    character (spawn timer from level 3, building pick with per-type Y
    offsets, animation, help marker, pickup heal and shot death), game
    over when the last building falls, the building-save heal and bonus
    score, the music rotation with menu crossfades, the wreck00 spawn
    speed thresholds (levels 5, 10, 20, 40) with the rising wreck00 cap,
    and the full restart/level-reload flow (AI groups and script data
    cleared through the `scriptCleanupCallback` slot, the level's five
    strategies deleted and reloaded from
    `-reload-`, cameras/player/HUD/timers reset, game over menu closed,
    game start menu reopened).
  - Done in Phase 8: mini_boss_00 (descend to a random height near the
    player, cross-map flight, mines dropped into the player's path,
    death bursts picked inside its collision polygons) and mini_boss_01
    (descend to the player's height, seek and destroy across the wrap),
    their hit/die scripts and the mine, hit counts that grow per kill,
    the spawn timer with type rotation and streak, the level gates, ram
    and mine damage, and the loop sounds with their fades. The AI keeps
    running while a mini-boss dies, so it keeps flying in X as in JS.
    The enemy and enemy shot templates now live in the JS-named
    enemy.strategy and enemyshot.strategy.
  - Done in Phase 9: pest00 (roam away from the player, charge in, spin
    attack flinging a ring of homing missiles, flee weaving and dodging
    shots) and pest01, the swarm (a flocking group that wanders, scatters
    and regroups when disturbed, then hunts in attack runs, its members
    shooting in view), their hit/die scripts, missiles and bolts, the
    shared Pest spawn timer with type rotation, the level threshold, ram
    and shot damage, HUD scoring, and the swarm spawn from the run state.
    The shared AI code is now split by area (pest_shared,
    miniboss_shared, enemy_shared, health_character), and each enemy's AI
    registers from its own file.
  - Done in Phase 10: boss00 (descend onto a far building, fast travel to
    the next with random charges toward the player, the beam attack that
    grows, destroys and retracts, the attack interruptible by emptying the
    hit bar, holding over empty spots, and missiles), its health and hit
    bars, the death bursts and drop, the boss music playlists, the boss
    battle spawn after both mini-bosses, the screen lock and brake with
    the faster camera easing and input guards, ram and missile damage, and
    the wreck/pest spawn changes during the battle.
  - Done in Phase 11: the constant parity audit (every ported
    wreck/mini-boss/pest/boss value matches the JS; the remaining
    hardcoded ones became named constants), the AGENTS notes for the new
    AI scripts and the script cleanup callback, and validation play tests
    of focus loss (the pause menu opens), window resize (1280x720 and
    1000x700, then back), pause/resume, quit, restart, and the boss
    behavior compared against the JS in headless Chrome (descend,
    vulnerability window, beam full scale, retract, travel, defeat flags).
  - Left: the final acceptance play test (Howard), and the MinGW/Proton
    smoke test if requested.
  - Resolved: the player ship's collision polygon does follow the ship.
    The repro (ship moved 5 px a frame, printing its pos, transPos, the
    collision center, and a transformed polygon point) showed all four
    moving together, 1:1. Checks use the last transform, so a script sees
    the ship one frame behind, as in the JavaScript engine.
  - Fixed while porting: a divide by zero in the camera edge easing
    (AngelScript throws where JS gets `Infinity`), a duplicate AI script
    registration call in `HandleTrain`, a null parent in
    `Wreck00Ship_Hit`, and collisions from the enemy before its AI has
    positioned it. Also: the health character's template wasn't in the
    loaded enemy strategy (it became a plain object-data sprite with no
    scripts or id), the explosion kept a reference to a freed ship and
    freed its node from the wrong strategy (a crash when the health
    character was shot), and the game over menu could toggle more than
    once when several buildings finished falling. Also a wreck spawned at
    0,0 hit the player on its first AI frame: collision checks use the
    last transform, so it is now spawned above the view, as the
    JavaScript game spawns it. And the collision callback ignored wreck00
    projectiles and rams: shots did no damage and stayed alive, and a ram
    damaged only the player. Both now follow the JavaScript state's
    callback (shot damage 10, aggressive 20, ram 15, which also counts a
    hit on the wreck), and a wreck shot that hits is hidden and freed by
    its own shoot script, since a node freed at once left the hit's
    explosion a stale reference (a crash). And `getNode()` throws for an
    instance that isn't there, so the health character and its help
    marker are found by scanning active heads by id. Also: a player shot
    hitting a wreck00 now plays its explosion sound; the boost and shield
    bars recharged past their maximum forever (the JS stops them with an
    `EAP_IDLE` press state), which made boost look unlimited; and a
    one-control menu now reactivates its button on any direction press,
    as the JS does (the port skipped the ACTIVE event when the nav
    pointed back at the active control). And these now follow the JS
    where they differed: the ram cooldown is per wreck (not one shared
    timer), music crossfades respect the sound settings, a restart
    reloads only the five level strategies (`-reload-`) and sorts them,
    the wreck spawn speeds up by level with a rising cap, the doubled
    health bar is rescaled, the player shot takes the ship's facing
    rotation, and the camera edge checks use the rendered position. The
    health spawn timer stays expired until a spawn succeeds, as JS's
    does. From the mini-boss work: the `<script>` lines copied from the JS
    data had two keys (`ai_enemy` and `ai`), which the parser rejects
    (this engine has no `ai` flag; the entry function calls the AI manager
    itself); the math add-on has no `exp()`, so the mine drag uses `pow`;
    the mine's prepare passed its own sprite, which is implicit; the death
    bursts needed a script whose signature matched their prepare shape;
    and a mini-boss stopped moving in X when it died, so its AI now stays
    until the end of the die script. The Phase 6 menus also gained modal
    menu support after their phase (`d0a284c`): the start and game over
    menus ignore the user's Escape, Toggle, and Back actions while idle.
    From the pest work: a swarm member's death now frees its group slot
    (the group kept handles to freed sprites), the swarm spawn fills the
    AI data if no enemy AI has run yet, the pest templates use their own
    hit scripts (the wreck one counted three hits on a one-hit swarm
    member), and the explosion positioning for pest00 and mini-boss hits
    was missing from the JS branches. From the boss work: the boss health
    and hit bars were defined inline in the strategy, but this engine
    reads a progress bar's sprites from its .ctrl file, so two .ctrl files
    were added; a CEasing can't be passed to a helper by reference (&in
    copies it and &inout isn't allowed for value types), so the beam
    stepping is inline; and the math add-on has no round().
- The JavaScript invaders game has 287 data files, about 11,800 lines of gameplay,
  AI, and menu scripts, a packed level sprite sheet, 6 AI behavior trees, 5 music
  tracks, 3 enemy sound groups, and 3 menu trees (start, pause, game over).
- The Vulkan library already has script-only loading, events, menus, strategies,
  collision, sound playlists/channels/fades, easing, and a script host. The main
  missing engine pieces for this game are dynamic script preparation, full
  per-strategy update/render control, a 2D radar viewport, camera view queries,
  some node/sprite/collision accessors, and a reusable AI behavior-tree system.

## Porting approach
### Scripts and data
- Keep gameplay in `data/objects/scripts/`. Suggested organization:
  - `(main)`: `main.as`, `game.as`, `igamestate.as`, `startupstate.as`,
    `runstate.as`, `state.as`, `state_defs.as`, shared utilities and game defs.
  - `(menu)`: the existing converted menu scripts plus the Invaders menu scripts
    for game start/game over, settings, key bindings, and confirmation.
  - `(run)`: the level's sprite/entity scripts, grouped into player, enemies,
    enemy shots, health character, explosions, AI, and utility files.
- Port JavaScript's generator/class scripts to AngelScript scripts. Most
  behaviors become infinite `while(true) { ...; Suspend(); }` functions or
  stateful update loops; one-shot hit/die/explode/shoot scripts can be short
  coroutines.
- JavaScript attaches arbitrary fields to sprites (`hitCount`, `targetBuilding`,
  `shakingBuilding`, `vulnerable`, etc.). Add a stable runtime node id to the
  engine and keep per-entity script state in AngelScript classes/arrays keyed by
  that id, or add a small script user-data facility if it proves cleaner. Do not
  add game properties to the C++ `CSprite`/`CNode` types.
- Replace JavaScript's `strategy.recycle(node)` pooling with Vulkan
  `strategy.destroy(node)` and `strategy.create(...)`. Pool only if profiling
  shows a need; C++ nodes do not have JavaScript's GC cost.
- Replace JavaScript's `nodeAry` loops with script-accessible active node
  iteration on `CStrategy`; adapt property names from JavaScript to Vulkan's
  script names (`setPos`/`incPos`, `getCurrentFrame`, `getId`, etc.).
- Keep script names matching the Vulkan engine's naming style. Do not port SDL,
  boost, browser, or platform SDK dependencies.

### Engine script support needed
The following library additions are needed because the game is script-only and
the current script bindings cover only the template's limited use cases:
- **Dynamic object scripts:** the engine already supports script arguments
  through `CScriptParam` and `CScriptComponent::prepare`/`CScriptMgr::prepare`
  (bool/int/uint/float/registered-object parameters). Add script bindings for
  `prepare(key)`, `stopAndRecycle(key)`, `stopAndRestart(key)`, and
  `resetAndRecycle()` on `CSprite`/`CObject` that build those parameter lists
  from script arguments for the shapes the game needs: another sprite, two
  sprites, and one or two floats (for `hit`, `die`, `explode`, and `shoot`). The
  game creates and prepares scripts dynamically instead of only using
  `prepareOnInit`.
- **Node/strategy access:** `CStrategy` already has `update()`, `transform()`,
  `render()`, `render(camera)`, `getCamera()`, `getActiveCount()`, and
  `getActiveNodes()` in C++. Add the missing script bindings for per-strategy
  `update`/`transform`/`render`/`render(camera)`/`getCamera` and a script-friendly
  active node count/index accessor; add `CNode` radius (`getRadius()`) and stable
  runtime id; keep existing `create`/`destroy`/`getNode`/named instance calls.
- **Sprite/object access:** `getTransPos()`, `transform()`, `forceTransform()`,
  `getSize()`, and collision polygon/matrix point transform access for mini-boss
  death bursts (or a game-side approximation if preferred).
- **Collision control:** mutable collision filter mask accessors for the player
  shield (JavaScript temporarily sets the ship mask to 0 while the shield is up,
  then restores it from the shield child).
- **Camera:** bind `inView`, `inViewX`, `inViewY`, and `inViewWrapped`; make
  script camera position/rotation calls use `CCamera`'s negated-position
  semantics (the current generic `CObject` bindings bypass `CCamera`'s hiding
  methods). Provide a way to reset camera transforms after a level restart, or
  store and restore the initial transforms from script.
- **Rendering frame control:** `CStrategy::render(camera)` and
  `CStrategyMgr::render()` already exist in C++, but scripts cannot interleave
  custom passes with menus inside `Device.render()`. Add script bindings for
  `Device.beginFrame()`/`Device.endFrame()` (or an equivalent small render API)
  and `MenuMgr.render()` so `CRunState` can draw per-strategy passes, extra
  wrap-around passes, the radar pass, then HUD and menus. Per-strategy
  `update`/`transform`/`render` calls use the bindings above.
- **Radar viewport:** add a game-specific radar viewport renderer script binding
  and a 2D viewport setting to `CVulkanRender` (batched like scissor/clip rects).
  The binding takes the radar rectangle in design-space (1280x720) coordinates
  and converts it through the aspect-locked 2D display rect to window pixels, so
  stretching or shrinking the window scales/offsets it with the game view.
  JavaScript changes the GL viewport to a strip across the top of the screen for
  the radar cameras; Vulkan currently always uses the aspect-locked display rect.
- **Menu transitions/events:** already supported. Keep using the existing
  `MenuMgr.transitionMenu(treeName)` and the existing menu script pattern
  `DispatchEvent(NMenuEvent::TRANS_IN/OUT, NTransCode::END)`; C++ menu trees
  handle the transition state and multiple active trees. Game-specific menu
  actions use execute scripts dispatching game events. No new menu event binding
  is planned unless testing a specific multi-tree overlap shows the existing
  null-menu end event needs a per-menu handle.
- **Timers/easing/timing:** add `HighResTimer.restart()` and a time-scale value
  matching JavaScript's frame-rate-normalized movement (or implement a script
  wrapper using `getElapsedTime()`), and add script timer helper support with
  pause/resume/interval/disabled behavior (the bound `CTimer` is absolute-time and
  has no pause/resume/interval getter). `CEasing` is already bound; adapt
  `ValueTo` usages or add small getters if needed.
- **Settings persistence:** save/load the master and per-type sound enabled flags
  in `data/settings/usersettings.json`, alongside the existing window/full-screen/dead-zone
  settings and key bindings. Provide script getters/setters so the settings menu
  can drive `SoundMgr` and `Settings.saveSettings()`.
- **UI helpers (optional):** progress bars need min/max comparisons (`isMinValue`,
  `isMaxValue`) and max increment. These can be written in script with the
  existing getters/setters, or added to `scriptuicontrol.cpp` if cleaner.

### Reusable AI behavior-tree library
- Port the JavaScript AI system's generic, non-game-specific parts into
  `../library/` as C++ with script bindings: behavior-tree node data XML loading
  and validation, `AINodeData`/`AINodeDataList`, the AI manager with AI clock and
  debug tracing, generic composite nodes (sequence/selector/reactive/parallel),
  decorators (repeater/inverter/always_succeed/always_fail/timeout/cooldown/guard),
  wait nodes, condition base, and per-tree group objects (`update`/`clear`).
- Provide script bindings so game scripts supply the head, leaf, condition, and
  group behaviors with lifecycle calls (`init`, `evaluate`, `reset`, `abort`,
  `respawn`, group `update`/`clear`). Keep the API general enough for future games
  and follow the JavaScript validation rules and debug-trace behavior.
- Load the JavaScript `.ai` XML files (`wreck00`, `mini_boss_00`,
  `mini_boss_01`, `pest00`, `pest01`, `boss00`) through the new library loader.
  Register the game's AI scripts before loading the trees so load-time validation
  catches missing script names.
- Load-thread rule: AI data and strategies load on the startup thread only if no
  script context or main-thread manager is touched by the thread. Create group
  instances / prepare AI instances on the main thread if the script bindings
  require it.

### Asset conversion
- Copy the JavaScript game's textures, sounds, fonts, font list, sound lists,
  camera file, object data, sprite-sheet `.xml`, `.strategy` and `.loader` files,
  menus, and controller mapping into this workspace. Keep the JS project
  untouched.
- Convert object data XML to Vulkan conventions:
  - `<shader id="shader_2d"/>` and `<shader id="shader_2d_spriteSheet"/>` to
    `<shader name="tintAlphaBlend"/>` (or `alphaBlend` where no tinting is needed);
    `<shader id="shader_solid_2d"/>` to `<shader name="solidAlphaBlend"/>`.
  - Filter values to lowercase (`nearest`/`linear`), explicit where needed.
  - Use the Vulkan sprite-sheet layout (glyph VBOs) already supported by the
    library; verify `genType="null"` objects (player/boss collision heads) render
    nothing without errors.
  - Drop JS-only attributes that strict parsers reject, and remove the unused
    example physics block from menu misc defaults if it fails validation.
- Convert list tables to this engine's `.lst` JSON files/names, retain data group
  names (`(startup)`, `(menu)`, `(level_1)`, etc.), and copy the JS list tables
  for fonts, sounds, strategies, object data, menus, and camera.
- Convert `controllerMapping.json` to Vulkan key names (`ENTER` -> `RETURN`,
  `SHIFT LEFT` -> `LEFT SHIFT`, `CTRL LEFT` -> `LEFT CTRL`, etc.); drop touch
  mapping. Update key-binding menu rows to match the mapping's `playerVisible`
  actions (including `fullscreen_toggle` only if a matching engine action is
  wired; otherwise use the settings menu checkbox).
- Port the JavaScript menus and control XML to the Vulkan menu schema, reusing
  the template's converted menu scripts and `keybindbtn.as`/`applybtn.as` style
  where they already match. Add `game_start_tree` and `game_over_tree` as modal
  trees in `main_menu.cfg`; remove the ad game-over menu/tree. Convert JS
  `<stateScript>`/duplicate keys/missing key names to valid Vulkan `<scriptList>`
  entries.
- The JS game loads music/effects with `soundManager.createGroupPlayer()`; use
  `SoundMgr.play/pause/resume/getSound/fadeTo` directly or add a small script
  `GroupPlayer` helper instead of an engine binding.
- Keep `LOAD_FILE_COUNT` (startup bar maximum) equal to the number logged by
  `StartUp State load complete!` as assets are added. Sounds load on the main
  thread after the load thread, as in the script template; include them in the
  progress accounting or document the load-thread count explicitly.
- **Template asset cleanup:** after the Invaders data is wired in, compare the
  workspace's template assets against all load tables and references and remove
  what Invaders no longer uses. Candidate removals to name in the asset phase
  review include `data/objects/3d/`, the 3D run strategy/loader and
  `data/textures/run/`, `data/textures/3d/`, the template `runData.lst`, unused
  template menus/controls/object data entries and fonts not in the Invaders
  `font.json`, the unused physics example if not kept intentionally, and template
  sounds not used by Invaders. Do not delete any file until its removal is listed
  for review.

### Browser/platform code omitted
- Omit CrazyGames/GameMonetize/YouTube Playables, rewarded-ad request flow,
  `platform.*` calls, `localStorage`, `performance.now()`, touch events/gestures,
  mobile menus, pointer lock, and browser fullscreen requests.
- Keep desktop keyboard, mouse, and gamepad input with Vulkan action names. Use
  the save file for settings.
- Keep the non-ad game-over menu with feature/battle-time selectors applying on
  restart; remove only the ad branch, ad callbacks, ad menu tree, and ad-only
  start-menu messages.

## Phases
Each phase ends with a build, focused testing, and Howard's code review. No phase
is documentation-only.

### Phase 1 — Engine script API for dynamic gameplay
- Add the script bindings/API from "Engine script support needed" for dynamic
  script preparation (exposing the existing `CScriptParam` argument support),
  node/strategy/camera/sprite/collision queries, unique node ids, camera reset,
  and timer/easing support.
- Add the script-side state registry/timer/utility helpers that the game will use.
- Test with a temporary script scene or the existing run state: dynamically
  prepare a shoot/hit/die/explode script with arguments, create/destroy nodes,
  iterate active nodes, query camera/wrap visibility, read node radius/size,
  toggle collision masks, and run a timer/easing exercise. Build Debug on Linux
  and check validation output.
- Review: confirm the API shape before building game scripts on it.

### Phase 2 — Engine rendering, menu, and persistence support
- Bind script frame control (`beginFrame`/`endFrame`, menu render) and the
  missing script bindings for per-strategy update/transform/render, plus the 2D
  viewport/radar rendering path.
- Add `HighResTimer.restart`/time scale and save-file persistence for sound
  enable switches, with script getters/setters on `Settings`.
- Reuse the existing menu transition event support and `MenuMgr.transitionMenu`;
  test multiple active trees (start, pause, game over) to confirm no overlap
  needs a menu-specific end event.
- Test a script-only frame that draws an active strategy, an extra camera pass,
  a radar-style top-strip viewport (design-space rect mapped to the display rect),
  and menus in the intended order; resize the window to verify
  letterboxing/viewport/clip behavior. Test saving/reloading sound settings and
  key bindings.
- Review: confirm rendering order and viewport API against the JavaScript
  level's needs.

### Phase 3 — Library AI behavior-tree system
- Implement the reusable C++ AI behavior-tree system and script bindings from
  "Reusable AI behavior-tree library": XML loading/validation, AI manager, clock,
  generic nodes/reactive/parallel/decorator/wait/condition semantics, group
  objects, lifecycle callbacks, and debug tracing.
- Add a small script test (temporary scene or test scripts) covering sequence,
  selector, reactive guard/interrupt, parallel main/all/any, repeater, timeout,
  cooldown, wait, group update/clear, respawn/reset/abort, and load-time data
  validation.
- Review: confirm the library AI API and validation/debug behavior before porting
  the six Invaders trees.

### Phase 4 — Asset import, template cleanup, startup state, and level skeleton
- Copy and convert the Invaders assets/data listed above into the workspace;
  update list tables, fonts, sound tables, camera file, and controller mapping.
- Run the template-asset cleanup audit, list exact removals for review, and remove
  approved unused template files/entries.
- Replace the template startup content with Invaders startup loading: fonts,
  action mapping, object data groups, script groups, level object data, menu
  tables/actions, AI trees, and resources needed so far. Keep the load thread safe
  (object data, textures, script groups, menus, strategies; sounds on the main
  thread; no strategy activation on the load thread).
- Implement `CRunState` skeleton in `runstate.as`: fade in from startup,
  load/activate the background, clouds, buildings-back/front, foreground, train,
  and initial camera setup; draw wrapped world passes and the radar strip with
  placeholder/no gameplay scripts; preserve pause/resume menu flow and focus-loss
  behavior.
- Test startup load count, progress bar, fade transitions, world scrolling/wrap,
  radar camera/viewport, pause menu, AI tree load validation, and clean shutdown.
- Review: verify the workspace runs the Invaders world shell and loads every
  startup asset.

### Phase 5 — Player ship, HUD, movement, shooting, and collisions
- Port the player ship strategy setup and HUD controls (health, boost, shield
  bars, level text/progress), player ship object/fire-tail/shield scripts,
  movement/boost/shield easing and wrap-around, camera easing/follow, player
  shots with sweep and wrap collision, clouds/train/radar movement, collision
  signal wiring, player hit/death effects, and game-over trigger.
- Use cached action IDs from `ActionMgr.getActionId` for movement/shoot/boost/
  shield; port only desktop keyboard/mouse/gamepad input.
- Test movement, camera wrap, boost drain/recharge, shield mask/drain/recharge,
  shooting and projectile collisions, HUD updates, radar alignment, focus-loss
  pause, and player death/game-over event.
- Review: play test the ship in the world shell with placeholder enemies/menus.

### Phase 6 — Menus, settings, key bindings, game start, and game over
- Port the Invaders menu trees and layouts: game start modal, pause, settings,
  key bindings, confirmation, and non-ad game over (feature/battle-time selectors).
  Reuse the template's converted menu script style where possible; add
  sound-enabled checkboxes driving `SoundMgr` and persist them via `Settings`.
- Convert the controller mapping and key-binding scroll-box rows to the Vulkan
  key names and Invaders's actions. Remove unused template menu controls/scripts
  after audit.
- Wire menu action execution scripts to game events for restart, confirmation,
  and tree transitions. Verify multi-tree transitions (game over closing while
  game start opens after a restart) with the existing menu transition event
  support; add a per-menu handle binding only if a concrete overlap requires it.
- Test keyboard/mouse/gamepad navigation, settings apply/save, sound toggles,
  rebinding/saving/resetting keys, pause/focus-loss, game start, game over, and
  restarting into the start menu.
- Review: verify all menu flows and saved choices.

### Phase 7 — Core enemies and gameplay loop
- Register the game AI scripts and port the `AI_Enemy_Head` shared AI data plus
  the `wreck00` tree/group, building destruction/shake scripts, health character
  spawn/animation/hit, wreck00 shots, explosion animation, spawn timers,
  level/score progression and thresholds, health character heal, building-save
  bonus, game-over when all buildings fall, music rotation/channels/fades, and
  restart/level-reload flow (clear AI groups/data, delete/reload level strategies,
  reset cameras/player/HUD/music/timers).
- Test spawns, wreck00 shooting/building attacks, building destruction, health
  pickup, scoring/levels, audio fades/playlists, pause pausing timers, and repeated
  restarts without stale nodes/scripts.
- Review: verify the core playable loop and restart stability.

### Phase 8 — Mini-bosses
- Port `mini_boss_00` (descend, cross-map movement, mine drops, death bursts) and
  `mini_boss_01` (descend, seek-and-destroy) AI trees/scripts, their projectiles
  and hit/die scripts, collision/ram cooldowns and damage, kill-count scaling,
  spawn timer gates/thresholds, and sound loops/fades.
- Add any remaining collision-polygon/matrix support for mini-boss death bursts,
  or use the agreed approximation.
- Test both mini-bosses to defeat and through level progression/restart, including
  mine collision, ram cooldown, death animation, and audio cleanup.
- Review: verify mini-boss behavior and balance constants against the JS game.

### Phase 9 — Pests
- Port `pest00` (roam, charge, spin attack, volleys, homing missiles, flee/dodge)
  and `pest01` (swarm group, flocking, disturb/scatter/regroup, hunting, attack
  runs, zigzag/circle-back, member shots, swarm death scoring).
- Wire their spawn timer/streak/level thresholds, collisions, damage, hit counts,
  and interactions with mini-boss/boss flags on restart.
- Test each Pest type in isolation and together with wreck00/mini-boss spawns,
  including swarm timing/streak rules, missile dodging, pause/resume behavior, and
  kill/score rules.
- Review: play test both Pest encounters and restart cleanup.

### Phase 10 — Boss battle
- Port `boss00` AI leaves/tree (descend, building/empty-spot target selection,
  travel/charge, beam grow/destroy/retract/save, hold, shooting), boss health/hit
  bars and vulnerable/interrupted state, homing missiles, death bursts/drop,
  boss music playlists on the `music` channel, boss defeat event, mini-boss/series
  spawn logic, boss screen lock, brake, camera easing, and player input guards.
- Test boss spawn after both mini-bosses, building attacks, interrupted attacks,
  empty-spot holding, death/music restore, pause during boss music, boss screen
  lock/brake, and restart after a boss game over.
- Review: complete boss battle playthrough and timing/balance check.

### Phase 11 — Parity, polish, and documentation
- Compare all JavaScript constants, spawn rules, sounds, anim frames, menu
  strings, score/damage values, and edge cases against the reference; confirm the
  intentional omissions (mobile/touch/ads) match the decisions above.
- Run full Debug validation playtests on Linux and the MinGW/Proton smoke test if
  requested; fix leaks/errors and check performance (script context count, frame
  allocations in hot loops).
- Update `roadmap.md`, `AGENTS.md`, startup load count, and any new engine notes
  for library features added in Phases 1–3.
- Test: complete new game from startup to boss, game over, settings/key-binding
  changes, restart, quit, window resize/focus loss, and all menu transitions.
- Review: final acceptance play test with Howard.

## Suggestions
- Reuse the existing template's menu script framework (`menu.as`, `keybindbtn.as`,
  `applybtn.as`, etc.) rather than porting duplicate menu animation code; only
  port the Invaders layouts, modal trees, sound settings, and action names.
- Keep a small shared AngelScript utility file for `wrapDelta`, `randomArbitrary`,
  shuffle, timer helpers, easing wrappers, animation/fade helpers, and font/color
  helpers, so game scripts stay readable and avoid per-frame allocations.
- Avoid one long-lived script context per bullet/explosion if profiling shows
  context overhead: keep the natural per-entity coroutine first, and optimize
  with per-strategy projectile arrays only if needed.
- Convert data with consistent rules and verify each data group loads before
  layering gameplay on it. The template's already-ported menu XML is a good
  reference for shader/filter/scaled-frame conversions.
- Use `Settings.getDeviceSize()`/`getDeviceSizeHalf()` for the fixed 1280x720
  design space rather than browser canvas sizes; the Vulkan renderer handles
  window resizing/letterboxing.
- Keep all game logic in `.as`; add C++ only where the script API is missing,
  where the Vulkan renderer needs the game-specific radar viewport binding, or
  for the reusable library AI system.

## Open questions
None. All scope and API-direction decisions are resolved. Exact binding names
and signatures follow existing engine conventions and are reviewed in each
library phase before game code depends on them.
