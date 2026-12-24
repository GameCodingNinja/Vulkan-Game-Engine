# Plan: General Cursor Control During Gameplay

## Goal
Add cursor visibility and lock-to-window control to the Vulkan Game Engine and
Software Rendering Engine libraries, driven by a developer-only `"cursor"`
settings group, and use the same rule in Invaders and the game templates:

- Cursor visibility is controlled by `hideDuringGamePlay`: hidden during
  gameplay, and kept hidden in menus while the last input device is gamepad.
- `lockToWindow` confines the cursor to the window client area only in windowed
  mode and only while the cursor is being hidden by the rule above.
- `lockToWindow` works on all platforms:
  - Windows: `ClipCursor` to the client rect.
  - X11: pointer grab confined to the window (`XGrabPointer` with
    `confine_to = m_window`).
  - Wayland: `zwp_pointer_constraints_v1` `confine_pointer`, available only
    when the compositor advertises the global (checked against
    `zwp_pointer_constraints_v1_interface.name`).
  - Wayland fallback: if `zwp_pointer_constraints_v1` is not present, lock is a
    no-op and cursor hiding is only allowed in fullscreen (windowed hide
    requests are ignored). The same rule applies on any platform where
    `CDevice::CanLockMouse()` is false.
- Two settings default to `false` (the feature is off).
- Startup, loading, and fades outside the run state: the cursor stays visible.
- Development starts with Phase 1 only (Vulkan library + Vulkan Invaders).
  Phases 2 and 3 (other templates and the Software Rendering Engine) start
  only when Howard indicates.

## Decisions
- The switches are developer options only:
  - `"cursor"` object inside the `"device"` group in each game's
    `data/settings/settings.json`:
    ```json
    "device": {
        ...
        "gamepad": { "stickDeadZone": 0.1 },
        "cursor": {
            "hideDuringGamePlay": false,
            "lockToWindow": false } },
    ```
  - Keep the exact key names/casing shown above.
  - Default `false` for any missing key.
  - Not exposed in the settings menu, not in `usersettings.json`, and not
    written by `saveSettings()`.
  - Read from `settings.json` at startup; changing it requires restarting the
    game.
- Settings API:
  - `CSettings` members, all initialized `false`:
    `m_hideDuringGamePlay`, `m_lockToWindow`.
  - Getters: `getHideDuringGamePlay()`, `getLockToWindow()`.
  - Library-internal only; no script getters or setters.
  - Loaded from the optional `"cursor"` object inside the `"device"` group
    object in `CSettings::loadFromJSON()`. Not saved in `saveSettings()`.
- Engine API:
  - `IWindow::SetMouseVisible(bool visible)` (all platforms)
  - `IWindow::SetMouseLocked(bool locked)` (all platforms; Wayland implementation
    is active only when the pointer-constraints protocol is present)
  - `CDevice::SetMouseVisible(bool visible)`,
    `CDevice::SetMouseLocked(bool locked)`, and `CDevice::CanLockMouse()`
    (library-internal; no script bindings)
  - `IWindow::CanLockMouse() const`: true on X11/Windows; on Wayland true only
    when `zwp_pointer_constraints_v1` was bound.
  - Repeated calls with the same value do nothing (the window caches state).
- Cursor hiding rule, applied by `CMenuMgr::update()` after updating the menu
  trees (no per-game run-state copy):
  - `canHide = Settings.getFullScreen() || CDevice.CanLockMouse()` (if the
    cursor cannot be locked to the window, hiding only happens in fullscreen)
  - `hide = Settings.getHideDuringGamePlay() && canHide && (!MenuMgr.isActive() || ActionMgr.wasLastDeviceGamepad())`
  - In menus the cursor stays hidden only while the last used input device is
    gamepad; moving the mouse or using a keyboard shows it (no grace period
    for now).
