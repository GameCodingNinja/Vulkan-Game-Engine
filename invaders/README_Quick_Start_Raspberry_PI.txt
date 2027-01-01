## Game support on Raspberry PI

Invaders has been tested to run on PI4B and PI5 on raspios-trixie.

Raspberry PI's can be a bit fickle when it comes to playing games.
jumping around a bunch of app before running a game could cause the
game to have performance issues since you need the PI to be runing
at it's best. Restart your PI before playinga game that can stress
it's frame rate.

## Packages needed to play

Install the runtime packages the game is linked against. A standard 
Raspberry Pi OS desktop install probably already has most of these. 
The command is safe to run again.

sudo apt update
sudo apt install libx11-6 libwayland-client0 libwayland-cursor0 libasound2t64 libvulkan1 mesa-vulkan-drivers

## Raspberry Pi running X11: Disable xcompmgr / Desktop Compositing

You should be running Wayland which is the default after OS install but if for some reason
you want to run X11, windowed gameplay shows horizontal tearing and reduced frame rate.

The problem is `xcompmgr -aR` uses `CompositeRedirectAutomatic`, forcing the X server to
composite redirected windows every frame. On the Pi's V3D/V3DV stack this throttles the 
game and races scanout, producing the tearing.

## Check whether xcompmgr is running

pgrep -a xcompmgr

If it prints a line such as `xcompmgr -aR`, compositing is active.

## Fix

Stop it for the current session

killall xcompmgr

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