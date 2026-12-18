# Script Game Template Plan

Goal: make `scriptGameTemplate` a game written entirely in AngelScript
that does exactly what `gameTemplate` does: the startup screen with its
fade in, loading bar, and load thread, then the run state behind the
pause menu with its fades. It tests the script-only game support
(`../gameTemplate/scripted_game_plan.md`). The C++ shrinks to a host
that starts the engine, registers the bindings, polls the window, and
runs the script's `main()`.

The reference is the SDL2 engine's
`~/Development/SDL2-Vulkan-Game-Engine/scriptGameTemplate/`: its C++
host (`source/game/`) and its scripts (`data/scripts/source/game/` and
`state/`). Script names follow it where this engine has the call. Its
SDL, command buffer, and title or level states are left out; this
template keeps `gameTemplate`'s two states.

## What stays in C++

The plan's decision that window polling stays at game level holds, and
so does all per-event work that must run once per event in order:

| C++ host does | Why |
|---|---|
| Settings, cameras, sound, thread pool, window, gamepads, Vulkan setup and shutdown | Must exist before any script runs, and shut down after the last one |
| `CScriptMgr::init()` and every `Register()` at startup | The script engine needs them before it builds `(main)` |
| `PollEvents()` bound for script: window events, gamepad poll, `clearQueue()`, then per event: resize kept for after the loop, focus (`pauseAll`/`resumeAll`, `setFocus`), `CActionMgr::handleEvent()`, `CMenuMgr::handleEvent()` | Menus and actions see each event in order, as now. `MenuMgr.handleEvent` isn't bound, and script needn't call it |
| `CSoundMgr::update()` once per frame inside `PollEvents()` | Not bound; it's frame upkeep like the gamepad poll |
| The game loop: run spawned scripts, then `main()`'s own context, until `main()` returns (the quit flag) | Runs `main()` one `Suspend()` per frame, as in SDL2, and ends with it |
| `~CGame()`: `waitForThreads()`, then the existing teardown order | Threads load into the managers being freed |

## What moves to script

- `main.as` and `game.as`: `CGame` with `init()`, `gameLoop()`
  (state change, `PollEvents()`, events, `HighResTimer.calcElapsedTime`,
  `update()`, `Suspend()`, `transform()`, `Device.render()`,
  `StatCounter.incCycle()` in debug), and `destroy()`. A quit event
  ends the loop and hides the window.
- `igamestate.as`: the state interface (`init`, `destroy`,
  `handleEvent`, `update`, `transform`, `doStateChange`). No
  `CStateMessage` or common state: there is one state change.
- `startupstate.as`: `CStartUpState` and its `LoadStartUpAssets()`
  thread function, ported line for line from `startupstate.cpp`:
  load `(startup)` and the list tables, `StrategyLoader.load` the
  startup screen, find the loading bar control, turn actions off, spawn
  `State_StartUpFadeIn`; on fade in complete, `SpawnByThread` the load;
  on thread load complete, load the sounds, turn actions on, spawn
  `State_FadeOut`; on fade out complete, change state. The bar is set
  each frame from the load count.
- `runstate.as`: `CRunState`, from `runstate.cpp`: activate `_run_`,
  one strategy update, open `pause_tree`, fade in; strategies update
  only while no menu is active; focus loss reopens the pause menu.
  `Device.render()` already draws strategies, then menus.
- Script layout: a `(main)` group (main, game, state defs, the two
  states, plus the existing `state.as` fades and shared utilities).
  The `(state)` group goes away, since `(main)` holds the fades.
  `(menu)` and `(run)` stay and load on the thread. The SDL2 layout
  (`data/scripts/`) is not copied; scripts stay in
  `data/objects/scripts/`.
- The C++ `source/state/` folder is deleted.

## Library gaps

One small binding: `GetLoadCount()` for the loading bar
(`NGenFunc::GetLoadCount()`), in `scriptglobals.cpp`.
`ActionMgr.enableAction()` is already bound.

`MenuMgr.handleEvent` and `SoundMgr.update` stay unbound; the host does
them (see above).

## Phase 1: C++ host and the game loop in script

- Add the library binding above and update `library/AGENTS.md`.
- Rewrite `CGame` as the host; `main.cpp` runs the script loop until
  the quit flag is set. Call
  `CActionMgr::enableEventQueue()` at startup.
- The host names the script list table, the `(main)` group, and `main`
  in code; `CSettings` has no script entry, and adding one isn't needed.
- Script `CGame` and a stub state that shows a black screen and quits
  on window close.
- Test: builds; the window opens, runs, and closes cleanly, also when
  closed during a fade, with no
  validation errors. `gameTemplate` still builds and runs. Howard
  reviews and commits.

## Phase 2: Startup state in script

- Port `CStartUpState` and the load thread. Errors on the thread come
  back through `CScriptMgr::update()`.
- Test: the logo fades in, the bar fills to the logged file count, the
  sounds load, and the screen fades out. A broken XML file on the load
  thread shows the error. Howard reviews and commits.

## Phase 3: Run state in script

- Port `CRunState` and delete `source/state/`.
- Test: the run state starts behind the pause menu and fades in; menus,
  settings, key binding, gamepad, focus loss, resize, and exit work as
  in `gameTemplate`. Howard reviews and commits.

## Phase 4: Docs

- Rewrite `scriptGameTemplate/AGENTS.md` for the script game, and
  update the roadmap (script-only template done).
- Howard tests the Windows build.

## Decisions

- The host handles every event in C++ before script polls it; script
  only reacts. This keeps menu and action behavior identical to
  `gameTemplate`.
- All bindings register at startup instead of half on the load thread,
  as in SDL2, since `main()` itself needs most of them.
- Two states only, matching `gameTemplate`, not SDL2's title and level
  states.
- The loop ends when the script's `main()` (in `main.as`) returns,
  and the C++ `main()` then shuts down as now. `CScriptMgr::update()` returns
  true while any spawned context runs, so it can't be the loop test.
  The host runs `main()` in its own context list
  (`CScriptMgr::prepare( group, "main", contextVec )`) and updates it
  with `CScriptMgr::update( contextVec )` after the spawned scripts'
  `update()`; when that list empties, the quit flag is set and the
  loop stops, even with a fade still running. No binding is needed.
- At shutdown, script frees only what its states loaded;
  `~CGame()` clears the strategies, menus, and worlds as now.
- `LOAD_FILE_COUNT` becomes a script constant, updated to the new
  logged count, since `(main)` builds before the counted load.
- This plan stays in `scriptGameTemplate/`.