- Cursor lock rule:
  - `lock = Settings.getLockToWindow() && hide && !Settings.getFullScreen()`
  - Only in windowed mode, and only while the cursor is actually hidden by the
    rule above. In fullscreen, or whenever the cursor is shown, the lock is
    released.
  - Platform behavior:
    - Windows: `ClipCursor` to the client rect (screen coordinates).
    - X11: `XGrabPointer(..., owner_events=True, confine_to=m_window, ...)`,
      released with `XUngrabPointer`.
    - Wayland: `zwp_pointer_constraints_v1_confine_pointer()` on `m_pSurface`
      with `m_pPointer`, `region = nullptr`, persistent lifetime, tracked with
      a `zwp_confined_pointer_v1` object. Only if the registry global
      `zwp_pointer_constraints_v1` (compared to
      `zwp_pointer_constraints_v1_interface.name`) was bound.
- Wayland pointer-constraints availability:
  - `OnRegistryGlobal()` compares `interface` to
    `zwp_pointer_constraints_v1_interface.name`; if present, bind version 1 and
    store `m_pPointerConstraints`.
  - Generate the client protocol files from the existing local XML
    `~/Development/SDL2.32.2/wayland-protocols/pointer-constraints-unstable-v1.xml`
    with the installed `wayland-scanner`; add
    `pointer-constraints-unstable-v1-client-protocol.h` and
    `pointer-constraints-unstable-v1-protocol.c` to `library/system/` and
    `library/CMakeLists.txt` (no download/install needed).
  - If the global is present: `SetMouseLocked` creates/destroys the confined
    pointer; handle `confined`/`unconfined` events and reapply on pointer enter;
    guard against duplicate constraints (`already_constrained`).
  - If the global is absent: `SetMouseLocked` is a no-op, and cursor hiding is
    restricted to fullscreen (`SetMouseVisible(false)` in windowed mode keeps
    the default cursor). Leaving fullscreen while hidden restores the visible
    cursor; entering fullscreen hides it again if requested.
- Focus and cleanup:
  - Every window tracks focus state. On focus loss, release the lock and show
    the default cursor; on focus regain, reapply the last requested hide/lock
    state.
  - `Show(false)` and `Destroy()` reset the cursor to visible and release any
    lock, so hiding or quitting the window cannot leave the cursor hidden or
    trapped; the next frame re-applies the desired state if needed.
  - X11/Wayland fall back to the visible cursor if cursor hiding/showing setup
    fails (`wl_shm`, cursor theme, or cursor surface).
- Platform lock lifecycle details:
  - Windows: release `ClipCursor` on `WM_KILLFOCUS`/deactivate, window hide,
    unlock, and destroy; reapply on `WM_SETFOCUS`/activate if still locked;
    re-clip on `WM_SIZE`/`WM_MOVE`/placement/display changes; use multi-monitor
    and DPI-safe client rect screen coordinates; ignore failed `ClipCursor`.
  - X11: release `XUngrabPointer` on focus loss, hide, unlock, and destroy;
    re-grab on focus regain if still locked; ignore `XGrabPointer` failure
    (retry on later lock/focus events); keep the window's existing focus
    handling behavior.
  - Wayland: destroy `zwp_confined_pointer_v1` on unlock, focus loss, hide, and
    destroy; re-request on focus regain/pointer enter if still locked; keep the
    persistent constraint while `unconfined` may reactivate it.
  - Lock confines the pointer; it is not a relative-mouse capture.
- Hiding affects only the game window; the system cursor over other windows and
  the desktop is untouched.
- Last-device switching matches the current JavaScript engine: `lastDeviceUsed`
  changes immediately on any keyboard, mouse (including motion), or gamepad
  event. No gamepad mouse-motion grace period for now.

## Current state
- Neither library has cursor visibility or pointer confinement support:
  - X11 windows use the default cursor and have no pointer grab for gameplay.
  - Wayland windows never call `wl_pointer_set_cursor`, and their pointer
    enter/leave callbacks are empty. The Vulkan Wayland window does not bind
    `wl_shm`; the Software Rendering Engine Wayland window already binds
    `wl_shm` for its framebuffer. Neither binds `zwp_pointer_constraints_v1`.
  - Windows windows use the class `IDC_ARROW` cursor and have no
    `WM_SETCURSOR` handler and no `ClipCursor` usage.
