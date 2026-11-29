# Lightkeeper: The Last Beacon

## Final project report

**Designer / developer:** Shirsha Mitra  
**Type:** 2D stealth puzzle adventure  
**Desktop:** Python / Pygame Zero  
**Browser edition:** JavaScript / Canvas

## Idea

A small maintenance robot must restore power to a dark city. Its light freezes
nearby security drones, but a full battery lasts only four seconds. The player
chooses when to spend light, where to recharge, and how to reach the next core.

The central decision is route planning under a limited resource. The player
can slip behind patrols, take a detour around a wall, or spend battery to cross
a dangerous area. The flashlight also interrupts a drone that is chasing.

## Rules and gameplay loop

Each district starts with 90 seconds, three hull points and a full battery.
Collect the three gold cores, reach the beacon in the upper-right of the map,
and press E to restore it. Restore all three districts to complete the game.

Red drones are dangerous on contact. A hit removes one hull point and briefly
protects against repeated damage. Zero hull or zero time ends the attempt.
Frozen cyan drones are safe to pass. Blue pads recharge the battery; cyan
sparks provide a battery top-up and points. Retrying restarts the current
district rather than adding another reward for a completed attempt.

## Main features

- Three authored districts: Station Courtyard, City Gardens and Relay Tower.
- Grid-based solid walls with smooth, continuous robot movement.
- Patrol routes, directional vision cones, wall-blocked sight, alert and chase
  behavior, and a return to patrol after losing the robot.
- Battery-powered area freezing and charging pads.
- Core collection, energy sparks, scoring and timed stage objectives.
- Stars for restoring the beacon, avoiding damage and meeting the time target.
- Stage selection, progress within the session, menus, guide, pause and retry.
- Desktop music and locally synthesized feedback sounds.

## Technical approach

The desktop version follows Pygame Zero's `draw`, `update`, keyboard and mouse
callbacks. Game simulation is separated from rendering so map and rule checks
can run without a display. The simulation uses small fixed steps, normalized
movement, and collision resolution against the wall grid.

Drones follow authored patrol paths. Their vision tests both the direction of
the cone and whether a wall blocks the line to the robot. The light changes a
nearby drone's state. A path search helps a drone return around walls rather
than passing through them. The scene controller separates active play from
help, pause and results, so time and battery remain still while paused.

The browser version is an adaptation of these rules, written in JavaScript and
rendered with Canvas. It uses code-native artwork, keyboard and touch controls,
and browser local storage for best scores and unlocked districts. It is a
separate implementation; it does not execute the Python program in a browser.

## Graphics, audio and credits

The desktop robot and tiles are Kenney assets released under CC0. The music
is Space Arp by Centurion_of_war, listed as CC0 by its uploader. Original source
links and license records accompany the assets. The menu concept illustration
is separately labeled AI-generated and is not a gameplay screenshot or part
of the downloaded CC0 pack. Lighting, drones, HUD and effects are drawn in code.
The browser's graphics are drawn in code and do not require those media files.

## Verification

The current public desktop build passes 1,831 simulation checks. These cover
objective reachability, walls, patrol paths, sight and chase rules, freezing,
battery, charging, sparks, health, timer, stars, scoring, retry and stage flow.
A complete three-map route is also simulated at normal movement speed; damage
protection is extended only for that isolated geometry check. This does not
enable invincibility in the normal game.

The browser model passes 1,517 checks. Real desktop windows and browser pages
were also opened for rendering/input checks. Browser checks cover starting,
moving, light input, pause/resume, mobile layout and touch start. These checks
establish the tested behavior; they do not substitute for longer player testing.

## A short demonstration

1. Begin in Station Courtyard and point out the three gold cores and beacon.
2. Move toward a patrol and hold Space to freeze it. Show the battery falling.
3. Return to a blue pad and show the battery recharge.
4. Collect the remaining cores, reach the beacon and press E.
5. Show the results, stars and next district, then explain the separated model
   and renderer and the drone's patrol / alert / chase behavior.

## Future improvements

Add more districts, playtest time limits with new players, improve touch
precision on small screens, and introduce new obstacles that create different
uses for the same light mechanic.
