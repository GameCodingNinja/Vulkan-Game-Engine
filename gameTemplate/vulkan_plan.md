# Vulkan Renderer Plan

Replace the software rasterizer (`library/softwareRender/` and the
platform pixel framebuffers) with a Vulkan renderer, keeping everything
above the render layer unchanged: nodes, strategies, GUI, scripts, sound,
input, physics, collision, and all game XML and scripts.

The reference is `~/Development/SDL2-Vulkan-Game-Engine/` (read only). Its
render design is ported where it fits, but not its SDL2, boost signals,
or SOIL dependencies: this engine keeps its own X11, Wayland, and Win32
windows, event queue, gamepad code, and stb_image.

## Where the software renderer touches the engine today

- `CSoftwareRender` (singleton) is called from `game.cpp`, `device.cpp`,
  `camera.cpp` (display rect), `strategy.cpp` (2D batching),
  `menumanager.cpp`, `uiscrollbox.cpp` (clip rect, stencil),
  `scriptvisual.cpp` (additive color), `visualcomponent2d.cpp`, and
  `visualcomponent3d.cpp`.
- `IFrameBuffer` and its X11, Wayland, and Windows implementations own the
  pixel buffer the window shows. `IWindow::GetFrameBuffer()` returns it.
- `CShaderMgr` and `gameTemplate/source/game/softshader.h` hold C++
  per-pixel shaders.
- `CTextureMgr` and `CVertBufMgr` keep pixels and vertices in CPU memory.
- `library/AGENTS.md` forbids GPU APIs and has rasterizer performance
  rules; both change with this work.

Keeping the call sites' shape (`render2D()`, `begin2DBatch()`,
`setClipRect()`, `setAdditiveColor()`, `clearStencilBuffer()`) behind a
new `CVulkanRender` singleton keeps the change contained to the render
layer.

## Design

- **Vulkan 1.3 baseline**, not the reference's 1.0 style: dynamic
  rendering (no render pass or framebuffer objects), synchronization2,
  per-frame buffers for per-draw data (a 3D draw reads its entry by
  instance index), and descriptor indexing (one bindless texture array). This removes the reference's per-object UBO vectors,
  descriptor pools per pipeline, and secondary command buffers per group,
  which were the bulk of its `device.cpp`.
- **Frames in flight:** two, each with a command buffer, fence and
  semaphores, and its own vertex and index buffers for the frame's 2D
  draws (sprites and font strings).
- **2D batching:** `render2D()` transforms each draw's vertices on the
  CPU, as the software renderer does, and appends them to the frame's
  lists in draw order. Each vertex carries its texture's slot, so only a
  pipeline or scissor change splits the batch. A whole frame batches, so
  `begin2DBatch()`/`end2DBatch()` go away.
- **Pipelines** are built in code from a small fixed set, replacing both
  `pipeline.cfg` and the "own shader per draw" rule. Object data's
  `<shader name>` picks the 2D pipeline: `default` (no blending),
  `alphaBlend`, and `tintAlphaBlend`/`solidAlphaBlend` (texel times color);
  other names throw. Phase 3 adds stencil write, test equal, and test not
  equal variants, picked by object data `<stencil>`; Phase 4 adds the 3D
  mesh with Gouraud and Phong variants. No new XML.
- **Clip rect** becomes `vkCmdSetScissor`. **Stencil masks** use a
  depth/stencil attachment cleared once per frame, so nothing calls
  `clearStencilBuffer()`.
- **Additive color** is set once per frame, nothing per draw, and every
  fragment shader multiplies its output by it. Blending is linear, so
  this matches multiplying the finished frame, with no extra pass.
  It's in the per-frame uniform buffer, beside the per-frame 3D draw and
  light buffers.
  `CVisual` scripts don't change.
- **Display rect:** the aspect-locked 2D rect becomes the viewport for 2D
  draws; 3D uses the full swapchain. `getHalfDisplay()`/`getDisplayOffset()`
  stay, so `camera.cpp` and GUI hit tests don't change.
