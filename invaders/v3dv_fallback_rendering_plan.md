# Plan: V3DV-Compatible Fallback Rendering Path

## Goal
Let the Vulkan library run on hardware Vulkan 1.3 GPUs that lack the bindless
descriptor-indexing features, so Invaders uses the Raspberry Pi 5's V3D GPU
(V3DV driver) instead of falling back to the CPU `llvmpipe` renderer. The
existing bindless path stays the default on GPUs that support it and must
stay byte-for-byte equivalent in behavior on Linux x86 and Windows.

## Findings on the Pi 5 (Mesa 26.2.8, V3DV)
- `vulkaninfo --summary` reports `V3D 7.1.7.0` (Vulkan 1.3.354) as GPU0 and
  `llvmpipe` as GPU1.
- V3DV supports Vulkan 1.3, `dynamicRendering`, `synchronization2`,
  `VK_KHR_swapchain`, `VK_KHR_buffer_device_address`,
  `VK_KHR_descriptor_update_template`, and maintenance extensions.
- V3DV reports these features `false`:
  - `descriptorBindingPartiallyBound`
  - `descriptorBindingSampledImageUpdateAfterBind`
  - `descriptorBindingUpdateUnusedWhilePending`
  - `shaderSampledImageArrayNonUniformIndexing`
  - **`shaderSampledImageArrayDynamicIndexing`** (core Vulkan 1.0 feature)
- V3DV limits: `maxPerStageDescriptorSampledImages = 16`,
  `maxDescriptorSetSampledImages = 64`, `maxPerStageDescriptorSamplers = 24`,
  `maxDescriptorSetSamplers = 96`, `maxPushConstantsSize = 256`.
- The library currently fails V3DV's suitability check in
  `CVulkanDevice::selectPhysicalDevice()` (the four bindless features), so it
  selects llvmpipe and renders on the CPU (~40 fps in Release on the Pi 5).

## Why the current renderer cannot just relax the check
`library/vulkan/vulkanrender.cpp` and `data/shaders/frame.glsl` are built
around one bindless descriptor set (set 0):
- A 4096-entry `texture2D textures[4096]` array, updated with
  `vkUpdateDescriptorSets` from the load thread while frames are in flight
  (requires update-after-bind, update-unused-while-pending, partially-bound).
- Shaders dynamically index the texture array per vertex (`inTexIndex`) and
  combine it with `samplers[2]` using `nonuniformEXT` (requires non-uniform
  and dynamic indexing of sampled-image arrays).
- Even a smaller fixed array cannot be dynamically indexed on V3DV because
  `shaderSampledImageArrayDynamicIndexing` is false. The fallback therefore
  needs a single-texture binding per draw (or per texture batch), not an
  array.

## Suggested design (fallback "single-texture" mode)
- **Device capability mode:** record during `selectPhysicalDevice()` whether
  the chosen device supports the bindless feature set
  (`CVulkanDevice::isBindlessSupported()` / enum). Accept devices that have
  Vulkan 1.3 + dynamicRendering + sync2 + swapchain + present queue but lack
  bindless; treat bindless as an optional enhancement.
- **Device preference:** keep discrete-over-integrated preference as today,
  but never let a `VK_PHYSICAL_DEVICE_TYPE_CPU` device beat a suitable
  hardware GPU just because the CPU driver has bindless. On the Pi, V3DV
  (integrated) must win over llvmpipe (CPU).
- **Logical device features:** only enable the four Vulkan 1.2 bindless
  features in bindless mode; do not request unsupported features in fallback
  mode.
- **Descriptors (set 0):**
  - Bindless mode: unchanged layout (4096 sampled images + 2 immutable
    samplers), unchanged `m_textureSet` and `createTexture()` descriptor
    writes.
  - Fallback mode: set 0 has one `VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER`
    binding (binding 0), no descriptor arrays/update-after-bind. Each frame in
    flight gets its own descriptor pool; after `beginFrame()` waits on that
    frame's fence, reset its pool, allocate/cache descriptor sets for the
    texture+filter pairs used by the frame's draws, and write them with the
    texture view plus the nearest or linear sampler selected by
    `LINEAR_FILTER_BIT`. `createTexture()` still creates the image/view and
    assigns `m_textureSlotVec` slots, but does not update a global descriptor
    set; `deleteTexture()` keeps its `waitIdle()`.
- **Shader variants:** add a fallback compile of the fragment shaders (same
  GLSL sources via a define such as `SINGLE_TEXTURE`), where set 0 binding 0
  is `uniform sampler2D texture0` and `sampleTexture()` samples it directly
  without `GL_EXT_nonuniform_qualifier`, arrays, or `nonuniformEXT`. Keep the
  bindless `frame.glsl` path unchanged. Create pipelines from the variant
  matching the device mode.
- **2D batching:** in fallback mode, include texture slot and filter in the
  2D draw-merge condition so each `SDraw` uses one texture; `render2D()`
  records the texture key per draw. In bindless mode the merge condition
  stays as it is. Draw order is preserved (no reordering).
