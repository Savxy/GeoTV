# geotv

**English** | [Español](README.es.md)

Play Geometry Dash on your Android TV with the TV remote or a gamepad. A [Geode](https://geode-sdk.org) mod by **savxy**.

## Features

- On-screen cursor to use the menus without a touchscreen
- Scroll mode for level lists and long pages
- Platform mode: jump with the 8 button
- Jump, move and pause with your remote or gamepad
- Settings and messages in Spanish or English
- Assign your own OK button if the mod doesn't recognize it

## Controls

| Button | In menus | While playing |
| --- | --- | --- |
| Up | Move cursor up | Jump |
| Down | Move cursor down | Pause |
| Left / Right | Move cursor | Move (platformer levels) |
| OK / A | Click | Jump |
| Start (gamepad) | No action | Pause |
| Back | Game default | Game default |

- **Scroll mode:** hold OK for about half a second (the cursor turns blue). The arrows scroll up, down, left and right. Press OK to return to the pointer.
- **Platform mode:** hold 8 for about half a second (the cursor turns dark green in menus). While playing, 8 jumps and Left/Right move. Hold 8 in a menu or the pause screen to turn it off.
- **Drag:** hold OK and use the arrows (only if your remote can send both at once).
- **OK not working?** Hold it for 1 second and release. The mod saves it as your OK button.

## Requirements

- Android TV (32-bit or 64-bit)
- Your own copy of Geometry Dash 2.2091
- [Geode Android Launcher](https://github.com/geode-sdk/android-launcher) with Geode 6.0.0 or newer

## Installation

1. Get the `.geode` file.
2. Copy it to `Android/media/com.geode.launcher/game/geode/mods` on your TV.
3. Restart the game from Geode Launcher.

## Building

Push this repository to GitHub. The included workflow (`.github/workflows/build.yml`) builds the mod for Android32 and Android64. Download the **Build Output** artifact from the **Actions** tab.

## Settings

- **Cursor speed:** distance per press, from 5 to 60. Default: 20.
- **Language:** ES (default) or EN for setting names and messages. Press Apply after changing it.

## Troubleshooting

- **The game lags or closes:** many TVs have little memory. Turn on Low Detail Mode in heavy levels.
- **A button does nothing:** your remote or the launcher may not send it to the game. Try another button or a gamepad.