- Neither library has `cursor` settings.
- All run states already update menus in `update()` and can query
  `isActive()`; `handleEvent()` already opens the pause menu on
  `EVENT_WINDOW_FOCUS_LOST`.
- Fullscreen state, last-used input device, and `wasLastDeviceGamepad()` are
  already available to both C++ and scripts.
- JavaScript reference (read-only):
  - `library/managers/eventmanager.js` (`setGameplayMouse`, `lockGameplayMouse`,
    `onPointerLockChange`, `onUncaughtError`)
  - `invaders/source/state/level1state.js` `Level1State.update()`
  - `library/managers/actionmanager.js` (`lastDeviceUsed`, `wasAction`,
    `clearLastDeviceUsed`)
  - `library/gui/uicontrol.js` / `menu.js` use `wasLastDeviceMouse()`

## Implementation

### Engine library (Vulkan and Software Rendering Engine)
- `gui/menumanager.cpp`: at the end of `CMenuMgr::update()`, apply the cursor
  settings through `CDevice`: compute the hide flag from
  `CSettings::getHideDuringGamePlay()`, `CActionMgr::Instance().wasLastDeviceGamepad()`,
  `isActive()`, `getFullScreen()`, and `CDevice::Instance().CanLockMouse()`,
  then call `SetMouseVisible(!hide)` and `SetMouseLocked(getLockToWindow() &&
  hide && !fullscreen)` only when the hide state changes.
- `utilities/settings.h/.cpp`:
  - Add `bool m_hideDuringGamePlay`, `m_lockToWindow`, both initialized
    `false`.
  - Add the two getters.
  - In `loadFromJSON()`, read the optional `"cursor"` object inside the
    `"device"` object and load the two keys with `NJsonParseHelper::loadBool`,
    defaulting to `false`.
  - Do not add them to `loadFromSaveFile()` or `saveSettings()`.
- `system/iwindow.h`: add
  `virtual void SetMouseVisible(bool visible) = 0;` and
  `virtual void SetMouseLocked(bool locked) = 0;`.
- `system/pointer-constraints-unstable-v1-client-protocol.h` and
  `system/pointer-constraints-unstable-v1-protocol.c`: generated client files
  from the local Wayland protocol XML, added to `library/CMakeLists.txt`.
- `system/cursor-shape-v1-*` and `system/tablet-v2-*`: generated client files
  from the local XMLs (`cursor-shape-v1` references the tablet tool interface),
  added to `library/CMakeLists.txt`; link `libwayland-cursor` in the game
  CMake files.
- `system/x11window.h/.cpp`:
  - Cursor visibility: create a 1×1 transparent X11 cursor once on `Create`
    (zero source/mask pixmaps + `XCreatePixmapCursor`); if creation fails leave
    the default cursor. Apply with `XDefineCursor` when hidden and
    `XUndefineCursor` when visible, flush, free in `Destroy()`. Restore default
    cursor on `Show(false)`, `Destroy()`, and focus loss; reapply on focus gain.
  - Lock: track desired lock and focus; when locked and focused call
    `XGrabPointer` with `owner_events=True`, button/motion event masks,
    `GrabModeAsync` for pointer and keyboard, `confine_to=m_window`,
    `cursor=None`, `CurrentTime`; release with `XUngrabPointer` on unlock/focus
    loss/hide/destroy; ignore grab failure; re-grab on focus regain if desired.
  - Track focus (`FocusIn`/`FocusOut`) and preserve existing filtered focus
    event behavior.
