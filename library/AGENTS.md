# Vulkan Game Engine Library

## Rules for Development

These rules come first and apply to all work in the library and in every
project that uses it. Follow them before any other guidance.

- **Never commit.** Leave all changes uncommitted. Only Howard commits.
- **Never delete without asking.** Ask Howard before deleting any file,
  folder, or section, and name exactly what will go.
- **Never install software without asking.** Never install, update, or
  remove software on Howard's computer (system packages, toolchains,
  libraries, or tools, with or without sudo) until he says yes. When a task
  needs software that isn't installed, stop and ask.
- **Ask before implementing.** Before implementing anything, asks first
  to develop a plan. Never start implementing
  on your own.
- **Plans:** a plan has phases, suggestions, and open questions. Write it to
  a Markdown (`.md`) file, with a summary in plain language in a `.txt`
  file. Put both in the root of the workspace unless another place is named. 
  Do not place in `library/` or the root of the repo.
- **Phases:** each phase ends with testing and Howard's code review. He
  commits the phase before work on the next one starts. A phase can't be
  only doc updates; fold doc work into the phase whose changes it
  describes.

## Workspace Overview
This directory is the shared C++26 engine library for the other workspaces.
It renders with Vulkan 1.3 and no other graphics API.

Every rule in this file also applies to any workspace that uses this library,
including work done only in that workspace's own files.

## Reference Engines
Consult these engines for design and implementation patterns, using best
judgment when adapting them to this engine:

- `~/Development/javajcript-webgl-game-engine/gameTemplate/`
- `~/Development/Vulkan-Game-Engine/gameTemplate/`
- `~/Development/SDL/`

The JavaScript/WebGL engine shares essentially the same architecture and
patterns in a different language/API.

Only develop this workspace (includes `library/`). The reference
engines are read-only: never edit their code or data, even where this engine
deliberately differs from them.

## Architecture

- `2d/` and `3d/` contain visual components for the rendering pipelines.
- `vulkan/` contains the Vulkan device (instance, GPU, queue, memory,
  swapchain, attachments, frames in flight) and the renderer (pipelines,
  textures, meshes, 2D and 3D draws, lights). See Vulkan below.
- `common/` contains shared math, geometry, camera, lighting, and render types.
- `sprite/`, `node/`, and `objectdata/` implement scene composition and reusable
  object creation data.
- `managers/` contains singleton-style resource managers.
- `ai/` contains the reusable AI behavior-tree system: the XML node data and
  tree loading, the AI manager (clock, groups, instances, debug tracing), and
  the generic nodes (composites, decorators, wait, script leaves and
  conditions). `script/scriptai.cpp` binds it; game script classes supply the
  head, leaf, condition, and group behaviors.
- `gui/` contains the GUI controls and the menu system (`CMenuMgr`, menu
  trees, menus). See GUI below.
- `collision/` contains the sprites' 2D collision component. See Collision
  below.
- `physics/` contains Box2D 2D physics: worlds, the world manager, and the
  sprites' physics component. See Physics below.
- `system/` contains platform windows, devices, gamepads, and events.
- `sound/` contains the custom audio engine, codecs, and platform backends.
- `script/` contains the AngelScript manager and the script bindings.
- `utilities/` contains settings, timing, threading, XML/JSON, and helper code.

## AngelScript

- AngelScript 2.39.0 lives unmodified in `../angelscript/`. The game
  template's CMake builds it with upstream's CMake file plus an
  `angelscript_addons` target (`scriptstdstring`, `scriptstdstring_utils`,
  `scriptarray`, `scriptdictionary`, `scriptmath`), compiled with `-fno-strict-aliasing` as AngelScript
  requires. The library links `angelscript_addons`.
- Scripts add behavior to game objects such as GUI controls, menus, and
  sprites, like the Vulkan engine's `data/scripts/applybtn.as`.
  Games may also be written entirely in script: the loading, per-frame,
  camera, and event queue bindings below, `SpawnByThread`, and the
  dictionary and math add-ons (a script game registers them with
  `RegisterScriptDictionary` and `RegisterScriptMath`) give a game's
  scripts its loop, states, and loading.
- The game's startup state calls `CScriptMgr::init()` and registers what
  its fade scripts use: `RegisterStdString`, globals, color, visual, the
  high resolution timer, and easing. Its load thread then registers
  `RegisterScriptArray`, `RegisterStdStringUtils`, and the remaining
  `NScript*::Register()` calls in dependency order: value types (size,
  point, bitmask), timer, settings, device, action manager, sound, sprite,
  then uiControl, CMenu, CMenuMgr, the strategy bindings, and the
  collision bindings (`NScriptCollision`), then the physics bindings
  (`NScriptPhysics`). The game frees its state and calls
  `CStrategyMgr::clear()`, `CMenuMgr::clear()`, and
  `CPhysicsWorldMgr2D::clear()` before `CScriptMgr::cleanup()` so sprites
  recycle their contexts first and worlds release their contact scripts.
- Script-visible names match the Vulkan engine. Never port anything that
  depends on SDL3, boost, or another system this engine removed.
- Scripts run on the main thread, with two exceptions. Menus init on the
  load thread, so a menu control's `prepareOnInit` + `forceUpdate` script
  runs there and must not play sounds or touch other main-thread state.
  `SpawnByThread( func, group = '' )` (`CScriptMgr::spawnByThread()`)
  runs a function to its end on a new thread, on its own context, since
  the context pool isn't thread safe; the function is found on the main
  thread, without a group in the caller's module. Its error, or a
  `Suspend()`, is kept with the call stack and rethrown by the next
  `CScriptMgr::update()` on the main thread. A game that uses it calls
  `CScriptMgr::waitForThreads()` first when it shuts down, before freeing
  the managers a thread loads into; `cleanup()` also joins any still
  running. It's for loading.
  There is no bytecode cache. Script groups may be built on the load
  thread, before any object whose script list names them. `CScriptMgr`
  separates script execution from engine changes: each script update
  slice (and a load thread's menu init script) holds a shared engine
  lock, while a module build or `freeGroup()` holds it exclusively, so a
  build waits for the running slice and briefly stops the next main
  frame. A `spawnByThread()` function's own `Execute()` runs outside
  that lock, so its C++ binding calls keep alternating with the main
  thread's frames and the loading screen keeps animating; its function
  and context maps have their own mutex. The main thread can keep
  running scripts, `Spawn()`, and prepare scripts meanwhile, but must
  still not use objects or managers the load thread is loading until it
  finishes.
- Objects get scripts from a `<scriptList>` of `<script key="Function"/>`
  lines with optional `group`, `prepareOnInit`, and `forceUpdate`.
  `CScriptTable` resolves each function pointer once at load and throws on
  bad data. Keys the owner passes as fixed keys take the index of their
  position, so a control can prepare a state's script by index with no
  string or map lookup; other keys follow in file order and can be prepared
  by key, such as a control's `keybindReset` script or a sprite's `changed`
  script. All script code lives in `CObject`, as in Vulkan: it owns the
  table and a `CScriptComponent`, prepares a script by index or key (passing
  itself, plus the type and code for an event), and `CObject::update()` runs
  them. `CSprite`, `CUIControl`, and `CMenu` inherit it; a script receives
  the object as its first argument, typed as the script class (`CSprite &`,
  `uiControl &`, `CMenu &`, or `CObject &` for an object node).
- `scriptstrategy.cpp` binds object behavior only: `CNode` (`getSprite`,
  `getObject`, `getControl`, `getType` with the `ENodeType` enum, `getId`,
  `getParent`, `findChild`), `getNode()` on `CSprite` and `CObject`,
  `CStrategy` (`create`, `destroy`, `activateNode`, `deactivateNode`,
  `getNode`, `setCamera`, `clear`, `sortActive`, and the `CObject`
  transforms), and the
  `StrategyMgr` global (`getStrategy`, `activateStrategy`,
  `deactivateStrategy`, `deleteStrategy`, their `array<string>` forms
  `activateStrategyLst`, `deactivateStrategyLst`, `deleteStrategyLst`,
  and `sort`).
  Calls that can find nothing return a handle that may be null; a bad name
  throws. `getStrategy` and `activateStrategy` return `CStrategy@`.
  A `prepareOnInit` + `forceUpdate` script on a node loaded on the load
  thread must not activate strategies.
- Loading bindings, for games written only in script: `ObjectDataMgr`
  (`loadListTableFromXML`/`loadListTableFromJSON`, `loadGroup`, `freeGroup`,
  and the `array<string>` forms `loadGroupLst`, `freeGroupLst`), `LightMgr`
  (`loadListTableFromXML`/`loadListTableFromJSON`, `loadGroup`, `freeGroup`),
  `FontMgr.loadFromXML`/`loadFromJSON`, `ScriptMgr`
  (`loadListTableFromXML`/`loadListTableFromJSON`, `loadGroup`, `freeGroup`,
  `setMaxPoolPercentage`, and `call`/`callBool( group, funcName, int arg = 0 )`
  (a nonzero arg is passed to the function as its int argument; 0 means the
  function takes none), which run another group's function synchronously on
  a pooled context; the function must not `Suspend()`, and a missing group
  or function, suspend, or script error throws),
  `StrategyMgr.loadListTableFromXML`/`loadListTableFromJSON`, the
  `StrategyLoader` global
  (`loadListTableFromXML`/`loadListTableFromJSON`, `loadGroup`, `load`),
  `MenuMgr` (`loadListTableFromXML`/`loadListTableFromJSON`,
  `loadMenuActionFromXML`/`loadMenuActionFromJSON`, `loadGroup( group, doInit = true )`, `initGroup`,
  `freeGroup`), and `ActionMgr.loadFromJSON`. Each is a thin call into its
  manager, so bad data throws as in C++. `ScriptMgr.clear()` isn't bound:
  it releases every context, including the running one. Register
  `NScriptObjectDataManager`, `NScriptLightManager`, `NScriptFontManager`,
  and `NScriptScriptManager` after the script array; the strategy, menu,
  and action calls register with their types.
- Per-frame bindings, for games written only in script:
  `StrategyMgr.update`, `transform`, `clear`; `MenuMgr.update`,
  `transform`; `Device.render()`, which begins the frame, renders the
  active strategies and then the menus, and ends it, as Vulkan's does;
  `HighResTimer.calcElapsedTime`; and `StatCounter.incCycle()`. A game whose C++ loop does these must not
  call them from script too. The three `StrategyMgr` calls and
  `Device.render()` throw during a strategy pass
  (`CStrategyMgr::isInPass()`), where a script would re-enter or free the
  active list.
- `NScriptCamera` binds `CCamera` (the `CObject` visibility and transform
  calls, `toOrthoCoord`, `toScreenCoord`, `inView`, `inViewX`, `inViewY`,
  `inViewWrapped`, `getProjSize`, `reset`, `transform`) as references to
  the manager's cameras, and the `CameraMgr` global (`getDefault`,
  `get`, `addToTransList`, `removeFromTransList`, `clearTransList`,
  `transform`, `rebuildProjectionMatrix`, `reset`). It also adds
  `CStrategy::render(const CCamera &)` and `getCamera()`, so register it
  after `CPoint` and `NScriptStrategy`; register `NScriptStatCounter` with
  it. `CameraMgr.clear()` isn't bound: strategies and scripts keep camera
  references.
