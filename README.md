<p align="center"><img src="docs/assets/arcade-banner.svg" alt="Shirsha Arcade — Small worlds. Big play." width="100%"></p>

<p align="center"><a href="https://shirsha2002.github.io/shirsha-arcade/"><b>PLAY THE ARCADE ↗</b></a> &nbsp; · &nbsp; <a href="https://github.com/shirsha2002/lightkeeper">FEATURED FINAL PROJECT</a> &nbsp; · &nbsp; <a href="#run-the-desktop-games">BUILD & RUN</a></p>

Nine games by **Shirsha Mitra**, from a colorful collision playground to a city-restoring stealth adventure. Four have browser editions: open a link and play, with no account or installation. The complete desktop collection is here to explore, run, and modify.

## Lightkeeper: The Last Beacon

<img src="docs/assets/screenshots/lightkeeper.png" alt="Actual Lightkeeper desktop gameplay with patrol drones, cores and charging pads" width="100%">

My final project: a 2D stealth puzzle game where a flashlight freezes nearby drones. Collect three cores, manage a four-second light battery, recharge on blue pads, and restore each district's beacon. Three authored maps, patrol vision and chase behavior, health, score, sparks, stage unlocks, and a star rating.

**[Play the browser edition](https://shirsha2002.github.io/shirsha-arcade/play/lightkeeper/) · [Explore the dedicated project](https://github.com/shirsha2002/lightkeeper) · [Read the design and technical report](native/lightkeeper/PROJECT_REPORT.md)**

## The collection

| Game | Genre | Desktop | Instant play |
| --- | --- | --- | --- |
| [Lightkeeper: The Last Beacon](native/lightkeeper) | Stealth / puzzle | Python | [Play ↗](https://shirsha2002.github.io/shirsha-arcade/play/lightkeeper/) |
| [Skyline Strike](native/skyline-strike) | Shoot ’em up | C++ | [Play ↗](https://shirsha2002.github.io/shirsha-arcade/play/skyline-strike/) |
| [Prism Breaker](native/prism-breaker) | Brick breaker | C++ | [Play ↗](https://shirsha2002.github.io/shirsha-arcade/play/prism-breaker/) |
| [Deep Descent](native/deep-descent) | Survival platformer | C++ | [Play ↗](https://shirsha2002.github.io/shirsha-arcade/play/deep-descent/) |
| [Ember Maze](native/ember-maze) | Bomb maze | C++ | Desktop source |
| [Iron Front](native/iron-front) | Tank tactics | C++ | Desktop source |
| [Bubble Bump](native/bubble-bump) | Physics playground | C++ | Desktop source |
| [Balloon Burst](native/balloon-burst) | Aim trainer | C++ | Desktop source |
| [Precision Pulse](native/precision-pulse) | Moving-target challenge | C++ | Desktop source |

The browser editions are JavaScript/Canvas adaptations of the desktop game ideas. They have their own controls and feature sets; they do not run the C++ or Python source inside the browser. Each game page explains its controls. Touch controls are provided alongside keyboard controls.

## Run the desktop games

### Lightkeeper · Python

Requires Python 3.10 or newer. From the repository root:

```sh
python -m pip install -r requirements.txt
python native/lightkeeper/lightkeeper.py
```

Keep the supplied assets next to the Python file. Enter starts, WASD/arrows move, holding Space shines the light, E activates the beacon, and P pauses.

### Arcade games · C++17 / SFML 3

Install a C++17 compiler, CMake 3.22+, and **SFML 3** (SFML 2 is incompatible), then:

```sh
cmake -S . -B build
cmake --build build --parallel
```

If SFML is not installed, `cmake -S . -B build -DARCADE_FETCH_SFML=ON` fetches the pinned SFML dependency; on Linux, install the system dependencies listed in `.github/workflows/verify.yml` first.

Run a target such as `build/ember-maze` or `build/skyline-strike` (`.exe` on Windows; multi-configuration generators may place binaries in `build/Release/`). See each game's README for exact controls. Shared SFML runtime libraries must be available if using a shared-library installation.

## Check the games

```sh
python native/lightkeeper/lightkeeper.py --self-test
ctest --test-dir build --output-on-failure
```

For a local preview of the browser collection:

```sh
python -m http.server 8000 --directory docs
```

Open `http://localhost:8000`. The public website is deployed from `docs/` through GitHub Pages.

## Where these games came from

This collection grew out of a software development course. Classroom exercises became finished arcade games with clearer controls, custom interfaces, scoring, and testable game logic. Lightkeeper is the final project. Small demonstrations and duplicate versions were left out so the collection stays focused.

Code is shared under [MIT](LICENSE). Lightkeeper's downloaded art and music use CC0; its menu concept illustration is separately labeled AI-generated. See [third-party notices](THIRD_PARTY_NOTICES.md) for provenance. Classroom image packs without a clear redistribution license are not included.

Want to improve a game? Open an issue with the game name, what happened, and steps to reproduce it, or send a pull request.
