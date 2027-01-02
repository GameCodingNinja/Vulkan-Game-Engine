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
- **Ask before implementing.** Before implementing anything, ask first to
  develop a plan. Never start implementing on your own.
- **Plans:** a plan has phases, suggestions, and open questions. Write it to
  a Markdown (`.md`) file, with a plain-language summary in a `.txt` file.
  Put both in the root of the workspace unless another place is named. Do
  not place them in `library/` or the root of the repo.
- **Phases:** each phase ends with testing and Howard's code review. He
  commits the phase before work on the next one starts. A phase can't be
  only doc updates; fold doc work into the phase whose changes it describes.

## Workspace, Architecture, and References

This directory is the shared C++26 engine library for the game workspaces
beside it (`gameTemplate`, `invaders`, `scriptGameTemplate`,
`scriptInvaders`). It renders with Vulkan 1.3 and no other graphics API.
Every rule in this file also applies to those workspaces.

- `2d/`, `3d/` — visual components for the 2D and 3D pipelines.
- `vulkan/` — Vulkan device and renderer; `vulkan/pi5/` is the single-texture
  Pi 5 device/renderer.
- `common/` — math, geometry, camera, lighting, and render types.
- `sprite/`, `node/`, `objectdata/` — scene composition and object creation.
- `managers/` — singleton resource managers and the list-table base.
- `ai/` — AI behavior-tree data, loading, manager, and generic nodes.
- `gui/` — controls, menus, menu trees, and menu manager.
- `collision/`, `physics/` — 2D collision and Box2D physics.
- `system/` — windows, devices, gamepads, events.
- `sound/` — audio engine, codecs, and platform backends.
- `script/` — AngelScript manager and bindings.
- `utilities/` — settings, timing, threading, XML/JSON, easing, helpers.

Reference engines for design/implementation patterns (read-only, never edit):
`~/Development/javajcript-webgl-game-engine/gameTemplate/` and
`~/Development/SDL/`.

## AngelScript

- AngelScript 2.39.0 lives unmodified in `../angelscript/`. Each game's CMake
  builds it via upstream CMake plus `angelscript_addons` (`scriptstdstring`,
  `scriptstdstring_utils`, `scriptarray`, `scriptdictionary`, `scriptmath`)
  with `-fno-strict-aliasing`; the library links `angelscript_addons`.
- Scripts add behavior to objects (sprites, controls, menus) or drive a whole
  game through the bindings below plus `SpawnByThread` and dictionary/math
  add-ons.
- C++ games: the startup state calls `CScriptMgr::init()` and registers fade
  bindings (string, globals, color, visual, high-res timer, easing); the load
  thread registers the rest in dependency order (array/string utils,
  size/point/bitmask/timer/settings/device/ActionMgr/sound/sprite/AI/uiControl/
  CMenu/CMenuMgr/strategy/camera/collision/physics). Script-only games register
  all in C++. Free states, strategies, menus, and physics worlds before
  `CScriptMgr::cleanup()`. Script-visible names are stable; no SDL/Boost/non-
  engine dependencies.
