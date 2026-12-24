# Roadmap

## Completed features

- **GUI / menus:** the Vulkan GUI is ported into `library/gui/`. The run
  state starts behind the pause menu, with settings, key bindings, and exit
  confirmation menus.
- **Game save file:** `data/settings/usersettings.json` holds the window size, full
  screen, stick dead zone, and key bindings. `settings.json` is never
  written.
- **Strategy system:** `CStrategy`, `CStrategyMgr`, and `CStrategyLoader`
  own the node trees, give them cameras and lights, and run their scripts.
  The startup screen and run state are strategies defined in
  `data/objects/strategy/`. A stress test of
  1,000+ nodes with heads created and destroyed every frame runs clean
  under AddressSanitizer.

- **Strategy z sorting:** `StrategyMgr.sort()` orders the active
  strategies by z, and `CStrategy::sortActive()` orders a strategy's heads
  by z (2D) or by depth from its camera, near first for opaque 3D or far
  first for blending, with `std::sort` or `std::stable_sort`. Sorts run
  only when called.

- **Gamepad support:** `CGamepadMgr` reads pads through evdev on Linux
  (with hotplug), mapped by SDL's `gamecontrollerdb.txt` or SDL's guessed
  mapping, and on Windows through XInput, plus Raw Input with the
  database's Windows lines for other pads. Gamepad bindings drive the menus,
  can be rebound in the key bindings menu, and save; the stick dead zone
  applies to `ActionMgr.getControllerPosLeft()`/`Right()`.

- **State fades:** as in Vulkan, the startup screen runs `State_FadeOut`
  when the load is done and the run state runs `State_FadeIn`, through the
  `CVisual` additive color.

- **Easing:** `NEasing` curves and `CEasing` in `library/utilities/`,
  bound to AngelScript with the `NEasing::EEasing` enum.

- **Vulkan renderer:** Vulkan 1.3 on the engine's own X11, Wayland, and
  Windows windows (no SDL), replacing the software rasterizer the engine
  started with (`vulkan_plan.md`). 2D draws batched sprites, text, menus,
  clip rects, stencil masks, and fades; 3D draws meshes with Gouraud or
  Phong lighting. Optional MSAA, VSync from the settings, and textures in
  a bindless array uploaded from the load thread.

- **Lighting:** ambient, directional, point, and spot lights, with Gouraud
  or Phong shading chosen at compile time.

- **Text:** BMFont fonts drawn through font sprites.

- **Window resize:** resizable windows on X11, Wayland, and Windows, with a
  fixed vertical FOV in 3D and an aspect-locked display rect in 2D.

- **Node system:** `CNode` and `CCompositeNode` trees of objects, sprites,
  and UI controls, defined in XML.

- **Sound system:** custom mixer (ALSA and WASAPI) playing WAV, OGG, MP3,
  and FLAC, with streaming, pitch and volume ranges, fades, playlists, and
  script playlists, following the JavaScript engine's XML.

- **AngelScript:** scripts drive sprites, menus, controls, strategies, and
  state fades, with Vulkan's script names.

- **Loading screen:** assets load on a thread behind a progress bar that
  counts loaded files.

- **Collision:** the JavaScript engine's 2D collision, with its XML: point,
  circle, line, rect, and polygon shapes, collision filters, sweeps for
  fast objects, and a collision signal, from C++ and from scripts.

- **Counted script handles:** script handles to nodes, objects, sprites,
  strategies, and UI controls are counted proxies, so a handle kept after
  its object is freed gives a script error instead of a crash.

- **2D physics:** Box2D 3.2 bodies on sprites in node trees, heads and
  children, from the JavaScript engine's physics XML, Y up. Worlds step on a
  fixed or variable step, serially or across the thread pool, and sprites
  blend between steps. Contact and sensor events reach C++ signals and
  each world's contact scripts, and scripts move bodies with Vulkan's
  names.

- **Script-only game support:** the library has what a game written
  entirely in AngelScript needs: loading object data, lights, fonts,
  scripts, strategies, menus, and bindings; cameras; strategy and menu
  updates and `Device.render()`; the frame timer and stat counter; an
  event queue on `ActionMgr`; `SpawnByThread` for loading; and the
  dictionary and math add-ons. A bad XML file throws instead of exiting.

- **Script game template:** `scriptGameTemplate` is `gameTemplate`
  written entirely in AngelScript: a small C++ host runs the script's
  `main()`, and the game loop, startup state with its load thread, and
  run state are scripts (`scriptGameTemplate/script_template_plan.md`).

## In progress

- Howard tests the Vulkan renderer and the script game template on
  Windows.

## Deferred until needed

- AI
- Attached controls with mouse input. Buttons and other UI controls as node
  payloads attached to game objects (such as a button on a ship). The game
  passes mouse events to the strategy, which hit tests its active, visible
  control nodes with its own camera; collision quads follow the node's world
  transform, and the controls' state scripts respond as in the menus. Open
  menus take the mouse first, and a used event isn't passed to gameplay.
  Orthographic cameras only at first; perspective needs a ray cast.

## Obsolete

- Gamepad rumble.
- Interface (HUD) trees; a tree with `interfaceTree="true"` throws.
- Object pool for created heads.
- Stencil masking in 3D.
- Reparenting or removing children at runtime.
- Swapping a node's payload at runtime.
- Render order beyond insertion order and the strategy z and camera depth
  sorts

## Related Amp threads

- Vulkan renderer plan and phases: https://ampcode.com/threads/T-01a2746f-cee8-7621-a8f6-02c825f8afc0

- Strategy z sorting (phases 1–3): https://ampcode.com/threads/T-01a273c7-e68d-70d3-a142-6e5c3391c570
- Gamepad support: https://ampcode.com/threads/T-01a26af1-8d84-7145-85a5-e06f4c062d9b
- Strategy system (phases 1–6): https://ampcode.com/threads/T-01a2658a-f58a-72f0-b59c-43576b8244c4
- Node system: https://ampcode.com/threads/T-019e7ea2-2534-7510-85cb-c3981e089fca
- Sound system (original): https://ampcode.com/threads/T-019e7968-91d3-7414-abbc-4efd2dfa272b
- Sound system (JavaScript features, phases 1–7): https://ampcode.com/threads/T-01a256d5-1317-714e-b72d-03f723d71563
- GUI port (phases 1–10): https://ampcode.com/threads/T-01a25bca-88c3-757a-8b1f-2ac8ee5704f0
- Window / engine setup: https://ampcode.com/threads/T-019e2984-b888-72d3-9afc-504a301e9821
- Build / launch setup: https://ampcode.com/threads/T-019e28b5-4fba-72ab-a524-221cd301ea12
- Windows build: https://ampcode.com/threads/T-019e2e58-c542-7436-bc41-3a51b4e128f3
- AngelScript port: https://ampcode.com/threads/T-01a25ab8-025a-76b8-b5b6-0db93fd04832
- Collision system (phases 1–4): https://ampcode.com/threads/T-01a26f32-79a7-75a3-b026-168f9dbb4a42
- Counted script handles (phases 1–4): https://ampcode.com/threads/T-01a26fd9-472b-7001-8f3e-6a322c8c80b4
- Box2D 2D physics (phases 1–5): https://ampcode.com/threads/T-01a2701f-f731-7124-83ee-a4ff3ca7e958
- Script-only game support (phases 1–4): https://ampcode.com/threads/T-01a27f35-0ffa-7736-938d-c5bbfbb539a5
- Script game template (phases 1–4): https://ampcode.com/threads/T-01a284f6-c76a-746d-a4bd-e82f6ab29696