- Event queue, for games written only in script: once the game's C++
  calls `CActionMgr::enableEventQueue()` (off by default, so a game that
  never clears it doesn't grow it), `handleEvent()` also keeps each
  event with the actions it hit, and the game's own `PollEvents()` calls
  `clearQueue()` before it polls each frame. The queue keeps its
  capacity. Scripts get `CEvent` (a value type: `type`, plus getters
  that throw on another event type: `getCode` for game events,
  `getKeyCode`, `isRepeat`, `getButton` for mouse and gamepad,
  `getMousePos`, `getMouseRelPos`, `getWheel`, `getPadId`, `getAxis`,
  `getAxisValue`, `getResize`), the `EEventType` and `EActionPress`
  enums, and on `ActionMgr`: `pollEvent( CEvent &out )` (false when every
  event was read), `isQueueEmpty` (no events this frame, read or not), `clearQueue`, `getActionId`,
  `wasAction( event, actionId, press = EAP_DOWN )`, the frame-wide
  `wasActionEvent`, `wasEvent`, `wasGameEvent( type, code = 0 )`, and
  `wasKeyboardEvent`, `wasMouseBtnEvent`, `wasGamepadBtnEvent` by the key
  names of `controllerMapping.cfg` (unknown names throw; OS key repeats
  don't count), plus `getMouseAbsolutePos`, `getMouseRelativePos`, and
  `resetLastUsedDevice`.
- Cross-group callbacks: `script/scriptcleanup.h` registers
  `CScriptCleanup`, a slot holding a script function of the funcdef
  `ScriptCleanupFunc` (`void f()`). One script group sets it with
  `set(@func)` and another calls it with `call()` through C++. It exists
  because each group is its own module and `shared` code can't reach
  module globals. The game registers a global instance (Invaders names it
  `scriptCleanupCallback`) and clears it before the modules are discarded.
  For a synchronous call into another group, scripts use `ScriptMgr.call`
  or `ScriptMgr.callBool`; the target runs to its end on a pooled context
  and must not `Suspend()`.
- `script/scriptai.cpp` binds the AI behavior-tree manager (`CAIMgr` as
  `AIMgr`) and `IAIGroup`/`AIHead`/`AINodeData` for script AI trees:
  `registerHead`, `registerLeaf`, `registerCondition`, `registerGroup`
  (the registry is looked up in the calling script module), `loadFromXML`,
  `hasAI`, `deleteAI`, `clear`, `clearGroups`, `create`, `destroy`,
  `getGroup`, `getTime`, and the debug tracing calls. AI script classes and
  tree instances are main-thread only, and `CAIMgr` records the thread that
  first constructs the singleton, so a game that registers `NScriptAI` on
  its load thread must construct `CAIMgr::Instance()` on the main thread
  first. There is no script-table `ai` option: an AI script is a normal
  script function or method that creates its tree through `AIMgr`.
  `CScriptMgr::cleanup()` calls `CAIMgr::cleanup()` before the script
  engine shuts down.
- `CSprite` and `CObject` share the `CObject` visibility and transform
  calls through `NScriptObject::Register()`.
- `CNode`, `CObject`, `CSprite`, `CStrategy`, and `uiControl` handles are
  counted proxies (`CScriptRef<T>`, `script/scriptref.h`), never the
  object. `CNode` and `CObject` each make theirs on a script's first
  request (`getScriptRef()`) and detach it in their destructors; a handle
  never keeps an object alive. Using a handle whose object is freed throws
  a script exception, except `CStrategy::destroy()` with a dead node,
  which posts a warning and does nothing. Bindings take the proxy: CObject
  types use `NScriptObject::Get<T>()`, `ToRef()`, and `WRAP_REF()` in
  `scriptobject.h`, and register with `RegisterCountedType()` and
  `Register( ..., true )`. A call returning a handle adds a reference
  (`ToRef()`); a binding that takes a handle (`@`, not `@+`) releases it.
  The count isn't atomic. A script receives its owner through the virtual
  `CObject::getScriptArg()`, which returns the proxy; `CMenu` and the
  manager globals aren't counted, so `CMenu` returns itself.
- Errors abort with `NExcept::CCriticalException`. A build failure lists
  every compiler message. A C++ exception thrown inside a script becomes a
  script exception through `SetTranslateAppExceptionCallback`, and
  `executeScript()` rethrows it with the call stack, so bindings need no
  try/catch of their own.
- Register value types with `asGetTypeTraits<T>()`, never hand-written
  flags. The autowrapper handles at most four arguments; write longer calls
  as generic calls (see `scriptsound.cpp`).
- Scripts can change only the player's choices on `Settings` (full screen,
  resolution, dead zone); `Settings.saveSettings()` and
  `ActionMgr.saveToFile()` write them to the save file, never to
  `settings.cfg`.
- Sound volumes in scripts are 0 to 1 floats, as in the JavaScript engine.

## Load Count

- `NGenFunc::IncLoadCount()` counts each finished file load, as the
  JavaScript engine's `broadcast_loadComplete()` does, and
  `GetLoadCount()` reads it from any thread for a loading bar. XML opens go
  through `NParseHelper::openFile()`, never `XMLNode::openFileHelper()`
  directly, so they count; JSON opens go through
  `NJsonParseHelper::openFile()`, which reads with
  `NGenFunc::FileToBuf()`, so they count once; textures, OBJ meshes, sounds
  (`NCodecFactory`), and `NGenFunc::FileToBuf()` (scripts) count where
  they read the file. A new kind of file load must count too.
- Scripts read it with the global `GetLoadCount()` (`scriptglobals.cpp`).

## Timer

- `utilities/timer.h` (`CTimer`, bound in `script/scripttimer.cpp`) matches
  the JavaScript engine's `Timer`: it counts milliseconds with
  `HighResTimer.getTime()` and accumulates elapsed time when checked, so
  time passes even while `expired()` is not called. `expired( resetOnExpire,
  disableOnExpire )` returns the disabled value when disabled (default
  false), `reset( interval = -1 )` clears elapsed/disabled while keeping the
  interval unless a nonnegative interval is passed, `set` changes and resets,
  `setExpired` marks it expired, `pause`/`resume` freeze wall-clock counting,
  and `getElapsedTime`, `getInterval`/`setInterval`, `isDisabled`,
  `isPaused`, and `setDisableValue` expose the rest of the JS Timer API.
  Scripts own their timers (non-copyable value type).

## Easing

- `utilities/easing.h` ports Vulkan's `NEasing` curves and `CEasing` with
  the JavaScript engine's formulas (`easingfunc.js`): correct sine and
  circle curves, Penner's bounce, tunable back, elastic, and the
  JavaScript-only pow curves. Curves: `linear`, then `in`/`out`/`inOut`
  of `Quad`, `Cubic`, `Quart`, `Sine`, `Circ`, `Back`, `Bounce`,
  `Elastic`, and `Pow`. Each maps t in [0, 1] to 0 at 0 and 1 at 1.
- Every curve is an `EasingFunc( float t, float a, float b )`, so tunable
  curves need no closures. Back takes the amount in `a` (usually 1.7);
  elastic the amplitude in `a` (below 1 is taken as 1) and period in `b`
  (usually 1 and 0.3); pow the power in `a`. Other curves ignore both.
- `CEasing::init()` takes seconds; `execute()` advances by the frame time
  in milliseconds. `a` and `b` default to 0, so back and elastic tweens
  must pass theirs.
- `script/scripteasing.cpp` binds `CEasing` (a value type), the
  `NEasing::EEasing` enum with the same curve names, and
  `NEasing::ease( type, t, a = 0, b = 0 )`. One table, indexed by the
  enum, maps each value to its curve and names the enum values; an out of
  range value throws a script exception, as does an elastic curve with a
  period (`b`) or a pow curve with a power (`a`) not above 0, since the
  default 0 gives NaN or a jump. `CStartUpState::Init()` registers
  it, so the `(state)` group can use it.

## GUI

- The GUI is ported from the Vulkan engine (`library/gui`), with its menu and
  control XML.
- `CUIControl` is the control base. Label, button, sub control, button list,
  check box, slider, progress bar, scroll box, and meter derive from it, as
  in Vulkan. `NUIControlFactory::create()` builds a control from its
  `controlType`; unknown types throw. A meter or progress bar can also be a
  node's `UI_CONTROL` payload; controls render with the camera they're given.
- A progress bar keeps its current value clamped between its min and max
  when the value is set or incremented, or the range changes, as in the
  JavaScript engine, so a heal past full shows the damage that follows.
- Controls and their sprites take the fixed script keys
  `CUIControl::SCRIPT_KEYS`, in `EControlState` order, so a state change
  prepares its script by index. Other `<script key="..."/>` entries follow in
  file order: `uiControl.prepareSpriteScript(key)` prepares a non-state
  sprite script (such as `changed`) on every sprite, and `CUIControl` callers
  can prepare an arbitrary control script key by name.
- `CUIControl` action types include the XML `action_event` and the
  script-set `script_execute` strings, as in the JavaScript engine's
  `ECAT_ACTION_EVENT`/`ECAT_SCRIPT_EXECUTE`. `ACTION_EVENT` dispatches
  `NMenuEvent::ACTION_EVENT` with the CRC16 of the control's
  `executionAction` in the code and the control in `data1`; `SCRIPT_EXECUTE`
  prepares `executionAction` as a script key on the control (such as
  `keybindReset`) before its `execute` state script.
- Menu events (`NMenuEvent`, from 0x8000) carry no string pointers: a tree or
  menu target is the CRC16 of its name, transition events carry their
  `CMenu *` (null from a script means any menu), and control events carry the
  control, which is only compared. `ACTION_EVENT` (0x801B) carries the
  execution action's CRC16; the global `CalcCRC16(string)` lets scripts match
  action names such as `restart_game`. `USER_FOCUS_LOST`/`USER_FOCUS_GAINED`
  (0x8019/0x801A) are defined for parity; native window focus remains an
  engine event. Game state events start at 0x9000, and game gameplay events
  start at 0x9100.
- The menu routes `CONTROL_STATE_CHANGE` to its controls' `onStateChange()`;
  a sub control routes it on to its children.
- Collision quads are in world coordinates, Y up. Hit tests convert window
  pixels with the menu camera: `toOrthoCoord(p) - camera.getPos()`.
- `CMenuMgr` turns actions from `menu_action.lst` into menu events, with the
  action names resolved to `CActionMgr` IDs at load. Call its `handleEvent()`
  after `CActionMgr::handleEvent()`. Scroll repeat runs in `update()` from
  the frame time. Only the top menu of a tree, and menus still visible, are
  updated and transformed. `CVulkanRender` batches their draws with the
  rest of the frame's 2D. `CMenuMgr::update()` also applies the
  developer-only `device.cursor` settings through `CDevice` each frame:
  hides the pointer during gameplay per `hideDuringGamePlay` and keeps it
  hidden in menus while the last input device is gamepad; it locks it to the
  window while windowed and hidden per `lockToWindow`. If the window cannot
  lock the pointer (`CDevice::canLockMouse()`, which is false on Wayland
  without `zwp_pointer_constraints_v1`), hiding happens only in full screen.
  It calls the `CDevice` methods only when the hide state changes.
- Load errors throw `NExcept::CCriticalException` naming the menu, file, and
  control: unknown types, actions, or states; duplicate names; missing root,
  default, `to_menu`, or `to_tree` targets; bad slider ranges, travel, or
  label formats; bad progress bar ranges or sprite indexes.
- A scroll box updates, transforms, renders, and sends events to only its
  rows in view. An untextured, unrotated quad `<stencilMask>` becomes a clip
  rect, so its rows' object data needs no stencil mode; any other mask
  writes the stencil buffer and the rows' object data must test it. The
  wheel scrolls only the box under the mouse.
- While `CActionMgr::isAction()` is false (a key binding control capturing a
  key), `CMenuMgr` sends only raw key, mouse button, and gamepad button
  releases to the trees, and a control's event script gets the key or
  button as its code.
- Interface (HUD) trees are not ported; a tree with `interfaceTree="true"`
  throws.
- A `<menu type="modal">` menu ignores the user's Escape, Toggle, and Back
  actions while the top menu is idle, so it only closes through its own
  controls. A control action leaves the menu active while it runs, so the
  control's own Back or Close action still closes it, as in JavaScript. Any
  other menu type throws at load.
- Script bindings (`uiControl`, `CMenu`, the `MenuMgr` global) keep Vulkan's
  names. Calls that may find no control return a handle (`uiControl@`):
  `findControl()` and `getActiveControl()`. A call for one control type,
  such as `getToggleState()`, throws a script exception on another type.
  `CMenu.getName()` returns the menu's name for state event handling.
  `MenuMgr` binds only what menu scripts use; the game's C++ loads, updates,
  and draws the menus. Scripts end a menu transition with
  `DispatchEvent( NMenuEvent::TRANS_IN, NTransCode::END, menu )` (the `CMenu@`
  overload) so only that menu's tree sees it; the binding without a menu
  carries no menu, so it ends the transition of every tree's top menu.
- A slider prepares its `execute` script on a left/right action release, on
  mouse release after a drag, and when a drag ends by deactivation or reset,
  matching the JavaScript slider, as well as its `select`/`change` scripts.

## Node Architecture

- `CNode` is a generic tree with only what a node needs: parent, children
  (`getChildren()`, a span), CRC name, ids, and one payload. It owns its
  payload (`CObject`, `CSprite`, or `CUIControl`) through a raw `CObject *`
  that starts as `nullptr`, is cast to the derived type by `m_type`, and is
  freed in the destructor.
- `CCompositeNode : CNode` groups CObjects, CSprites, and UI controls into
  one game construct and runs them: `init()`, `update()`, `transform()`,
  `render()`, and `calcRadius()`. It is one class for one object or many;
  most hold a single sprite, and a node with no children never allocates
  its branch. Do not bring back Vulkan's class per payload type or leaf
  and branch classes. Its methods are not virtual; `~CNode()` is virtual
  only so children owned as `CNode` delete correctly. Every node in a
  composite tree is a `CCompositeNode` (the factory makes them), so its
  walks `static_cast` their children. Do not use `std::variant`,
  `std::visit`, or lambdas for payload dispatch. C++ references nodes by
  pointer; scripts hold counted proxies (see AngelScript).
- `CNode::setPayload()` sets the payload's `CObject::getNode()` back pointer,
  so a sprite, object, or control reaches its node with no cast or search.
  Objects that aren't payloads keep it null.
- An object node's payload is a plain `CObject`. Its scripts receive it as
  a `CObject &` (registered with the sprite bindings).
  `CCompositeNode::update()` runs every payload's scripts, then its children.
- The factory loads payloads (visibility, transforms, scripts, a font
  sprite's font) but prepares nothing. `CCompositeNode::init()` runs once on
  a head after any overrides: it prepares every `prepareOnInit` script and
  inits the UI controls.
- `CCompositeNode::calcRadius()` follows JavaScript: a head's radius covers
  its own payload plus every child whose node data sets
  `useSizeForRadiusCalc` (default true, kept on `CNodeData`); a child at
  offset x from the head with width w counts as `2|x| + w`. Offsets and
  widths are scaled by every ancestor's scale down from the head, so a
  scaled middle node scales its children. A node's id is its index in the
  `CNodeDataList`. The radius lives on the `CCompositeNode`; `CNode` has
  none.
- `CCompositeNode::render()` skips a hidden node and its children.
- `CNodeData` takes the one `<object>`, `<sprite>`, `<uiMeter>`, or
  `<uiProgressBar>` element as the payload wherever it sits among the child
  `<node>`s; none or two throws. A tree holds at most 256 nodes (8-bit ids),
  and two named nodes in one tree can't share a name CRC.
- Node names are stored only as `uint16_t m_crcName`, computed with
  `NGenFunc::CalcCRC16()`. `findChild()` takes the CRC; there is no
  `getName()`.
- Children live in a lazily allocated `SBranch` created when a node gets its
  first child, so leaf nodes carry no branch overhead. `m_parent` stays on
  every node.

## Strategy

- Strategies are why nodes exist: a strategy groups CObjects, CSprites, and
  in-game UI controls into node trees defined in XML, so games describe
  their sprites in data instead of hand coding them. It owns instance
  behavior such as position, rotation, scale, and scripts.
- `CStrategy : CObject` (`strategy/strategy.h`) owns its head nodes as
  `unique_ptr<CCompositeNode>`. Its own transform is the parent of every
  head, so move the strategy to move them all. `loadFromFile()` reads
  `.strategy` templates; `create()` with a name that has no template builds a
  single-sprite node from object data, with the group from the call or
  `defaultGroup` (none throws). `create`, `activateNode`, `deactivateNode`,
  `destroy`, and `clear` only change a head's `EHeadState`; `update()` runs
  the active heads, then activates the queued ones (one transform and one
  update each, by index, so nodes created during it activate the same
  frame), then removes deactivated and deleted heads in one compacting pass
  that keeps render order. Heads render in activation order until
  `sortActive( order = Z_DESCENDING, type = STD_SORT )`, which only
  records the request (the last one wins): the end of the next
  `update()`, after the activations and removals, sorts once. The
  `CStrategy::ESortOrder` `Z_DESCENDING` sorts by each head's
  `getPos().z`, highest first, so the lowest z draws on top (2D);
  `Z_ASCENDING` sorts lowest first, so the highest z draws on top.
  `NEAR_FIRST` and `FAR_FIRST` sort 3D heads by depth from the strategy's
  camera: the z of the head's last `getTransPos()` after the camera's
  `getMatrix()`, its view matrix, so they follow the camera as it moves
  and turns. Positions come from the last `transform()`, one frame old.
  `NEAR_FIRST` is for opaque 3D: the GPU's depth test rejects hidden
  pixels before they're shaded, so near first draws the fewest.
  `FAR_FIRST` is for 3D heads that blend. Only heads sort; children draw
  in tree order. The `CStrategy::ESortType` picks `std::sort` (`STD_SORT`) or
  `std::stable_sort` (`STABLE_SORT`); `std::sort` may reorder heads that
  sort equal, so overlapping 2D heads with the same z need `STABLE_SORT`.
  Heads activated later go last until the next call. Script names the
  enums `ESortOrder` and `ESortType`. Destroying a named head frees its
  name at once;
  the head keeps a pointer to its map key, so there's no name scan. Only
  heads can be destroyed; a child throws.
- `CStrategy::render(camera)` culls heads by position and radius per the
  camera's cull type, with one loop per type. `CVulkanRender` batches the
  frame's 2D draws.
- `CStrategyMgr : CManagerBase` (`strategy/strategymanager.h`) owns the
  strategies by name; `addStrategy` loads the list table's files for that
  name, or makes an empty strategy. It runs the active ones in activation
  order until `sort()`, which orders them once by `getPos().z`, highest
  first, so the lowest z draws on top (the reference engines' order). It
  uses `std::sort`, so strategies with equal z may change order; it runs
  only when called, and strategies activated later go last until the next
  call.
  `activateStrategy`, `deactivateStrategy`, `deleteStrategy`, and `sort`
  called during its update, transform, or render pass are checked at once
  and applied after the pass (the sort after the queued changes), so a
  script can delete its own strategy.
  `clear()` frees everything at once and is not for use during a pass.
  Only the main thread activates, deactivates, deletes, or sorts strategies;
  `CStrategyMgr` records the thread that first uses it and throws on any
  other.
- `CStrategyLoader : CManagerBase` (`strategy/strategyloader.h`) loads
  `.loader` files. Its list table maps a load group such as `-run-` to
  files; `loadGroup()` throws on an unknown group. Each `<strategy>` is
  added with `addStrategy` (a duplicate throws), gets its camera, lights,
  and `<object>` transform, creates its `<node>` instances, and is activated
  when `activate="true"`, which only the main thread may do.
- A loader `<node>` passes itself to `CStrategy::create()`, which applies
  its overrides and id before `init()`, so every script is prepared once.
  A payload element overrides the head and a child `<node name>` with one
  payload element overrides that descendant. An override sets visibility,
  transforms, a sprite's `frameIndex`, and `<script prepare="key">`; the
  element must match the node's payload type, and anything else throws.
  Preparing a `prepareOnInit` script throws, since `init()` prepares it.
  The radius is calculated after the overrides.
- Object data defines reusable creation details such as textures, meshes,
  colors, and shaders. Keep this separate from strategy instance behavior.
- `UI_CONTROL` is for controls attached to in-game sprites, such as ship health
  bars. It is not the menu system.

## Collision

- 2D collision is ported from the JavaScript engine
  (`collisioncomponent.js`, `objectcollision2d.js`), with its XML; the
  Vulkan engine has none. There is no 3D collision.
- Object data takes one `<collision filterCategoryBits filterMaskBits
  collisionSignal>` holding exactly one shape: `pointList` of `<point>`s,
  `circle`, `lineList` of `<line>`s (two `<point>`s each), `rectList` of
  `<rect>`s, or `polygonList` of `<polygon>`s (three or more `<point>`s
  each). Every shape sets its broad phase radius with `radius` or
  `radiusFromVisual` (one, not both); `radiusModifier` is added to the
  unsquared radius. `pointsToModelView` takes points in art pixels from
  the top left; `optionalPointCheck` makes a polygon also find a shape
  inside it; rects take `rectFromVisual`, `rectAsSizeModifier` (with
  `rectFromVisual`), or `rectToModelView`. Filter bits are decimal or
  `0x` hex (`NParseHelper::loadBits()`). An object's `<collision>`
  replaces the default's. Bad data throws naming the object, including a
  rect that ends up inside out.
- `CObjectCollisionData2D` converts the shapes to model space (centered,
  Y up) and sets the final radius once per object in `createFromData()`.
  Radii are kept squared.
- `CSprite` owns a `CCollisionComponent2D` when its 2D object data has
  collision (`getCollisionComponent()`, else null). Its `transform()`
  overloads update the transformed shapes only when the matrix changed, or
  when they're stale after an enable or an offset. The radius scales with
  the matrix (parents included). Checks allocate nothing; each pair test
  counts in `CStatCounter`'s collision counter.
- `checkForCollision( strategy, checkChildren )` walks the strategy's
  active heads (`CStrategy::getActiveNodes()`), skipping any being
  deactivated or deleted this frame, and with `checkChildren` their
  children. It returns the first sprite hit, never the checker itself. A
  target counts when its component is enabled and the checker's category
  bits share a bit with its mask bits. Checks use the last transform, since
  scripts run before this frame's transform. To check several strategies,
  check each one; sweep the nearest first.
- Pairs: circle, rect, and polygon hit every shape; point hits circle,
  rect, and polygon; line hits circle, line, rect, and polygon. Point to
  point and point to line never hit, from either side. The broad phase
  compares the squared distance with `2 × (r1² + r2²)` (never misses, no
  square root); circle to circle is exact; line to circle measures to the
  clamped segment. Rects are axis aligned, so a rotating sprite uses a
  polygon. A line or rect wholly inside another shape hits only through
  `optionalPointCheck`.
- `sweepForCollision( strategy, moveX, moveY, maxStep )` checks the start
  and each step before the end of the move, stopping at the first hit;
  `offsetTransform()` shifts the component's own shape and center (never
  the sprite) until the next transform. Both are point and circle only and
  throw for other shapes; `maxStep` must be above 0, and a move that isn't
  finite or needs more than `MAX_SWEEP_STEPS` (256) steps throws.
- The collision signal is one slot:
  `CCollisionComponent2D::setSignal( std::function<void( CSprite & checker,
  CSprite & hit )> )` and `clearSignal()`. A hit by a checker whose data
  sets `collisionSignal` calls it before the check returns. The slot is a
  `shared_ptr` the call copies, so it allocates nothing and the signal can
  clear or replace it; an empty function clears it. A state sets it in
  `Init()` and clears it before it's freed.
- `script/scriptcollision.cpp` binds `checkForCollision`,
  `sweepForCollision`, `offsetCollision`, `setCollisionEnable`,
  `isCollisionEnabled`, and `hasCollision` on `CSprite`; all but
  `hasCollision()` throw a script exception on a sprite with no collision
  data. `SetCollisionSignal( @func )` (funcdef `CollisionSignal`) points
  the same slot at a script function, holding a reference to it; null
  clears it. The function runs to its end on its own pooled context
  (`CScriptMgr::call()`), so it must not `Suspend()`; a suspend or script
  exception throws with the call stack. `CScriptMgr::cleanup()` clears the
  slot.

## Physics

- Box2D 3.2.0 lives unmodified in `../box2d/`; the game template's CMake
  adds it as a subproject (only its static library builds) and the library
  links `box2d`. Box2D 3 is a C API with ids (`b2WorldId`, `b2BodyId`);
  fixtures are shapes. The JavaScript engine's physics XML is ported, with
  Vulkan's list names (`fixtureList`, `vertList`); physics is Y up, so
  ported world data negates its Y values (`gravity y="40"` becomes `-40`).
- Object data takes one `<physics world>` with `<body type linearDamping
  angularDamping fixedRotation>` and a `<fixtureList>` of `<fixture shape
  radius chainLoop friction density restitution sensor>`, each with
  optional `<collisionFilter categoryBits maskBits groupIndex>`,
  `<vertList>` of `<vert x y>`, and `<sizeMod top bottom left right>`.
  A body type makes a body. Shapes: circle (radius in pixels), polygon (3
  to 8 verts, or none for the object's rect adjusted by the size mods),
  edge (2 verts), and chain (2 or more, 3 for a loop; one-sided; can't be a
  sensor). Verts are art pixels from the top left. The body overrides the
  default's attributes and the fixtures update the default's in order.
  `CObjectPhysicsData2D::createFromData()` converts verts to centered, Y up
  model space; bad data throws naming the object. The 2D `runData.lst`
  default shows every member as an example.
- `CPhysicsWorld2D` (`physics/physicsworld2d.h`) owns one Box2D world loaded
  from `<physics2d>`: `<settings active threaded>`, `<gravity x y>` (meters
  per second squared), `<stepping velocity position fps>`, `<conversion
  pixelsPerMeter>`, and optional `<beginContactListener group script>` and
  `<endContactListener group script>`. Velocity plus position, halved, is
  Box2D's sub step count (6 and 2 give 4). `fixedTimeStep()` runs at most
  5 steps a frame and drops the rest after a stall; `getTimeRatio()` is the
  leftover fraction of a step; `variableTimeStep()` steps the frame time.
  A world steps only while active.
- A world runs serially on the main thread unless `threaded="true"`, which
  splits Box2D's solver across `CThreadPool` while the update runs, before
  rendering uses the pool (20,000 boxes: 5.1 ms serial, 2.9 ms threaded;
  small worlds are about 0.1 ms slower threaded).
- `CPhysicsWorldMgr2D : CManagerBase` loads one world file per list table
  group (`LoadGroup`, `FreeGroup`, `getWorld`, `clear`), like `CLightMgr`.
  The game state steps its worlds, before its strategy updates, as in
  Vulkan and JavaScript. `gameTemplate/data/objects/2d/physics/` holds an
  example list table and world that the template doesn't load.
- `CPhysicsComponent2D` (`physics/physicscomponent2d.h`) gives a sprite its
  body, in pixels and radians. `CSprite::initPhysics()` makes it, in the
  world its object data names (which must be loaded), and
  `CCompositeNode::init()` creates the body, disabled, after the loader's
  overrides. Only sprites in node trees get bodies. Any sprite node may hold
  one: bodies live in the strategy's space, a child's starting at its pose
  combined from its ancestors, with shapes sized by their scale. A body
  under a node with unequal X and Y scale throws. Moving the strategy or a
  parent doesn't move bodies.
- `CStatCounter::IncPhysicsCounter()` counts bodies applied to sprites, for
  debugging. Like the other counters, it's shown only when needed.
- After each step the world gives every body that moved its pose, from
  Box2D's move events. After the scripts run, `CCompositeNode::update()`
  sets each sprite to its body's last two poses blended by the time ratio,
  converted back to the parent's space for a child; a head whose body
  stopped is left alone. `setTransform()` jumps the sprite and wakes the
  body. Sprite angles become rotations with exact cos and sin
  (`CPhysicsComponent2D::makeRot()`), never `b2MakeRot()`, which
  approximates them.
- `CStrategy` enables a head's bodies when it joins the active list and
  disables them when it leaves at the end of that frame's update; freeing a
  node destroys its body. A component checks `b2World_IsValid()` before its
  body, since `b2Body_IsValid()` ignores the world's generation and passes
  for a body of a new world in a freed world's slot; so a body whose world
  is gone is skipped, even after the group is created again.
- After each step the world sends Box2D's contact and sensor begin and end
  events to its C++ signals (`setBeginContactSignal()`,
  `setEndContactSignal()`; empty clears) and then its contact scripts, with
  both sprites, a sensor's first. Shapes destroyed since are skipped. The
  scripts run to their end through `CScriptMgr::call()`, outside the step,
  so they may move bodies, create and destroy nodes, and delete strategies,
  but not `Suspend()`. A contact whose sprite the C++ signal freed skips the
  script. A listener that steps its world, or frees it (`FreeGroup()`,
  `clear()`), throws. A
  listener resolves at load and must match the funcdef `ContactListener`
  (`void f(CSprite &, CSprite &)`), so register `NScriptPhysics` and build
  the script group before loading the world.
- Box2D isn't thread safe: nothing may step or touch a world on the main
  thread while the load thread creates bodies in it.
- `script/scriptphysics.cpp` binds Vulkan's names on `CSprite`:
  `setPhysicsTransform( x, y, angle = 0, resetVelocity = true )`,
  `setLinearVelocity`, `setAngularVelocity`, `applyAngularImpulse( value,
  wake = false )`, `setPhysicsAwake`; and this engine's `getLinearVelocity`
  (a `CPoint`), `getAngularVelocity`, `applyLinearImpulse`, `applyForce`,
  `applyTorque` (all `wake = false`), `isPhysicsAwake`, `isPhysicsEnabled`,
  and `hasPhysics`. All but `hasPhysics()` throw a script exception on a
  sprite with no body. Positions, velocities, impulses, and forces are in
  pixels; angles in radians; torque and angular impulse in Box2D's units
  (kg m² per s² and per s), as in Vulkan. Vulkan's `setPhysicsActive`,
  `setPhysicsContactFilter`, `destroyPhysics`, and `physicsUpdate` aren't
  ported: a body is enabled while its head is active, filters come from
  object data, a body lives as long as its node, and `update()` applies
  poses. `CPhysicsWorld2D` binds `fixedTimeStep`,
  `variableTimeStep`, `setActive`, and `isActive`; the
  `PhysicsWorldManager2D` global binds `loadListTableFromXML` and
  `loadListTableFromJSON`, `createWorld`,
  `destroyWorld`, `getWorld`, and `clear`. A world handle is good only
  until its group is destroyed.

## Build and Language

- Use CMake 3.25 or newer and C++26 without exception.
- Supported platforms include Linux (X11 and Wayland) and Windows.
- Use `pthread` for threading where configured by the consuming project's CMake
  setup.
- The library is built through the consuming game template:
  `cmake -S ../gameTemplate -B ../gameTemplate/build
  -DCMAKE_BUILD_TYPE=Debug`, followed by
  `cmake --build ../gameTemplate/build`.

## Performance Rules (MUST Follow)

These rules apply to the CPU's hot loops: the sound mixer, `render2D()`'s
vertex transforms, and other per-frame work over many items. Drawing
itself belongs to the GPU; the CPU's job per draw is to stay small.

1. Use bit shifts instead of division for power-of-two operations.
2. Minimize branching and memory access in inner loops.
3. Use threading and platform SIMD intrinsics for performance-critical paths.
4. Guard intrinsics by architecture the way `common/matrix.h` does. On x86,
   prefer `__m128`/`__m128i` and `_mm_*`; on ARM/AArch64, use NEON
   (`float32x4_t`, `vld1q_f32`/`vst1q_f32`, `vmlaq_f32`, etc.), with scalar
   remainder and fallback paths kept for other targets.
5. Keep inner loops tight: avoid function calls, virtual dispatch, and heap
   allocation. The renderer's frame lists keep their capacity between
   frames, so a frame allocates nothing once they've grown.

## 2D Rendering

- 2D draws on the GPU through `CVulkanRender` (see Vulkan). Keep render
  paths free of per-draw options: a draw that needs something different
  gets its own pipeline, never a flag the common path checks. GUI art uses
  `tintAlphaBlend`; solid fills use `solidAlphaBlend`.
- `CTextureMgr` loads textures with stb_image (`utilities/stb_image.h`), built
  for JPEG (baseline and progressive), PNG, TGA, HDR (converted to 8-bit),
  and BMP. Another format needs its `STBI_ONLY_*` define in
  `texturemanager.cpp`.
- A null texture is a solid draw: it samples the white texture in slot 0.
- Object data `<stencil mode="write|test_equal|test_not_equal" ref="1"/>`
  selects the stencil state; it replaces the Vulkan stencil pipeline IDs.
  A write draws no color and writes `ref` where the texel isn't fully
  transparent (everywhere for a solid draw). The stencil clears to 0 each
  frame, so an object that tests it draws nowhere (equal) or everywhere
  (not equal) outside a mask written earlier in the frame.
- Scripts set the global additive color through `CVisual`
  (`scriptvisual.cpp`, registered after `CColor`); screen fades use it
  instead of a per-draw color.
- `CVulkanRender::setClipRect()` (window pixels, x2/y2 exclusive) clips 2D
  draws until `clearClipRect()`; it is the fast path for rectangular masks.
- `CCamera::toOrthoCoord()` and `toScreenCoord()` convert between window
  pixels and orthographic coordinates through the aspect-locked display rect.
- Text: `CFontMgr` loads the fonts in `font.lst` (BMFont `.fnt` + `.png`).
  A 2D object with genType `font` becomes a `CVisualComponentFont`; drive it
  through `CSprite::setFontProperties()` or `loadFontPropFromXML()`, then
  `createFontString()`. A string's glyph quads are one mesh in reused storage,
  rebuilt only when the string or properties change. All strings share one
  font IBO (`CVertBufMgr::CreateDynamicFontIBO()`) that grows to the longest
  string; it can move when it grows, so fonts get it again before each draw. `\n` breaks a line; `|`
  is an ordinary character.

## Lighting

- Gouraud (per-vertex) and Phong (per-pixel) shading are selected at compile
  time in `common/lightdefs.h`. They are mutually exclusive. The choice sets
  the 3D shaders' `PHONG` specialization constant: Gouraud lights each
  vertex in `mesh3d.vert`, Phong each pixel in `mesh3d.frag`.
- Ambient, Directional, Point, and Spot lights are defined in `common/light.h`.
  Spot lights use `m_innerCone` and `m_outerCone`, stored as cosines of
  half-angles, for smooth cone falloff.
- Lighting is in world space: normals use only the world matrix's rotation
  and scale (never the view or projection), and positions, light positions,
  and the camera position for specular are world positions. The formula is
  `computeLighting()` in `../gameTemplate/data/shaders/frame.glsl`, ported
  from the old software renderer: ambient, then N·L diffuse and reflected
  specular, faded linearly to zero at the radius and between the spot
  cones, with the sum clamped to 1. It multiplies the texel (times the
  color with `tintAlphaBlend`).
- `CVulkanRender::render3D()` adds each draw's light list to the frame's
  light buffer once per frame (lists are matched by address), with color
  times intensity. A draw whose strategy sets no lights, or an empty light
  group, gets the defaults: ambient 0.2 and a directional light into the
  screen.
- `CSprite::render(const CCamera &)` passes the model matrix and camera to
  `CVisualComponent3d`, which builds the MVP and world matrices internally.
- `CLightMgr` follows the `CManagerBase`
  `LoadListTableFromXML`/`LoadListTableFromJSON`/`LoadGroup` pattern.
  Light XML uses `<lightList>` as its root.
- `CSprite::setLights()` stores a raw pointer on `CVisualComponent3d`. The light
  vector must outlive the sprite. Capture manager results using `const auto &`,
  not `auto`, to prevent dangling pointers.

## Input

- Windows push key, mouse button, motion, and `EVENT_MOUSE_WHEEL` events.
  One wheel notch is 1.0; +y scrolls up and +x scrolls right. Wheel events
  map to no actions.
- Cursor control: `CDevice::setMouseVisible(bool)` / `IWindow::SetMouseVisible(bool)`
  hides or shows the pointer over the game window, and `SetMouseLocked(bool)`
  confines it to the window client area while windowed. The library applies
  these from `CMenuMgr::update()`; no script bindings expose them. On X11
  hiding uses a
  blank 1x1 cursor (`XDefineCursor`) and locking uses `XGrabPointer` with
  `confine_to = window`; on Windows hiding uses `WM_SETCURSOR`/`SetCursor(nullptr)`
  and locking uses `ClipCursor`; on Wayland hiding calls
  `wl_pointer_set_cursor( ..., nullptr, 0, 0 )` and showing uses
  `wp_cursor_shape_manager_v1` with the default shape when the compositor
  advertises it, otherwise a `wl_cursor_theme` `default`/`left_ptr` cursor
  surface loaded through `libwayland-cursor` (`wl_shm`), following SDL. Locking
  on Wayland uses `zwp_pointer_constraints_v1.confine_pointer` when the
  compositor advertises `zwp_pointer_constraints_v1_interface.name` (without
  that global, lock is a no-op and hiding is only allowed in full screen). Each
  window tracks focus: focus loss releases the lock and shows the default
  cursor, focus regain reapplies the requested state, and `Show(false)`/
  `Destroy()` reset both. Repeated calls with the current state do nothing.
  Generated Wayland client protocol files live in `system/`
  (`pointer-constraints-unstable-v1`, `cursor-shape-v1`, and `tablet-v2`, which
  cursor-shape references).
- `CGamepadMgr` (`system/gamepadmanager.h`) reads gamepads with no SDL:
  evdev nodes in `/dev/input` on Linux, with inotify for pads plugged in
  later; XInput on Windows, checking empty slots once a second, plus Raw
  Input for other pads. As in SDL, a pad is numbered like an SDL joystick
  (buttons, axes, hats) and a binding list turns that into gamepad buttons
  and axes. `system/gamepadmapping.h` (`NGamepadMapping`) holds the shared
  part: SDL's `gamecontrollerdb.txt` for the platform (`platform:Linux` or
  `platform:Windows` lines, matched by GUID as SDL does: last line wins,
  `crc:` must match, then a match ignoring the version), the bindings, and
  the conversion to gamepad state. Linux numbers evdev nodes as SDL's
  Linux driver does and falls back to SDL's guessed Linux mapping (Sony
  pads swap BTN_X and BTN_Y). A node opens if the database has it or
  it has BTN_GAMEPAD, unless SDL would class it as a sensor, touchpad, or
  mouse (DualShock 4 and DualSense motion and touchpad nodes share the
  pad's IDs).
  As in SDL, Steam's virtual pad (28de:11ff) is skipped unless
  `SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD` is set. When Steam
  launches a game with Steam Input it sets that and lists the real pads in
  `SDL_GAMECONTROLLER_IGNORE_DEVICES`, so each press is read once.
  `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT` and the `@file` form work too;
  the variables are read once in `init()`.
- Windows Raw Input reads HID joysticks and gamepads (usage page 1, usages
  4 and 5) through a message-only window (`RIDEV_INPUTSINK` and
  `RIDEV_DEVNOTIFY`), so pads plugged in later are found. Pads with `IG_`
  in their path are XInput pads and are left to XInput. HID buttons,
  axes, and hats are numbered as DirectInput numbers them (buttons in
  usage order; axes X, Y, Z, Rx, Ry, Rz, sliders, dials; then hats), so
  the database's DirectInput lines apply. GUIDs are matched in SDL's form
  (bus USB, or Bluetooth from the device path) and in the older PIDVID
  form. A Raw Input pad the database doesn't list is ignored, as SDL's
  DirectInput driver does. The game links `hid` and `xinput9_1_0`. The
  database file is loaded with `FileToBuf()`, so it counts as a load.
  `CGame` calls `init()` with the database path after the window exists,
  `poll()` after the window's `PollEvents()`, `setFocus()` on window focus
  changes, and `cleanup()` in `~CGame()`. It pushes
  `EVENT_GAMEPAD_ADDED`/`REMOVED`, `BUTTON_DOWN`/`UP`, and `AXIS` events.
  Sticks run ±32767 with +y up; triggers 0 to 32767. The triggers (past
  half) and stick directions (past 0.2 plus the stick dead zone, as in the
  JavaScript engine) are also buttons, so `L STICK UP` binds like any
  button. Without focus, pads read as idle:
  held buttons release, and press again when focus returns.
  Pad IDs are the lowest free number, reused after a removal.
- `CActionMgr` loads the keyboard, mouse, and gamepad bindings of
  `controllerMapping.cfg`, with Vulkan's gamepad button names. Every pad
  drives the same actions. `getControllerPosLeft()`/`Right()` give -1 to 1,
  +y up, past the round dead zone (`CSettings` stick dead zone, a
  percentage), from the pad pushing that stick furthest. A stick inside the
  dead zone doesn't make the gamepad the last device used.
  `CGame::HandleEvent()` calls `CActionMgr::handleEvent()` once per event,
  before the state sees it; the state then asks
  `wasAction(id, press)` with an ID from `getActionId()`, resolved once
  instead of comparing names per event. At most 64 actions.
- OS key repeats hit no actions. Rebinding (`resetAction()`) changes the
  bindings in memory; `saveToFile()` saves them, and
  `resetKeyBindingsToDefault()` saves its reset. Only configurable player
  visible bindings go in the save file, and `loadFromSaveFile()` copies them back
  onto the mapping, so mapping file changes still load.
- Actions are in three groups, as in the JavaScript engine: exclusive
  (menu toggle and escape, checked on every input), menu (the other
  `menu_action.lst` actions, checked only while a menu is open), and
  gameplay (the rest). `CMenuMgr::loadMenuActionFromXML()` and
  `loadMenuActionFromJSON()` set them with
  `CActionMgr::setActionGroups()`. A menu and a gameplay action may share
  a key (gamepad A for menu select and shoot), but two actions of one
  group can't: binding an action to the configurable key of another action
  of its group on the same device moves the key, and the other action
  becomes `---` (a move, not a swap). `resetAction()` names it in its
  `unboundAction` out parameter, and `keybindbtn.as` redraws that row's
  label. A key an exclusive action would share with another group, or that
  another action of the group has as a hidden binding (ARROW UP for
  `menu_up`), is refused: `resetAction()` returns empty with
  `configurable` false and nothing changes.

## Vulkan

- `CVulkanDevice` (`vulkan/vulkandevice.h`) needs Vulkan 1.3 with dynamic
  rendering and synchronization2, picks a GPU whose graphics queue presents
  to the window (a discrete GPU first), and runs two frames in flight. No
  SDL: each window reports its surface extension
  (`IWindow::GetVulkanSurfaceExtension()`) and creates its surface
  (`CreateVulkanSurface()`) through its platform's own Vulkan header
  (`vulkan_xlib.h`, `vulkan_wayland.h`, `vulkan_win32.h`), since
  `iwindow.h` already includes `vulkan.h`.
- Invaders has a separate Pi 5 Vulkan device/renderer under
  `vulkan/pi5/` (same `CVulkanDevice`/`CVulkanRender` class names and
  API, shadowing the desktop headers via the include path) for GPUs without
  bindless descriptor indexing, such as V3DV. It is compiled instead of
  `vulkan/vulkandevice.cpp` and `vulkan/vulkanrender.cpp` only when CMake is
  configured with `-DVULKAN_PI5=ON`; normal Linux and Windows builds compile
  only the desktop files. The Pi 5 device needs Vulkan 1.3, dynamic
  rendering, synchronization2, and a presenting graphics queue; it prefers
  hardware over the CPU and requests no bindless features. Its renderer
  uses set 0 with one combined image sampler bound per draw, cached per
  texture slot and filter across frames (rewritten after `waitIdle()` only when
  a slot's view changes; the cached sets are freed when a texture is deleted, and the
  pool grows with `waitIdle` if needed), and 2D batches split on
  texture/filter changes. It has its own shader set under
  `../scriptInvaders/data/shaders/pi5/`. With VSync on, a Wayland surface
  presents a non-blocking MAILBOX swapchain and caps `endFrame()` to 60 fps
  with a steady-clock schedule, since V3DV's Wayland FIFO present blocks the
  CPU and drops every other refresh. X11 and other surfaces use FIFO directly
  so Pi 4's X11 presentation stays vblank-synchronized without software
  pacing. On Pi 4 X11, keep the desktop's `xcompmgr -aR` compositor disabled
  (`killall xcompmgr`; `sudo raspi-config nonint do_xcompmgr 1` turns off its
  autostart): its automatic server-side compositing throttles the game from
  about 58 fps to about 37 fps and tears the window.
- The swapchain is `B8G8R8A8_UNORM`. `settings.cfg` `<backbuffer VSync>`
  picks the present mode as the reference engine does: FIFO when on;
  immediate, then FIFO relaxed, then FIFO when off. Before hiding the
  window or destroying the device, `waitForLastPresent()` uses
  `VK_KHR_present_wait` so a queued FIFO present finishes before the
  swapchain is hidden or freed; immediate present mode skips that wait
  because it has no queued frame to complete and waiting can stall quit.
- A frame is `CVulkanRender::beginFrame()`, the state's `render()`, and
  `CVulkanRender::endFrame()`, which calls `CVulkanDevice::beginFrame()`
  (wait for the frame's fence, acquire an image, begin dynamic rendering
  cleared to black), records the frame's draws, and calls `endFrame()`
  (submit and present). The CPU work happens before the acquire.
- `CDevice::handleResolutionChange()` calls `recreateSwapchain()` and
  `CVulkanRender::setDisplaySize()` between frames. `beginFrame()` also
  recreates the swapchain after an out of date or suboptimal result, and
  returns no command buffer while the window has no area (minimized), so
  the frame is skipped. While minimized it recreates nothing until the
  surface reports area again, and sleeps 10 ms a frame, since no present
  paces the loop. A replaced swapchain's render-done semaphores are
  retired, not destroyed: device idle doesn't cover a present's wait, so
  they're freed `MAX_FRAMES_IN_FLIGHT` + 1 frames later.
- Memory comes from Vulkan Memory Allocator 3.5.0, its single header kept
  unmodified in `utilities/vk_mem_alloc.h` (`VMA_IMPLEMENTATION` is in
  `vulkandevice.cpp`). The desktop device's GPU must also have the
  descriptor indexing a bindless texture array needs (partially bound,
  update after bind, update unused while pending, nonuniform sampled image
  indexing); the Pi 5 device/renderer does not use bindless descriptors.
  The load thread writes new slots while frames in flight use others.
  `sampleTexture()` marks the image, the sampler, and the combined sampler
  `nonuniformEXT`, since a 2D batch mixes textures and filters. The Pi 5
  renderer's shaders sample one `sampler2D` bound per draw instead, and its
  `endFrame()` builds the frame's texture descriptor sets after the frame's
  fence is waited on.
- One queue serves the frames and the load thread's uploads, so every
  submit, present, and `waitIdle()` holds `CVulkanDevice`'s queue mutex.
  `immediateSubmit()` records, submits, and waits for one-time commands
  from any thread, one call at a time.
- Debug builds turn on `VK_LAYER_KHRONOS_validation` when it's installed.
  Its errors can't throw through the driver, so the callback records the
  first one and `create()`, `beginFrame()`, and `endFrame()` throw it on the
  main thread as `NExcept::CCriticalException`. A failed Vulkan call throws
  too.
- `CGame::~CGame()` calls `CVulkanRender::destroy()` (textures, meshes, and buffers)
  and then `CVulkanDevice::destroy()` while the window still exists. Don't
  free Vulkan from `~CDevice()`: the Vulkan statics are built after
  `CDevice`'s, so they're destroyed first.
- `CVulkanRender` (`vulkan/vulkanrender.h`) draws 2D and 3D in the order
  they're added. `render2D()` transforms a draw's vertices to clip space on
  the CPU and appends them to the frame's
  vertex and index lists; a 2D draw with the last draw's pipeline, stencil
  state, and clip rect extends it, so a frame costs one GPU draw per run.
  `render3D()` adds one draw per mesh. `endFrame()` copies the frame's
  lists into the frame in flight's host visible buffers, which grow as
  needed. There's no begin/end batch call.
- Textures live in one bindless array of `MAX_TEXTURES` (4096) sampled
  images, beside two immutable samplers: nearest with only the full-size
  image, so 1:1 art stays exact, and linear with mipmaps (trilinear). Both
  clamp at the edges. Object data `<texture filter="nearest|linear">`
  (`ETextureFilter`) picks one per object; 2D defaults to nearest and 3D
  to linear, and another value throws at load. Each 2D vertex and 3D draw
  carries its texture's slot (`CTexture::m_index`) with
  `LINEAR_FILTER_BIT`, the top bit, set for linear, so neither a texture
  nor a filter change splits a draw; `sampleTexture()` in `frame.glsl`
  splits them again.
  Slot 0 is a 1×1 white texture, which untextured (solid) draws sample.
  `CTextureMgr::load()` uploads each texture with `createTexture()`, which
  any thread may call (the load thread does) and which blits the mipmaps;
  the slot table and descriptor writes are under a mutex, and update after
  bind lets the load thread fill slots while frames run. `deleteTexture()`
  waits for the GPU. Textures are `B8G8R8A8_UNORM`.
- Object data's `<shader name>` picks the blend mode (`EBlendMode`,
  `vulkan/vulkandefs.h`), in 2D and 3D: `default` draws the texel with no
  blending; `alphaBlend` blends the texel by its alpha; `tintAlphaBlend`
  and `solidAlphaBlend` multiply the texel by the color and blend. Other
  names throw at load. Each kind's pipelines share its shaders
  (`sprite2d.vert`/`.frag`, `mesh3d.vert`/`.frag`); the `TINT`
  specialization constant and the blend state differ.
- The aspect-locked 2D display rect (`getHalfDisplay()`,
  `getDisplayOffset()`) is the 2D viewport. `setClipRect()` (window pixels,
  x2/y2 exclusive) becomes the scissor until `clearClipRect()`.
  `CDevice::setViewport(x, y, width, height)` maps a design-space rect
  (top-left origin) through the aspect-locked display rect to the renderer's
  window-pixel viewport, and `CDevice::clearViewport()` restores the full
  display; the `Device.setViewport`/`clearViewport` script calls and C++
  radar passes share them. `CVulkanRender::setViewport()` itself still takes
  window pixels.
- Descriptor set 0 holds the textures and samplers (desktop) or one
  combined image sampler bound per draw (Pi 5). Set 1, one per frame
  in flight, holds the frame's uniform (the additive color), its 3D draw
  data, and its lights, declared for every shader in
  `../gameTemplate/data/shaders/frame.glsl`. A grown buffer gets the set
  rewritten before the frame records. There are no push constants.
- The scripts' `CVisual` additive color is written once per frame to the
  frame's uniform; every fragment shader multiplies its color by it.
  Blending is linear, so that equals multiplying the finished frame.
- Each 2D pipeline has a variant per stencil mode
  (`m_pipeline2DAry[blendMode][EStencilMode]`), with the reference as
  dynamic state, so a stencil mode or reference change splits the batch.
  Write variants mask out color and set the fragment shader's
  `DISCARD_TRANSPARENT` constant; the device enables
  `shaderDemoteToHelperInvocation`, which `discard` needs in shaders
  compiled for 1.3. The template's masks are untextured, unrotated quads,
  which clip with the scissor and use no stencil.
- `CVulkanDevice` owns one depth/stencil image (D24S8, else D32S8),
  recreated with the swapchain, shared by both frames in flight, and
  cleared every frame; every pipeline declares its format. 3D uses the
  depth; 2D masks use the stencil.
- 3D meshes have device-local vertex and index buffers.
  `CObjectVisualData3D::createFromData()` uploads its mesh or quad with
  `createMesh()` (any thread; the load thread does) and keeps the index.
  It uploads once per group and VBO name (mesh file or quad UVs), so the
  group's objects that share a mesh share its buffers;
  `CObjectDataMgr::FreeGroup()` frees the group's meshes with
  `deleteMeshGroup()`, which waits for the GPU. Mesh vertices are `CVertex`
  as loaded.
- A 3D draw's MVP and world matrices, color, texture slot, camera world
  position, and light range go in the frame's 3D draw buffer; the mesh
  draws as one instance whose first instance is the draw's index, so the
  shaders read `draws[gl_InstanceIndex]`. `CMatrix` (row vectors) reads as
  the column-major GLSL matrix that multiplies column vectors, so matrices
  copy as they are. `mesh3d.vert` negates clip Y; `perspectiveFovRH()`'s
  depth is already 0 to 1. 3D uses the whole window as its viewport, isn't
  clipped, culls back faces (counter-clockwise with Y up is front), and
  tests and writes depth (nearer wins). 3D pipelines have no stencil
  variants.
- `settings.cfg` `<antiAliasing msaa>` (1, 2, 4, or 8; 1 is off; another
  value throws at startup) sets the sample count, lowered to what the GPU supports for color, depth, and
  stencil (`CVulkanDevice::getSampleCount()`). With more than one sample,
  frames draw into a multisampled color image that's resolved into the
  swapchain image, the depth/stencil is multisampled too, and every
  pipeline uses the count. It's read once at startup.
- `../gameTemplate/CMakeLists.txt` compiles each `data/shaders/*.vert`,
  `*.frag`, and `*.comp` to `name.stage.spv` beside it with `glslc`, and
  rebuilds one only when it or a file it includes changes. The `.spv` files
  are build outputs and ignored by git. Invaders with `-DVULKAN_PI5=ON`
  compiles `data/shaders/pi5/*` to `.spv` there instead, for the Pi 5
  renderer; normal builds compile only `data/shaders/*`.

## Window Resize and Projection

- Windows are resizable on X11, Wayland, and Windows.
- Window implementations push `EVENT_WINDOW_RESIZE`, but resize work is
  deferred to `CDevice::handleResolutionChange()` from the game's event loop.
  `CGame::PollEvents()` keeps the newest size the frame's events sent and
  calls it once after them, so a drag resize recreates the swapchain once
  a frame.
  Never resize the framebuffer, recreate the swapchain, or rebuild projection
  state while rendering.
- Each window tracks the size it last reported and pushes
  `EVENT_WINDOW_RESIZE` only when that changes. A Wayland window that
  configures at a size other than the one it was created with reports it
  once it's created, since the swapchain is made for the created size.
- The 3D viewport is the whole window. Perspective projection uses a fixed
  vertical FOV and adjusts horizontal FOV through the aspect ratio in
  `perspectiveFovRH()`.
- 2D rendering uses an aspect-locked display rectangle centered in the
  window. `CVulkanRender` derives `m_halfDisplay` and `m_displayOffset`
  from `CSettings::getNativeAspectRatio()`. Extra framebuffer space remains
  black after the clear.
- `settings.cfg` `<device><resolution>` is the 2D design size
  (`CSettings::getDeviceSize()`, as the JavaScript engine's device
  resolution) and alone sets `CSettings::m_nativeAspectRatio`. Cameras
  project and ortho culling tests against it. `<display><resolution>` is
  only the starting window size; resizing, or a saved size, must not
  change the design size or the aspect ratio.
- +Y is up in 2D and 3D, as in the JavaScript engine. `render2D()` and
  `mesh3d.vert` negate Y for Vulkan's clip space. UV y1 is the texture's top row, the
  OBJ loader stores `1 - v`, and data ported from the Vulkan engine (Y down)
  gets its Y values negated.
- `perspectiveFovRH`, `perspectiveFovLH`, `orthographicRH`, and
  `orthographicLH` initialize their matrices themselves. Perspective builders
  explicitly set `m_33 = 0`.
- `CCamera::setProjHeight()` changes an orthographic camera's projection
  height and rebuilds its projection and final matrices, for per-camera
  viewports such as the radar strip. `CCamera::reset()` restores the loaded
  transform and visibility, not the projection size.
- Consumers must keep references to managed cameras rather than copies so
  `CCameraMgr::rebuildProjectionMatrix()` updates remain visible.

## Sound System

- `sound/` is custom engine code with no SDL or SDL_mixer dependency. Its
  features and XML follow the JavaScript engine's `library/sound/` so games
  port between engines.
- `CMixEngine` owns an `IAudioDevice`, runs a dedicated audio thread, and mixes
  one channel pool per sound type (`NDefs::EMixBus`: music, ambient, dialog,
  effect). It also keeps a volume and enable flag per type and a master
  volume, which `CSoundMgr` leaves at 1 and on; sound on/off goes through the
  `CSoundMgr` switches instead.
- `audiodevicefactory.cpp` selects ALSA on Linux and WASAPI on Windows. ALSA
  device fallback order is `pipewire`, `pulse`, `default`, then `plughw:0,0`.
- Audio devices own the audio thread. It uses a wait/mix/write loop,
  `snd_pcm_wait` with a 100 ms timeout on ALSA, and event-driven
  `WaitForSingleObject` on WASAPI. Linux uses `SCHED_FIFO`; Windows uses MMCSS
  `"Pro Audio"`.
- Mix internally in F32. ALSA converts to S16LE; WASAPI uses F32 with
  AUTOCONVERTPCM. Hot mixing and clamp loops use guarded SIMD intrinsics:
  SSE (`_mm_mul_ps`, `_mm_add_ps`, `_mm_min_ps`, `_mm_max_ps`) on x86 and
  NEON (`vmlaq_f32`, `vmaxq_f32`, `vminq_f32`) on ARM/AArch64, with scalar
  remainder and fallback loops on other targets.
- WAV is built in; OGG uses stb_vorbis, MP3 uses minimp3, and FLAC uses dr_flac.
  These dependencies are bundled header-only. `NCodecFactory::load()` detects
  formats by magic bytes and decodes the whole file; streamed sounds use
  `loadStreamData()` and `openStream()` instead.
- `CSoundMgr` inherits `CManagerBase` and owns sound data loaded from XML groups.
  `CSound` wraps PCM/stream data, and `CPlayList` supports sequential and random
  playback with anti-repeat shuffle.
- `CMixEngine::shutdown()` must clear play state under the mutex, then stop
  and join the stream thread and free the stream slots, then close the device
  and join its thread. Null sound-data pointers before their owners can be
  destroyed.
- `stream="true"` sounds keep their compressed file bytes in memory
  (`CStreamData`) and decode as they play through an `IStreamDecoder` from
  `NCodecFactory::openStream()`. Only compressed formats (OGG, MP3, FLAC)
  stream; WAV is uncompressed and throws. Streams are mono or stereo.
- `CMixEngine` runs a stream thread that keeps a ring buffer per streaming
  channel filled, resamples to the device rate as it decodes, rewinds looping
  streams, and frees decoders of stopped streams. The audio thread only reads
  ring buffers: it never decodes, allocates, frees, or takes a stream slot's
  mutex. An empty ring plays silence and posts a debug message.
- Every `SWavData` passed to `CMixEngine::playSound()` must outlive playback
  because the mix engine stores a raw pointer.
- Final volume is
  `sound_volume * bus_volume * master_volume * bus_enabled`.
- `play()` takes `bool loop`: play once, or loop until stopped. Volumes are
  0.0–1.0 floats in XML and in the API.
- `CMixEngine::playSound()` returns an `SSoundHandle` (channel plus
  generation). Per-channel calls ignore a handle whose channel has since been
  given to another sound; never control mixer channels by raw index. Channel
  acquisition prefers a free channel; when a bus is full it replaces the
  oldest active non-looping, unpaused channel, so persistent loops (player
  thrust, mini-boss loops, boss alarm) and paused sounds aren't stolen by
  one-shots.
- Sound XML follows the JavaScript engine's format: `<load>` with `type`
  (`music`, `ambient`, `dialog`, `effect`), `stream`, `defaultVolume`,
  `initVolume`, `playOnLoad`, `loop`, `maxVoices`, `pitchRange`, and
  `volumeRange`. Loading throws on unknown attributes or bad values. `ambient`
  exists only in this engine.
- `CSound` keeps one mixer handle per voice (`maxVoices`, from 1 up to its
  type's channel count in `settings.cfg` `<channels>`). `play()` uses
  a free voice or replaces the oldest; a looping play, or a play while a voice
  is paused or looping, stops every voice first. Each play picks its random
  rate and volume once; the mixer channel keeps them through pause and resume,
  and `setVolume()` multiplies the sound volume by each voice's random volume.
- Mixer channels have a 16.16 fixed-point playback rate. Rate 1.0 must stay on
  the original SIMD path (`mixChannel`; SSE on x86, NEON on ARM/AArch64),
  preserving the x86 SSE result bit-identically to unpitched playback; other
  rates use `mixChannelPitched` with linear interpolation and no division,
  allocation, or function calls in the per-frame loop. Streams always play at
  rate 1.0.
- Fades run on the audio thread. `CMixEngine::fadeChannelTo()` ramps a
  channel's volume once per buffer, then does its end action (none, pause,
  stop). `CSound::fadeTo()` fades each voice to the target times its random
  volume; a paused voice takes the result at once. `play()`, `stop()`, and
  `setVolume()` cancel a fade, and `getVolume()` reads the live channel volume
  mid-fade.
- `CSoundMgr` owns named channels (`CSoundChannel`): one sound per purpose,
  such as `"music"`, plus sounds remembered by name. They hold `CSound *`
  into the group maps, so `freeGroup()` must forget the group's sounds,
  including playlist copies, in every channel.
- `CSoundMgr` calls that take a group and ID check playlists first; on a
  playlist they act on the sound it played last (`getCurrentSound()`), except
  `play()`, which plays the next one. Random and sequential `CPlayList`s hold
  copies of sounds with their own voices, so freeing a group frees those
  copies too. A `CSound` copy starts with its own idle voices, and `CSound`
  can't be assigned, so no two objects share a mixer channel. A random
  playlist shuffles a play order, never the sounds, so pointers to its copies
  stay valid. The group calls (`stopGroup`, `pauseLoopingSounds`,
  `resumeLoopingSounds`) cover these copies.
- `freeGroup()` forgets each freed sound in every channel and every script
  playlist (`CSoundMgr::forgetSound()`), because a script step can hold a
  sound from any group that it took off or restored to a channel.
- `pauseAll()` silences the whole mix (`CMixEngine::mixCallback()` mixes
  nothing) and stops script clocks until `resumeAll()`. It never touches a
  channel's own pause flag, so game pauses and resumes made meanwhile keep
  their state, and `isPlaying()` stays true for sounds held this way.
- Script playlists (`playtype` `together` or `inOrder`) run timed `<sound>`,
  `<fade>`, and `<stop>` steps, ported from the JavaScript `playlist.js`.
  Their steps hold `CSound *` into the group maps (no copies), possibly from
  another group named by `group=`, which must already be loaded.
  `freeGroup()` throws while another group's playlist uses the group.
  `CSoundMgr::update()` advances running scripts once per frame. A script
  runs until every step started and it holds no sound; a sound it brought in
  on a channel stays held while it is the channel's sound. `pause()` freezes
  the script clock. Script IDs throw on `setVolume`, `getVolume`, and
  `fadeTo`. `stopGroup()`, `pauseLoopingSounds()`, and
  `resumeLoopingSounds()` also act on a group's scripts.
- The `settings.cfg` `<sound>` tag holds the device values (`frequency`,
  `sound_channels`, `chunksize`); its `<channels>` child holds the mixer
  channel count per type (`music`, `ambient`, `dialog`, `effect`).
  `CMixEngine` sizes its channel list from them once in `init()`, before the
  audio thread starts. A count of 0 (the default for `ambient` and `dialog`)
  means the type is unused: nothing is allocated for it, and loading a sound
  of that type throws.
- `CSoundMgr` holds in-memory on/off switches for all sound and each type, all
  on at startup. `CSound::play()` and `resume()` start nothing while the
  sound's type or all sound is off; sounds already playing keep playing. As
  in JavaScript, `play()` still does its stopping first: it ends a looping or
  paused play and replaces the oldest voice.
- Windows push `EVENT_WINDOW_FOCUS_LOST` and `EVENT_WINDOW_FOCUS_GAINED`;
  `CGame::HandleEvent()` answers them with `CSoundMgr::pauseAll()` and
  `resumeAll()`.

## Settings and Save File

- `settings.cfg` holds only static settings the game reads at startup; never
  write player choices back to it. `CUserSettings` holds them in
  `data/settings/usersettings.json`, which works on every platform.
  `CSettings::loadFromJSON()` reads it after `settings.cfg`; the native aspect
  ratio still comes from `settings.cfg`'s device resolution. Resolution is the windowed size
  (`getResolution()`); full screen fills the desktop. A save file of another
  version starts over.
- `CSettings` also reads two developer-only cursor booleans from the
  `cursor` object inside the `device` group of `settings.json` —
  `hideDuringGamePlay` and `lockToWindow` (default `false`) — applied by
  `CMenuMgr::update()` each frame. They are never written to the save file,
  shown in a settings menu, or cleared by a save version reset. Cursor hiding
  is limited to full screen when `CDevice::canLockMouse()` is false.

## Code Style

- Use header/source pairs named `foo.h` and `foo.cpp`.
- Constructors initialize members and, for the most part, don't call
  singletons or load anything. Put loading and manager calls in a separate
  method such as `Create()`, `init()`, or `load()`, which the owner calls
  after construction (`CGame::Create()` runs inside `main()`'s `try`, so its
  load errors are reported). The usual exceptions are a reference member
  that must bind at construction, such as a game state's `CCamera &`, and
  taking `CCameraMgr::getDefault()`, which is built in code and can't fail.
- File and function headers use `//` lines that open and close with a bare
  `//`. File headers put two spaces after `FILE:` and `DESC:`; function
  headers put one space after `DESC:`, `PARAM:`, `RET:`, and `NOTE:`.
  Continuation lines align under the text:

  ```cpp
  //
  //  FILE:  game.cpp
  //  DESC:  CGame class
  //

  //
  //  DESC: Handle events
  //  PARAM: const CEvent & rEvent - event to handle
  //
  ```

  `../tools/convert_headers.py FILE...` converts old `/******` headers.
  Leave third-party code alone (`sound/dr_libs`, `sound/minimp3`,
  `sound/stb`, `utilities/stb_image.h`, `utilities/xmlParser.*`,
  `utilities/json.hpp`, `utilities/vk_mem_alloc.h`). One
  change is ours: `XMLNode::openFileHelper()` throws
  `NExcept::CCriticalException` with the parser's message (file, error,
  line, column) instead of printing it and calling `exit(255)`; keep it
  through parser updates.
- Name `XMLNode` parameters and variables `xmlNode` (or `childXMLNode` and
  the like), never `node`, which means a `CNode`. Functions that load from
  XML end in `FromXML`, such as `loadTransFromXML()`, and ones that load
  from JSON end in `FromJSON`, such as `LoadListTableFromJSON()`.
- Prefer a single exit point. Avoid guard-clause and mid-function returns when a
  positive conditional block is practical.
- Prefer `if (ptr != nullptr) { ... }` over
  `if (ptr == nullptr) return;`.
- Preserve existing public interfaces and cross-platform behavior unless the
  task explicitly requires an API change.