- **Lighting** moves to GLSL. The `CLight` list goes in a per-frame
  storage buffer; Gouraud vs Phong stays a compile-time choice
  (`lightdefs.h`) that picks the shader. Point lights in Phong get real
  positions, fixing today's known gap.
- **Y up** stays. Projection matrices flip Y for Vulkan's clip space in
  one place, so data and math stay as they are.
- **Textures:** stb_image decoding stays. `CTextureMgr` uploads to a
  `VkImage` in the bindless array. 2D samples it nearest with only the
  full-size image, so 1:1 art matches the software renderer exactly; 3D
  samples its mipmaps with linear filtering. Load-thread uploads use their own command pool
  and a submit guarded by a queue mutex, so the startup loading bar keeps
  working. Load counting doesn't change.
- **Vertex data:** 2D needs no GPU copies of `CVertBufMgr`'s quads or the
  font IBO, since `render2D()` reads them on the CPU. Phase 4 gives 3D
  meshes device-local buffers.
- **Shaders:** GLSL in `gameTemplate/data/shaders/`, compiled to SPIR-V
  by CMake with `glslc` at build time into `data/shaders/`; the `.spv`
  files are committed too.
- **Windows:** keep `X11Window`, `WaylandWindow`, `WindowsWindow` and the
  event queue. Replace `GetFrameBuffer()` with a way to create a
  `VkSurfaceKHR` (`VK_KHR_xlib_surface`, `VK_KHR_wayland_surface`,
  `VK_KHR_win32_surface`). Resize stays deferred to
  `CDevice::HandleResolutionChange()`, which recreates the swapchain.
- **Memory:** Vulkan Memory Allocator (VMA), the single MIT header kept
  unmodified in `../vma/` like `box2d/` and `angelscript/`. Group
  loading and freeing sit on top of it.
- **Shutdown:** `vkDeviceWaitIdle()` then free in reverse order. Freeing
  a texture waits for the GPU; groups are freed rarely, so a deferred
  delete queue (as the reference's `AddToDeleteQueue`) waits until one
  needs it.
- **Validation layers** on in Debug builds, with errors raised as
  `NExcept::CCriticalException`.

## Phases

Each phase builds, runs, and ends with testing and Howard's review and
commit. Docs (`library/AGENTS.md`, `gameTemplate/AGENTS.md`,
`roadmap.md`, `README.md`) update in the phase whose changes they
describe.

### Phase 1: Vulkan device, swapchain, and present

- CMake: `find_package(Vulkan REQUIRED)`, shader compile step, link
  `Vulkan::Vulkan`.
- New `library/vulkan/` (instance, physical device pick, logical device,
  queue, swapchain, frames in flight, debug messenger).
- Windows create Vulkan surfaces. The software renderer still draws each
  frame, into a CPU frame buffer that Vulkan copies to the swapchain and
  presents, so the game stays playable until the GPU draws take over.
- Swapchain recreation on resize, minimize, full screen; X11, Wayland,
  Windows.
- Present mode from the existing `VSync` setting.
- Drop "Software Rendering" from titles and docs (`README.md`, both
  `AGENTS.md` titles and overviews, window title, CMake project names)
  and replace the "no GPU rendering APIs" rule with the Vulkan rule.
- Test: the game runs and presents through Vulkan, resizes, toggles full
  screen, minimizes, and closes clean with zero validation errors.

### Phase 2: Textures, 2D sprites, fonts, clip rects, and fades

- Swapchain image views and dynamic rendering into them.
- VMA added to the repo, staging uploads, textures in the bindless array,
  thread-safe uploads from the load thread.
- `CVulkanRender`: the three 2D pipelines, per-frame batching, the
  display rect viewport.
- `CVisualComponent2d` renders through `CVulkanRender`. Fonts go through
  it too, so text moves to the GPU here instead of Phase 3.
- Scissor clip rects (the key bindings scroll box) and the additive color
  (the state fades), so the template keeps working.
- 3D isn't shown from here until Phase 4; the template draws none.
- Test: startup logo, loading bar, and fades, run state backgrounds,
  menus and the key bindings scroll box, load count still matches
  `LOAD_FILE_COUNT`, validation clean, Windows build under Proton.

### Phase 3: Stencil masks (done)

- Depth/stencil image (recreated with the swapchain) and the stencil
  write, test equal, and test not equal pipelines, picked by object data
  `<stencil>`, for textured or rotated masks.
- Test: a textured mask made for the test (the startup logo writing the
  stencil, then solid quads testing equal and not equal) draws the logo's
  silhouette and its outside; all menus still draw as before. The test
  data was removed afterward.

### Phase 4: 3D meshes and lighting (done)

- 3D mesh pipeline, depth buffer, light storage buffer, Gouraud and Phong
  shaders, `CVisualComponent3d`, strategy near/far sorts unchanged.
- MSAA from the new `settings.cfg` entry (default 1, off): the sample
  count on every pipeline, a multisampled color and depth/stencil
  target, and a resolve at the end of the frame.
- Lighting is in world space for both models, which also fixes the
  software Gouraud path's point and spot lights (it measured from the
  clip-space position) and gives Phong real positions.
