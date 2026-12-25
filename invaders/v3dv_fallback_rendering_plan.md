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

### Phase 1: Library fallback + Invaders on V3DV (current)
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

### Phase 2: gameTemplate and scriptGameTemplate (deferred)
- Copy the same shader fallback changes and CMake shader compilation rules
  to `gameTemplate` and `scriptGameTemplate` data shaders/CMakeLists.
- Test that those projects still build with bindless and fall back on V3DV.

### Phase 3 (optional): Fallback performance tuning
- If profiling on the Pi shows descriptor set up-front/update cost is
  significant, cache per-texture/filter descriptor sets or use descriptor
  blocks within the per-frame pool; keep draw order and correctness.

## Open Questions
1. Scope confirmation: Phase 1 = library + Invaders only, with templates in
   Phase 2 as with the cursor plan?
2. Device preference: is "any hardware GPU (even without bindless) beats
   llvmpipe CPU" the right rule, with discrete preferred within hardware?
   Or should bindless hardware beat non-bindless hardware when both exist?
3. Descriptor pooling: start with per-frame descriptor pools + per-frame
   texture cache (suggested), or cache descriptor sets globally per texture
   with explicit invalidation on delete?
4. Do you want a developer-only fallback override (environment variable) to
   test the fallback path on bindless GPUs?
5. Should `CVulkanRender::MAX_TEXTURES` (4096) still cap loaded textures in
   fallback mode, or only in bindless mode?
