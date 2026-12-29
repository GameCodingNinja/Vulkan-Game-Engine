# Raspberry Pi 5: Installing Invaders to Play

This guide is for playing Invaders on a **Raspberry Pi 5** with the
Raspberry Pi OS (Debian 13 "trixie") desktop. It covers only what is needed
to run the game, not to build it.

## 1. Install the runtime packages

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
| `mesa-vulkan-drivers` | Vulkan GPU driver for the Pi 5 (V3DV) |

A standard Raspberry Pi OS desktop install probably already has most of these.
The command is safe to run again.

You do **not** need compilers, CMake, or the `-dev` packages to play.

## 2. Start the game

The game loads its files from relative `data/` paths, so run it from the
`invaders` folder:

```bash
cd ~/Development/Vulkan-Game-Engine/invaders
./release/source/invaders
```

Adjust the path if the project is somewhere else.

## 3. Check the binary's libraries (optional)

If the game fails to start with a "library not found" or similar error, list
any missing shared libraries:

```bash
ldd release/source/invaders | grep "not found"
```

No output means all libraries were found. Otherwise install the package that
provides the missing library.

## 4. Notes for playing

- **Settings save file:** player choices are saved to
  `data/settings/usersettings.json` inside the project folder. The account
  that runs the game needs write access to `data/settings/`. If another user
  plays, give them their own copy of the project or make that folder writable
  for them.
- **Gamepads:** the game reads controllers from `/dev/input/event*`. Check that
  your user can read them:

  ```bash
  ls -l /dev/input/event*
  ```

  If a controller isn't detected, your user may need to be in the `input`
  group (`sudo usermod -aG input $USER`, then log out and back in).
- **Cursor:** the game can hide the pointer during play and confine it to the
  window while windowed. If the window system can't confine the pointer, the
  pointer is hidden only in full screen.
- **Sound:** the game uses ALSA and tries these devices in order: `pipewire`,
  `pulse`, `default`, then `plughw:0,0`. The Raspberry Pi OS desktop normally
  routes ALSA through PipeWire, so sound should work without extra setup.

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| "No display server available" | Run the game from the desktop session, not over SSH without a display. |
| "library not found" or a missing `.so` | Run the `ldd` check in step 3, then install the package that provides it. |
| No Vulkan device or driver errors | Confirm `mesa-vulkan-drivers` is installed. `vulkaninfo --summary` (from `vulkan-tools`) shows what the driver sees. This is optional. |
| Game runs but the controller does nothing | See the gamepad note above. |
| No sound | Check that PipeWire is running (`systemctl --user status pipewire`) and that the volume isn't muted. |
