# Skyline Strike

A complete vertical or horizontal aircraft shooter with weapon pickups, missiles, enemy waves and a dreadnought boss.

By Shirsha Mitra.

## Play

Enter: start/resume; WASD/arrows: move; automatic guns; Space: missile; P: pause; R: restart; H in game: help; F1 on menu: help; Tab on menu: flight direction; Esc: pause/menu/quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/skyline-strike
```