- `system/waylandwindow.h/.cpp`:
  - Cursor visibility (SDL approach): track pointer enter/leave and latest
    pointer enter serial; hiding calls `wl_pointer_set_cursor(..., nullptr, 0,
    0)`. Showing uses `wp_cursor_shape_manager_v1` with
    `WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT` when available, otherwise loads a
    `wl_cursor_theme` `default`/`left_ptr` cursor through `libwayland-cursor`
    and attaches its buffer to a cursor `wl_surface` (bind `wl_shm`, honoring
    `XCURSOR_THEME`/`XCURSOR_SIZE`). Reapply on pointer enter; destroy cursor
    surface/theme/device in `Destroy()`. If show support cannot be created,
    leave the pointer visible.
  - Wayland hiding fallback: track whether `zwp_pointer_constraints_v1` was
    bound; when absent, `SetMouseVisible(false)` is ignored in windowed mode
    (default cursor kept), while fullscreen hiding still works. Track fullscreen
    changes and restore the visible cursor if leaving fullscreen while hidden.
  - Lock: bind `zwp_pointer_constraints_v1` in `OnRegistryGlobal` when
    `interface` matches `zwp_pointer_constraints_v1_interface.name`; when the
    global exists create `zwp_confined_pointer_v1` via
    `confine_pointer(m_pSurface, m_pPointer, nullptr, persistent)` while locked
    and focused; destroy on unlock/focus loss/hide/destroy; re-request on focus
    regain/pointer enter if still locked; handle `confined`/`unconfined` events
    and avoid creating a second constraint while one exists.
  - Track keyboard/pointer focus via `KeyboardEnter`/`KeyboardLeave` (focus
    events already emitted there) for cursor/lock restore behavior.
- `system/windowswindow.h/.cpp`:
  - Cursor visibility: track hidden state and focus; handle `WM_SETCURSOR` on
    `HTCLIENT` with `SetCursor(nullptr)` when hidden and class arrow otherwise;
    update immediately on state change; restore default cursor on focus loss,
    `Show(false)`, and `Destroy()`; reapply on focus regain.
  - Lock: track desired lock and focus; `ClipCursor` to client rect converted
    via `ClientToScreen` when locked and focused; release with
    `ClipCursor(nullptr)` on unlock/focus loss/hide/destroy; reapply on focus
    regain and re-clip on `WM_SIZE`/`WM_MOVE`/placement/display changes; ignore
    `ClipCursor` failures.
- `system/device.h/.cpp`: add `SetMouseVisible(bool)` and
  `SetMouseLocked(bool)` forwarding to the window.
- `AGENTS.md`: add a concise note under window/input documentation about the
  cursor API, per-platform lock behavior (including the Wayland protocol check
  and no-protocol fullscreen-only hiding), focus cleanup, and the
  developer-only `cursor` settings.

### Game data
- Add the `"cursor"` object inside the `"device"` group of each game's
  `data/settings/settings.json` (same edit in all five files):
  ```diff
  -        "gamepad": { "stickDeadZone": 0.1 } },
  +        "gamepad": { "stickDeadZone": 0.1 },
  +        "cursor": {
  +            "hideDuringGamePlay": false,
  +            "lockToWindow": false } },
  ```
  Files:
  - `Vulkan-Game-Engine/invaders/data/settings/settings.json`
  - `Vulkan-Game-Engine/gameTemplate/data/settings/settings.json`
  - `Vulkan-Game-Engine/scriptGameTemplate/data/settings/settings.json`
  - `SoftwareRenderingEngine/gameTemplate/data/settings/settings.json`
  - `SoftwareRenderingEngine/scriptGameTemplate/data/settings/settings.json`
- All values stay `false` in the checked-in files; developers set them locally.
- `CSettings` defaults both to `false` when absent.
- Do not add them to any `usersettings.json` or settings menu.

