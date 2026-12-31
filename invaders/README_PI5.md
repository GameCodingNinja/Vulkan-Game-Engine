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

## 2. Start the game

The game loads its files from relative `data/` paths, so run it from the
`invaders` folder:

```bash
cd ~/invaders
./invaders
```
Or you can double click on the invaders executable in the invaders folder