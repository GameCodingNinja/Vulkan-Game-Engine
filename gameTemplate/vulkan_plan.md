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
  push constants for per-draw data, and descriptor indexing (one bindless
  texture array). This removes the reference's per-object UBO vectors,
  descriptor pools per pipeline, and secondary command buffers per group,
  which were the bulk of its `device.cpp`.
- **Frames in flight:** two, each with a command buffer, fences and
  semaphores, and a per-frame linear upload buffer for dynamic vertices
  (2D batches, font strings).
- **2D batching:** `begin2DBatch()`/`end2DBatch()` collect quads into the
  per-frame vertex buffer and record as few draws as possible, keeping draw
  order. A pipeline, scissor, or stencil change splits the batch.
- **Pipelines** are built in code from a small fixed set, replacing both
  `pipeline.cfg` and the "own shader per draw" rule: 2D textured
  (`tintAlphaBlend`), 2D solid (`solidAlphaBlend`), 2D font, each with
  stencil write, test equal, and test not equal variants; 3D mesh with
  Gouraud and Phong variants. Object data `<stencil>` maps to the variant;
  no new XML.
- **Clip rect** becomes `vkCmdSetScissor`. **Stencil masks** use a
  depth/stencil attachment cleared once per frame; `clearStencilBuffer()`
  becomes a no-op or a scoped clear.
- **Additive color** lives in a per-frame uniform buffer with the camera
  matrices and lights, bound once per frame; every fragment shader
  multiplies its output by it. Blending is linear, so this matches
  multiplying the finished frame, with no extra pass and nothing added
  per draw. `CVisual` scripts don't change.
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
  `VkImage` with mipmaps and puts it in the bindless array. Load-thread
  uploads use their own command pool and a transfer submit guarded by a
  queue mutex, so the startup loading bar keeps working. Load counting
  doesn't change.
- **Vertex data:** `CVertBufMgr` creates device-local buffers for static
  meshes and quads; the shared font IBO becomes one device buffer that
  grows (re-fetched before each draw, as now).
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
- **Shutdown:** `vkDeviceWaitIdle()` then free in reverse order; a
  per-frame deferred delete queue frees GPU objects of freed groups once
  the GPU is done with them (as the reference's `AddToDeleteQueue`).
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

### Phase 2: Textures, buffers, and 2D sprites

- Depth/stencil image (recreated with the swapchain), swapchain image
  views and dynamic rendering into them.
- VMA added to the repo, staging uploads, textures in the bindless array,
  thread-safe uploads from the load thread.
- `CVertBufMgr` on GPU buffers; 2D textured and solid pipelines; 2D
  batching; display rect viewport.
- `CVisualComponent2d` renders through `CVulkanRender`.
- Test: startup logo and loading bar, run state backgrounds, load count
  still matches `LOAD_FILE_COUNT`.

### Phase 3: Fonts, GUI, clip rects, stencil, additive color

- Font pipeline and shared font IBO; `CVisualComponentFont`.
- Scissor clip rects and stencil variants for scroll boxes.
- Additive color for the state fades.
- Test: all menus (pause, settings, key bindings, confirmation), scroll
  box clipping, fade in and out, text.

### Phase 4: 3D meshes and lighting

- 3D mesh pipeline, depth buffer, light storage buffer, Gouraud and Phong
  shaders, `CVisualComponent3d`, strategy near/far sorts unchanged.
- MSAA from the new `settings.cfg` entry (default 1, off): the sample
  count on every pipeline, a multisampled color and depth/stencil
  target, and a resolve at the end of the frame.
- Test: the 3D strategies and lights render as before, Phong point lights
  now lit.

### Phase 5: Remove the software renderer

- Ask first, then delete `library/softwareRender/`, the framebuffer
  classes and `IFrameBuffer`, `softshader.h`, the C++ shader parts of
  `CShaderMgr`, and the software-only paths in the managers.
- Rewrite the rendering sections of `library/AGENTS.md` (GPU API rule,
  performance rules, 2D Rendering, Lighting, Window Resize) and the
  roadmap.
- Test: clean Debug and Release builds on Linux (X11 and Wayland),
  AddressSanitizer
  run, the 1,000-node strategy stress test, validation clean.

Windows: the Win32 code is written alongside the Linux code in each
phase, but Howard builds and runs it on Windows himself; it is not a
phase of this plan.

## Suggestions

- Keep the public render calls' names so the GUI, strategy, and camera
  code barely change; only `CSoftwareRender::Instance()` becomes
  `CVulkanRender::Instance()`.
- Keep both renderers buildable until Phase 5 so each phase can compare
  screenshots against the software output.
- Use dynamic rendering and push constants: much less code than the
  reference's render pass, UBO, and descriptor pool setup.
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