- **3D draws:** each 3D draw is already its own draw call; in fallback mode
  bind the descriptor set for `draw.texIndex` before each 3D draw.
- **Recording:** in fallback mode bind set 1 once per frame as today; bind
  set 0 per draw (only when the texture+filter changes) with the per-frame
  descriptor set. Keep the current bindless single bind of set 0+1.
- **Textures and threading:** copy the needed `STextureSlot` view under
  `m_textureMutex` before updating a fallback descriptor; keep the existing
  load-thread texture creation working. No script/API changes.

## Suggestions
- Implement the fallback in the library and add the fallback shader variants
  to Invaders first; measure fps on the Pi 5 (expect a large jump versus
  llvmpipe).
- Keep the fallback correct and simple first (per-frame descriptor pool and
  per-texture-set binding). If CPU overhead of per-draw binds is noticeable,
  a later phase can cache descriptor sets per texture/filter across frames
  or retain small per-frame descriptor blocks.
- Add a developer-only way to force fallback mode on a bindless machine for
  testing (e.g. an internal environment variable checked at startup), unless
  testing only on the Pi and a fallback tester is preferred.
- Update all three projects' extra shader compilation rules and data copies
  when the templates are brought in (Phase 2).

## Phases
Each phase ends with testing and Howard's code review; he commits before the
next phase starts.

### Phase 1: Library fallback + Invaders on V3DV (done, committed)
- Add bindless-capability detection and fallback device ranking in
  `CVulkanDevice` (`vulkandevice.cpp/.h`); update `createLogicalDevice()`.
- Branch descriptor creation, `createTexture()`, `endFrame()` recording, and
  `render2D()` batching in `CVulkanRender` (`vulkanrender.cpp/.h`).
- Add single-texture shader variant support in `data/shaders/frame.glsl`
  (`SINGLE_TEXTURE` define / guarded declarations) and compile the fallback
  fragment SPIR-V variants in `invaders/CMakeLists.txt`; load the matching
  variants in `createPipelines()`. Update `.spv` ignore expectations (the
  `*.spv` ignore already covers new files).
- Testing:
  - Pi 5 Debug and Release: startup log shows `V3D 7.1.7.0` selected, not
    llvmpipe; Invaders runs and renders 2D/3D, fonts, stencil masks/clip
    rects, menus, and game restart (`-reload-`) correctly; measure fps
    versus the current llvmpipe ~40 fps.
  - Force/verify both code paths: bindless path still selected on x86 Linux
    / Windows (MinGW rebuild); fallback path exercised on V3DV and, if
    available, via the test override.
  - Confirm no validation errors if validation layers are available.

### Phase 2: gameTemplate and scriptGameTemplate (rolled back / out of scope)
- The template shader fallback changes were rolled back when Phase 3 was
  scoped to Invaders only; `gameTemplate` and `scriptGameTemplate` stay on
  the desktop renderer, shaders, and CMake rules (matching `d8e4ad3`).

### Phase 3: Isolate the Pi 5 rendering device and shaders (implemented, Invaders only)
Goal: revert the local Phase 1 commit (`64bdceb`) so the Windows/Linux Vulkan
renderer and shaders return to their pre-Pi-5 state, then move every Pi 5/V3DV
change into its own Pi 5-only set of files for Invaders.
`64bdceb` is not on `origin/main` (`origin/main` is `d8e4ad3`), so it can be
reverted cleanly (`git revert 64bdceb`, or reset if preferred before pushing).
Linux and Windows builds compile only the original bindless device, renderer,
and shaders; the Pi 5 build compiles a completely separate Vulkan
device/renderer and its own shader set.

Scope: Invaders workspace only. `gameTemplate` and `scriptGameTemplate` get no
Pi 5 device/shader files or build option in this phase; their uncommitted
Phase 2 template changes are restored to `d8e4ad3` (unless told otherwise).

- **Revert Phase 1 commit `64bdceb` and restore shared/pre-Pi-5 files**:
  - Revert `64bdceb` (including its `library/vulkan/vulkandevice.*`,
    `library/vulkan/vulkanrender.*`, `frame.glsl`, CMake fallback rules, and
    doc changes) so shared files match `d8e4ad3`.
  - Restore `library/vulkan/vulkandevice.{h,cpp}`,
    `library/vulkan/vulkanrender.{h,cpp}`, and `invaders/data/shaders/frame.glsl`
    to `d8e4ad3`; normal Invaders builds compile only the original shaders.
  - Restore the uncommitted `gameTemplate`/`scriptGameTemplate` Phase 2
    changes (shader, CMake, AGENTS) to `d8e4ad3`; templates stay untouched.
  - Doc updates (AGENTS.md) go with this phase so both paths are described.
