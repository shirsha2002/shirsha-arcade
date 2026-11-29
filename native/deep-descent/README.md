# Deep Descent

Descend through 100 randomized platform levels while managing health, avoiding thorns and collecting gifts.

By Shirsha Mitra.

## Play

A/D or Left/Right: move; P: pause; R: restart; Esc: quit. This desktop game is a descent challenge, without a jump key.

## Run the desktop version

Build from the repository root with CMake, a C++17 compiler and **SFML 3** (Graphics, Window, System, Audio):

```sh
cmake -S . -B build
cmake --build build --config Release
```

On Windows use the corresponding `.exe`, usually in `build/` or `build/Release/`. The SFML runtime libraries must be installed or available on PATH. No image downloads or asset folders are required. Text uses an installed system font.

```sh
build/deep-descent
```