- Test (with temporary data, removed afterward: the repo's spinning cube
  in a `_run3d_` strategy at a fixed rotation): the cube matches the
  software renderer's under the default lights, apart from linear
  filtering; point, spot, and specular lights light it in Gouraud and
  Phong; MSAA 4 smooths its edges.

### Phase 5: Remove the software renderer (done)

- Ask first, then delete `library/softwareRender/`, the framebuffer
  classes and `IFrameBuffer`, `softshader.h`, `CShaderMgr` (it was only
  the C++ shader registry), and the software-only paths: the 3D unique
  vertex lists and the CPU texture pixels, now freed after upload.
  `EStencilMode` moved to `vulkan/vulkandefs.h`.
- Rewrite the rendering sections of `library/AGENTS.md` (GPU API rule,
  performance rules, 2D Rendering, Lighting, Window Resize) and the
  roadmap.
- Test: clean Debug and Release builds on Linux (X11 and Wayland),
  AddressSanitizer
  run, the 1,000-node strategy stress test, validation clean. The stress
  test was temporary code that replaced 1,000 heads every frame.

Windows: the Win32 code is written alongside the Linux code in each
phase, but Howard builds and runs it on Windows himself; it is not a
phase of this plan.

## Suggestions

- Keep the public render calls' names so the GUI, strategy, and camera
  code barely change; only `CSoftwareRender::Instance()` becomes
  `CVulkanRender::Instance()`.
- Keep both renderers buildable until Phase 5 so each phase can compare
  screenshots against the software output.
- Use dynamic rendering and per-frame buffers: much less code than the
  reference's render pass, per-object UBO, and descriptor pool setup.
- Keep `CThreadPool` for physics and loading; drop the rasterizer's use of
  it.

## Open questions

1. Answered: target Vulkan 1.3 as the minimum (dynamic rendering,
   synchronization2, bindless). Vulkan 1.4 adds little this plan needs.
2. Answered: use VMA.
3. Answered: the additive color goes in a per-frame uniform buffer that
   every shader multiplies by.
4. Answered: keep the engine's own windows. The goal is no SDL2 or SDL3.
5. Answered: CMake compiles shaders with `glslc` at build time, into
   `data/shaders/`, rebuilding a `.spv` only when its source or an
   `#include` it uses changes (`glslc -MD` depfiles). Howard also commits
   the `.spv` files when they change.
6. Answered: Phase 5 removes the software renderer once Linux works,
   before Windows testing.
7. Answered: vsync uses the existing `settings.cfg` `<backbuffer VSync>`
   setting, as the reference does (FIFO when on, falling back to mailbox;
   immediate when off, falling back to FIFO relaxed). Anti-aliasing gets
   a new `settings.cfg` entry, MSAA samples (1, 2, 4, or 8, clamped to
   what the GPU supports), defaulting to 1 (off).
8. Answered: Phase 1 drops "Software Rendering" from titles and docs.
