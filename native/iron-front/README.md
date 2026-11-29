# Iron Front

A tank arena with enemy line of sight, armor, projectile trails, skill drops, a minimap and scoring combos.

By Shirsha Mitra.

## Play

Enter: start/resume/retry; WASD/arrows: drive; hold Space: cannon; P/Esc: pause; H: help; R: new mission; M: mute; Tab on menu: difficulty; F11: fullscreen; Q: quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/iron-front
```
