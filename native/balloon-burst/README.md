# Balloon Burst

Aim and fire at moving balloons, chase golden bonuses, build combos and score through timed waves.

By Shirsha Mitra.

## Play

Up/Down or W/S: aim; Space: shoot; R after game over: restart; Esc: quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/balloon-burst
```
