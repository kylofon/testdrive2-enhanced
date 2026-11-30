# TD2 Enhanced (the launcher)

`TD2 Enhanced.exe` starts Test Drive II Enhanced (`testdrive2-enhanced`) with the options chosen in its window:
from the game's intro and menus as usual, or straight into a race on a stage and car picked here. It is built with
[wxWidgets](https://www.wxwidgets.org/) 3.2 from the platform's own controls, like the map viewer's launcher
(`viewer-launcher/`) it is modelled on.

## The window

The window shows the game's files and **Play**. Everything else is under the **Game settings** menu: each item
shows its page in the window in place of the main one, with **Apply** (keeps the changes and saves them) and
**Cancel** or Esc (goes back without them); the menu is greyed out while a page is open. The window keeps
the same width on every page (Key bindings is wider) and only its height changes.

* **Game files** (the main page)
  * **Folder**: the folder with the original game's files (default `Game` beside the launcher).
  * **Program**: `testdrive2-enhanced.exe` (default: beside the launcher).
  * The line below says how many sceneries, stages and cars the folder has, or what is missing. **Play** stays
    greyed out until the folder and the program are there.
* **Game settings > Start**
  * **Start a race with no intro, menus or difficulty screen**: off (the default), the game starts with its intro and menus. On, it goes straight
    onto the road (`--start`), without the intro, the menus or the difficulty screen (the difficulty the screen
    starts at); after the race the game goes on as usual: the results, the next stage, the menus.
  * **Scenery** and **Stage**: the stage the race starts on. *Default* is the scenery last chosen in the game's
    menu, its first stage.
  * **Race against**: the clock or the opponent (`--race`).
  * **Car** and **Opponent**: the cars (`--car`, `--opponent`), as if chosen in the game's menu, so they also
    apply when the game starts with its menus. *Default* is the game's own last choice. The opponent list only
    has the cars that can be raced against.
* **Game settings > Options**
  * **Game speed** (`--sim-ticks`, default 7): timer ticks per simulation step; the original steps every 10.
    Fewer ticks make everything faster (your car, the opponent, the traffic, the police); the race clock always
    counts real seconds. Stored as `GameSpeed`.
  * **Show the position** (`--show-position`; F9 in the game).
  * **Classic** (`--classic`): the original road view at 15 frames a second; the position and the Graphics
    options other than the window size do not apply.
* **Game settings > Graphics**
  * **Window size** (`--scale`), **Resolution** (`--res-scale`) and **Draw distance** (`--draw-distance`).
  * **Enhanced road** (`--enhanced-road`, on by default): the road and its shoulders alternate between a lighter
    and a darker shade every two road units, as in Test Drive Enhanced, so the speed shows.
  * **Enhanced side scenery** (`--enhanced-sides`, on by default): the ground beside the road (grass, sand, earth)
    alternates between a lighter and a darker shade with the road's bands, as in Out Run. Rock faces, mountains,
    water and the sky stay plain.
  * **Mix cars between sceneries** (`--mix-cars`, off by default): some of the traffic is drawn as the other
    sceneries' cars - the Beetle and the grey Saab in California and the Master Scenery, the Mercedes in Europe -
    always keeping at least one of each of the scenery's own cars on a stage.
  * **Valley floor far below drop-offs** (`--valley`) and **Most detailed sprites** (`--sprite-detail max`).
* **Play** starts the game; the launcher stays open.
* **Game settings > Key bindings**: the game's keys, shown in the window in place of the main page. Each action
  (accelerate, brake, steer, shift, gate shifting, the gear gate, pause, sound, music, joystick, keyboard) has a
  button with its key: click it and press the new key (Shift, Ctrl or Alt can be held with it; **No key** leaves
  the action without one). A key already used by another action asks first and takes it from that action. Keys
  not on their defaults are shown in bold; **Default** puts every key back. The keys that keep their job (the
  keypad's digits, Home / Page Up / End / Page Down, Enter, Esc, Ctrl+X, F9, Alt+Enter) are listed below the
  game's keys. This page is wider than the others. **Apply** keeps the changes (in `settings.ini`, section `[Keys]`), **Cancel** or Esc goes back
  without them. The game gets the keys not on their defaults with `--keys` and applies them while you drive;
  the menus and the pause and exit prompts keep the game's own keys.
* **File > Preferences**: always on top. **About** (on the menu bar): version, author and links.

Everything is remembered in `%APPDATA%\TD2 Enhanced\settings.ini` (`~/.config/td2-enhanced` on Linux). A folder
or program left at its default is stored empty, so it follows the launcher if the whole folder moves. Delete the
file to go back to the defaults.

## Building

Needs CMake 3.24, a C++17 compiler and wxWidgets 3.2 (MSYS2 `mingw64`: `mingw-w64-x86_64-wxwidgets3.2-msw`;
Debian and Ubuntu: `libwxgtk3.2-dev`). To build it beside `testdrive2-enhanced.exe`, add `-DTD2_LAUNCHER=ON` when
configuring the game:

```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Release -DTD2_LAUNCHER=ON
cmake --build build
```

It also builds on its own (`cmake -S launcher -B launcher/build -G Ninja`); then choose the program in the window
or copy the launcher next to it.

On Windows the build copies every DLL the launcher needs beside it (`copy_dlls.cmake`): the two wxWidgets DLLs
and the MSYS2 libraries they load. Keep them with the `.exe` in a release. The C++ runtime of the launcher itself
is linked in.

## Files

* `app.cpp`: the wxWidgets application.
* `launcher.h`, `launcher.cpp`: the window (the main page with the game files, the Start, Options, Graphics
  and Key bindings pages, menus, Preferences) and the About box.
* `game.h`, `game.cpp`: reading `SCENES.DAT` and `CARS.DAT`, the file checks and starting the game.
* `keys.h`, `keys.cpp`: the actions that can have their key changed (the same names and defaults as the game's
  `src/enhanced/enh_keys.c`), key names, the `--keys` argument and the "Press new key" prompt.
* `settings.h`, `settings.cpp`: `settings.ini`.
* `icon.h`, `icon.cpp`: the app icon, a banded road running to the horizon drawn in code. `make_icon.py` (Pillow)
  writes the same drawing to `app.ico` for Explorer.
* `app.rc`, `app.manifest`, `app.ico`, `version.h`: icon, visual styles, DPI awareness, version info.
* `copy_dlls.cmake`: the post-build DLL copy.
* `CMakeLists.txt`: the build, standalone or from the main project.
