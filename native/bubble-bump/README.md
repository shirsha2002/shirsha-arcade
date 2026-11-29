# Bubble Bump

An interactive unequal-mass elastic collision lab with five bodies, trails and real-time energy and momentum readouts.

By Shirsha Mitra.

## Play

Enter/Space/P: play/pause; R: reset; T: trails; +/-: simulation speed; H: help; Esc: back/quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/bubble-bump
```
