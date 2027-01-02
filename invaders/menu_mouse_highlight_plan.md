# Menu Mouse Highlight Fix Plan

## Summary

After switching from full screen to windowed with the mouse, returning to the
pause menu leaves the previously selected control logically active but not
highlighted, and hovering it does not start the highlight. The same happens
when a menu opens with the mouse as the last device.

The control's logical state (`m_state`) is set to `ACTIVE`, but the skip path
for "mouse used and not over the control" never updates the sprites' display
state. `onMouseMove()` then ignores the control because `isActive()` is already
true. Move away to another control and back, or close/reopen the menu, resets
the state and it works again.

## Findings

- `CUIControl::onSetActiveControl()` (LAST after a transition back),
  `CUIControl::onReactivate()` (after a select animation), and
  `CUIControl::activateFirstInactiveControl()` (menu opening while the mouse
  was the last device) all set `m_lastState = m_state = ACTIVE` without calling
  `recycleContext()` / `setDisplayState()` when the mouse was used and the
  pointer is not over the control.
- `CUIControl::onMouseMove()` only dispatches `CONTROL_STATE_CHANGE` to
  `ACTIVE` when `!isActive()`, so a logically active control whose active
  display was never started can never start highlighting on hover.
- `CUIControl::changeState()` also early-outs when `m_state == state`, so the
  hover cannot refresh the display even if an event were sent.
- Reproduced on Windows with mouse-driven fullscreen -> windowed flow:
  - Returning from Settings to the pause menu leaves the Settings button
    logically active with no highlight; hovering it does nothing.
  - The first control of the Settings menu has no highlight when the menu is
    opened with the mouse.
  - Hovering another control and returning, or closing/reopening the pause
    menu, restores highlighting.

## Suggestions

- Track the last control state actually displayed on the sprites (for example
  `m_displayState` in `CUIControl`).
- When the mouse-skip path keeps a control logically `ACTIVE`, explicitly
  recycle its scripts and display the `INACTIVE` visuals while setting
  `m_displayState = INACTIVE`.
- Let `onMouseMove()` dispatch activation when the control is not logically
  active OR its displayed state does not match its logical state.
- Let `changeState()` refresh the display when `m_state` already equals the
  requested state but `m_displayState` differs, so the active animation and
  active sound start normally on first hover.
- Keep the behavior of not animating the control while the pointer is away.
- Update the GUI section of `library/AGENTS.md` with the logical vs displayed
  control state rule.

## Phases

### Phase 1 - Fix mouse-selected menu control highlighting

Files:
- `library/gui/uicontrol.h`
- `library/gui/uicontrol.cpp`
- `library/AGENTS.md`

Changes:
1. Add `EControlState m_displayState` (initialized to `_NULL`) to `CUIControl`.
2. Update `setDisplayState()` to record the state whose scripts were prepared.
   Add an overload or helper to display a specific state without changing
   `m_state` (used for inactive visuals while logically active).
3. In `onSetActiveControl()`, `onReactivate()`, and
   `activateFirstInactiveControl()`, when the mouse-skip condition applies,
   recycle the sprite contexts and show the `INACTIVE` display so the control
   has no stale highlight. When the mouse is over the control, keep the normal
   active display path.
4. In `onMouseMove()`, dispatch `CONTROL_STATE_CHANGE`/activation when the
   control is not active or when `m_displayState != m_state`.
5. In `changeState()`, allow the update when `m_displayState != state` even if
   `m_state == state`, so hovering a logically active control starts its
   active animation (and control active script/sound) once without restarting
   on subsequent mouse moves.
6. In `onTransition()`, refresh the display when either `m_lastState` or
   `m_displayState` differs from `m_state`.
7. Document the logical-state vs displayed-state handling for mouse-active
   controls in `library/AGENTS.md`.

Testing:
- Build Debug and Release on Windows.
- Fullscreen -> windowed with mouse: click Settings, toggle Full Screen
  unchecked, click Apply, click the Settings back button; returning to the
  pause menu must highlight the Settings option on hover and keep the pulsing
  highlight; hovering other options must still work normally.
- Open Settings with the mouse: the first control must highlight when hovered
  and keyboard navigation must still work from the logically active control.
- Test keyboard-only navigation and select on pause, settings, key bindings,
  check boxes, sliders, and button lists.
- Test click -> move mouse off during select animation (REACTIVATE) and verify
  the control returns to inactive visuals and highlights again on hover.
- Run the Debug build with `VK_LAYER_KHRONOS_validation` and check for
  validation errors.

Acceptance:
- The previously selected pause menu option highlights normally after
  returning from Settings when the mouse was the last device.
- Menus opened with the mouse highlight their first control on hover.
- No repeated animation restarts while the mouse moves inside an active
  control, and keyboard/controller navigation is unchanged.

## Open Questions

1. Should a control that is logically active but not displayed as active
   (mouse not over it) show its inactive look (recommended), or a static active
   look without the pulsing animation? Inactive visuals match the existing
   no-animation intent and the menu appearance before hover.