### Cursor rule in `CMenuMgr::update()` (after the menu trees update)
```angelscript
const bool gameplay = !MenuMgr.isActive();
const bool fullscreen = Settings.getFullScreen();
const bool canHide = fullscreen || Device.CanLockMouse();
const bool keepHiddenInMenu = ActionMgr.wasLastDeviceGamepad();

bool hideCursor = Settings.getHideDuringGamePlay() && canHide &&
    (gameplay || keepHiddenInMenu);

const bool lockCursor = Settings.getLockToWindow() && hideCursor && !fullscreen;

if( hideCursor != m_lastHideCursor )
{
    m_lastHideCursor = hideCursor;
    CDevice::Instance().SetMouseVisible( !hideCursor );
    CDevice::Instance().SetMouseLocked( lockCursor );
}
```
Implemented in C++ in `library/gui/menumanager.cpp` using
`CSettings::Instance()`, `CActionMgr::Instance()`, `isActive()`, and
`CDevice::Instance()`. Every game that calls `MenuMgr.update()` gets the rule;
the run states (`invaders/data/objects/scripts/runstate.as`,
`gameTemplate/source/state/runstate.cpp`,
`scriptGameTemplate/data/objects/scripts/runstate.as`, and the Software
templates) need no cursor code of their own. On Wayland without
`zwp_pointer_constraints_v1`, the window ignores windowed hide requests and
`SetMouseLocked`, so hiding only happens in fullscreen.

Update the game `AGENTS.md` notes in the phase that changes that game.

## Phases

### Phase 1 — Vulkan library cursor/lock API + Vulkan Invaders (current)
- Add the `"cursor"` settings (two members/getters, library-internal loading)
  and add `"cursor"` defaults to Invaders' `data/settings/settings.json`.
- Generate and add `pointer-constraints-unstable-v1`, `cursor-shape-v1`, and
  `tablet-v2` protocol files to `library/system/` and `library/CMakeLists.txt`;
  link `wayland-cursor` in the Vulkan game CMake files.
- Add `SetMouseVisible` and `SetMouseLocked` to `IWindow`, X11, Wayland,
  Windows, and `CDevice` in `library/` (internal only; no script bindings).
  - X11: `XGrabPointer` confined to the window.
  - Windows: `ClipCursor` to the client rect.
  - Wayland: `zwp_pointer_constraints_v1` check and `confine_pointer`; without
    the global, lock is a no-op and hiding is fullscreen-only.
- Add focus-loss/focus-gain cursor/lock restoration and platform lifecycle
  handling (X11 grab, Wayland constraint, Windows clip rect).
- Apply the generalized rule at the end of `CMenuMgr::update()` in
  `library/gui/menumanager.cpp`; Invaders' `CRunState::update()` keeps only its
  menu/sound logic (no cursor code).
- Update `library/AGENTS.md` and `invaders/AGENTS.md` notes in this phase.
- Testing:
  - Build Invaders (Linux Debug); build validation clean.
  - Defaults (all false): cursor always visible and unlocked.
  - `hideDuringGamePlay` true: hides in windowed and fullscreen gameplay when
    the cursor can be locked; without lock support (`CanLockMouse()` false)
    hides only in fullscreen.
  - In menus the cursor stays hidden only for gamepad input; moving the mouse
    or using the keyboard immediately shows it; clicking menu controls works;
    same fullscreen-only restriction without lock support.
  - `lockToWindow` true: locks only in windowed mode while the cursor is
    hidden; releases when cursor shows or in fullscreen.
    - X11: pointer confined to window, released on focus loss/hide/unlock.
    - Windows: pointer confined to client rect; released on focus loss/hide/
      unlock; clip updated on move/resize; tested by Howard on Windows.
    - Wayland with pointer constraints: pointer confined to window; released
      on focus loss/hide/unlock; tested on KWin/Mutter/wlroots compositor.
    - Wayland without pointer constraints: `lockToWindow` has no effect and
      hiding occurs only in fullscreen (windowed hide ignored); fullscreen
      hide still works.
  - Focus loss/regain restores cursor and releases/resumes lock on X11 and
    Wayland; Windows verified by Howard.
  - Toggle fullscreen/windowed from settings and verify cursor/lock updates
    after the menu closes, including Wayland no-protocol fallback.
  - Quit/hide while hidden/locked and verify desktop cursor is normal; Windows
    verified by Howard on Windows.
  - Change another player setting and verify the save file has no `cursor` entry
    and `settings.json` is never written.