- Scripts run on the main thread except load-thread menu controls'
  `prepareOnInit`+`forceUpdate` scripts (no sounds/main-thread state) and
  `SpawnByThread(func, group='')` (`CScriptMgr::spawnByThread()`): it resolves
  a function on the main thread (caller's module if group is empty), runs it
  to its end on a new thread/context, and its error or `Suspend()` is rethrown
  by the next `CScriptMgr::update()` with the call stack. Call
  `waitForThreads()` before shutdown/freeing managers (`cleanup()` joins too).
  For loading only; no bytecode cache, and groups may build on the load thread
  before objects naming them load.
- `CScriptMgr` uses a shared engine lock for update slices and load-thread
  menu init scripts, and an exclusive lock for module builds/`freeGroup()`.
  A `spawnByThread()` function's `Execute()` runs outside that lock with
  mutex-guarded maps, so its binding calls interleave with main-thread frames.
  The main thread may run scripts/`Spawn()`/prepare, but must not touch objects
  or managers the load thread is loading.
- `<scriptList>` entries like `<script active="Control_Active"/>` take optional
  `group`, `prepareOnInit`, `forceUpdate`. `CScriptTable` resolves at load and
  throws on bad data. Fixed keys use position index; other keys follow file
  order and are preparable by key (`keybindReset`, `changed`). `CObject` owns
  the table and `CScriptComponent`; prepare receives the object first (`CSprite
  &`, `uiControl &`, `CMenu &`, or `CObject &`) plus event type/code for event
  scripts. `update()` runs active scripts. `CSprite`, `CUIControl`, `CMenu`
  inherit `CObject`.
- Strategy bindings (`scriptstrategy.cpp`): `CNode` accessors (`getSprite`,
  `getObject`, `getControl`, `getType`/`ENodeType`, `getId`, `getUniqueId`,
  `getRadius`, `getParent`, `findChild`), `getNode()` on `CSprite`/`CObject`,
  `CStrategy` (`create`/`destroy`, `activateNode`/`deactivateNode`, `getNode`,
  `setCamera`, `clear`, `sortActive`, `update`, `render`, active node access,
  `CObject` transforms), and `StrategyMgr` (`getStrategy`, activate/deactivate/
  delete forms, `sort`, list-table loads, `update`, `transform`, `render`,
  `clear`). Nullable lookups may return null; bad names throw. A load-thread
  node's `prepareOnInit`+`forceUpdate` script must not activate strategies.
- Loading bindings: `ObjectDataMgr`/`LightMgr` (list-table loads, `loadGroup`,
  `loadGroupLst`, `freeGroup`, `freeGroupLst`), `FontMgr.loadFromXML`/
  `loadFromJSON`, `ScriptMgr` (list-table loads, `loadGroup`, `freeGroup`,
  `setMaxPoolPercentage`, `call(group, funcName)`, `callBool(group, funcName,
  int arg = 0)`; pooled calls must not `Suspend()`, missing names/suspends/
  errors throw, nonzero `arg` is the bool arg), `StrategyMgr`/`StrategyLoader`
  (list-table loads, `loadGroup`/`load`), `MenuMgr` (list-table/menu-action
  loads, `loadGroup(group, doInit = true)`, `initGroup`, `freeGroup`), and
  `ActionMgr.loadFromJSON`. `ScriptMgr.clear()` isn't bound. Register
  object/light/font/script managers after the script array; strategy/menu/
  action calls register with their types.
- Per-frame: `StrategyMgr.update`/`transform`/`clear`, `MenuMgr.update`/
  `transform`/`render`, `Device.render()`/`beginFrame()`/`endFrame()`,
  `HighResTimer.calcElapsedTime()`, `StatCounter.incCycle()`. `Device.render()`
  begins a frame, draws active strategies then menus, and ends it; a C++ loop
  doing this must not call it from script too. Those `StrategyMgr` and
  `Device` frame calls throw during a strategy pass (`CStrategyMgr::isInPass()`).
- `NScriptCamera` binds `CCamera` (CObject transform/visibility, `toOrthoCoord`,
  `toScreenCoord`, `inView`, `inViewX`, `inViewY`, `inViewWrapped`,
  `getProjSize`, `reset`) and `CameraMgr` (`getDefault`, `get`,
  `addToTransList`, `removeFromTransList`, `clearTransList`, `transform`,
  `rebuildProjectionMatrix`, `reset`), and adds `CStrategy::render(camera)`/
  `getCamera()`. Register after `CPoint` and `NScriptStrategy`; register
  `NScriptStatCounter` with it. `CameraMgr.clear()` isn't bound.
- Event queue: after C++ calls `CActionMgr::enableEventQueue()` (off by
  default), `handleEvent()` queues each event with its action hits; the game's
  `PollEvents()` calls `clearQueue()` before polling (capacity kept). Scripts
  get `CEvent` (value type: `type` plus `getCode`, `getKeyCode`, `isRepeat`,
  `getButton`, `getMousePos`, `getMouseRelPos`, `getWheel`, `getPadId`,
  `getAxis`, `getAxisValue`, `getResize`; wrong event type throws),
  `EEventType`/`EActionPress`, and on `ActionMgr`: `pollEvent`, `isQueueEmpty`,
  `clearQueue`, `getActionId`, `wasAction(event, id, press = EAP_DOWN)`,
  frame-wide `wasActionEvent`, `wasEvent`, `wasGameEvent`,
  `wasKeyboardEvent`/`wasMouseBtnEvent`/`wasGamepadBtnEvent` (names from
  `controllerMapping.json`; unknown names throw; OS repeats don't count),
  mouse positions, `resetLastUsedDevice`, and menu lookup/rebind calls.
- `scriptcleanup.h` registers `CScriptCleanup`, a slot for `void f()`: one group
  sets it with `set(@func)`, another calls it through C++ (groups are separate
  modules). Games register a global (`scriptInvaders` uses
  `scriptCleanupCallback`); `CScriptMgr::cleanup()` clears it before discarding
  modules. Synchronous cross-group calls use `ScriptMgr.call`/`callBool`
  (target must not `Suspend()`).
- `scriptai.cpp` binds `AIMgr` (`registerHead`/`Leaf`/`Condition`/`Group` with
  behavior lookup in the calling module, `loadFromXML`, `hasAI`, `deleteAI`,
  `clear`, `clearGroups`, `create(name[, CSprite&])`, `destroy`, `getGroup`,
  `getTime`, debug `setDebug`/`getActivePath`), `IAIGroup` (`update`, `clear`),
  `AIHead` (`execute`, `recycle`, `resetTree`, `getInstanceId`, `getName`,
  `debugPath`, `getNodeData`, `getSprite`, `getGroup`), and `AINodeData` (ids,
  behavior/type/condition, timings, scripts, result). AI is main-thread only;
  `CAIMgr` records its constructing thread, so register `NScriptAI` on the main
  thread or construct `CAIMgr::Instance()` there first. No script-table `ai`
  option; AI scripts create trees through `AIMgr`. `cleanup()` calls
  `CAIMgr::cleanup()` first.
- Counted handles: `CNode`, `CObject`, `CSprite`, `CStrategy`, and `uiControl`
  are `CScriptRef<T>` proxies (`scriptref.h`), never objects. `CNode`/`CObject`
  create them in `getScriptRef()` and detach the pointer in destructors; handles
  do not keep objects alive. Using a freed handle throws, except
  `CStrategy::destroy()` with a dead node (warning, no-op). Bindings use
  `NScriptObject::Get<T>()`, `ToRef()`, `WRAP_REF()`, and
  `RegisterCountedType()`/`Register(..., true)`. Returning a handle adds a
  reference; taking one (`@`, not `@+`) releases it. Counts aren't atomic.
  Scripts receive their owner via `CObject::getScriptArg()` (proxy); `CMenu`
  and manager globals aren't counted, so `CMenu` returns itself.
- Errors abort with `NExcept::CCriticalException`; build failures list every
  compiler message. C++ exceptions inside scripts become script exceptions via
  `SetTranslateAppExceptionCallback`; `executeScript()` rethrows with the call
  stack, so bindings need no try/catch. Register value types with
  `asGetTypeTraits<T>()`; the autowrapper handles at most four arguments, so
  write longer calls as generic calls (`scriptsound.cpp`, `scriptcollision.cpp`).
- Scripts change player choices through `Settings` (full screen, dead zone,
  sound switches), `Device.changeResolution()`, and `ActionMgr` key bindings;
  `Settings.saveSettings()` and `ActionMgr.saveToFile()` write
  `data/settings/usersettings.json`, never `settings.json`. Script sound
  volumes are 0–1 floats.

## Load Count, Timer, and Easing

- `NGenFunc::IncLoadCount()` counts each finished file load; `GetLoadCount()`
  reads it from any thread for loading bars (scripts call the global
  `GetLoadCount()`). XML opens use `NParseHelper::openFile()`, never
  `XMLNode::openFileHelper()` directly, so they count. JSON opens use
  `NJsonParseHelper::openFile()` (via `NGenFunc::FileToBuf()`), counting once;
  textures, OBJ meshes, sounds (`NCodecFactory`), and scripts (`FileToBuf`)
  count where read. Every new load path must count.
- `utilities/timer.h` (`CTimer`, bound in `scripttimer.cpp`) counts
  milliseconds with `HighResTimer.getTime()` and accumulates elapsed time when
  checked. `expired(resetOnExpire, disableOnExpire)` returns the disabled
  value while disabled (default false); `reset(interval = -1)` clears
  elapsed/disabled keeping the interval unless a nonnegative one is passed;
  `set` changes and resets; plus `setExpired`, `pause`/`resume`,
  `getElapsedTime`, `getInterval`/`setInterval`, `isDisabled`, `isPaused`,
  `setDisableValue`. Scripts own non-copyable timer value types.
- `utilities/easing.h`/`.cpp`: `NEasing` curves and `CEasing`: `linear`,
  `in`/`out`/`inOut` of `Quad`, `Cubic`, `Quart`, `Sine`, `Circ`, `Back`,
  `Bounce`, `Elastic`, `Pow`, mapping [0, 1] to 0..1. All are
  `EasingFunc(float t, float a, float b)`: back amount in `a` (1.7 typical);
  elastic amplitude `a` (below 1 taken as 1) and period `b` (1 and 0.3
  typical); pow power `a`; others ignore `a`/`b`. `CEasing::init` takes
  seconds, `execute()` uses frame milliseconds, and `a`/`b` default to 0, so
  back/elastic callers pass theirs. `scripteasing.cpp` binds `CEasing`,
  `NEasing::EEasing`, and `NEasing::ease(type, t, a = 0, b = 0)`; bad enum
  values or nonpositive elastic period/pow power throw. Register
  `NScriptEasing` before scripts use it.

## GUI

- `gui/` XML controls: label, button, sub control, button list, check box,
  slider, progress bar, scroll box, and meter derive from `CUIControl` (unknown
  `controlType` throws). Meter/progress bar can be a node's `UI_CONTROL`
  payload; controls render with the given camera. Progress bars clamp values
  to min/max on set/increment/range change. Controls and sprites use fixed
  script keys `CUIControl::SCRIPT_KEYS` in `EControlState` order (state changes
  prepare by index); other `<script key>` entries follow file order, and
  `prepareSpriteScript(key)` prepares a non-state script (e.g. `changed`) on
  every sprite.
- Actions: XML `action_event` dispatches `NMenuEvent::ACTION_EVENT` with the
  execution action CRC16 as code and control as data1; script-set
  `script_execute` prepares `executionAction` as a control script key (e.g.
  `keybindReset`) before its `execute` script.
- `NMenuEvent` (from 0x8000) carries no strings: targets are name CRC16s,
  transitions carry `CMenu *` (null means any menu), controls carry the control
  (compared only). `ACTION_EVENT` (0x801B) carries execution-action CRC16;
  global `CalcCRC16(string)` matches names like `restart_game`. State events
  start 0x9000, gameplay 0x9100. `CONTROL_STATE_CHANGE` routes to controls'
  `onStateChange()`, sub controls route to children. Collision quads are world
  coords, Y up; hit tests convert window pixels via
  `toOrthoCoord(p) - camera.getPos()`.
- `CMenuMgr` turns `menu_action.json` (or XML) actions into menu events,
  resolving names to `CActionMgr` IDs at load; call `handleEvent()` after
  `CActionMgr::handleEvent()`. Scroll repeat runs in `update()` from frame
  time; only a tree's top and visible menus update/transform. `update()`
  applies `device.cursor`: hide during gameplay per `hideDuringGamePlay`, stay
  hidden in menus while the last device is gamepad, lock while windowed and
  hidden per `lockToWindow`; when `CDevice::canLockMouse()` is false (Wayland
  without `zwp_pointer_constraints_v1`) hiding happens only in full screen.
  It calls `CDevice` only when the hide state changes.
- Menu load errors throw naming menu/file/control: unknown types/actions/
  states, duplicate names, missing root/default/`to_menu`/`to_tree` targets,
  bad slider/progress ranges, or bad sprite indexes.
- Scroll boxes update, transform, render, and send events only to visible rows.
  An untextured unrotated quad `<stencilMask>` becomes a clip rect (no stencil
  needed for rows); other masks write stencil and rows must test it. The wheel
  scrolls only the box under the mouse. While `CActionMgr::isAction()` is false
  (key capture), `CMenuMgr` sends only raw key/mouse-button/gamepad-button
  releases to trees; the control event script gets the key/button code.
- Interface (HUD) trees throw (`interfaceTree="true"`). Only `<menu
  type="modal">` is supported; it ignores Escape/Toggle/Back while the top menu
  is idle, and a running control action keeps the menu active so its own
  Back/Close still closes it.
- Script bindings (`uiControl`, `CMenu`, `MenuMgr`) expose the menu API.
  Nullable lookups return `uiControl@` (`findControl`, `getActiveControl`);
  type-specific calls (e.g. `getToggleState`) throw on other types.
  `CMenu.getName()` returns the name. `MenuMgr` binds loading, activation,
  update/transform/render, query, and `allow`; C++ games call directly. End a
  transition with `DispatchEvent(NMenuEvent::TRANS_IN, NTransCode::END, menu)`
  (the `CMenu@` overload) so only that tree sees it; omitting the menu ends
  every tree's top transition. A slider prepares `execute` on left/right
  release, mouse release after drag, and drag end by deactivation/reset, plus
  `select`/`change`.

## Node and Strategy

- `CNode` is a generic tree: parent/children (`getChildren()` span), CRC name,
  ids, and one payload (`CObject`/`CSprite`/`CUIControl`) through raw
  `CObject *` dispatched by `m_type`, freed in the destructor. `setPayload()`
  sets the payload's `CObject::getNode()` back pointer. `CCompositeNode : CNode`
  groups payloads and runs `init`/`update`/`transform`/`render`/`calcRadius`.
  One class serves one or many; leaf nodes allocate no branch. Never add
  per-payload classes or use `variant`/`visit`/lambdas for dispatch. Methods are
  non-virtual except `~CNode()` (deleting children as `CNode`). Every
  composite-tree node is `CCompositeNode` (`static_cast` walks); C++ uses
  pointers, scripts proxies.
- Object nodes hold plain `CObject`, passed to scripts as `CObject &`;
  `CCompositeNode::update()` runs payload scripts before children. The factory
  loads payloads (visibility, transforms, scripts, font) but prepares nothing.
  `CCompositeNode::init()` runs once on a head after overrides: creates physics
  bodies, prepares `prepareOnInit` scripts, and inits UI controls.
- `calcRadius()` covers a head payload plus every child with
  `useSizeForRadiusCalc` (default true): offset x + width w counts as
  `2|x| + w`, scaled by ancestors. Node id is its `CNodeDataList` index; radius
  lives on `CCompositeNode`; `render()` skips hidden nodes/children.
- `CNodeData` finds one `<object>`/`<sprite>`/`<uiMeter>`/`<uiProgressBar>`
  payload among child `<node>`s (none/two throws). Max 256 nodes (8-bit ids);
  two named nodes can't share a CRC. Names are only `uint16_t m_crcName` via
  `NGenFunc::CalcCRC16()`; `findChild()` takes CRC, no `getName()`. Children use
  a lazily allocated `SBranch`; `m_parent` is always present.
- Strategies group CObjects/CSprites/in-game UI controls into XML node trees,
  owned by `CStrategy : CObject` as `unique_ptr<CCompositeNode>` head nodes; the
  strategy transform parents every head. `loadFromFile()` reads `.strategy`
  templates; `create()` without one builds a single-sprite node from object
  data using the given group or `defaultGroup` (none throws).
- `create`/`activateNode`/`deactivateNode`/`destroy`/`clear` only change a
  head's `EHeadState`. `update()` runs active heads, activates queued heads
  (transform+update in index order, so new nodes activate the same frame),
  removes deactivated/deleted heads in one compacting pass keeping render order,
  then runs a pending sort. Heads render in activation order until `sortActive(
  order = Z_DESCENDING, type = STD_SORT)` records a request and sorts next
  `update()`. `Z_DESCENDING` sorts by `getPos().z` highest first (lowest z on
  top in 2D); `Z_ASCENDING` reverse. `NEAR_FIRST`/`FAR_FIRST` sort 3D heads by
  depth in the strategy camera view matrix from last frame's transformed
  positions (near for opaque, far for blending). Children draw in tree order.
  `STD_SORT` may reorder equal heads; overlapping equal-z 2D heads need
  `STABLE_SORT`. Later-activated heads go last until sorted. Destroying a named
  head frees its map key at once (heads hold a pointer to it); only heads can
  be destroyed. Script exposes `ESortOrder`/`ESortType`. `render(camera)` culls
  heads by position/radius per cull type; `CVulkanRender` batches 2D draws.
- `CStrategyMgr : CManagerBase` owns strategies by name; `addStrategy` loads
  list-table files for the name or makes an empty strategy. It runs active
  strategies in activation order; `sort()` orders them once by `getPos().z`
  highest first with `std::sort` only when called. Changes during a pass are
  checked immediately and applied after it (sort after queued changes),
  allowing scripts to delete their own strategy; `clear()` frees all at once
  (not during a pass). Only the main thread changes/sorts; other threads throw.
- `CStrategyLoader : CManagerBase` loads `.loader` files from a list table
  mapping groups like `-run-` to files (`loadGroup()` throws on unknown).
  Each `<strategy>` is added (duplicates throw), gets camera/lights/`<object>`
  transform, creates `<node>` instances; only the main thread may apply
  `activate="true"`. A loader `<node>` passes itself to `create()` before
  `init()` so every script is prepared once. Head payload and child `<node
  name>` overrides set visibility, transforms, sprite `frameIndex`, and
  `<script prepare="key">`; mismatched payloads, other content, or preparing a
  `prepareOnInit` script throws. Radius is calculated after overrides. Object
  data is reusable creation detail; strategy XML holds instances. `UI_CONTROL`
  is for in-game sprite controls, not menus.

## Collision

- 2D collision only (`collision/`, `objectdata/objectcollisiondata2d.*`).
- Object data has one `<collision filterCategoryBits filterMaskBits
  collisionSignal>` with one shape: `pointList` (`<point>`), `circle`,
  `lineList` (`<line>` two points), `rectList` (`<rect>`), or `polygonList`
  (`<polygon>`, 3+ points). Every shape needs `radius` or `radiusFromVisual`
  (not both); `radiusModifier` adds to unsquared radius; `pointsToModelView`
  treats art pixels as top-left; `optionalPointCheck` lets a polygon find
  shapes inside;
  rects use `rectFromVisual`, `rectAsSizeModifier` (with `rectFromVisual`), or
  `rectToModelView`. Bits accept decimal or `0x` (`NParseHelper::loadBits()`).
  Object `<collision>` replaces default; bad data throws naming the object
  (including inside-out rects). `CObjectCollisionData2D::createFromData()`
  converts shapes to centered Y-up model space and sets final squared radius.
- `CSprite` owns `CCollisionComponent2D` when its 2D data has collision
  (`getCollisionComponent()`, else null). `transform()` updates transformed
  shapes only when the matrix changed or after enable/offset; radius scales
  with the matrix (parents included). Checks allocate nothing and count in
  `CStatCounter`.
- `checkForCollision(strategy, checkChildren)` walks active heads
  (`getActiveNodes()`), skipping heads being deactivated/deleted, plus children
  when asked; returns the first hit sprite, never the checker. A target counts
  when enabled and the checker's category bits share a bit with its mask bits.
  Uses last transform positions (scripts run before current transform); check
  each strategy separately, nearest first.
- Pairs: circle/rect/polygon hit every shape; point hits circle/rect/polygon;
  line hits circle/line/rect/polygon; point-point and point-line never hit.
  Broad phase uses `2 × (r1² + r2²)`; circle-circle exact; line-circle clamps to
  the segment. Rects are axis aligned, so rotating sprites use polygons. A
  line/rect wholly inside another shape only hits with `optionalPointCheck`.
- `sweepForCollision(strategy, moveX, moveY, maxStep, checkChildren)` checks the
  start and each step before the move's end, stopping at first hit;
  `offsetTransform()` shifts the component's own shape/center until the next
  transform. Both are point/circle only and throw otherwise; `maxStep` > 0 and
  moves finite with at most `MAX_SWEEP_STEPS` (256) steps.
- One signal slot: `CCollisionComponent2D::setSignal(std::function<void(CSprite
  &, CSprite &)>)` / `clearSignal()`. A hit by a checker whose data sets
  `collisionSignal` calls it before returning. The slot is copied as a
  `shared_ptr` per check (no allocation), may be cleared/replaced from the
  callback; empty clears it. A state sets it in `Init()` and clears when freed.
- `scriptcollision.cpp` binds on `CSprite`: `checkForCollision`,
  `sweepForCollision`, `offsetCollision`, `setCollisionEnable`,
  `isCollisionEnabled`, `hasCollision`, `setCollisionFilterMaskBits`,
  `getCollisionFilterMaskBits`, and polygon count/point queries. All but
  `hasCollision()` throw without collision data. `SetCollisionSignal(@func)`
  points the slot at a script function holding a reference; null clears. Runs
  to its end on a pooled context (`CScriptMgr::call()`) and must not
  `Suspend()`. `CScriptMgr::cleanup()` clears it.

## Physics

- Box2D 3.2.0 unmodified in `../box2d/`; each game adds it as a subproject and
  the library links `box2d`. Box2D 3 uses ids (`b2WorldId`, `b2BodyId`); fixtures
  are shapes. Physics is Y up; Y-down source data negates Y.
- Object `<physics world>` has `<body type linearDamping angularDamping
  fixedRotation>` and `<fixtureList>` of `<fixture shape radius chainLoop
  friction density restitution sensor>`, optional `<collisionFilter
  categoryBits maskBits groupIndex>`, `<vertList>` of `<vert x y>`, and
  `<sizeMod top bottom left right>`. Shapes: circle (radius px), polygon (3–8
  verts, or none for object rect adjusted by size mods), edge (2 verts), chain
  (2+, 3 for loop, one-sided, not sensor). Verts are top-left art pixels. Body
  overrides defaults; fixtures update defaults in order.
  `CObjectPhysicsData2D::createFromData()` converts to centered Y-up model
  space; bad data throws naming the object. The 2D `runData.lst` default shows
  every member.
- `CPhysicsWorld2D` loads `<physics2d>`: `<settings active threaded>`,
  `<gravity x y>` (m/s²), `<stepping velocity position fps>`, `<conversion
  pixelsPerMeter>`, optional `<beginContactListener group script>`/
  `<endContactListener group script>`. `(velocity + position) / 2` (min 1) is
  Box2D's sub-step count. `fixedTimeStep()` runs at most 5 steps a frame and
  drops the rest after a stall; `getTimeRatio()` is leftover step fraction;
  `variableTimeStep()` steps frame time. A world steps only while active.
  `threaded="true"` splits Box2D's solver across `CThreadPool` before rendering
  uses the pool.
- `CPhysicsWorldMgr2D : CManagerBase` loads one world per list-table group
  (`LoadGroup`, `FreeGroup`, `getWorld`, `clear`). Game states step worlds
  before strategy updates. `gameTemplate/data/objects/2d/physics/` holds an
  unloaded example.
- `CPhysicsComponent2D` gives a sprite its body (pixels/radians).
  `CSprite::initPhysics()` creates it in its data's named world (must be
  loaded); `CCompositeNode::init()` creates bodies disabled after loader
  overrides. Only sprites in node trees get bodies; bodies live in strategy
  space, child pose from ancestors, shapes scaled by scale. Unequal X/Y scale
  throws. Moving a strategy/parent doesn't move bodies.
  `CStatCounter::IncPhysicsCounter()` counts bodies.
- After a step, moved bodies get poses from Box2D move events. After scripts
  run, `CCompositeNode::update()` blends the last two poses by world time ratio
  (relative to parent for children); settled heads stay put. `setTransform()`
  jumps and wakes the body. Angles become rotations with exact cos/sin
  (`CPhysicsComponent2D::makeRot()`), never `b2MakeRot()`.
- `CStrategy` enables a head's bodies on activation and disables them when the
  head leaves at update end; freeing a node destroys its body. Components check
  `b2World_IsValid()` as well as `b2Body_IsValid()` (body validity ignores
  world generations and can match a reused slot).
- After each step the world sends Box2D contact/sensor begin/end events to C++
  signals (`setBeginContactSignal()`/`setEndContactSignal()`; empty clears),
  then contact scripts with both sprites, sensor first; destroyed shapes are
  skipped. Scripts run to completion through `CScriptMgr::call()` outside the
  step and may move bodies, create/destroy nodes, delete strategies, but must
  not `Suspend()`. A sprite freed by the C++ signal skips the script. A listener
  that steps/frees its world throws. Listeners resolve at load and must match
  funcdef `ContactListener` (`void f(CSprite &, CSprite &)`), so register
  `NScriptPhysics` and build the script group before loading.
- Box2D isn't thread safe: never touch a world on the main thread while the
  load thread creates bodies in it.
- `scriptphysics.cpp` binds on `CSprite`: `setPhysicsTransform(x, y, angle = 0,
  resetVelocity = true)`, `setLinearVelocity`, `getLinearVelocity` (`CPoint`),
  `setAngularVelocity`, `getAngularVelocity`, `applyLinearImpulse`,
  `applyForce`, `applyAngularImpulse`, `applyTorque` (all `wake = false`),
  `setPhysicsAwake`, `isPhysicsAwake`, `isPhysicsEnabled`, `hasPhysics`. All
  but `hasPhysics()` throw without a body. Pixels for positions/velocities/
  impulses/forces (forces px/s²); radians for angles; Box2D units for torque/
  angular impulse. Filters come from object data; bodies live with nodes.
  `CPhysicsWorld2D` binds `fixedTimeStep`, `variableTimeStep`, `setActive`,
  `isActive`; `PhysicsWorldManager2D` global binds list-table loads,
  `createWorld`, `destroyWorld`, `getWorld`, `clear`. A world handle is valid
  until its group is destroyed.

## Build, Language, and Performance

- Use CMake 3.25+ and C++26 (MSVC builds C++23 with `/std:c++latest`).
  MSVC builds use the static runtime (`/MT`, `/MTd` for Debug) so the games
  need no VC++ redistributable. Supported platforms are Linux (X11 and Wayland)
  and Windows. Build through a game workspace: `cmake -S ../gameTemplate -B
  ../gameTemplate/build -DCMAKE_BUILD_TYPE=Debug`, then `cmake --build
  ../gameTemplate/build`.
- Performance rules for CPU hot loops (sound mixer, `render2D()` vertex
  transforms, and other per-frame work over many items); drawing belongs to
  the GPU:
  1. Use bit shifts instead of division for power-of-two operations.
  2. Minimize branching and memory access in inner loops.
  3. Use threading and platform SIMD intrinsics for performance-critical paths.
  4. Guard intrinsics by architecture as `common/matrix.h` does: `__m128`/
     `__m128i` and `_mm_*` on x86; NEON (`float32x4_t`, `vld1q_f32`,
     `vst1q_f32`, `vmlaq_f32`, etc.) on ARM/AArch64, with scalar remainder
     and fallback paths.
  5. Keep inner loops tight: avoid function calls, virtual dispatch, and heap
     allocation. Frame lists keep capacity between frames, so steady-state
     frames allocate nothing once grown.

## 2D Rendering and Lighting

- 2D draws on the GPU through `CVulkanRender`. No per-draw options in the
  common path: different behavior gets its own pipeline. GUI art uses
  `tintAlphaBlend`; solid fills use `solidAlphaBlend`.
- `CTextureMgr` loads textures with stb_image (`utilities/stb_image.h`) built
  for JPEG (baseline/progressive), PNG, TGA, HDR (converted to 8-bit), and
  BMP. Another format needs its `STBI_ONLY_*` define in
  `texturemanager.cpp`. A null texture is a solid draw sampling slot 0's white
  texture.
- Object data `<stencil mode="write|test_equal|test_not_equal" ref="1"/>`
  selects stencil state. Write draws no color and writes `ref` where the texel
  isn't fully transparent (everywhere for solids). Stencil clears to 0 each
  frame, so tests draw nowhere (equal) or everywhere (not equal) outside an
  earlier mask.
- Scripts set the global additive color via `CVisual` (`scriptvisual.cpp`,
  registered after `CColor`); fades use it. `CVulkanRender::setClipRect()`
  (window pixels, x2/y2 exclusive) clips 2D until `clearClipRect()`.
  `CCamera::toOrthoCoord()`/`toScreenCoord()` convert through the
  aspect-locked display rect.
- Text: `CFontMgr` loads fonts listed in `font.json` or XML (BMFont `.fnt` +
  `.png`). A 2D object with genType `font` becomes a `CVisualComponentFont`;
  drive via `CSprite::setFontProperties()` or `loadFontPropFromXML()`, then
  `createFontString()`. Glyph quads are one reused mesh, rebuilt only when the
  string/properties change. All strings share one font IBO
  (`CVertBufMgr::CreateDynamicFontIBO()`) that grows to the longest string and
  can move, so fonts fetch it before each draw. `\n` breaks a line; `|` is
  ordinary.
- Gouraud (per-vertex) and Phong (per-pixel) lighting are compile-time
  choices in `common/lightdefs.h` (mutually exclusive). The selection sets the
  3D shaders' `PHONG` specialization constant: Gouraud lights vertices in
  `mesh3d.vert`, Phong lights pixels in `mesh3d.frag`.
- `common/light.h` defines Ambient, Directional, Point, and Spot lights. Spot
  cones use `m_innerCone`/`m_outerCone` cosines of half-angles. Lighting is
  world space: normals use only the world matrix rotation/scale (never
  view/projection); positions, light positions, and specular camera position
  are world positions. `computeLighting()` in the shaders' `frame.glsl`
  computes ambient, N·L diffuse, reflected specular, radial and spot-cone
  falloff, clamped to 1, multiplying texel (and color with `tintAlphaBlend`).
- `CVulkanRender::render3D()` adds each draw's light list to the frame buffer
  once per frame (matched by address), color × intensity. No lights or an
  empty group uses defaults: ambient 0.2 and a directional light into screen.
- `CSprite::render(const CCamera &)` passes model matrix and camera to
  `CVisualComponent3d`, which builds MVP/world matrices. `CLightMgr` follows
  the `CManagerBase` list-table/group pattern; light XML root is `<lightList>`.
  `CSprite::setLights()` stores a raw pointer on `CVisualComponent3d`, so the
  light vector must outlive the sprite; capture manager results as
  `const auto &`, not `auto`.

## Input

- Windows push key, mouse button, motion, `EVENT_MOUSE_WHEEL`; one wheel notch
  is 1.0, +y up, +x right; wheel maps to no actions. `CWindowsWindow` drops
  mouse motion events whose screen position is unchanged, since `ClipCursor`
  emits those for cursor locking and they would otherwise switch the active
  device back from the gamepad. Leaving full screen for windowed mode
  (`CWindowsWindow::SetFullScreen()`, `CX11Window::SetFullScreen()`, and
  `CWaylandWindow::SetFullScreen()`) shows and unlocks the cursor and clears
  the last-used device so the player can use the mouse; the next mouse or
  gamepad input reapplies the normal cursor state.
- Cursor control: `CDevice::setMouseVisible(bool)`/`IWindow::SetMouseVisible`
  and `SetMouseLocked(bool)` are applied by `CMenuMgr::update()` (no script
  bindings). Native implementations: X11 blank `XDefineCursor` + `XGrabPointer`
  confined to window; Windows `WM_SETCURSOR`/`SetCursor(nullptr)` + `ClipCursor`;
  Wayland null cursor via `wp_cursor_shape_manager_v1` or `libwayland-cursor`,
  confine via `zwp_pointer_constraints_v1`. Wayland protocol files
  (`xdg-shell`, `xdg-decoration`, `plasma-shell`, pointer constraints, cursor
  shape, tablet-v2) live in `system/`. Focus loss releases lock/shows default;
  regain reapplies; `Show(false)`/`Destroy()` reset; repeat calls do nothing.
- `CGamepadMgr`: Linux evdev `/dev/input` + inotify hotplug; Windows XInput
  (empty slots checked 1/s) plus Raw Input for other pads via message-only
  window (`RIDEV_INPUTSINK`, `RIDEV_DEVNOTIFY`). `NGamepadMapping`
  (`system/gamepadmapping.h`) parses SDL's `gamecontrollerdb.txt`
  (`platform:Linux`/`platform:Windows`, last matching GUID wins with `crc:`,
  version ignored), numbers/maps like SDL (guesses missing Linux mapping; Sony
  pads swap BTN_X/BTN_Y). Linux opens database nodes or BTN_GAMEPAD, excluding
  sensor/touchpad/mouse nodes; skips Steam virtual pad `28de:11ff` unless
  `SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD` is set. Steam Input sets
  that and `SDL_GAMECONTROLLER_IGNORE_DEVICES`;
  `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT` and `@file` work; env vars read
  once in `init()`. Windows Raw Input uses DirectInput numbering matching SDL
  GUIDs; `IG_` pads stay XInput; unlisted Raw Input ignored. Links `hid`,
  `xinput9_1_0`; DB loads via `FileToBuf()` and counts. `CGame` calls `init()`
  after window creation, `poll()` after `PollEvents()`, `setFocus()` on focus
  changes, `cleanup()` in `~CGame()`. Events
  `EVENT_GAMEPAD_ADDED`/`REMOVED`, `BUTTON_DOWN`/`UP`, `AXIS`. Sticks ±32767
  (+y up), triggers 0–32767; triggers past half and sticks past 0.2 plus dead
  zone also act as buttons. Unfocused pads read idle; pad IDs are lowest free,
  reused after removal.
- `CActionMgr` loads bindings from `controllerMapping.json`; every pad drives
  the same actions. `getControllerPosLeft()`/`Right()` return -1..1 (+y up)
  past the round `CSettings` dead zone, from the furthest pad; a stick inside
  dead zone doesn't count as using gamepad. `CGame::HandleEvent()` calls
  `CActionMgr::handleEvent()` once per event before states see it; states query
  `wasAction(id, press)` with IDs from `getActionId()` resolved once. Max 64
  actions; OS repeats hit none.
- Rebinding (`resetAction()`) changes memory; `saveToFile()` saves,
  `resetKeyBindingsToDefault()` saves its reset. Only configurable
  player-visible bindings enter the save file; `loadFromSaveFile()` copies them
  back onto the mapping so mapping-file changes still load.
- Action groups: exclusive (toggle/escape, checked always), menu
  (`menu_action.json` actions, checked only while menu open), gameplay (rest).
  Menu action loading calls `CActionMgr::setActionGroups()`. Menu/gameplay may
  share a key; two in one group can't. Binding to another group member's
  configurable key in the same group moves the key and sets the other to `---`
  (not swap); `resetAction()` reports `unboundAction`, `keybindbtn.as` redraws
  the row. A key shared with an exclusive action in another group, or a hidden
  binding in the same group (ARROW UP for `menu_up`), is refused:
  `resetAction()` returns empty with `configurable` false and changes nothing.

## Vulkan

- `CVulkanDevice` needs Vulkan 1.3 with dynamic rendering and synchronization2,
  picks a GPU whose graphics queue presents to the window (discrete first), and
  uses two frames in flight. No SDL: each window supplies its surface extension
  and creates its surface with `vulkan_xlib.h`/`vulkan_wayland.h`/`vulkan_win32.h`.
- `-DVULKAN_PI5=ON` builds `vulkan/pi5/` (same class names/API, shadowing
  desktop headers) for GPUs without bindless (e.g. V3DV) and defines
  `VULKAN_PI5` for the library (Pi 4 and Pi 5 builds): needs Vulkan 1.3,
  dynamic rendering, synchronization2, presenting queue; prefers hardware,
  requests no bindless. Set 0 binds one combined image sampler per draw, cached
  per texture slot/filter across frames (rewritten after `waitIdle()` when a
  view changes; freed with texture; pool grows with `waitIdle`). 2D batches
  split on texture/filter. Shaders live in each game's `data/shaders/pi5/`.
  With VSync on, Wayland uses non-blocking MAILBOX when available and caps
  `endFrame()` to 60 fps with a steady clock (V3DV FIFO blocks/misses
  refreshes); X11 and others use FIFO. On Pi 4 X11 keep `xcompmgr` disabled
  (`killall xcompmgr`; `sudo raspi-config nonint do_xcompmgr 1`): it throttles
  and tears.
- Swapchain `B8G8R8A8_UNORM`. `settings.json` `device.backbuffer.VSync` picks
  FIFO on; immediate, FIFO relaxed, FIFO when off. On Windows, with VSync on,
  each frame waits for its present with `VK_KHR_present_wait` (2 s timeout,
  skipped on timeout or if unsupported) because the default layered DXGI
  present path doesn't block FIFO presents; Linux and Pi 5 keep their existing
  behavior. Before hiding the window or destroying the device,
  `waitForLastPresent()` uses `VK_KHR_present_wait` for any still-queued FIFO
  present (immediate skips; waiting can stall quit).
- Frame: `CVulkanRender::beginFrame()` collects draws; state renders;
  `endFrame()` runs `CVulkanDevice::beginFrame()` (wait fence, acquire image,
  begin dynamic rendering cleared black), records draws, then
  `CVulkanDevice::endFrame()` (submit/present). CPU work precedes acquire.
  `CDevice::handleResolutionChange()` calls `recreateSwapchain()` and
  `CVulkanRender::setDisplaySize()` between frames. `beginFrame()` recreates
  after out-of-date/suboptimal and skips the frame (no command buffer) when the
  window has no area, sleeping 10 ms until it returns. Replaced swapchains'
  render-done semaphores are retired and freed `MAX_FRAMES_IN_FLIGHT` + 1
  frames later (device idle doesn't cover present waits).
- Memory: Vulkan Memory Allocator 3.5.0 unmodified in `utilities/vk_mem_alloc.h`
  (`VMA_IMPLEMENTATION` in `vulkandevice.cpp`). Desktop requires bindless
  descriptor indexing (partially bound, update after bind, update unused while
  pending, nonuniform sampled image indexing); the load thread writes new slots
  while frames use others. `sampleTexture()` marks image/sampler/combined
  sampler `nonuniformEXT`. Pi 5 samples one `sampler2D` per draw and builds
  per-frame texture sets after waiting on the frame fence.
- One queue serves frames and load-thread uploads; every submit, present, and
  `waitIdle()` holds the queue mutex. `immediateSubmit()` records/submits/waits
  for one-time commands one call at a time from any thread.
- Debug builds enable `VK_LAYER_KHRONOS_validation` when installed; the callback
  records the first error and `create()`/`beginFrame()`/`endFrame()` throw it on
  the main thread as `NExcept::CCriticalException`. Failed Vulkan calls throw.
- `CGame::~CGame()` calls `CVulkanRender::destroy()` then
  `CVulkanDevice::destroy()` while the window exists. Don't free Vulkan in
  `~CDevice()` (Vulkan statics are built after `CDevice`'s and destroyed first).
- `CVulkanRender` draws 2D/3D in add order. `render2D()` transforms vertices to
  clip space on CPU and appends to frame lists; consecutive 2D draws with the
  same pipeline, stencil state, clip rect, and viewport merge (one GPU draw per
  run, including viewport changes). `render3D()` adds one draw per mesh.
  `endFrame()` copies lists to per-frame host-visible buffers that grow as
  needed. No begin/end batch call.
- Textures: bindless array `MAX_TEXTURES` (4096) plus two immutable clamp
  samplers: nearest (full-size, exact 1:1) and linear with trilinear mipmaps.
  `<texture filter="nearest|linear">` (`ETextureFilter`): default nearest 2D,
  linear 3D; other values throw. Each 2D vertex/3D draw carries texture slot
  (`CTexture::m_index`) with top bit `LINEAR_FILTER_BIT` so texture/filter
  changes don't split batches; `sampleTexture()` splits via bit. Slot 0 is a
  1×1 white texture. `CTextureMgr::load()` uploads via `createTexture()` (any
  thread; blits mipmaps); slot table/descriptor writes use a mutex and
  update-after-bind; `deleteTexture()` waits for GPU. Textures are
  `B8G8R8A8_UNORM`.
- `<shader name>` picks `EBlendMode`: `default` (none), `alphaBlend`,
  `tintAlphaBlend`, `solidAlphaBlend`; unknown throws. Pipelines share
  `sprite2d.vert`/`.frag` and `mesh3d.vert`/`.frag`; `TINT` and blend state differ.
- Aspect-locked 2D display rect (`getHalfDisplay()`, `getDisplayOffset()`) is
  the 2D viewport. `setClipRect()` becomes scissor until `clearClipRect()`.
  `CDevice::setViewport(x,y,w,h)` maps design-space rect through display rect
  to window pixels; `clearViewport()` restores full display.
  `CVulkanRender::setViewport()` takes window pixels.
- Set 0 = textures/samplers (desktop) or one combined sampler per draw (Pi 5).
  Set 1 (per frame in flight) = frame uniform (additive color), 3D draw data,
  lights, declared for every shader in `frame.glsl`. Grown buffers rewrite the
  set before recording. No push constants. `CVisual` additive color writes once
  per frame; every fragment shader multiplies by it.
- 2D pipelines vary by stencil mode (`m_pipeline2DAry[blendMode][EStencilMode]`);
  reference is dynamic state (mode/reference change splits batch). Write
  variants mask color and set `DISCARD_TRANSPARENT`; device enables
  `shaderDemoteToHelperInvocation`. Template masks are untextured unrotated
  quads using scissor.
- `CVulkanDevice` owns one depth/stencil image (D24S8 else D32S8) recreated with
  swapchain, shared by both frames, cleared each frame; all pipelines declare
  format. 3D uses depth; 2D masks use stencil.
- 3D meshes have device-local vertex/index buffers.
  `CObjectVisualData3D::createFromData()` uploads mesh/quad via `createMesh()`
  (any thread), once per group and VBO name (mesh file or quad UVs), so shared
  meshes share buffers; `FreeGroup()` calls `deleteMeshGroup()`, which waits for
  GPU.
- 3D draw data (MVP/world matrices, color, texture slot, camera world pos,
  light range) is in the frame buffer; meshes draw as one instance, first
  instance = draw index (`draws[gl_InstanceIndex]`). `CMatrix` row-vector
  storage reads column-major in GLSL; matrices copy unchanged. `mesh3d.vert`
  negates clip Y; `perspectiveFovRH()` depth is already 0..1. 3D uses whole
  window viewport, no clipping, back-face culling (CCW with Y up front), depth
  test/write, no stencil variants.
- `settings.json` `device.antiAliasing.msaa` (1,2,4,8; else throws at startup)
  is lowered to GPU support (`getSampleCount()`); >1 draws to multisampled
  color resolved to swapchain and multisampled depth/stencil; all pipelines use
  the count. Read once.
- Each game's CMake compiles `data/shaders/*.vert/.frag/.comp` (or
  `data/shaders/pi5/*` with `-DVULKAN_PI5=ON`) to `name.stage.spv` beside it
  with `glslc` (depfile rebuilds on includes); `.spv` is git-ignored.

## Window Resize and Projection

- Windows are resizable on X11, Wayland, and Windows. `EVENT_WINDOW_RESIZE` is
  deferred: `CGame::PollEvents()` keeps the newest size and calls
  `CDevice::handleResolutionChange()` once after events, so drag resize
  recreates the swapchain once a frame. Never resize framebuffer/swapchain or
  rebuild projection while rendering. Windows report size only on change; a
  Wayland window configured at another size than created reports once created
  (swapchain uses created size).
- Fullscreen transitions re-center windowed windows on X11 and KDE Wayland
  (including compositor-initiated exits from full screen). Desktop Wayland
  builds hide a centered windowed first frame (`wp_alpha_modifier_v1`,
  decoration off) before requesting startup full screen so KWin has valid
  centered restore geometry for the first exit, send
  `xdg_toplevel_unset_fullscreen` immediately on exit, and wait for the
  windowed configure before resizing the swapchain and applying the
  plasma-shell center position, so the first windowed commit is acknowledged
  in the windowed state, at the picked size and centered. Raspberry Pi builds
  (`VULKAN_PI5`, both Pi 4 and Pi 5) defer the Wayland unset until the next
  poll and the plasma-shell center until the windowed configure arrives,
  matching labwc's first-frame sizing.
- 3D uses whole-window viewport; perspective has fixed vertical FOV and derives
  horizontal FOV via aspect in `perspectiveFovRH()`. 2D uses an aspect-locked
  display rect centered in the window (`CVulkanRender::m_halfDisplay`,
  `m_displayOffset`) from `CSettings::getNativeAspectRatio()`; extra area stays
  black.
- `settings.json` `device.resolution` is 2D design size (`getDeviceSize()`) and
  alone sets native aspect ratio; orthographic cameras and 2D layout use it,
  perspective uses window aspect. `display.resolution` is only starting window
  size; resizing/saved size never changes design size or aspect ratio.
- +Y is up in 2D/3D; `render2D()` and `mesh3d.vert` negate Y for clip space. UV
  y1 is texture top row; OBJ loader stores `1 - v`; Y-down source data negates
  Y. `perspectiveFovRH/LH` and `orthographicRH/LH` initialize their matrices
  themselves; perspective builders set `m_33 = 0`.
- `CCamera::setProjHeight()` changes ortho projection height and rebuilds
  projection/final matrices for per-camera viewports (e.g. radar strip).
  `CCamera::reset()` restores loaded transform/visibility, not projection size.
  Keep camera references (not copies) so `rebuildProjectionMatrix()` stays
  visible.

## Sound System

- `sound/` is custom audio (no SDL/SDL_mixer); XML follows the reference
  engine's `library/sound/` format. `CMixEngine` owns `IAudioDevice`, a dedicated
  audio thread, one channel pool per `NDefs::EMixBus` (music/ambient/dialog/
  effect), per-type volume/enable, and master volume. `CSoundMgr` keeps master
  at 1/on and has its own sound switches.
- `audiodevicefactory.cpp` picks ALSA (Linux) or WASAPI (Windows). ALSA tries
  `pipewire`, `pulse`, `default`, `plughw:0,0`, outputs S16LE with F32 mixing,
  `snd_pcm_wait` 100 ms, SCHED_FIFO. WASAPI uses F32 with `AUTOCONVERTPCM`,
  `WaitForSingleObject`, MMCSS `"Pro Audio"`. Hot mixing/clamp loops use guarded
  SSE (x86) or NEON (ARM/AArch64) with scalar fallback.
- Codecs: WAV, OGG (stb_vorbis), MP3 (minimp3), FLAC (dr_flac), headers bundled.
  `NCodecFactory::load()` detects magic bytes and decodes whole files;
  `loadStreamData()`/`openStream()` handle streams.
- `CSoundMgr : CManagerBase` loads XML groups; `CSound` wraps PCM/stream data;
  `CPlayList` supports random, sequential, and scripted `together`/`inOrder`
  playlists. `CMixEngine::shutdown()` clears play state under mutex, stops/joins
  the stream thread, frees stream slots, closes device, joins the audio thread.
- `stream="true"` keeps compressed bytes in `CStreamData` decoded via
  `IStreamDecoder`; only OGG/MP3/FLAC stream (WAV throws), mono or stereo. A
  stream thread fills per-channel ring buffers, resamples to device rate,
  rewinds loops, frees stopped decoders; audio thread only reads rings (no
  decode/alloc/free/slot mutex); empty rings play silence and log. Streams play
  at rate 1.0. `SWavData` passed to `playSound()` must outlive playback.
- Mix volume = sound × bus × master; disabled/paused channels/buses skip.
  `play()` takes `loop` and `resetVolume`; volumes are 0–1 floats.
  `playSound()` returns `SSoundHandle` (channel + generation); per-channel calls
  ignore stale handles; never use raw channel indexes. Acquisition prefers a
  free channel, else replaces oldest active non-looping unpaused channel;
  persistent loops (thrust, mini-boss loops, boss alarm) and paused sounds
  aren't stolen; no replaceable channel returns an invalid handle.
- Sound XML `<load>` attrs: `id`, `file`, `type` (`music`/`ambient`/`dialog`/
  `effect`), `stream`, `defaultVolume`, `initVolume`, `playOnLoad`, `loop`,
  `maxVoices`, `pitchRange`, `volumeRange`; unknown attrs/bad values throw.
  `CSound` keeps one handle per voice (`maxVoices` up to type channel count in
  `settings.json` `sound.channels`). `play()` uses a free voice or replaces the
  oldest; looping play or play while paused/looping stops all voices first.
  Each play picks random pitch/volume once, preserved through pause/resume;
  `setVolume()` multiplies volume by each voice's random volume.
- Channels use 16.16 fixed-point playback rate. Rate 1.0 uses SIMD `mixChannel`
  (SSE x86/NEON ARM; x86 SSE bit-identical to unpitched); other rates use
  `mixChannelPitched` with linear interpolation, no division/allocation/calls.
- Fades run on the audio thread. `fadeChannelTo()` ramps once per buffer then
  runs end action (none/pause/stop). `CSound::fadeTo()` fades each voice target
  × random volume; paused voice takes result at once. `play()`, `stop()`,
  `setVolume()` cancel a fade; `getVolume()` reads live mid-fade volume.
- `CSoundMgr` owns named `CSoundChannel`s (e.g. `"music"`) and remembered
  sounds holding `CSound *` into group maps, so `freeGroup()` forgets the
  group's sounds (including playlist copies) in every channel and script
  playlist (`forgetSound()`). Group/ID calls check playlists first; on a
  playlist they act on last played (`getCurrentSound()`), except `play()`
  advances. Random/sequential playlists hold sound copies with their own
  voices; freeing a group frees copies. `CSound` copy has idle voices and can't
  be assigned; random shuffle play order, not sounds (copy pointers stay
  valid). Group calls `stopGroup`, `pauseLoopingSounds`, `resumeLoopingSounds`
  cover copies/scripts. `freeGroup()` throws while another group's playlist
  uses the group.
- `pauseAll()` silences mix (`mixCallback()` mixes nothing) and stops script
  clocks until `resumeAll()`; channel pause flags and `isPlaying()` stay true.
- Script playlists (`together`/`inOrder`) run timed `<sound>`/`<fade>`/`<stop>`
  steps holding `CSound *` into group maps (another group named by `group=`
  must be loaded). `CSoundMgr::update()` advances scripts once a frame. A
  script ends when all steps started and it holds no sound; a sound on a
  channel stays held while it is that channel's sound. `pause()` freezes script
  clocks. Script IDs throw on `setVolume`/`getVolume`/`fadeTo`. `stopGroup`/
  `pauseLoopingSounds`/`resumeLoopingSounds` also act on group scripts.
- `settings.json` `sound` holds `frequency`, `sound_channels`, `chunksize`;
  `sound.channels` holds per-type mixer counts. `CMixEngine` sizes channels once
  in `init()` before the audio thread starts. A 0 count (default
  `ambient`/`dialog`) means unused; loading that type throws.
- `CSoundMgr` keeps in-memory all/type on/off switches (all on initially;
  `CUserSettings` restores saved switches in `init()`). `play()`/`resume()`
  start nothing while off; already playing continue. `play()` still
  stops/replaces first. Windows focus loss/gain calls
  `CSoundMgr::pauseAll()`/`resumeAll()`.

## Settings and Save File

- `data/settings/settings.json` holds static settings read at startup; never
  write player choices back to it. It contains `display.resolution` (starting
  window size/fullscreen), `device.resolution` (2D design size/native aspect),
  `device.projection`, `device.backbuffer.VSync`, `device.antiAliasing.msaa`
  (1/2/4/8), `device.gamepad.stickDeadZone` (0–1 fraction), `device.cursor`
  developer booleans, and `sound.*`.
- `CUserSettings` stores player choices in `data/settings/usersettings.json` on
  every platform: resolution, full screen, stick dead zone (saved as 0–1
  fraction; older percentage saves accepted), sound switches, and key bindings.
  `CSettings::loadFromJSON()` reads `settings.json`, then `CUserSettings`
  overrides. Resolution is the windowed size (`getResolution()`); full screen
  fills the desktop. A save of another version starts over; save failures are
  reported without throwing.
- `CSettings` also reads developer-only `device.cursor.hideDuringGamePlay` and
  `device.cursor.lockToWindow` (default false) from `settings.json`, applied by
  `CMenuMgr::update()` each frame. They are never saved, shown in menus, or
  cleared by a save reset. Cursor hiding is limited to full screen when
  `CDevice::canLockMouse()` is false.

## Code Style

- Use header/source pairs named `foo.h` and `foo.cpp`.
- Constructors initialize members and, for the most part, don't call
  singletons or load anything. Put loading and manager calls in a separate
  method such as `Create()`, `init()`, or `load()`, which the owner calls after
  construction (`CGame::Create()` runs inside `main()`'s `try`, so its load
  errors are reported). The usual exceptions are reference members that must
  bind at construction, such as a component's immutable data reference, and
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
  `utilities/json.hpp`, `utilities/vk_mem_alloc.h`). `XMLNode::openFileHelper()`
  throws `NExcept::CCriticalException` with the parser's message (file, error,
  line, column); keep that behavior through parser updates.
- Name `XMLNode` parameters and variables `xmlNode` (or `childXMLNode` and the
  like), never `node`, which means a `CNode`. Functions that load from XML end
  in `FromXML`, such as `loadTransFromXML()`, and ones that load from JSON end
  in `FromJSON`, such as `LoadListTableFromJSON()`.
- Prefer a single exit point. Avoid guard-clause and mid-function returns when a
  positive conditional block is practical.
- Prefer `if (ptr != nullptr) { ... }` over `if (ptr == nullptr) return;`.
- Preserve existing public interfaces and cross-platform behavior unless the
  task explicitly requires an API change.
