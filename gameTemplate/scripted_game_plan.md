# Fully Scripted Game Development (AngelScript) Plan

Goal: add the script bindings and library support that are still missing,
so a game in another project can be written entirely in script. All work
is in `library/`. Nothing about setting up a script game (a loop, states,
startup code) is added here; that belongs to the project that uses it.

The reference is the Vulkan engine's `gameTemplate` and the library it
uses (`~/Development/SDL2-Vulkan-Game-Engine/library/script/`). Names
match it where it has the call. Calls that depend on SDL, command
buffers, or other systems this engine removed are left out.

## What's missing

Compared with the reference library's bindings, this library has none of
these, and a script-only game needs each one:

| Area | Missing calls |
|---|---|
| Object data | `ObjectDataMgr`: `loadListTable`, `loadGroup`, `loadGroupLst`, `freeGroup`, `freeGroupLst` (this engine's `Lst` names, as on `StrategyMgr`) |
| Fonts | `FontMgr.load` |
| Scripts | `ScriptMgr`: `loadListTable`, `loadGroup`, `freeGroup`, `setMaxPoolPercentage` (`clear` isn't bound: it releases the running context) |
| Cameras | `CCamera` (position, rotation, scale, `toOrthoCoord`, `toScreenCoord`, `transform`), `CameraMgr` (`getDefault`, `get`, trans list, `transform`, `rebuildProjectionMatrix`) |
| Lights | `LightMgr`: `loadListTable`, `loadGroup`, `freeGroup` (this engine only) |
| Strategies | `StrategyMgr`: `loadListTable`, `update`, `transform`, `clear`; `StrategyLoader` (`loadListTable`, `loadGroup`, `load`), standing in for Vulkan's `loadStrategy` |
| Menus | `MenuMgr`: `loadListTable`, `loadMenuAction`, `loadGroup`, `initGroup`, `freeGroup`, `update`, `transform` |
| Input | `ActionMgr.loadFromFile`; the event queue: `clearQueue`, `CEvent`, `pollEvent`, `isQueueEmpty`, `getActionId`, `wasAction`, `wasActionEvent`, `wasGameEvent`, `wasKeyboardEvent`, `wasMouseBtnEvent`, `wasGamepadBtnEvent`, `wasEvent`, `getMouseAbsolutePos`, `resetLastUsedDevice` |
| Frame | `HighResTimer.calcElapsedTime`; `StatCounter.incCycle`; `Device.render()` |
| Threads | `SpawnByThread` |
| Add-ons | AngelScript dictionary and math add-ons |

## Phase 1: Loading bindings

- Bind `ObjectDataMgr`, `FontMgr`, `ScriptMgr`, `LightMgr`,
  `StrategyMgr.loadListTable`, `StrategyLoader`, `MenuMgr.loadListTable`,
  `loadMenuAction`, `loadGroup`, `freeGroup`, and `ActionMgr.loadFromFile`.
- New files follow the existing pattern (`scriptobjectdatamanager.cpp`,
  `scriptfontmanager.cpp`, `scriptscriptmanager.cpp`,
  `scriptlightmanager.cpp`), each with a `Register()`.
- `ScriptMgr.clear()` isn't bound, since it releases every context,
  including the one running the script. Freeing a group from its own
  code is safe: AngelScript keeps a discarded module alive while a
  context uses it.
- Update the AngelScript section of `library/AGENTS.md`.
- Test: the library builds and `gameTemplate` runs unchanged. Howard
  reviews and commits.

## Phase 2: Cameras and per-frame calls

- `scriptcamera.cpp` binds `CCamera` and the `CameraMgr` global. The
  game's C++ loads the cameras. Camera handles are
  references to managed cameras, never copies, so projection rebuilds
  stay visible. `CameraMgr.clear()` isn't bound, since strategies and
  scripts keep camera references.
- Bind `StrategyMgr.update`, `transform`, `clear`, and `MenuMgr.update`,
  `transform`, plus `Device.render()`, as in Vulkan: it begins the frame
  (`CVulkanRender::beginFrame()`), renders the active strategies and then
  the menus, and ends the frame.
- Bind `HighResTimer.calcElapsedTime`; `scriptstatcounter.cpp` binds
  `StatCounter.incCycle()`.
- The three `StrategyMgr` calls and `Device.render()` throw during a
  strategy pass (`CStrategyMgr::isInPass()`), since a script there would
  re-enter or free the active list.
- Update `library/AGENTS.md`.
- Test: the library builds and `gameTemplate` runs unchanged. Howard
  reviews and commits.

## Phase 3: Events from script

- `CActionMgr::handleEvent()` also keeps each event, with the actions it
  hit, in a queue that fills only after the game's C++ calls
  `enableEventQueue()`, so `gameTemplate`, which never clears it, doesn't
  grow it. The game's own `PollEvents()` (game level, not in the
  library) calls `clearQueue()` before polling, as Vulkan's does.
- Bind a `CEvent` value type with this engine's event data (type, game
  event code, key, mouse button and position, wheel, gamepad button and
  axis, resize), whose getters throw on another event type, the
  `EEventType` and `EActionPress` enums, and on `ActionMgr`: `pollEvent`,
  `isQueueEmpty`, `clearQueue`, `getActionId`, `wasAction` on a polled
  event, the frame-wide `wasActionEvent`, `wasEvent`, `wasGameEvent`,
  `wasKeyboardEvent`, `wasMouseBtnEvent`, `wasGamepadBtnEvent`, and
  `getMouseAbsolutePos`, `getMouseRelativePos`, `resetLastUsedDevice`.
  Actions are tested by ID, as in C++, instead of Vulkan's name.
- The queue keeps its capacity between frames, so a frame allocates
  nothing once it has grown.
- Update `library/AGENTS.md`.
- Test: the library builds and `gameTemplate` runs unchanged, with
  input and menus working as before. Howard reviews and commits.

## Phase 4: Load thread and add-ons

- `SpawnByThread( func, group )` runs a script function on a new thread
  and posts its error to the main thread, as the startup load does. It
  makes its own context instead of taking one from `CScriptMgr`'s pool,
  which has no lock, and frees it when the thread ends. The function is
  found on the main thread, `CScriptMgr::update()` rethrows an error or
  a `Suspend()` there, and `cleanup()` joins threads still running.
- Build the dictionary and math add-ons into `angelscript_addons` (in
  the game template's CMake, which builds that target); a script game
  registers them. `UniformRandomInt` and `UniformRandomFloat` aren't
  ported: nothing uses them, and `RandInt` and `RandFloat` cover them.
- Update `library/AGENTS.md` and the roadmap, noting that the
  scriptGameTemplate comes next.
- Test: the library builds and `gameTemplate` runs unchanged. Howard
  reviews and commits.

## Testing

These phases add library calls only. Each phase is tested by building
the library and running `gameTemplate`, which must work unchanged. The new
calls are tested afterward in a separate scriptGameTemplate, which runs a
game written entirely in script.

## Decisions

- `Device.render()` is one call, as in Vulkan.
- `SpawnByThread` is ported.
- Window polling (`PollEvents()`) stays at game level.

## Suggestions

- Keep each binding a thin call into the existing manager, with no new
  manager behavior except the event queue and `SpawnByThread`.
- Until scriptGameTemplate exists, nothing runs the new calls, so a short
  check list of each call's expected result in each phase's review would
  make the later testing faster.