- Howard reviews and commits the phase.

### Phase 2 — Vulkan game templates (deferred until Howard says)
- Add the `"cursor"` group to
  `gameTemplate/data/settings/settings.json` and
  `scriptGameTemplate/data/settings/settings.json` (the rule is already
  applied centrally by `CMenuMgr::update()`).
- Update both template `AGENTS.md` notes.
- Testing:
  - Build and run both templates (Debug).
  - Repeat the settings-combination, windowed/fullscreen, menu/gamepad/mouse,
    focus-loss, lock, Wayland fallback, and quit checks for both.
  - Confirm the templates receive the cursor rule from `MenuMgr.update()`
    without any script calls.
- Howard reviews and commits the phase.

### Phase 3 — Software Rendering Engine library + both templates (deferred)
- Add the same `"cursor"` settings and cursor/lock API to the Software
  Rendering Engine library, including the pointer-constraints, cursor-shape,
  and tablet protocol files and Wayland check/fallback, linking
  `wayland-cursor` and reusing its existing `wl_shm` for the default cursor
  theme; X11 grab and Windows `ClipCursor`.
- Add the cursor rule to the Software Rendering Engine's
  `CMenuMgr::update()` and the `"cursor"` group to both templates'
  `data/settings/settings.json`.
- Update the Software engine and template `AGENTS.md` notes.
- Testing:
  - Build both Software Rendering Engine templates (Debug).
  - Repeat the settings-combination, windowed/fullscreen, menu/gamepad/mouse,
    focus-loss, lock, Wayland fallback, fullscreen toggle, and quit checks for
    both templates on X11 and Wayland; Windows tested by Howard on Windows.
- Howard reviews and commits the phase.

## Test Matrix (per game/phase)
- All `cursor` settings false: cursor always visible, no lock.
- `hideDuringGamePlay`: fullscreen and windowed hiding when lock is available;
  fullscreen-only hiding when `CanLockMouse()` is false.
- Menus: hidden cursor stays hidden only for gamepad input, in fullscreen and
  windowed when lock is available (fullscreen-only otherwise); mouse move shows
  cursor; keyboard/mouse menus show cursor; menu controls remain usable while
  hidden.
- `lockToWindow`: active only in windowed mode with cursor hidden; released
  when cursor shows, in fullscreen, in menus showing the cursor, focus loss,
  window hide, and quit; re-applied on resume; X11 grab, Windows clip rect, and
  Wayland confine pointer as supported.
- Wayland without `zwp_pointer_constraints_v1`: windowed hiding ignored, hiding
  only in fullscreen, lock no-op.
- Pause/resume via keyboard, mouse, and gamepad.
- Focus loss (Alt+Tab / switching windows) while hidden or locked.
- Window hide/quit while hidden or locked; pointer leave/re-enter over window.
- Save other settings and confirm `cursor` settings are not written to the save
  file and `settings.json` is untouched.
- Validate Vulkan builds in Debug (validation layers); script changes need no
  rebuild for the script templates, only a restart after editing `settings.json`.

## Suggestions
- Keep the gameplay rule in `CMenuMgr::update()` rather than per-game run
  states, so every game that calls `MenuMgr.update()` gets it; the run state
  only decides when gameplay is active through `CMenuMgr::isActive()`.
- Consider a small per-game helper function or local struct if the block is
  reused; no shared cross-game helper is needed.
- Wayland pointer constraints are best-effort per protocol: the compositor may
  delay or decline confinement; `confined`/`unconfined` events track activation.

## Open questions
Exact `SetMouseVisible`/`SetMouseLocked` naming can be adjusted during Phase 1
review before the templates depend on it.