- **New Pi 5 Vulkan device/renderer files** (separate files, not branches in
  the original renderer), e.g. under `library/vulkan/pi5/`:
  - Pi 5 Vulkan device: selects V3DV/V3D (Vulkan 1.3, dynamic rendering,
    synchronization2; no bindless features requested) and keeps the separate
    single-texture renderer's swapchain/device setup.
  - Pi 5 Vulkan renderer: the single-texture implementation (one combined
    image sampler in set 0, per-frame descriptor pools, 2D batches split by
    texture/filter, per-draw descriptor bind) in its own class/files, with no
    bindless code paths.
  - Keep the same `CVulkanDevice`/`CVulkanRender` public API and class names
    in Pi 5-specific headers selected by the build include path, so shared
    call sites (`CDevice`, objectdata, managers, scripts, camera, visual
    components, GUI) stay untouched and are never conditionally compiled.
- **Pi 5-only shaders (Invaders)**:
  - Add a complete separate shader set under `invaders/data/shaders/pi5/`:
    `frame.glsl`, `sprite2d.vert`, `sprite2d.frag`, `mesh3d.vert`,
    `mesh3d.frag`, written as plain single-texture shaders (no
    `SINGLE_TEXTURE` ifdefs, no `EXT_nonuniform_qualifier`, no texture
    array) and loaded by the Pi 5 renderer from `data/shaders/pi5/`.
  - Normal builds compile only `invaders/data/shaders/*`; Pi 5 builds compile
    only `invaders/data/shaders/pi5/*` to `.spv` there.
- **Build selection**:
  - Add explicit CMake option `VULKAN_PI5` (`-DVULKAN_PI5=ON`, default OFF)
    that switches the library source list/include paths between the original
    files and the Pi 5 files, and switches Invaders shader compilation
    between `data/shaders/` and `data/shaders/pi5/`.
  - Add a Pi 5 CMake configure task/preset using the option; existing
    Windows/Linux configure paths stay unchanged.
- **Testing**:
  - Windows MinGW (and Linux x86 if available) build: confirm source list
    and compile commands contain no `pi5` device/renderer/shader files;
    bindless path still works (forced `llvmpipe` on Pi checks it too).
  - Pi 5 Debug and Release with `-DVULKAN_PI5=ON`: V3DV selected, Pi 5
    shaders loaded, Invaders runs; no missing-file or validation errors.
  - Confirm restored shared files match `d8e4ad3` and the Pi 5 code lives
    only in the new Pi 5-specific files/directories.
- Frame pacing/jitter on V3DV Wayland (the blocking FIFO present issue) is
  **not** part of this phase; it stays a separate follow-up phase so the
  isolation change stays behavior-preserving.

### Phase 4: Fallback performance and frame pacing (implemented)
- Profiling on the Pi showed V3DV's Wayland FIFO `vkQueuePresentKHR` blocks
  the main thread (~23 ms) and misses every other refresh (~42 fps), while
  MAILBOX/IMMEDIATE return immediately (~0.15 ms).
- Fix: on the Pi 5 with VSync on, use a non-blocking `MAILBOX` swapchain and
  pace `CVulkanDevice::endFrame()` to 60 fps with a steady-clock schedule
  (reset after a stall). VSync off remains IMMEDIATE/uncapped.
- The Pi 5 renderer also caches its set 0 combined-image-sampler descriptor
  sets per texture slot and filter across frames, rewriting a set only when
  the slot's image view changes (pool grows with `waitIdle` if needed), so
  steady frames do no descriptor allocation or updates.
- Tried and not kept: `VK_KHR_present_wait` (V3DV's presentation feedback
  completes several refreshes late), Wayland frame callbacks, and
  `wp_presentation` pacing; none improved the display cadence over the
  steady-clock cap. The presentation-time protocol files were not kept.
- Testing on the Pi 5 (VSync on): 60.3 fps steady, present call ~0.25 ms,
  frame intervals 16.3–17.2 ms with no alternating 33 ms gaps; game renders
  and loads 185 files. Desktop and Windows builds do not compile the Pi 5
  device, so they are unaffected.

## Decisions (Phase 3)
1. Build switch: explicit CMake option `VULKAN_PI5` (`-DVULKAN_PI5=ON`,
   default OFF); the `CMake Debug/Release (Raspberry Pi)` tasks configure
   `build`/`release` with it, and the Pi build/launch tasks use those same
   directories as desktop builds on their respective platforms.
2. API/headers: same `CVulkanDevice`/`CVulkanRender` names and API in Pi 5
   headers selected by the include path; shared call sites untouched.
3. Scope: Invaders workspace only; gameTemplate and scriptGameTemplate stay
   on the original shared renderer and their uncommitted Phase 2 changes are
   restored to `d8e4ad3`.
4. Pi 5 shaders: `invaders/data/shaders/pi5/`.
5. `.gitignore`: `/invaders/data/shaders/*.spv` broadened to
   `/invaders/data/shaders/**/*.spv`; Pi 5 builds reuse `build`/`release`
   (already ignored).

## Open Questions
None.
