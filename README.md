# mio-frecam-mod
A freecam mod for MIO: Memories in Orbit

## Summary

This mod allows freely moving the camera through the world.

## Controls

- All controls use these controls by default. These can be rebound.
- `Enter`: Enter/exit freecam. Anything that moves the camera is ignored when freecam is disabled.
- `Q`,`E`: Decrease/Increase speed by a factor of 2
- `W`,`A`,`S`,`D`: WASD movement.
- `Space`,`Left Control`: Move up and down
- `DEL`: Reload keybind and location file.

The keybind file is located at `<Mio install location>\modconfig\freecam\keybinds.txt`. The keybind values use [Virtual Key Codes](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes).

Human-readable values can also be used, such as copying from the "Constants" value in the table, or certain shorthand values (such as N0 for Numpad0, * for Multiply)

### Running in Game

1. Copy `x64/Release/freecam-mod` folder into your MIO install's `mods` directory
    - This copy step is done automatically with [freecam-mod/post-build.bat](freecam-mod/post-build.bat) on every build. Edit this to use your own `STEAMAPPS` path, if needed.
2. Launch the game
