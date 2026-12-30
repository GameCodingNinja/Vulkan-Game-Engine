# Vulkan Game Engine - Script Invaders

**Before doing anything, read and follow `../library/AGENTS.md`.**

## Project Overview
This repository holds a C++26 Vulkan game written entirely in AngelScript:
a small C++ host, the game's scripts, and its runtime assets. It is a port
of the JavaScript Invaders game (`~/Development/javajcript-webgl-game-engine/invaders/`,
read-only) to the library's script-only game support, following
`invaders_port_plan.md`. The shared engine lives in `../library/`, in the
same repository. Data and script groups for the level are named `(run)`.

## Architecture
- **`source/game/`** — The C++ host: `main.cpp` and `CGame`. There are no
  C++ states.
  - `CGame::Create()` loads the settings and cameras, starts sound, the
    thread pool, the window, and the gamepads, shows a black frame, calls
    `CActionMgr::enableEventQueue()`, creates the script engine, registers
    every binding in dependency order (`RegisterScripts()`), builds the
    `(main)` script group, and prepares the script's `main()` in its own
    context list.
  - It binds `PollEvents()` for script. That clears the action queue,
    polls the window and gamepads, and per event: keeps the newest resize
    for after the loop, answers focus loss and gain (`pauseAll()`/
    `resumeAll()`, `CGamepadMgr::setFocus()`), and calls
    `CActionMgr::handleEvent()`, which queues it for script, then
    `CMenuMgr::handleEvent()`. Then it calls `CSoundMgr::update()` once.
    Menus see every event in order; they ignore raw input until the run
    state calls `MenuMgr.allow()`. `MenuMgr.handleEvent` and
    `SoundMgr.update` aren't bound, and scripts must not do this work.
  - `CGame::GameLoop()` runs `CScriptMgr::update()` (spawned scripts; it
    also rethrows a load thread's error), then the script's `main()` up to
    its next `Suspend()`. The loop ends when the script's `main()`
    returns, even while spawned scripts still run.
  - `~CGame()` calls `CScriptMgr::waitForThreads()`, aborts a `main()`
    an error stopped, then frees the strategies, menus, and physics
    worlds before `CScriptMgr::cleanup()`, then sound, gamepads, and
    Vulkan. Scripts free only what their states loaded.
- **`data/scripts/`** — The game. The `(main)` group, built at
  startup, holds `main.as`, `game.as`, `igamestate.as`, the two states
  (`startupstate.as`, `runstate.as`), the fades, state and menu event defines
  (`state.as`, `state_defs.as`, `uidefs.as`), the shared utilities, and
  `run/game_defs.as`. The `(run)` script group holds the level's sprite
  and AI scripts (`run/`): the player ship (including its looping 24 fps
  fire-tail animation script), shot and explosion, the AI data, the
  wreck00, mini-boss, pest, and boss AI and scripts, the health character,
  and the shared utilities. The `(menu)` group holds the menu scripts.
  - `main()` makes a `CGame` (`game.as`) and calls `gameLoop()` once a
    frame, with a `Suspend()` between frames. `gameLoop()` changes state
    (a state-change frame returns immediately so the new state starts on
    the next frame), calls `PollEvents()`, reads the frame's events with
    `ActionMgr.pollEvent()` (a quit event hides the window and ends the
    loop), restarts the frame timer with `HighResTimer.restart()` on the
    first frame and the first frame after a state change, calls
    `HighResTimer.calcElapsedTime()`, the state's `update()` and
    `transform()`, then `Device.beginFrame()`, the state's `render()`
    and `Device.endFrame()` (a state's default `render()` draws the
    strategies, then the menus), and `StatCounter.incCycle()`.
  - States derive from `iGameState` (`init`, `destroy`, `handleEvent`,
    `update`, `transform`, `doStateChange`, `getNextState`). A state
    names the one that follows; the startup state's change to the run
    state is the only one. `CGame::doStateChange()` returns true when it
    swapped states, which ends that game-loop frame.
  - `ScreenFade()` in `state.as` fades the screen and dispatches the
    `ESE_FADE_IN_START`/`ESE_FADE_OUT_START` and
    `ESE_FADE_IN_COMPLETE`/`ESE_FADE_OUT_COMPLETE` events with the fade
    type as the event code, as the JavaScript `ScreenFade` does. The
    state event IDs and values are in `state_defs.as`.
  - `CStartUpState` (`startupstate.as`) loads `(startup)` and the
    strategy and loader list tables, loads `state/startup.loader` (the
    `_startup_` logo and loading bar), starts faded to black, turns
    actions off, and spawns `State_StartUpFadeIn` (250 ms black hold per
    OQ8, then 500 ms fade in). On `ESE_FADE_IN_COMPLETE` with
    `ESE_FADE_GAME_STATE_CHANGE` it starts `LoadStartUpAssets()` with
    `SpawnByThread`. Each frame it sets the bar to `GetLoadCount()` since
    its `init()`, out of `LOAD_FILE_COUNT` (kept at 184 per OQ8). The load
    logs the real count ("StartUp State load complete!: N files"). On
    `ESE_ASSET_LOAD_COMPLETE` (0x9007, sent at
    the end of the thread function) it loads the sounds on the main
    thread, turns actions on, and schedules the fade-out for max(now +
    500 ms post-load hold, load start + 1500 ms `MIN_LOAD_TIME`), with
    the hold measured after those sound loads finish; `update()` spawns
    `State_FadeOut` when that time arrives. On `ESE_FADE_OUT_COMPLETE`
    with `ESE_FADE_GAME_STATE_CHANGE` it changes to the run state. It
    overrides `render()` to draw strategies only, as JS does. A quit
    during the load skips its `destroy()` frees, since `~CGame()` waits
    for the thread before it frees the managers; `CGame` stops passing
    events to the state after a quit.
  - `LoadStartUpAssets()` loads the fonts, bindings, and menu list table,
    builds the `(menu)` and `(run)` script groups, calls `loadRunAssets()`
    (`runstate.as`: the `(run)` and `(menu)` object data and the `-run-`
    strategies), then loads the menu actions and the `(menu)` menus. Add
    run assets to `loadRunAssets()` and their sprites to its strategies in
    XML.
  - `CRunState` (`runstate.as`) is the level. Its `init()` sets the
    collision signal, spawns `State_FadeIn` (fade type
    `ESE_FADE_GAME_STATE_CHANGE`), clears the event queue and last device,
    activates the menu trees (`pause_tree`, `game_start_tree`,
    `game_over_tree`) with `MenuMgr.allow()`, calls `Run_RegisterAndLoadAI`
    synchronously (the `(run)` group registers the AI scripts and loads the
    enemy trees on the main thread before the strategies activate), activates
    the world strategies, places the clouds (once, on the initial load), resets the
    cameras, moves the buildings into the active list, initializes the
    player ship and timers/state, sets up the HUD, initializes the reward
    flags and easings, primes `player_thrust` paused, and shuffles/selects
    the music rotation. Its `ESE_FADE_IN_START` handler pre-updates
    `StrategyMgr`, the lower and upper HUD, enemy, and player strategies for
    the game start menu, as JS does. Each frame it updates the menus, and
    while no menu is active it runs the JS update order: easings and camera
    brake, `handleBossScreenLock()`, `handleEnemySpawn()`, Rapid Fire,
    train, clouds, radar, music, slow-heal, boost/shield bars, camera/ship
    moves and wraps, then the strategy updates (manager, upper/lower HUD,
    enemy, enemy shot, player). Gameplay input matches JS: shoot and shield
    releases are always processed, the menu-active/alive branches preserve
    the JS movement/shoot/boost/shield ordering, and user events are not
    input. `handleEnemySpawn()` does the swarm-gone Pest timer reset and Pest
    spawn timer, then one of wreck00, mini-boss, or health character. Enemy
    collision hit/death scoring is in the run state's `collisionCallBack()`,
    as in the JavaScript game: `wreck00Hit()` handles passive/aggressive
    kills, `buildingSaveBonus()` (heal/bonus with the shaking state queried
    through `ScriptMgr.callBool("(run)", "Wreck00_IsShaking", id)`), and one
    combined `updateHudProgress()`; `pest01Killed()` disturbs the
    swarm/removes the member (through `Pest01_Killed`) and scores
    member/bonus; the pest00 branch calls `Pest00_ApplyShotHit` for the
    spin/hit count, then kills, scores and resets the Pest spawn timer; the
    boss branch checks `Boss00_IsVulnerable` and calls
    `Boss00_ApplyShotHit` for the hit bar/health/interrupt state, then kills
    and scores. The `(run)` helper calls only read/mutate the `(run)` AI state
    synchronously; the screen lock also reads boss vulnerability directly
    through `Boss00_IsVulnerable`. Per-enemy state lives in `(run)` data
    records (wreck `hitCount`/`ramTime`/`targetBuilding`/`shakingBuilding`,
    pest00 `hitCount`/`ramTime`, pest01 data, mini-boss `moveX`/`hitCount`/
    `alive`, boss controls/health/target, and health character
    `targetBuilding` plus its pair's help-node id); mini-boss hit thresholds
    live with the mini-boss data and reset in `Run_ClearRunAI`/restart
    cleanup, along with all enemy and health data. Because AS `prepare()`
    queues a coroutine, JS die/building constructor/recycle side effects run
    synchronously before `prepare("die")` through `(run)` helpers:
    `Wreck00_ApplyHit`/`Wreck00_PrepareDie`/`Wreck00_TryRam`,
    `Pest00_ApplyShotHit`/`Pest00_PrepareDie`/`Pest00_TryRam`,
    `Pest01_Killed`, `MiniBoss00_ApplyShotHit`/`MiniBoss01_ApplyShotHit`/
    `MiniBoss01_PrepareDie`, `Boss00_PrepareDie`, and
    `Building_PrepareDie`. The Pest00/Pest01/Boss hit/death scripts only
    show hit effects and fall; death spin directions match JS and the
    mini-boss/boss deaths have no extra hold. The `(run)` scripts call
    `DispatchEvent` only where the matching JavaScript script does
    (`Building_Die`, `Boss00_PrepareDie` for `Boss00Ship_Die`, and
    `PlayerShip_Die`).
    The health character's target building is included in
    `IsBuildingTargeted()`/`IsBuildingFree()` (which also rejects destroyed
    buildings); health pickup/shot recycle only that character and its own
    help marker (`HealthCharacter_Pickup`/`HealthCharacter_Hit`), clear its
    target at collision, and the shot's explosion/hidden-shot prepare side
    effects run in `collisionCallBack()` while the queued hit recycles the
    pair. `Explode_animation` treats the health character as an ordinary
    enemy. Building destruction follows JS's `destroyed`/`toBeDeleted`
    model: `Building_PrepareDie()` sets `destroyed` and the fall spin,
    buildings stay in `gAIData.buildings` while falling, `Building_Die`
    marks `toBeDeleted`, destroys its node, dispatches
    `EGE_BUILDING_DESTROYED` without a payload, and removes it from the
    list; `Run_AllBuildingsToBeDeleted()` scans the buildings strategy's
    active nodes for the `toBeDeleted` ids. The fixed `gBuildingTypeOrder`/
    `gBuildingYOffset` table follows the fixed `buildings.loader` order
    (OQ7). The `(run)` scripts use `randomInt` at JS integer-random sites
    and `RandomArbitrary` where JS uses `Math.random`/`randomArbitrary`;
    shot scripts use `Settings.getDeviceSize().w` and the shield child's
    visibility for `checkChildren`.
    Health character and pest01 swarm creation call the
    `(run)` helpers synchronously through `ScriptMgr.callBool`/
    `ScriptMgr.call`, so they start in the same frame. It uses `CTimer` (the library script timer
    matching JS `Timer`) for the music, wreck spawn/max, mini-boss, train,
    health, pest, slow-heal, and shared mini-boss/boss collision timers;
    menus pause the seven JS-paused timers through
    `pauseGameTimers()`/`resumeGameTimers()`, while slow-heal and
    collision/ram timing stay wall-clock; per-enemy ram times use
    `HighResTimer.getTime()` in the enemy data records. Menu pause/resume, crossfades, and the
    shoot/shield reset are driven by edge-detecting `MenuMgr.isActive()` in
    `update()` because the engine has no script-facing menu transition event
    with the menu pointer; the state caches the active menu's name for the
    close crossfade. `updateHudProgress()` adds integral score values and
    checks thresholds in JS order (mini-boss, pest, health, wreck).
    `init()` and restart keep the JS constructor/callback order where the
    engine allows, and document the engine camera reset and strategy
    activation adaptations. `PlayAnim` keeps the JS fields (`sprite`,
    `frameCount`, `time`, `fps`, `counter`, `loop`), constructor, and
    `init(fps, loop = false, sprite = null)` defaults (null `sprite` keeps
    the old one); the player fire tail runs `PlayerShip_FireTailAnim` on
    `player_fire_tail`, prepared in `initPlayerShip()`, looping at 24 fps
    while the tail sprite is visible. Visibility is the AS analog of JS's
    `pause` flag; runstate toggles visibility where JS toggles visibility
    and pause together. `Explode_animation` runs its JS constructor/recycle
    setup immediately under `forceUpdate` and `Suspend()`s before the
    follow/animation loop so the first animation step waits for the next
    update. It keeps the JS position/offset/follow math, looks the hit ship
    up by unique id each frame (holding its last position if freed), treats
    the health character as an ordinary enemy, and destroys the node instead
    of recycling it. `EnemyShip_CheckForCollideWithPlayer` caches the player
    strategy/camera/shield at its start, checks the camera first, calls
    collision every frame (the engine returns null while disabled), and ends
    the coroutine when a hit disables the sprite, matching JS's `return
    true`; shield child visibility is the `shieldOn` equivalent. One-shot hit
    scripts (`Wreck00Shot_Hit`, `Boss00Shot_Hit`) hide their shot and let its
    flight script destroy it out of view or at lifetime end because the
    engine has no node pool (JS recycles the hit shot at once); the health
    shot and explosion prepare side effects still run synchronously in
    `collisionCallBack()`. The AI scripts use JS camelCase helper names on
    `C*Node` wrappers and per-enemy data records; `CBoss00Node.stepBeam` is
    inlined in Grow/Retract because AS rejects `&inout` for a non-handle
    value type such as `CEasing` (and `&out` needs an unavailable opAssign),
    and `MiniBoss00Mine_Drop` uses `pow` for JS `Math.exp` because the math
    addon lacks `exp`; zero-frame-time guards are documented at their sites.
    The fade utilities (`NSpriteUtils::ColorTo`/`AlphaTo`,
    `NVisualUtils::ColorTo`, and `ScreenFade`) are coroutine forms of the JS
    script objects that step/order values like JS and set the final value
    before returning without an extra suspend. `Hold` remains for the startup
    delay; the menu `Control_Fast_*` scripts use a frame-exact 80 ms wait so
    they finish on the same frame as JS.
    It transforms menus, then cameras, then strategies,
    and draws the world,
    the wrap-around pass (`_buildings_`, `_forground_`, and the active
    train; enemies in a wider band), the player, the radar strip
    (design-space top of the screen, fixed `radarCamera1` then
    `radarCamera2`), the upper HUD, then the menus. It reopens the pause menu on `EVENT_WINDOW_FOCUS_LOST`, opens
    the game over menu when the player dies or every building has finished
    falling (`Building_Die` marks the building `toBeDeleted`, destroys its
    node, and dispatches `EGE_BUILDING_DESTROYED`; the state scans the
    building nodes through `Run_AllBuildingsToBeDeleted()` and opens the menu
    when all are marked), and restarts from it through `runRestartFade`: a
    500 ms fade out with fade type `ESE_GAME_RELOAD`, `restartGame()` stops the
    run sounds, re-primes `player_thrust` paused, resets the music channel,
    clears the `(run)` AI state/groups through `scriptCleanupCallback`, and
    deletes and reloads the five level strategies in JS `-reloadrun-` order
    (`enemy`, `enemy_shot`, `buildings`, `player_ship`, `train`); it then
    activates the buildings and player strategy nodes for the active lists,
    initializes the player ship and misc state, sorts strategies, resets the
    cameras, movement/easings, HUD, rewards, and last device; `runRestartFade`
    then closes the game over menu and opens the game start menu, followed by
    a 500 ms fade in with `ESE_GAME_RELOAD`. `setupRewards()` reads both menu selections
    and calls `setBattleTime(battleTimeIndex)`, which sets the train node's
    frame directly even while inactive, as in JS; the slow-heal timer is
    enabled only when that reward is picked. The port runs that reset inline
    in the fade coroutine rather than on the fade-out complete event (a
    `PORT` note in the handler); the fade events still carry the JS fade
    type. Only the first `restart_game` menu action event
    (`NMenuEvent::ACTION_EVENT`, matched with `CalcCRC16( "restart_game" )`) is
    accepted (`mRestartPicked`, reset when the game over menu opens). Opening
    a menu drops `mShootHeld`/shield state and pauses timers/looping sounds;
    music crossfades to ambient only if music is enabled and ambient is paused,
    and back only when a gameplay menu (game_start/pause/settings/key_bindings)
    closes. `ActionMgr.resetLastUsedDevice()` runs on init, restart, and game
    over show. Clouds are initialized once with `initClouds()` on the initial load and
    kept across restarts (`releaseLevelHandles()` doesn't clear
    `mClouds`/`mCloudSpeed`; `destroy()` does), using JS's discrete `RandInt`
    values; train off-screen positions use `Settings.getDeviceSizeHalf().w`.
    The camera easing brakes as it nears 400 px
    from the screen center, like the JavaScript game, so the ship stops
    without overshoot, and the ship stays 90 px from the screen sides (60 px
    while the boss screen is locked). The vertical edge stop resets the Y
    easing at once. Boost and shield buttons use JS `EAP_UP`/`EAP_DOWN`/
    `EAP_IDLE` states; their bars recharge while the button is up, hide at
    full, and shield recharge waits for `EAP_UP`; unlimited boost stays full
    and hides on release. The port-only developer switch `CRunState::mGodMode`
    (false by default, OQ6) makes the player take no damage and have unlimited
    boost. The
    developer-only `device.cursor` settings from
    `data/settings/settings.json` are applied by `MenuMgr.update()`: the engine
    hides the cursor during gameplay when `hideDuringGamePlay` is true, keeps
    it hidden in menus while the last input device is a gamepad, and locks it
    to the window while windowed and hidden when `lockToWindow` is true. If the
    platform can't lock the cursor to the window, hiding happens only in full
    screen.
- The load thread must only load what the main thread doesn't read while
  it runs: object data, textures, lights, script groups, menus, and
  strategies it doesn't activate. Sound loads on the main thread because
  `CSoundMgr::update()` walks the sound groups every frame. `CScriptMgr`
  serializes script execution with script builds and menu init, so
  `main()` and the startup state keep running while the load thread
  builds scripts; the main thread can also `Spawn()` and prepare scripts.
  Until the load completes it must not activate, deactivate, or delete
  strategies or touch objects and managers the load thread is loading.
- Menus load and init on the thread. Init prepares the controls' scripts.
  A `prepareOnInit` script with `forceUpdate` runs on the load thread, so
  it must not play sounds or touch other main-thread state.
  `data/objects/2d/menu/` holds the menu list table, tree files, `.menu`
  and `.ctrl` files, and `menu_action.json`. `main_menu.cfg` has three
  trees: `pause_tree` (pause, settings, key bindings, confirmation),
  `game_start_tree`, and `game_over_tree`. `game_start.menu`,
  `game_over.menu`, and `confirmation.menu` are modal (`<menu type="modal">`):
  while the active menu is idle it ignores the user's Escape, Toggle, and Back
  actions, while a control's own Back/Close action still runs (the menu stays
  active during its action). The `(menu)` script group holds `defs.as`,
  `uidefs.as`, `menu.as`, `menusettings.as`, `confirmbtn.as`, and the settings
  and key binding control scripts; `uidefs.as` is also in `(main)` for
  `NMenuEvent::ACTION_EVENT` in `CRunState`.
  Menu script behavior follows JS: `Menu_TransIn` fades 0 to 1 and
  `Menu_TransOut` keeps the menu visible, fades from its current alpha to 0,
  and dispatches `TRANS_OUT END` on completion; `Menu_Show`/`Menu_Hide` finish
  at once; control active/selected color tweens and the 80 ms fast-selected
  scripts step like JS (`Control_Fast_Face_Selected_Exe_Act` included). The
  game-over Ok button is `action_event`/`restart_game`, and `CRunState` handles
  `NMenuEvent::ACTION_EVENT` by `CalcCRC16`. `ConfirmBtn_execute` sets the
  confirmation Yes action to `script_execute`/`keybindReset` for
  `Key_Binding_reset_btn` (port exit buttons use `quit_game`) and the Yes
  button loads the custom `keybindReset="Control_OnKeybindReset"` script;
  that resets/saves bindings, re-inits the key-binding rows, and dispatches
  `BACK_ACTION`. Key-binding capture ignores keyboard Enter and Escape,
  `key_binding_button_label.ctrl` has the `changed` script, and
  `KeyBindBtn_bindButtonPress` prepares it for updated and unbound labels;
  `KeyBindBtn_init` only disables nonconfigurable device labels. The desktop
  fullscreen checkbox/Apply controls are the port's fullscreen UI (OQ3), so
  the JS `fullscreen_toggle` key-binding row and action are intentionally
  omitted from `key_binding_scroll_box.ctrl` and `controllerMapping.json`.
  The settings dead-zone slider uses JS `DeadZoneSlider_InitStatus`/`execute`
  names and saves immediately (engine Settings stores the 0-70 percent integer
  instead of JS's 0-1 fraction, and the label uses printf `%d%%`); the port's
  resolution/fullscreen/apply controls remain for resolution/fullscreen, while
  sound check boxes keep the engine `SoundMgr` enable/type calls around the JS
  control-state and music order. The key binding scroll box rows must match
  the `playerVisible` actions in `controllerMapping.json`. Player choices go
  in the save file `data/settings/usersettings.json`, never in
  `settings.json`.
- **`data/`** — Runtime assets: `objects/`, `settings/`,
  `sound/`, `textures/`.
- The game has no physics scene. A state that uses physics loads its
  world group, steps it before its strategy updates, and creates its
  physics sprites after the world loads.

## Strategy and Menu Usage
- The game's sprites are defined in XML under `data/objects/strategy/`.
  `strategyListTable.json` maps a strategy to its `.strategy` templates and
  `loaderListTable.json` maps a load group to `.loader` files.
  `state/startup.loader` (loaded by file on the main thread, and the only
  loader that activates) builds `_startup_`. The `-run-` group's loader
  files, loaded on the load thread by `loadRunAssets()`, build the level's
  strategies in JavaScript strategy order as closely as the bundled loader
  allows: `run.loader` holds the non-reloaded strategies (background,
  buildings back and front, foreground, lower HUD, upper HUD, in JavaScript
  relative order), followed by the per-strategy loaders for buildings,
  enemy, enemy shots, player ship, and train. The `-reloadrun-` group lists
  the five level strategies that a restart deletes and reloads in JavaScript
  order (enemy, enemy shot, buildings, player ship, train). A loader on the
  load thread must not use `activate="true"`.
- Engine-required strategy XML differences: `enemy.strategy` omits the
  JavaScript `ai="true"` script option (the engine script table has no AI
  option; each AI script is a normal script function that creates its tree
  through `AIMgr`), and `enemy.strategy`/`playerShip.strategy` mark the
  `explode` scripts `forceUpdate="true"` so their setup runs when prepared,
  as JavaScript constructors do. `playerShip.strategy` and
  `upper_hud.strategy` use `<filePath>` progress-bar control files
  (`shieldbar.ctrl`, `boostbar.ctrl`, `healthbar.ctrl`,
  `runprogressbar.ctrl`) instead of JavaScript's inline sprite lists and
  stencil masks. AI XML trees load in `CRunState.init()` through
  `Run_RegisterAndLoadAI` on the main thread before strategies activate,
  since the startup load thread and startup load count (OQ8) can't load
  them before the strategy loader as JavaScript does.
- The `(run)` script group holds the level's sprite and AI scripts. A
  sprite script that shouldn't act during the update that activates its
  node behind a menu `Suspend()`s once first.

## Port Scope and Retained Decisions
- Touch/mobile parity is excluded per OQ2: no touch callbacks/fields,
  `TOUCH_*` constants, mobile menus/counts, `LeftHandedCheckBox`, or mobile
  settings branches.
- Port-added desktop pause/game-over/settings controls and scripts remain per
  OQ3 (resolution, fullscreen, apply, exit buttons, confirmation flow); the
  JavaScript `fullscreen_toggle` key-binding row/action is intentionally
  omitted in favor of the desktop fullscreen checkbox.
- `CRunState::mGodMode` stays mutable and defaults false per OQ6.
- The fixed `gBuildingTypeOrder`/`gBuildingYOffset` table depends on the
  fixed `buildings.loader` order per OQ7; don't reorder buildings.
- Startup keeps `LOAD_FILE_COUNT = 184` and the 250 ms black hold before the
  500 ms fade in per OQ8.
- Other retained engine adaptations in this port: AngelScript coroutines
  for JavaScript script objects, destroy instead of node pooling,
  cross-group helpers through `ScriptMgr`/`scriptCleanupCallback`, engine
  `SoundMgr` calls for sound switches and playlists, `filePath` progress-bar
  controls, bundled non-reloaded `run.loader` strategies, startup load-thread
  loading, main-thread AI tree loading, and the documented menu/fade/slider
  timing conventions.

## Build
- CMake ≥ 3.25, C++26, Linux (X11 + Wayland) and Windows.
- Vulkan 1.3 headers, loader, and `glslc` (on Windows, the Vulkan SDK).
  The build compiles `data/shaders/` to `.spv` files, which are build
  outputs and ignored by git.
  `sprite2d.vert` and `sprite2d.frag` draw all 2D.
- Debug: `mkdir build && cd build && cmake -DCMAKE_BUILD_TYPE=Debug .. && make`
- Release: `mkdir release && cd release && cmake -DCMAKE_BUILD_TYPE=Release .. && make`
- Raspberry Pi 5: configure `build`/`release` with `-DVULKAN_PI5=ON` (the
  CMake Debug/Release (Raspberry Pi) tasks do this and reuse the `build` and
  `release` folders). This builds the separate single-texture Vulkan
  device/renderer in `../library/vulkan/pi5/` and the separate shader set in
  `data/shaders/pi5/`, instead of the desktop bindless renderer and shaders.
  Desktop Linux/Windows builds configure without the option and never
  compile the Pi 5 files or shaders.
- Scripts are read at startup, so script changes need no rebuild.
- Windows smoke test on Linux: cross-build with MinGW-w64 through
  `mingw-w64.cmake`, which makes the `vulkan-1` import library and
  copies the system Vulkan headers, then run the `.exe` under Steam's
  Proton, whose Wine passes Vulkan to the host driver. From `scriptInvaders/`:

  ```bash
  cmake -S . -B mingw -DCMAKE_TOOLCHAIN_FILE=mingw-w64.cmake -DCMAKE_BUILD_TYPE=Debug
  cmake --build mingw
  WINEPREFIX=$HOME/.local/share/wineprefixes/scriptinvaders WINEPATH='Z:\usr\x86_64-w64-mingw32\bin' \
      "$HOME/.steam/steam/steamapps/common/Proton - Experimental/files/bin/wine" \
      mingw/source/scriptInvaders.exe
  ```

  `WINEPATH` finds MinGW's runtime DLLs. Wine isn't Windows: Howard still
  builds with MSVC and tests on Windows. Check validation in the Linux
  build; it isn't confirmed to run under Wine. GCC ignores
  `#pragma comment(lib, ...)`, so list every Windows library in
  `source/CMakeLists.txt`.

## Engine Integration
- `CGame` initializes `CSoundMgr` in `Create()` and calls its `cleanup()`
  in `~CGame()`.
- The load thread loads `data/settings/controllerMapping.json` into
  `CActionMgr`. `CStartUpState` turns actions off with
  `ActionMgr.enableAction(false)` until the load completes, because
  `CActionMgr::handleEvent()` runs on the main thread for every event and
  only reads the bindings while actions are on.
- Runtime sound data lives in `data/sound/`. The startup state loads the
  sound list table and the `(menu)`, `(music)`, and `(run)` sound groups
  when the load thread is done.
- `CGame` calls `CGamepadMgr::init( "data/settings/gamecontrollerdb.txt" )`
  after the window is created, `poll()` in `PollEvents()`, `setFocus()` on
  window focus loss and gain, and `cleanup()` in `~CGame()`.
- Load a sound group before any group whose playlists use its sounds (for
  example `(music)` and `(menu)` before a level group), and free them in
  the reverse order; `freeGroup()` throws otherwise.
- `data/settings/settings.json` `<sound><channels>` sets the mixer channels per
  sound type. Ambient is 0 (unused); dialog has 4 for the health character's
  sounds. Raise a count before adding sounds of that type.
