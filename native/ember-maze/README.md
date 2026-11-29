# Ember Maze

A bomb-and-maze arcade game with chain reactions, upgrades, enemies, difficulty modes and a countdown.

By Shirsha Mitra.

## Play

Enter: start/resume/retry; WASD/arrows: move; Space: bomb; P/Esc: pause; H: help; R: new mission; B: blast preview; M: mute; Tab on menu: difficulty; F11: fullscreen; Q: quit.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/ember-maze
```
