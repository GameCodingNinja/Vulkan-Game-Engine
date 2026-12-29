## Packages needed to play

Install the runtime packages the game is linked against and the Pi 4 Vulkan
driver:

```bash
sudo apt update
sudo apt install libx11-6 libwayland-client0 libwayland-cursor0 libasound2t64 libvulkan1 mesa-vulkan-drivers
```

| Package | Used for |
|---------|----------|
| `libx11-6` | Window system (X11) |
| `libwayland-client0`, `libwayland-cursor0` | Shared libraries the game is linked against, required even when running on X11 |
| `libasound2t64` | Sound (ALSA) |
| `libvulkan1` | Vulkan loader |
| `mesa-vulkan-drivers` | Vulkan GPU driver for the Pi 4 (V3DV) |

A standard Raspberry Pi OS desktop install probably already has most of
these. The command is safe to run again.

If the game fails to start with a missing-library error, check which shared
libraries are missing:

```bash
ldd release/source/invaders | grep "not found"
```

No output means all libraries were found. Otherwise install the package that
provides the missing library.

# Raspberry Pi 4 Model B X11: Disable xcompmgr / Desktop Compositing

This note applies to running Invaders on a **Raspberry Pi 4 Model B** with the
Raspberry Pi Desktop using **X11** (the `rpd-x` / Openbox LXDE session).

## Symptom

On the Pi 4B under X11, windowed gameplay shows horizontal tearing, most
noticeably near the bottom of the window when the ship or other objects are
moving. Frame rate is also reduced. Enabling VSync in
`invaders/data/settings/settings.json` does not fix it, and switching Vulkan
present modes (`FIFO`, `MAILBOX`, `IMMEDIATE`) does not fix it either.

## Cause

Raspberry Pi Desktop's X11 session starts `xcompmgr` automatically:

```text
/usr/bin/cmstart -> xcompmgr -aR
```

`xcompmgr -aR` uses `CompositeRedirectAutomatic`, forcing the X server to
composite redirected windows every frame. On the Pi 4B's V3D/V3DV stack this
throttles the game and races scanout, producing the tearing. With it running,
Invaders was measured at roughly **37 fps**; with it stopped, the same build
ran at roughly **57–58 fps** and was tear-free.

This is a desktop-compositor/X11 issue, not a game or Vulkan swapchain setting.
There is no toggle for it in the game's Settings menu, and this Raspberry Pi OS
build does not expose it in the graphical Raspberry Pi Configuration tool.

## Check whether xcompmgr is running

```bash
pgrep -a xcompmgr
```

If it prints a line such as `xcompmgr -aR`, compositing is active.

## Fix

### Stop it for the current session

```bash
killall xcompmgr
```

The desktop continues to work without it, and the game should now run smoothly.

### Keep it disabled across logins/reboots (recommended, no sudo)

Create a user-level autostart override that hides the system entry:

```bash
mkdir -p ~/.config/autostart
cat > ~/.config/autostart/xcompmgr.desktop <<'EOF'
[Desktop Entry]
Type=Application
Name=xcompmgr
Comment=Disabled: breaks vsync/tearing on Pi 4 X11
NoDisplay=true
Hidden=true
X-GNOME-Autostart-enabled=false
Exec=/bin/true
EOF
```

Log out and back in, or reboot. Confirm `pgrep -a xcompmgr` prints nothing.

### Alternative: turn it off system-wide

```bash
sudo raspi-config nonint do_xcompmgr 1
```

or remove the system autostart entry:

```bash
sudo rm -f /etc/xdg/autostart/xcompmgr.desktop
```

A reboot or new desktop session is required.

## Re-enabling xcompmgr

Remove the user override:

```bash
rm -f ~/.config/autostart/xcompmgr.desktop
```

and log out/reboot. Or start it immediately in the current session with:

```bash
xcompmgr -aR &
```

## Notes

- This only concerns the X11 desktop session. Wayland sessions do not run
  `xcompmgr`.
- The engine uses `VK_PRESENT_MODE_FIFO_KHR` on X11 when VSync is enabled and
  only uses the V3DV `MAILBOX` plus software-pacing workaround on Wayland.
  That is necessary but not sufficient on the Pi 4B while `xcompmgr -aR` is
  compositing the desktop.
- Tested on Raspberry Pi 4 Model B (arm64, Raspberry Pi OS/Debian 13, Mesa
  V3DV 26.2.8) at a 2560x1440 60 Hz HDMI mode with the game in its default
  1280x720 window.
