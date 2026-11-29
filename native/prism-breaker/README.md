# Prism Breaker

A colorful brick-breaking game with a 5-by-6 board, three lives, multi-ball and falling power-ups.

By Shirsha Mitra.

## Play

A/D or Left/Right: paddle; Space: launch; P: pause; R: restart; Esc: quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/prism-breaker
```
