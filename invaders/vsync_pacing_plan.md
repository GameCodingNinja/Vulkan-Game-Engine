# VSync Frame Pacing Plan

## Summary

`device.backbuffer.VSync` already selects `VK_PRESENT_MODE_FIFO_KHR`, but on
Windows the default NVIDIA present path ("layered on DXGI swapchain") does not
block the CPU on FIFO presents. The game loop therefore runs uncapped
(1100-2700 fps observed at 60 Hz) even with VSync on. The engine already
enables `VK_KHR_present_wait` and tags presents with IDs; use
`vkWaitForPresentKHR` to pace displayed frames to the display refresh while
VSync is on.

## Findings

- `CSettings::loadFromJSON()` reads `device.backbuffer.VSync` from
  `settings.json`, and `CVulkanDevice::createSwapchain()` picks FIFO when on
  (immediate, then FIFO relaxed when off).
- Verified with a Vulkan API dump of the Windows Release build:
  `vkCreateSwapchainKHR` receives `VK_PRESENT_MODE_FIFO_KHR`.
- The window title from `CStatCounter` reported ~1100-2700 fps on a 2560x1440
  @ 60 Hz display (NVIDIA GTX 1060, driver 582.66).
- The Vulkan spec only requires FIFO to present at vblank without tearing; it
  does not require present or acquire to block. NVIDIA's default Windows
  present method is layered on a DXGI swapchain and returns from
  `vkQueuePresentKHR` immediately, queueing frames uncapped.
- `CVulkanDevice::createLogicalDevice()` already enables `VK_KHR_present_id`
  and `VK_KHR_present_wait` when supported (confirmed on this machine), and
  `CVulkanDevice::endFrame()` already attaches a present ID to every present.
  `vkWaitForPresentKHR` is only called in `waitForLastPresent()` when hiding
  the window or destroying the device.

## Suggestions

- In the desktop `CVulkanDevice`, wait with `vkWaitForPresentKHR` after each
  present on Windows when VSync is on, the present mode is not immediate, and
  `VK_KHR_present_wait` is available. This works on Windows regardless of the
  NVIDIA present-method setting, and uses the present IDs already attached.
  Linux desktop FIFO already blocks and is left unchanged, as is the Pi 5
  renderer.
- Wait on the just-presented frame after `vkQueuePresentKHR` for the lowest
  latency and deterministic display-refresh pacing.
- Use a bounded timeout instead of an infinite wait so a minimized, occluded,
  or stalled compositor cannot freeze the game loop. Treat a timeout as
  non-fatal.
- Reset the tracked "last present on this swapchain" state when a swapchain is
  created, so recreation never waits on a present ID belonging to an old
  swapchain.
- Leave Linux desktop and the Pi 5 renderer unchanged: Linux FIFO already
  blocks on present, Pi 5 Wayland uses MAILBOX plus a software 60 fps cap, and
  Pi 5 X11 uses FIFO as documented.
- Update `library/AGENTS.md` in the same phase as the code change.

## Phases

### Phase 1 - Desktop per-frame present-wait VSync pacing

Files:
- `library/vulkan/vulkandevice.h`
- `library/vulkan/vulkandevice.cpp`
- `library/AGENTS.md`

Changes:
1. Track per-swapchain present-wait state: reset the last presented ID when
   `createSwapchain()` creates a new swapchain. Continue incrementing the
   device present count so IDs stay unique.
2. After a successful `vkQueuePresentKHR` on Windows (`_WIN32`), when VSync is
   on, the present mode is not `VK_PRESENT_MODE_IMMEDIATE_KHR`, and
   `m_presentWait` is true, call `vkWaitForPresentKHR` for the presented ID
   with a bounded timeout.
   - `VK_SUCCESS`: next frame starts just after the frame was shown.
   - `VK_TIMEOUT`: skip waiting for this frame without throwing; avoid
     per-frame log spam.
   - `VK_ERROR_OUT_OF_DATE_KHR` / `VK_SUBOPTIMAL_KHR`: mark the swapchain dirty
     so the next frame recreates it.
   - Other failures: throw through the existing `check()` helper.
3. Keep `waitForLastPresent()` working for hide/destroy, reusing the tracked
   present state without waiting twice when the last frame was already paced.
4. Update the Vulkan section of `library/AGENTS.md` to describe present-wait
   pacing, the VSync-off immediate path, and the timeout behavior.

Testing:
- Build Debug and Release on Windows through CMake/MSVC.
- Run Invaders with VSync on: window title FPS should sit at the display
  refresh (60 on this 60 Hz display) instead of ~1500+.
- Confirm with the Vulkan API dump that `vkWaitForPresentKHR` is called each
  frame with the present ID from the preceding present.
- Run with VSync off: frames remain uncapped and immediate.
- Exercise window resize, fullscreen toggle, minimize/restore, and quit; check
  there is no stall on quit and no validation layer errors.
- Linux desktop and Pi 5 builds are unaffected; verify they still compile
  (Windows-only pacing code), no runtime change expected there.

Acceptance:
- With VSync on, the game is paced to the display refresh rate with low
  latency and no queued-frame runaway.
- With VSync off, behavior is unchanged (uncapped immediate presents).
- Pi 5 builds/behavior are unchanged.

### Phase 2 - Player-facing VSync option (optional, only if requested)

- Add VSync to `usersettings.json` save data and the Settings menu.
- Recreate the swapchain when toggled so the present mode/pacing changes at
  runtime.
- Requires binding `setVSync()` and a settings menu control; not needed for
  the reported bug if the static `settings.json` flag is sufficient.

## Open Questions

1. Should the per-frame wait block on the just-presented frame (recommended:
   lowest latency, simplest), or wait on the previous present before acquiring
   the next image (allows one frame of CPU/GPU overlap at the cost of latency)?
2. What timeout should the per-frame wait use? Suggested 250 ms, skipping the
   wait on timeout and logging a warning only once. Or should pacing be
   disabled until the next swapchain recreation after a timeout?
3. Should the Pi 5 renderer also use `VK_KHR_present_wait` on hardware where
   it is available, or keep its existing MAILBOX/60 fps and FIFO behavior?
4. Do you also want a player-facing VSync toggle in the Settings menu
   (Phase 2), or should VSync remain a static `settings.json` setting?
