# Windowing Startup Fix Plan

## Summary of Findings

Two separate startup windowing problems were found.

### 1. Fullscreen is not restored at startup (X11)

- `CDevice::create()` calls `setFullScreen(CSettings::getFullScreen())` when
  the saved setting is true.
- On X11, `CX11Window::SetFullScreen()` sends the `_NET_WM_STATE_FULLSCREEN`
  client message immediately.
- `CX11Window::Create()` does not map the window; `CGame::Init()` maps it later
  with `CDevice::showWindow(true)`.
- Openbox ignores the fullscreen client message for a window that is not yet
  managed/mapped. `CX11Window` still records `m_fullscreen = true`, so later
  calls do nothing and the window stays windowed.
- Changing full screen while the game is already running works because the
  window is mapped by then.

### 2. Startup window is not centered

- `CDevice::create()` never calls `CenterWindow()` for a windowed startup.
- On X11 the window is created at `0, 0`; Openbox then chooses its placement
  (the observed random corner). The existing `CenterWindow()` path is only
  used when leaving full screen.
- On Wayland, `CWaylandWindow::CenterWindow()` only supports KDE's
  `org_kde_plasma_shell` protocol. It is also not called at startup.
- Standard xdg-shell deliberately gives clients no control over window
  position. The installed Pi OS Trixie Wayland session uses `labwc` 0.20.2,
  which does not provide `plasma-shell`; its default placement policy is
  `cascade`, so windows appear at cascading offsets (random-looking corners).
  `labwc` can center through its own configuration
  (`<placement><policy>center</policy></placement>`), but not through the
  engine.
- Centering should use the full monitor area rather than the desktop work
  area (no panel/taskbar exclusion).

## Phases

### Phase 1: Restore fullscreen correctly at X11 startup

Changes:
- `library/system/x11window.h` / `library/system/x11window.cpp`:
  - Track whether the X11 window has been mapped.
  - When `SetFullScreen()` is requested before mapping, record the desired
    state and defer the EWMH fullscreen add/remove request until after the
    window is mapped.
  - Apply the pending fullscreen request from `Show(true)` (after
    `XMapWindow`), or as soon as the window becomes managed, and keep the
    remove request working once mapped.
  - Reset mapped/pending state on hide/destroy.
- `library/system/device.cpp`:
  - Confirm the startup order (`create()` -> `showWindow(true)` ->
    `PollEvents()`) still applies the fullscreen configure before or on the
    first frame; adjust if the initial resize arrives too late.
- Documentation:
  - Update the window/fullscreen notes in `library/AGENTS.md` as part of this
    phase if behavior/details change.

Testing:
- Build the Pi 5 Invaders target (`-DVULKAN_PI5=ON`), Debug and/or Release as
  needed.
- Enable Full Screen in Settings, Apply, quit, relaunch: game starts full
  screen on X11.
- Disable Full Screen, Apply, quit, relaunch: game starts windowed.
- Toggle full screen on and off while running: window returns to the picked
  resolution and is centered.
- Test both `usersettings.json` fullscreen values and verify the saved file is
  updated by Apply.
- Howard reviews and commits this phase before Phase 2 starts.

### Phase 2: Center startup window and handle Wayland limitation

Changes:
- `library/system/device.cpp`:
  - Request centering for a windowed startup after the window is shown, and
    avoid centering when starting full screen. This stays in the shared
    library; `CGame` remains unchanged.
- `library/system/x11window.h` / `library/system/x11window.cpp`:
  - Make startup centering reliable by waiting until the window is mapped and
    the window manager has placed/sized it (and frame extents are available
    when published), reusing `ApplyCenter()`/`UpdatePendingCenter()`.
  - Keep the existing leaving-fullscreen re-center behavior working.
  - Center against the full screen/monitor bounds instead of
    `_NET_WORKAREA` (panels/taskbars are not excluded); full-monitor
    centering matches Windows' existing `rcMonitor` behavior and the asked
    for result.
- `library/system/waylandwindow.h` / `library/system/waylandwindow.cpp`:
  - Call/allow startup centering via `plasma-shell` when that protocol is
    available (KDE).
  - For labwc/Pi OS Trixie Wayland, document the limitation; leave placement
    to labwc's default/player configuration. Do not edit the user's
    compositor config or change the Pi outside the game workspace.
- Preserve Windows behavior (`Create()` already centers on the monitor).
- Fold any documentation updates into this phase.

Testing:
- On Pi 5 X11/Openbox, start in windowed mode repeatedly: window frame is
  centered on the full monitor, including decorations, on every launch.
- Start full screen, leave full screen: window is centered at the picked
  resolution.
- Change resolution/full screen from Settings and Apply: placement remains
  correct.
- Test Wayland:
  - KDE Plasma: windowed startup is centered through plasma-shell.
  - Pi OS Trixie labwc: verify behavior matches the documented limitation
    (centering through labwc placement policy if configured).
- Check no regression on Windows build path if changed generically.
- Howard reviews and commits this phase.

## Suggestions

- Keep the changes small and local to `CDevice` and the platform windows; the
  `IWindow` interface does not need a new public method.
- Reuse the existing X11 frame-extents centering code rather than adding a
  second positioning path.
- Prefer deferring the fullscreen request over mapping the window early in
  `Create()`, avoids flashing a window before Vulkan is ready.
- Use a small X11 test helper or manual run with `xwininfo`/Openbox to verify
  `_NET_WM_STATE_FULLSCREEN` and actual frame geometry after startup.
- No software installation is needed; use the existing build directories.
- All fixes are library-level changes under `library/system/`; this is not a
  game-level fix. Do not change `invaders/source/`, `~/.config` files,
  system config, or labwc `rc.xml`. Keep the Pi similar to a player's Pi.

## Resolved Answers / Open Questions

1. Wayland compositor: the installed Pi OS Trixie Wayland session is `labwc`
   (`rpd-labwc`), while the current X11 session is LXDE/`openbox`. `labwc`
   defaults to `cascade` placement and cannot be positioned by a normal
   xdg-shell client. Leave labwc placement to its default/player config
   (document the limitation; do not edit the Pi config).
2. Startup fullscreen restore fails only under X11, not Wayland. Resolved.
3. Centering should use the full monitor area, not the work area. Resolved.
4. Scope resolved: changes must be in the shared library code only
   (`library/system/`). This is a library-level fix, not a game-level fix;
   leave all game code unchanged.
