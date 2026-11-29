"""Lightkeeper: The Last Beacon — Shirsha Mitra.

Python 3 + Pygame Zero. Run: python lightkeeper.py
Move: WASD/arrows. Hold Space: light. E: beacon. P: pause. R: retry stage.
Original game logic; Kenney CC0 PNGs and Space Arp CC0 music. See assets/licenses.
The simulation below is independent of pygame, so --self-test needs no display.
"""
import argparse
import array
from collections import deque
from dataclasses import dataclass, field
import math
import os
from pathlib import Path
import random

WIDTH, HEIGHT = 1280, 820
TITLE = "Lightkeeper: The Last Beacon | Shirsha Mitra"
ROOT = Path(__file__).resolve().parent
TILE, COLS, ROWS = 56, 16, 11
BOARD = (32, 132, 896, 616)
STEP = 1 / 120
RADIUS, MOVE_SPEED, LIGHT_RADIUS = 18, 185, 140
DRONE_RADIUS, HIT_RANGE, PICKUP_RANGE, USE_RANGE = 16, 33, 29, 53
VISION_RANGE, VISION_HALF = 150, math.radians(30)
SPOT_TIME, ALERT_TIME, CHASE_TIME, GIVE_UP = .3, .55, 3.2, .9
CHASE_BOOST, TURN_RATE = 1.45, 7.0
DRAIN, RECHARGE, SPARK_CHARGE = 25, 55, 20
START_CELL, STAGE_TIME, INTRO_TIME = (2, 8), 90.0, 2.6
BG, PANEL, EDGE = (7, 16, 27), (13, 29, 43), (36, 61, 77)
WHITE, MUTED, FAINT = (233, 243, 246), (146, 174, 190), (86, 120, 141)
CYAN, GOLD, RED, GREEN = (91, 229, 224), (255, 200, 112), (255, 105, 117), (102, 227, 161)
ORANGE, ICE, WARM, AMBER = (255, 164, 84), (196, 250, 255), (255, 206, 140), (255, 160, 60)


def distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def center(cell):
    return ((cell[0] + .5) * TILE, (cell[1] + .5) * TILE)


def cell_at(point):
    return (int(point[0] // TILE), int(point[1] // TILE))


def clamp(value, low=0.0, high=1.0):
    return max(low, min(high, value))


def ease_out(t):
    return 1 - (1 - clamp(t)) ** 3


def ease_back(t):
    t = clamp(t) - 1
    return 1 + 2.7 * t ** 3 + 1.7 * t ** 2


def mix(a, b, k):
    k = clamp(k)
    return tuple(int(a[i] + (b[i] - a[i]) * k) for i in range(3))


def polar(origin, angle, length):
    return (origin[0] + math.cos(angle) * length, origin[1] + math.sin(angle) * length)


def wrap_angle(angle):
    return (angle + math.pi) % math.tau - math.pi


def turn_toward(current, target, amount):
    return wrap_angle(current + clamp(wrap_angle(target - current), -amount, amount))


@dataclass
class Stage:
    name: str
    subtitle: str
    walls: set
    cores: tuple
    pads: tuple
    beacon: tuple
    patrols: tuple
    speed: float
    sparks: tuple
    par: int
    intro: str
    tip: str


def stages():
    border = {(x, y) for y in range(ROWS) for x in range(COLS)
              if x in (0, COLS - 1) or y in (0, ROWS - 1)}
    a = {(5, 2), (6, 2), (7, 2), (5, 3), (10, 3), (5, 4), (10, 4),
         (11, 4), (12, 4), (3, 6), (4, 6), (5, 6), (10, 6), (10, 7), (7, 8)}
    b = {(x, 2) for x in range(4, 9)} | {(x, 4) for x in (2, 3, 4, 10, 11, 12)}
    b |= {(x, 6) for x in range(5, 10)} | {(x, 8) for x in range(8, 12)}
    c = {(4, y) for y in range(2, 8) if y != 4}
    c |= {(9, y) for y in range(3, 9) if y != 6} | {(6, 3), (7, 3), (11, 7), (12, 7)}
    return (
        Stage("Station Courtyard", "Recover the station's emergency cores", border | a,
              ((3, 2), (12, 8), (8, 4)), ((2, 8), (8, 7)), (13, 2),
              (((2, 3), (4, 3), (4, 5), (2, 5)),
               ((11, 6), (13, 6), (13, 8), (11, 8)),
               ((7, 5), (9, 5), (9, 7), (7, 7))), 78,
              ((8, 1), (13, 4), (5, 8), (1, 5)), 45,
              "Recover 3 gold cores. Hold SPACE to freeze nearby drones.",
              "Drones only see inside their red cones. Stay behind them."),
        Stage("City Gardens", "Navigate the garden's faster patrols", border | b,
              ((2, 2), (13, 8), (8, 4)), ((2, 8), (11, 5)), (13, 2),
              (((1, 2), (3, 2), (3, 3), (1, 3)),
               ((11, 5), (13, 5), (13, 7), (11, 7)),
               ((6, 7), (7, 7), (7, 9), (6, 9)),
               ((9, 2), (13, 2), (13, 3), (9, 3))), 88,
              ((6, 3), (1, 6), (9, 9), (14, 5)), 40,
              "Faster patrols. Cyan sparks top up your battery on the move.",
              "Cyan sparks refill your battery. Plan a route through them."),
        Stage("Relay Tower", "Restore the last beacon", border | c,
              ((2, 2), (7, 5), (13, 8)), ((2, 8), (7, 8)), (13, 2),
              (((1, 2), (3, 2), (3, 5), (1, 5)),
               ((5, 4), (8, 4), (8, 6), (5, 6)),
               ((10, 2), (13, 2), (13, 5), (10, 5)),
               ((10, 8), (13, 8), (13, 9), (10, 9))), 102,
              ((6, 1), (1, 7), (14, 6), (11, 4)), 35,
              "The last beacon. A frozen drone loses track of you.",
              "Freeze a chasing drone with your light to make it give up."),
    )


STAGES = stages()


@dataclass
class Drone:
    route: tuple
    speed: float
    pos: list = field(default_factory=list)
    target: int = 1
    frozen: bool = False
    angle: float = 0.0       # direction of travel
    heading: float = 0.0     # where the eye and vision cone point; turns smoothly
    state: str = 'patrol'    # patrol, alert, chase or return
    timer: float = 0.0
    suspicion: float = 0.0
    lost: float = 0.0
    path: list = field(default_factory=list)
    home: int = 0

    def __post_init__(self):
        self.pos = list(self.route[0])
        nxt = self.route[1]
        self.angle = self.heading = math.atan2(nxt[1] - self.pos[1], nxt[0] - self.pos[0])

    def face(self, angle, dt, rate=TURN_RATE):
        self.angle = angle
        self.heading = turn_toward(self.heading, angle, rate * dt)

    def step(self, dt):
        """Follow the authored patrol loop."""
        if self.frozen:
            return
        remaining = self.speed * dt
        while remaining > 0:
            dest = self.route[self.target]
            dx, dy = dest[0] - self.pos[0], dest[1] - self.pos[1]
            length = math.hypot(dx, dy)
            if length < .001:
                self.target = (self.target + 1) % len(self.route)
                continue
            self.angle = math.atan2(dy, dx)
            travel = min(remaining, length)
            self.pos[0] += dx / length * travel
            self.pos[1] += dy / length * travel
            remaining -= travel
            if travel == length:
                self.target = (self.target + 1) % len(self.route)
        self.heading = turn_toward(self.heading, self.angle, TURN_RATE * dt)

    def travel(self, point, speed, dt):
        """Move straight toward a point; True on arrival."""
        dx, dy = point[0] - self.pos[0], point[1] - self.pos[1]
        length = math.hypot(dx, dy)
        if length <= speed * dt:
            self.pos = [point[0], point[1]]
            return True
        self.pos[0] += dx / length * speed * dt
        self.pos[1] += dy / length * speed * dt
        self.face(math.atan2(dy, dx), dt)
        return False


class Game:
    """Fixed-step tile collision, patrols, vision, light field, resources and progression."""
    def __init__(self):
        self.level = 0
        self.bank = 0
        self.load(0)

    def load(self, level):
        self.level = level
        self.stage = STAGES[level]
        self.player = list(center(START_CELL))
        self.angle = self.facing = -math.pi / 2
        self.elapsed = self.walk_time = 0.0
        self.hp, self.battery, self.remaining = 3, 100.0, STAGE_TIME
        self.damage_timer, self.light, self.charging = 1.3, False, False
        self.moving = self.clear = self.won = self.lost = self.hurry = False
        self.collected, self.points, self.knock = set(), 0, [0.0, 0.0]
        self.sparks = set(range(len(self.stage.sparks)))
        self.drones = [Drone(tuple(map(center, route)), self.stage.speed + i * 5)
                       for i, route in enumerate(self.stage.patrols)]
        self.toast, self.toast_time = self.stage.intro, 4.5
        self.events, self.hints = [], set()
        self.last_stage_score = self.damage_taken = self.stars = 0
        self.bonus, self.goals = (0, 0), (False, False, False)

    @property
    def score(self):
        return self.bank if self.clear else self.bank + self.points

    def message(self, text, seconds=2.7):
        self.toast, self.toast_time = text, seconds

    def hint(self, key, text):
        if key not in self.hints:
            self.hints.add(key)
            self.message(text, 3.5)

    def emit(self, name, pos=None):
        pos = pos or self.player
        self.events.append((name, pos[0], pos[1]))

    def blocked(self, x, y, radius=RADIUS):
        for row in range(int((y - radius) // TILE), int((y + radius) // TILE) + 1):
            for col in range(int((x - radius) // TILE), int((x + radius) // TILE) + 1):
                if not 0 <= col < COLS or not 0 <= row < ROWS or (col, row) in self.stage.walls:
                    near_x = max(col * TILE, min(x, (col + 1) * TILE))
                    near_y = max(row * TILE, min(y, (row + 1) * TILE))
                    if (x - near_x) ** 2 + (y - near_y) ** 2 < radius ** 2:
                        return True
        return False

    def wall_at(self, point):
        return cell_at(point) in self.stage.walls

    def line_clear(self, a, b):
        steps = max(1, int(distance(a, b) // 4))
        for i in range(1, steps):
            k = i / steps
            if self.wall_at((a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k)):
                return False
        return True

    def ray(self, origin, angle, limit):
        """Distance a sight line travels before a wall stops it."""
        c, s = math.cos(angle), math.sin(angle)
        travelled = 0.0
        while travelled < limit:
            nxt = min(limit, travelled + 4)
            if self.wall_at((origin[0] + c * nxt, origin[1] + s * nxt)):
                return travelled
            travelled = nxt
        return limit

    def bearing(self, drone):
        return math.atan2(self.player[1] - drone.pos[1], self.player[0] - drone.pos[0])

    def can_see(self, drone):
        if drone.frozen or distance(drone.pos, self.player) > VISION_RANGE:
            return False
        if abs(wrap_angle(self.bearing(drone) - drone.heading)) > VISION_HALF:
            return False
        return self.line_clear(drone.pos, self.player)

    def hurt(self, source=None):
        if self.damage_timer > 0 or self.clear or self.lost:
            return False
        self.hp = max(0, self.hp - 1)
        self.damage_taken += 1
        self.damage_timer = 1.35
        if source:
            dx, dy = self.player[0] - source[0], self.player[1] - source[1]
            length = math.hypot(dx, dy) or 1
            self.knock = [dx / length * 430, dy / length * 430]
        self.emit('hit')
        self.message("Hull hit! A brief shield protects you.")
        if self.hp == 0:
            self.lost, self.light = True, False
            self.emit('lose')
        return True

    def send_home(self, drone):
        """Walk a drone back to the nearest point of its patrol loop (tile BFS)."""
        start = cell_at(drone.pos)
        best = None
        for i, point in enumerate(drone.route):
            try:
                path = path_to(start, cell_at(point), self.stage.walls)
            except AssertionError:
                continue
            if best is None or len(path) < len(best[1]):
                best = (i, path)
        drone.state, drone.suspicion, drone.lost = 'return', 0.0, 0.0
        if best is None:
            drone.home, drone.path = drone.target, [drone.route[drone.target]]
        else:
            drone.home = best[0]
            drone.path = [center(start)] + [center(cell) for cell in best[1]]

    def pursue(self, drone, dt):
        dx, dy = self.player[0] - drone.pos[0], self.player[1] - drone.pos[1]
        length = math.hypot(dx, dy)
        if length < 1:
            return
        move = drone.speed * CHASE_BOOST * dt
        x = drone.pos[0] + dx / length * move
        if not self.blocked(x, drone.pos[1], DRONE_RADIUS):
            drone.pos[0] = x
        y = drone.pos[1] + dy / length * move
        if not self.blocked(drone.pos[0], y, DRONE_RADIUS):
            drone.pos[1] = y
        drone.face(math.atan2(dy, dx), dt, TURN_RATE * 1.5)

    def update_drone(self, d, dt):
        was = d.frozen
        d.frozen = self.light and distance(d.pos, self.player) <= LIGHT_RADIUS
        if d.frozen and not was:
            self.emit('freeze', d.pos)
        if d.frozen:
            d.suspicion = 0.0
            if d.state in ('alert', 'chase'):
                d.lost += dt
                if d.lost >= GIVE_UP:
                    self.send_home(d)
            return
        if d.state == 'alert':
            d.face(self.bearing(d), dt, TURN_RATE * 2)
            d.timer -= dt
            if d.timer <= 0:
                d.state, d.timer, d.lost = 'chase', CHASE_TIME, 0.0
            return
        if d.state == 'chase':
            self.pursue(d, dt)
            seen = (distance(d.pos, self.player) < VISION_RANGE * 1.8
                    and self.line_clear(d.pos, self.player))
            d.lost = 0.0 if seen else d.lost + dt
            d.timer -= dt
            if d.timer <= 0 or d.lost >= GIVE_UP:
                self.send_home(d)
            return
        if d.state == 'return':
            if d.travel(d.path[0], d.speed * 1.2, dt):
                d.path.pop(0)
                if not d.path:
                    d.state = 'patrol'
                    d.target = (d.home + 1) % len(d.route)
        else:
            d.step(dt)
        if self.can_see(d):
            d.suspicion += dt
            if d.suspicion >= SPOT_TIME:
                d.state, d.timer, d.lost, d.path = 'alert', ALERT_TIME, 0.0, []
                self.emit('alert', d.pos)
                self.hint('spotted', "Spotted! Break line of sight, or freeze it with SPACE.")
        else:
            d.suspicion = max(0.0, d.suspicion - dt * .5)

    def interact(self):
        if self.clear or self.lost:
            return
        if distance(self.player, center(self.stage.beacon)) > USE_RANGE:
            self.message("The beacon is the tower in the upper-right. Press E next to it.")
        elif len(self.collected) < 3:
            self.message(f"Beacon locked: recover {3 - len(self.collected)} more core(s).")
            self.emit('locked', center(self.stage.beacon))
        else:
            self.clear, self.light = True, False
            self.bonus = (int(self.remaining) * 10, self.hp * 100)
            self.goals = (True, self.damage_taken == 0, self.remaining >= self.stage.par)
            self.stars = sum(self.goals)
            self.last_stage_score = self.points + sum(self.bonus)
            self.bank += self.last_stage_score
            self.won = self.level == len(STAGES) - 1
            self.emit('win', center(self.stage.beacon))

    def step(self, dt, move=(0, 0), light=False, use=False):
        if self.clear or self.lost:
            return
        self.elapsed += dt
        self.remaining = max(0.0, self.remaining - dt)
        self.damage_timer = max(0.0, self.damage_timer - dt)
        self.toast_time = max(0, self.toast_time - dt)
        if self.remaining <= 0:
            self.lost, self.light = True, False
            self.emit('lose')
            return
        if not self.hurry and self.remaining <= 15:
            self.hurry = True
            self.emit('hurry')
            self.message("15 seconds left! Head for the beacon.")
        dx, dy = move
        length = math.hypot(dx, dy)
        self.moving = length > 0
        vx = vy = 0.0
        if length:
            dx, dy = dx / max(1, length), dy / max(1, length)
            self.angle = math.atan2(dy, dx)
            self.walk_time += dt
            vx, vy = dx * MOVE_SPEED, dy * MOVE_SPEED
        decay = math.exp(-10 * dt)
        self.knock = [self.knock[0] * decay, self.knock[1] * decay]
        vx, vy = vx + self.knock[0], vy + self.knock[1]
        if vx:
            x = self.player[0] + vx * dt
            if not self.blocked(x, self.player[1]):
                self.player[0] = x
            else:
                self.knock[0] = 0.0
        if vy:
            y = self.player[1] + vy * dt
            if not self.blocked(self.player[0], y):
                self.player[1] = y
            else:
                self.knock[1] = 0.0
        self.facing = turn_toward(self.facing, self.angle, 16 * dt)
        was_charging = self.charging
        self.charging = any(distance(self.player, center(p)) < 28 for p in self.stage.pads)
        if self.charging:
            self.battery = min(100.0, self.battery + RECHARGE * dt)
            if not was_charging and self.battery < 94:
                self.message("Charging pad online. Stand here to refill your battery.")
                self.emit('charge')
        was_light = self.light
        self.light = bool(light and self.battery > 0)
        if self.light:
            self.battery = max(0.0, self.battery - DRAIN * dt)
            if self.battery < .000001:
                self.battery, self.light = 0.0, False
                self.message("Battery empty. Return to a blue pad or grab a cyan spark.")
                self.emit('empty')
        if self.light and not was_light:
            self.emit('light')
        for drone in self.drones:
            self.update_drone(drone, dt)
            if (not drone.frozen and distance(drone.pos, self.player) < HIT_RANGE
                    and self.hurt(drone.pos)):
                self.send_home(drone)
        for i, core in enumerate(self.stage.cores):
            if i not in self.collected and distance(self.player, center(core)) < PICKUP_RANGE:
                self.collected.add(i)
                self.points += 100
                self.emit('core', center(core))
                self.message(f"Core recovered: {len(self.collected)} / 3" if len(self.collected) < 3
                             else "All cores recovered! Return to the beacon and press E.", 4)
        for k in sorted(self.sparks):
            spot = center(self.stage.sparks[k])
            if distance(self.player, spot) < PICKUP_RANGE - 2:
                self.sparks.discard(k)
                self.battery = min(100.0, self.battery + SPARK_CHARGE)
                self.points += 25
                self.emit('spark', spot)
        if self.level == 0 and not self.light and self.battery >= 25:
            near = min((distance(d.pos, self.player) for d in self.drones if not d.frozen), default=999)
            if near < 165:
                self.hint('freeze', "Drone nearby! Hold SPACE to freeze it with your light.")
        if self.battery < 25 and not self.charging:
            self.hint('low', "Battery low. Stand on a blue pad or grab a cyan spark.")
        if use and not self.lost:
            self.interact()


class Session:
    def __init__(self):
        self.game = Game()
        self.scene, self.back = 'menu', 'menu'
        self.scene_time = 0.0
        self.focused = True
        self.muted = False
        self.show_routes = True
        self.accumulator = 0.0
        self.unlocked = 1
        self.best = [0] * len(STAGES)
        self.best_stars = [0] * len(STAGES)
        self.sounds = []

    def set_scene(self, scene):
        self.scene, self.scene_time, self.accumulator = scene, 0.0, 0.0

    def action(self, action):
        if action == 'start':
            self.game = Game()
            self.set_scene('intro')
        elif action.startswith('stage') and action[5:].isdigit():
            level = int(action[5:])
            if level < self.unlocked:
                self.game = Game()
                self.game.load(level)
                self.set_scene('intro')
        elif action == 'go' and self.scene == 'intro':
            self.set_scene('play')
            self.sounds.append('go')
        elif action == 'resume' and self.scene == 'pause' and self.focused:
            self.set_scene('play')
        elif action == 'pause':
            if self.scene in ('play', 'intro'):
                self.set_scene('pause')
            elif self.scene == 'pause' and self.focused:
                self.set_scene('play')
        elif action == 'retry' and self.scene != 'menu':
            if self.game.clear:
                self.game.bank -= self.game.last_stage_score
            self.game.load(self.game.level)
            self.set_scene('intro')
        elif action == 'next' and self.scene == 'clear':
            self.game.load(self.game.level + 1)
            self.set_scene('intro')
        elif action == 'menu':
            self.set_scene('menu')
        elif action == 'help':
            if self.scene == 'help':
                self.set_scene(self.back)
            else:
                self.back = self.scene
                self.set_scene('help')
        elif action == 'mute':
            self.muted = not self.muted
        elif action == 'routes':
            self.show_routes = not self.show_routes

    def focus(self, active):
        self.focused = active
        if not active:
            if self.scene in ('play', 'intro'):
                self.set_scene('pause')
            if self.scene == 'help' and self.back in ('play', 'intro'):
                self.back = 'pause'

    def finish(self):
        g = self.game
        if g.clear:
            self.unlocked = max(self.unlocked, min(len(STAGES), g.level + 2))
            self.best[g.level] = max(self.best[g.level], g.last_stage_score)
            self.best_stars[g.level] = max(self.best_stars[g.level], g.stars)
        self.set_scene('lose' if g.lost else 'win' if g.won else 'clear')

    def advance(self, dt, move=(0, 0), light=False, use=False):
        self.scene_time += dt
        if self.scene == 'intro':
            if self.focused and self.scene_time >= INTRO_TIME:
                self.action('go')
            return
        if self.scene != 'play' or not self.focused:
            self.accumulator = 0
            return
        self.accumulator += min(dt, .08)
        while self.accumulator >= STEP:
            self.game.step(STEP, move, light, use)
            use = False
            self.accumulator -= STEP
            if self.game.lost or self.game.clear:
                self.finish()
                break


class Audio:
    NOTES = {
        'core': ('sine', ((659, .06), (784, .06), (988, .06), (1319, .15))),
        'spark': ('sine', ((1175, .04), (1568, .09))),
        'hit': ('noise', ((180, .08), (110, .16))),
        'light': ('sine', ((392, .05), (587, .12))),
        'charge': ('sine', ((440, .05), (554, .05), (659, .09))),
        'locked': ('square', ((220, .08), (185, .14))),
        'alert': ('square', ((660, .06), (880, .06), (1100, .1))),
        'freeze': ('sine', ((2093, .03), (1760, .03), (1397, .08))),
        'empty': ('square', ((196, .08), (147, .16))),
        'win': ('sine', ((523, .1), (659, .1), (784, .1), (1047, .32))),
        'lose': ('square', ((392, .14), (311, .14), (233, .3))),
        'click': ('sine', ((880, .03),)),
        'star': ('sine', ((1319, .05), (1976, .16))),
        'go': ('sine', ((523, .06), (784, .06), (1047, .12))),
        'hurry': ('square', ((988, .05), (0, .05), (988, .05))),
    }

    def __init__(self, enabled=True):
        self.ready = False
        self.track = None
        self.paused = False
        self.effects = {}
        if not enabled:
            return
        try:
            if not pygame.mixer.get_init():
                pygame.mixer.init()
            rate, fmt, channels = pygame.mixer.get_init()
            if fmt == -16:
                for name, (wave, notes) in self.NOTES.items():
                    self.effects[name] = self.synth(rate, channels, wave, notes)
            self.ready = True
        except pygame.error:
            pass

    @staticmethod
    def synth(rate, channels, wave, notes):
        """Short feedback sounds are synthesized here rather than loaded."""
        samples = array.array('h')
        noise = random.Random(3)
        for frequency, seconds in notes:
            count = int(rate * seconds)
            for i in range(count):
                envelope = min(1, i / (rate * .004)) * (1 - i / count) ** 2
                phase = i / rate * frequency * math.tau
                if not frequency:
                    value = 0
                elif wave == 'square':
                    value = (.45 if math.sin(phase) >= 0 else -.45) + math.sin(phase) * .25
                elif wave == 'noise':
                    value = noise.uniform(-.6, .6) + math.sin(phase) * .5
                else:
                    value = math.sin(phase) + .25 * math.sin(phase * 2)
                samples.extend([int(clamp(value * envelope, -1, 1) * 4300)] * channels)
        return pygame.mixer.Sound(buffer=samples.tobytes())

    def sync(self, session, names=()):
        names = list(names) + session.sounds
        session.sounds.clear()
        if not self.ready:
            return
        try:
            on_menu = session.scene == 'menu' or (session.scene == 'help' and session.back == 'menu')
            track = 'menu_space_arp.ogg' if on_menu else 'gameplay_space_arp.ogg'
            quiet = session.muted or not session.focused or session.scene in ('pause', 'help')
            # pygame's music calls lock the audio thread while holding Python's GIL, and a sound
            # effect that finishes at that moment needs the GIL too: the game would freeze.
            # So the music is only touched when its state changes and no effect is playing.
            if not pygame.mixer.get_busy():
                if track != self.track:
                    pygame.mixer.music.load(ROOT / 'assets/music' / track)
                    pygame.mixer.music.set_volume(.18)
                    pygame.mixer.music.play(-1)
                    self.track, self.paused = track, False
                if quiet != self.paused:
                    (pygame.mixer.music.pause if quiet else pygame.mixer.music.unpause)()
                    self.paused = quiet
            if not session.muted:
                for name in names:
                    if name in self.effects:
                        self.effects[name].play()
        except (pygame.error, OSError):
            self.ready = False


class Particle:
    __slots__ = ('x', 'y', 'vx', 'vy', 'age', 'life', 'color', 'size', 'drag', 'gravity', 'kind', 'spin')

    def __init__(self, x, y, vx, vy, life, color, size, drag, gravity, kind, spin=0.0):
        self.x, self.y, self.vx, self.vy, self.age, self.life = x, y, vx, vy, 0.0, life
        self.color, self.size, self.drag, self.gravity, self.kind, self.spin = color, size, drag, gravity, kind, spin

    def update(self, dt):
        self.age += dt
        damp = math.exp(-self.drag * dt)
        self.vx *= damp
        self.vy = self.vy * damp + self.gravity * dt
        self.x += self.vx * dt
        self.y += self.vy * dt
        return self.age < self.life


# Kenney tiles used for floors, wall tops and scattered decoration.
TILE_ART = (1, 2, 3, 4, 8, 9, 10, 271, 272, 273, 274, 183, 235, 213, 134, 210, 262, 264, 188, 237)
STYLES = (
    {'floor': (8, 9, 10, 9), 'tint': (74, 102, 114), 'top': (132, 156, 166), 'front': (40, 58, 68),
     'edge': (150, 190, 200), 'line': (14, 26, 34), 'dark': (3, 9, 18), 'decor': (213, 262, 188, 134)},
    {'floor': (1, 2, 3, 4), 'tint': (66, 110, 74), 'top': (30, 62, 38), 'front': (88, 66, 46),
     'edge': (126, 190, 118), 'line': (14, 28, 18), 'dark': (2, 12, 10), 'decor': (213, 134, 210, 213)},
    {'floor': (271, 272, 273, 274), 'tint': (86, 76, 120), 'top': (124, 112, 156), 'front': (44, 36, 64),
     'edge': (176, 156, 220), 'line': (18, 12, 30), 'dark': (9, 5, 20), 'decor': (262, 264, 188, 237)},
)
HELP_ROWS = (
    ('core', 'Gold core', 'Collect all three to unlock the beacon.'),
    ('beacon', 'Beacon', 'Stand next to it and press E to restore it.'),
    ('drone', 'Patrol drone', 'Sees inside its red cone. If it spots you, it chases.'),
    ('frozen', 'Frozen drone', 'Your light freezes drones inside the gold ring. Safe to touch.'),
    ('pad', 'Charging pad', 'Stand on it to refill your battery quickly.'),
    ('spark', 'Energy spark', 'Grab it for +20% battery and 25 points.'),
    ('heart', 'Hull', 'Three hits end the run. Each hit gives a short shield.'),
)
CONTROLS = (('WASD', 'Move (arrow keys work too)'), ('SPACE', 'Hold to shine your light'),
            ('E', 'Activate the beacon'), ('P', 'Pause'), ('R', 'Retry the stage'),
            ('T', 'Hints: patrol routes + objective arrow'), ('M', 'Sound on / off'),
            ('H', 'This guide'), ('ESC', 'Back / main menu'))


class Renderer:
    """Everything visual: tile art, lighting, animation, particles, HUD and menus."""
    def __init__(self, surface):
        self.surface = surface
        self.fonts, self.text_cache, self.glows, self.masks, self.turns, self.shadows = {}, {}, {}, {}, {}, {}
        self.buttons, self.hover = [], {}
        pack = ROOT / 'assets/kenney/PNG'
        self.png = {n: pygame.image.load(pack / f'Tiles/tile_{n:02}.png').convert_alpha() for n in TILE_ART}
        self.robot = pygame.transform.smoothscale(
            pygame.image.load(pack / 'Robot 1/robot1_stand.png').convert_alpha(), (36, 47))
        self.robot_carry = pygame.transform.smoothscale(
            pygame.image.load(pack / 'Robot 1/robot1_hold.png').convert_alpha(), (38, 47))
        cover = pygame.image.load(ROOT / 'assets/concept_art/lightkeeper_concept.png').convert()
        self.cover = pygame.transform.smoothscale(cover, (WIDTH + 64, HEIGHT + 42))
        size = BOARD[2:]
        self.board = pygame.Surface(size)
        self.layer = pygame.Surface(size, pygame.SRCALPHA)
        self.dark = pygame.Surface(size, pygame.SRCALPHA)
        self.static_maps = [self.make_map(i) for i in range(len(STAGES))]
        self.vignette = self.make_vignette(size, (0, 0, 0), 170)
        self.red_vignette = self.make_vignette(size, (255, 40, 60), 210)
        self.menu_shade = self.make_menu_shade()
        self.title_glow = self.make_title_glow()
        self.clock = self.dt = 0.0
        self.particles, self.confetti, self.rings, self.floaters, self.flyers = [], [], [], [], []
        self.shake = self.flash = self.fade = 0.0
        self.flash_color = GOLD
        self.shown_score, self.shown_battery = 0.0, 100.0
        self.pops = {}
        self.last_scene, self.light_age, self.step_timer, self.stars_heard = None, 0.0, 0.0, 0
        rng = random.Random(5)
        self.motes = [[rng.uniform(0, WIDTH), rng.uniform(0, HEIGHT), rng.uniform(10, 34),
                       rng.uniform(1.2, 3.2), rng.uniform(0, math.tau)] for _ in range(42)]

    # ----- primitives -------------------------------------------------------
    def font(self, size, bold=False):
        key = (size, bold)
        if key not in self.fonts:
            self.fonts[key] = pygame.font.SysFont('segoeui,arial,dejavusans', size, bold=bold)
        return self.fonts[key]

    def render(self, value, size, color, bold=False):
        key = (str(value), size, color, bold)
        image = self.text_cache.get(key)
        if image is None:
            if len(self.text_cache) > 900:
                self.text_cache.clear()
            image = self.text_cache[key] = self.font(size, bold).render(str(value), True, color)
        return image

    def text(self, value, x, y, size=16, color=WHITE, bold=False, align='left', alpha=255, target=None):
        image = self.render(value, size, color, bold)
        if alpha < 255:
            image = image.copy()
            image.set_alpha(max(0, int(alpha)))
        if align == 'center':
            x -= image.get_width() / 2
        elif align == 'right':
            x -= image.get_width()
        (target or self.surface).blit(image, (round(x), round(y)))
        return image.get_width()

    def box(self, rect, fill=PANEL, border=None, radius=12, target=None):
        target = target or self.surface
        pygame.draw.rect(target, fill, rect, border_radius=radius)
        if border:
            pygame.draw.rect(target, border, rect, 1, border_radius=radius)

    def shade(self, alpha, rect=None):
        rect = pygame.Rect(rect or (0, 0, WIDTH, HEIGHT))
        veil = pygame.Surface(rect.size, pygame.SRCALPHA)
        veil.fill((2, 9, 18, int(clamp(alpha, 0, 255))))
        self.surface.blit(veil, rect)

    def button(self, label, rect, action, primary=False, key=None, danger=False):
        rect = pygame.Rect(rect)
        hot = rect.collidepoint(pygame.mouse.get_pos())
        slot = (action, rect.topleft)
        h = self.hover.get(slot, 0.0)
        h += ((1.0 if hot else 0.0) - h) * min(1, self.dt * 14)
        self.hover[slot] = h
        r = rect.move(0, round(-2 * h))
        pygame.draw.rect(self.surface, (3, 9, 16), rect.move(0, 3), border_radius=10)
        if primary:
            fill, ink, line = mix(CYAN, (168, 252, 246), h), BG, mix(CYAN, WHITE, h)
        else:
            fill, ink, line = mix(PANEL, (30, 58, 76), h), WHITE, mix(EDGE, RED if danger else CYAN, h)
        self.box(r, fill, line, 10)
        label_img = self.render(label, 16, ink, True)
        key_img = self.render(key, 11, mix(ink, fill, .45), True) if key else None
        width = label_img.get_width() + (key_img.get_width() + 12 if key_img else 0)
        x = r.centerx - width / 2
        self.surface.blit(label_img, (round(x), r.centery - label_img.get_height() // 2))
        if key_img:
            kx = x + label_img.get_width() + 12
            ky = r.centery - key_img.get_height() // 2
            pygame.draw.rect(self.surface, mix(ink, fill, .75), (kx - 5, ky, key_img.get_width() + 10,
                                                                    key_img.get_height()), 1, border_radius=4)
            self.surface.blit(key_img, (kx, ky))
        self.buttons.append((rect, action))

    def hit(self, pos):
        for rect, action in reversed(self.buttons):
            if rect.collidepoint(pos):
                return action
        return ''

    def glow(self, target, pos, radius, color, strength=.5):
        """Additive light: brightens what is underneath, like real light."""
        radius = max(2, int(radius) // 2 * 2)
        strength = round(strength * 8) / 8
        if strength <= 0:
            return
        key = (radius, color, strength)
        image = self.glows.get(key)
        if image is None:
            if len(self.glows) > 600:
                self.glows.clear()
            image = pygame.Surface((radius * 2, radius * 2))
            for r in range(radius, 0, -max(1, radius // 32)):
                k = strength * (1 - r / radius) ** 2
                pygame.draw.circle(image, tuple(min(255, int(c * k)) for c in color), (radius, radius), r)
            self.glows[key] = image
        target.blit(image, (pos[0] - radius, pos[1] - radius), special_flags=pygame.BLEND_RGB_ADD)

    def cut(self, dark, pos, radius, strength):
        """Remove darkness around a light source."""
        radius = max(4, int(radius) // 4 * 4)
        key = (radius, strength)
        mask = self.masks.get(key)
        if mask is None:
            mask = pygame.Surface((radius * 2, radius * 2), pygame.SRCALPHA)
            for r in range(radius, 0, -2):
                alpha = int(strength * (1 - r / radius) ** .7)
                pygame.draw.circle(mask, (0, 0, 0, alpha), (radius, radius), r)
            self.masks[key] = mask
        dark.blit(mask, (pos[0] - radius, pos[1] - radius), special_flags=pygame.BLEND_RGBA_SUB)

    def shadow(self, target, pos, w, h):
        key = (max(2, int(w)), max(2, int(h)))
        image = self.shadows.get(key)
        if image is None:
            image = self.shadows[key] = pygame.Surface(key, pygame.SRCALPHA)
            pygame.draw.ellipse(image, (0, 0, 0, 95), image.get_rect())
        target.blit(image, (pos[0] - key[0] / 2, pos[1] - key[1] / 2))

    def arc(self, target, color, c, radius, width, f0, f1):
        """Thick arc from the top, clockwise, between fractions f0 and f1."""
        if f1 - f0 <= .001:
            return
        steps = max(2, int(64 * (f1 - f0)))
        angles = [-math.pi / 2 + (f0 + (f1 - f0) * i / steps) * math.tau for i in range(steps + 1)]
        outer = [polar(c, a, radius) for a in angles]
        inner = [polar(c, a, radius - width) for a in reversed(angles)]
        pygame.draw.polygon(target, color, outer + inner)

    def star(self, target, pos, r, color, width=0):
        points = [polar(pos, -math.pi / 2 + k * math.pi / 5, r if k % 2 == 0 else r * .45) for k in range(10)]
        pygame.draw.polygon(target, color, points, width)

    def heart(self, target, pos, s, color):
        x, y = pos
        r = s * .27
        pygame.draw.circle(target, color, (x - r * .95, y - r * .3), r)
        pygame.draw.circle(target, color, (x + r * .95, y - r * .3), r)
        pygame.draw.polygon(target, color, [(x - r * 1.9, y), (x + r * 1.9, y), (x, y + r * 2.3)])

    def keycap(self, label, x, y, size=12, target=None):
        target = target or self.surface
        image = self.render(label, size, WHITE, True)
        w, h = max(image.get_width() + 14, 24), image.get_height() + 2
        rect = pygame.Rect(round(x), round(y), w, h)
        pygame.draw.rect(target, (4, 10, 18), rect.move(0, 2), border_radius=5)
        pygame.draw.rect(target, (30, 52, 68), rect, border_radius=5)
        pygame.draw.rect(target, (78, 110, 128), rect, 1, border_radius=5)
        target.blit(image, (rect.x + (w - image.get_width()) // 2, rect.y + 1))
        return w

    def turned(self, carry, angle):
        """The Kenney robot faces east, so a screen angle maps straight to rotation."""
        step = round(math.degrees(angle) / 4) % 90
        key = (carry, step)
        if key not in self.turns:
            self.turns[key] = pygame.transform.rotozoom(self.robot_carry if carry else self.robot, -step * 4, 1)
        return self.turns[key]

    # ----- static art -------------------------------------------------------
    def make_map(self, index):
        stage, style = STAGES[index], STYLES[index]
        rng = random.Random(41 + index * 17)
        w, h = COLS * TILE, ROWS * TILE
        result = pygame.Surface((w, h))
        floors = []
        for n in style['floor']:
            for k in (.86, .95, 1.04):
                tile = pygame.transform.smoothscale(self.png[n], (TILE, TILE))
                tile.fill(tuple(min(255, int(c * k)) for c in style['tint']), special_flags=pygame.BLEND_RGB_MULT)
                floors.append(tile)
        for y in range(ROWS):
            for x in range(COLS):
                result.blit(rng.choice(floors), (x * TILE, y * TILE))
        grid = pygame.Surface((w, h), pygame.SRCALPHA)
        for x in range(0, w, TILE):
            pygame.draw.line(grid, (0, 0, 0, 38), (x, 0), (x, h))
        for y in range(0, h, TILE):
            pygame.draw.line(grid, (0, 0, 0, 38), (0, y), (w, y))
        result.blit(grid, (0, 0))
        reserved = {START_CELL, stage.beacon, *stage.cores, *stage.pads, *stage.sparks}
        open_cells = [(x, y) for y in range(ROWS) for x in range(COLS)
                      if (x, y) not in stage.walls and (x, y) not in reserved]
        for cell in rng.sample(open_cells, 16):
            size = rng.randint(18, 30)
            decal = pygame.transform.rotate(pygame.transform.smoothscale(
                self.png[rng.choice(style['decor'])], (size, size)), rng.uniform(0, 360))
            decal.fill((150, 150, 150), special_flags=pygame.BLEND_RGB_MULT)
            decal.set_alpha(150)
            result.blit(decal, (cell[0] * TILE + rng.randint(4, 30), cell[1] * TILE + rng.randint(4, 30)))
        for pad in stage.pads:
            rect = pygame.Rect(0, 0, 54, 54)
            rect.center = center(pad)
            pygame.draw.rect(result, (12, 22, 28), rect, border_radius=12)
        shadows = pygame.Surface((w, h), pygame.SRCALPHA)
        for x, y in stage.walls:
            pygame.draw.rect(shadows, (0, 0, 0, 105), (x * TILE + 7, y * TILE + 10, TILE, TILE))
        result.blit(shadows, (0, 0))
        top = pygame.Surface((TILE, TILE))
        if index == 1:
            top.fill(style['top'])
        else:
            top.blit(pygame.transform.smoothscale(self.png[271], (TILE, TILE)), (0, 0))
            top.fill(style['top'], special_flags=pygame.BLEND_RGB_MULT)
        bush = pygame.transform.smoothscale(self.png[183], (64, 64))
        bush.fill((150, 182, 150), special_flags=pygame.BLEND_RGB_MULT)
        for cell in sorted(stage.walls, key=lambda c: (c[1], c[0])):
            self.draw_wall(result, index, cell, stage.walls, top, bush, rng)
        return result

    def draw_wall(self, surf, index, cell, walls, top, bush, rng):
        style = STYLES[index]
        x, y = cell
        solid = lambda c: c in walls or not (0 <= c[0] < COLS and 0 <= c[1] < ROWS)
        rect = pygame.Rect(x * TILE, y * TILE, TILE, TILE)
        face = 0 if solid((x, y + 1)) else 15
        top_rect = pygame.Rect(rect.x, rect.y, TILE, TILE - face)
        surf.blit(top, top_rect, (0, 0, TILE, TILE - face))
        if index == 2:
            inner = top_rect.inflate(-12, -12)
            pygame.draw.rect(surf, style['line'], inner, 1, border_radius=3)
            for corner in (inner.topleft, inner.topright, inner.bottomleft, inner.bottomright):
                pygame.draw.circle(surf, style['edge'], corner, 2)
        if face:
            front = pygame.Rect(rect.x, top_rect.bottom, TILE, face)
            pygame.draw.rect(surf, style['front'], front)
            if index == 0:
                for sx in range(rect.x + 14, rect.right, 14):
                    pygame.draw.line(surf, style['line'], (sx, front.y), (sx, front.bottom), 1)
            elif index == 1:
                pygame.draw.line(surf, (116, 88, 60), (front.x, front.y + 6), (front.right, front.y + 6), 1)
            else:
                surf.set_clip(front)
                for sx in range(front.x - 16, front.right + 16, 16):
                    pygame.draw.polygon(surf, (190, 150, 62), [(sx, front.bottom), (sx + 7, front.bottom),
                                                               (sx + 7 + face, front.y), (sx + face, front.y)])
                surf.set_clip(None)
            pygame.draw.line(surf, style['line'], front.topleft, (front.right - 1, front.y), 2)
            pygame.draw.line(surf, (0, 0, 0), (front.x, front.bottom - 1), (front.right - 1, front.bottom - 1), 2)
        if not solid((x, y - 1)):
            pygame.draw.line(surf, style['edge'], (rect.x, rect.y + 1), (rect.right - 1, rect.y + 1), 2)
        if not solid((x - 1, y)):
            pygame.draw.line(surf, style['edge'], (rect.x + 1, rect.y), (rect.x + 1, top_rect.bottom - 1), 1)
        if not solid((x + 1, y)):
            pygame.draw.line(surf, style['line'], (rect.right - 1, rect.y), (rect.right - 1, rect.bottom - 1), 2)
        if index == 1:
            jitter = rng.randint(-3, 3), rng.randint(-3, 3)
            surf.blit(bush, bush.get_rect(center=(top_rect.centerx + jitter[0], top_rect.centery + jitter[1])))
        elif index == 0 and rng.random() < .25:
            leaf = pygame.transform.rotate(pygame.transform.smoothscale(
                self.png[rng.choice((134, 210))], (28, 28)), rng.uniform(0, 360))
            leaf.fill((140, 170, 140), special_flags=pygame.BLEND_RGB_MULT)
            surf.blit(leaf, leaf.get_rect(center=(rect.x + rng.choice((6, 50)), rect.y + rng.randint(8, 40))))

    @staticmethod
    def make_vignette(size, color, strength):
        small = pygame.Surface((48, 33), pygame.SRCALPHA)
        for y in range(33):
            for x in range(48):
                d = math.hypot((x + .5) / 24 - 1, (y + .5) / 16.5 - 1) / 1.3
                alpha = int(strength * clamp((d - .42) / .58) ** 2)
                small.set_at((x, y), (*color, alpha))
        return pygame.transform.smoothscale(small, size)

    @staticmethod
    def make_menu_shade():
        shade = pygame.Surface((WIDTH, HEIGHT), pygame.SRCALPHA)
        for x in range(WIDTH):
            alpha = int(238 * clamp(1 - x / 820) ** 1.25)
            pygame.draw.line(shade, (3, 10, 18, alpha), (x, 0), (x, HEIGHT))
        return shade

    def make_title_glow(self):
        canvas = pygame.Surface((560, 260))
        for i, word in enumerate(('LIGHT', 'KEEPER')):
            canvas.blit(self.font(92, True).render(word, True, (150, 110, 50)), (30, 20 + i * 92))
        small = pygame.transform.smoothscale(canvas, (70, 32))
        return pygame.transform.smoothscale(small, (560, 260))

    # ----- effects ----------------------------------------------------------
    def burst(self, x, y, count, color, speed=(40, 180), life=(.35, .8), size=(1.5, 3.5),
              gravity=0, drag=3.0, kind='glow', target=None):
        target = self.particles if target is None else target
        for _ in range(count):
            angle, velocity = random.uniform(0, math.tau), random.uniform(*speed)
            target.append(Particle(x, y, math.cos(angle) * velocity, math.sin(angle) * velocity,
                                   random.uniform(*life), color, random.uniform(*size), drag, gravity,
                                   kind, random.uniform(-9, 9)))
        if len(target) > 700:
            del target[:len(target) - 700]

    def ring(self, x, y, r0, r1, life, color, width=2, delay=0.0):
        self.rings.append([x, y, r0, r1, -delay, life, color, width])

    def float_text(self, text, x, y, color, size=16):
        self.floaters.append([text, x, y, 0.0, 1.1, color, size])

    @staticmethod
    def socket_center(slot):
        return 1008 + slot * 90, 296

    def scene_changed(self, old, session):
        new = session.scene
        if new in ('intro', 'menu') and old is not None and old != 'help':
            self.fade = 1.0
        if new == 'intro':
            for bucket in (self.particles, self.confetti, self.rings, self.floaters, self.flyers):
                bucket.clear()
            self.shown_score, self.shown_battery = session.game.score, session.game.battery
            self.shake = self.flash = 0.0
        if new in ('clear', 'win', 'lose'):
            self.stars_heard = 0

    def effect(self, event, session):
        name, x, y = event
        g = session.game
        if name == 'core':
            self.burst(x, y, 30, GOLD, (60, 230), (.4, .9), (2, 4.5))
            self.ring(x, y, 10, 74, .5, GOLD, 3)
            self.float_text('+100', x, y - 26, GOLD, 20)
            slot = len(g.collected) - 1
            self.flyers.append([BOARD[0] + x, BOARD[1] + y, *self.socket_center(slot), 0.0, .7, slot])
            self.flash, self.flash_color = .35, GOLD
        elif name == 'spark':
            self.burst(x, y, 16, ICE, (40, 160), (.3, .6))
            self.ring(x, y, 6, 40, .35, CYAN, 2)
            self.float_text('+20% battery', x, y - 22, CYAN, 14)
        elif name == 'hit':
            self.shake = 12
            self.flash, self.flash_color = .7, RED
            self.burst(x, y, 24, (255, 150, 90), (80, 260), (.25, .6), (1.5, 3), drag=4)
            self.float_text('-1 HULL', x, y - 30, RED, 16)
            self.pops['hull'] = self.clock
        elif name == 'light':
            self.ring(x, y, 20, LIGHT_RADIUS, .35, GOLD, 3)
        elif name == 'freeze':
            self.burst(x, y, 12, ICE, (30, 120), (.3, .6), (1.5, 3))
            self.ring(x, y, 10, 36, .3, CYAN, 2)
        elif name == 'alert':
            self.ring(x, y, 12, 48, .4, ORANGE, 2)
            self.shake = max(self.shake, 3)
        elif name == 'charge':
            self.ring(x, y, 10, 54, .5, CYAN, 2)
        elif name == 'empty':
            self.float_text('NO POWER', x, y - 30, MUTED, 14)
        elif name == 'locked':
            self.float_text('LOCKED', x, y - 44, RED, 15)
            self.shake = max(self.shake, 4)
        elif name == 'win':
            self.flash, self.flash_color = 1.0, WARM
            for k in range(3):
                self.ring(x, y - 30, 10, 260, 1.1, GOLD, 4, k * .25)
            self.burst(x, y - 30, 70, GOLD, (80, 340), (.6, 1.4), (2, 5), drag=2)
        elif name == 'lose':
            self.shake = 16
            self.flash, self.flash_color = 1.0, RED
            self.burst(x, y, 40, (255, 140, 90), (60, 300), (.4, 1.0), (2, 4), drag=3)
        elif name == 'hurry':
            self.pops['time'] = self.clock

    def tick(self, dt, session, events=()):
        self.dt = dt
        g = session.game
        if session.scene != self.last_scene:
            self.scene_changed(self.last_scene, session)
            self.last_scene = session.scene
        for event in events:
            self.effect(event, session)
        self.fade = max(0.0, self.fade - dt * 2.6)
        if session.scene in ('pause', 'help'):
            return
        self.clock += dt
        self.shake = max(0.0, self.shake - dt * 34)
        self.flash = max(0.0, self.flash - dt * 2.2)
        self.light_age = self.light_age + dt if g.light else 0.0
        self.particles = [p for p in self.particles if p.update(dt)]
        self.confetti = [p for p in self.confetti if p.update(dt)]
        for ring in self.rings:
            ring[4] += dt
        self.rings = [r for r in self.rings if r[4] < r[5]]
        for floater in self.floaters:
            floater[3] += dt
        self.floaters = [f for f in self.floaters if f[3] < f[4]]
        for flyer in self.flyers:
            flyer[4] += dt
            if flyer[4] >= flyer[5]:
                self.pops[f'core{flyer[6]}'] = self.clock
        self.flyers = [f for f in self.flyers if f[4] < f[5]]
        if session.scene == 'play':
            self.step_timer -= dt
            if g.moving and self.step_timer <= 0:
                self.step_timer = .14
                back = polar(g.player, g.angle + math.pi, 12)
                self.burst(back[0], back[1] + 10, 2, (110, 124, 132), (8, 30), (.3, .5), (2, 3.5), kind='dust')
            if g.charging and g.battery < 99.5 and random.random() < dt * 30:
                pad = min(g.stage.pads, key=lambda p: distance(center(p), g.player))
                px, py = center(pad)
                self.particles.append(Particle(px + random.uniform(-20, 20), py + random.uniform(-10, 18), 0,
                                               random.uniform(-90, -50), random.uniform(.4, .7), CYAN,
                                               random.uniform(1.5, 2.8), 1.0, 0, 'glow'))
            if g.light and random.random() < dt * 22:
                p = polar(g.player, random.uniform(0, math.tau), random.uniform(20, LIGHT_RADIUS))
                self.particles.append(Particle(p[0], p[1], 0, -14, random.uniform(.5, 1), WARM, 1.6, 1, 0, 'glow'))
        if session.scene in ('clear', 'win') and random.random() < dt * 14:
            bx, by = center(g.stage.beacon)
            self.burst(bx, by - 34, 1, GOLD, (30, 110), (.6, 1.2), (1.5, 3), gravity=-30)
        if session.scene == 'win' and session.scene_time < 7 and random.random() < dt * 40:
            self.confetti.append(Particle(random.uniform(0, WIDTH), -10, random.uniform(-40, 40),
                                          random.uniform(60, 160), random.uniform(3, 5),
                                          random.choice((GOLD, CYAN, RED, GREEN, WHITE)),
                                          random.uniform(3, 6), .6, 90, 'confetti', random.uniform(-9, 9)))
        if session.scene == 'lose' and g.hp == 0 and random.random() < dt * 8:
            self.burst(g.player[0], g.player[1], 3, ORANGE, (40, 140), (.2, .5), (1, 2.5), drag=4)
        self.shown_score += (g.score - self.shown_score) * min(1, dt * 7)
        if abs(g.score - self.shown_score) < 1:
            self.shown_score = g.score
        self.shown_battery += (g.battery - self.shown_battery) * min(1, dt * 14)
        for mote in self.motes:
            mote[1] -= mote[2] * dt
            if mote[1] < -12:
                mote[0], mote[1] = random.uniform(0, WIDTH), HEIGHT + 12

    # ----- world ------------------------------------------------------------
    def cone_points(self, g, origin, heading, half, length, rays=12):
        return [polar(origin, a, g.ray(origin, a, length))
                for a in (heading - half + 2 * half * k / rays for k in range(rays + 1))]

    def world(self, session):
        g, b, t = session.game, self.board, self.clock
        stage = g.stage
        ready = len(g.collected) == 3
        beacon = center(stage.beacon)
        celebrate = min(1.0, session.scene_time / 1.6) if g.clear else 0.0
        light_r = 0.0
        if g.light:
            flicker = random.uniform(-7, 7) if g.battery < 25 else math.sin(t * 9) * 2
            light_r = LIGHT_RADIUS * ease_out(self.light_age / .18) + flicker
        b.blit(self.static_maps[g.level], (0, 0))
        # Darkness: a translucent night layer with soft holes cut by every light source.
        alpha = int(158 * (1 - celebrate * .85))
        if alpha > 0:
            d = self.dark
            d.fill((*STYLES[g.level]['dark'], alpha))
            self.cut(d, g.player, 124, 150)
            if light_r:
                self.cut(d, g.player, light_r + 44, 210)
            for pad in stage.pads:
                self.cut(d, center(pad), 96, 120)
            for i, core in enumerate(stage.cores):
                if i not in g.collected:
                    self.cut(d, center(core), 80, 110)
            for k in g.sparks:
                self.cut(d, center(stage.sparks[k]), 44, 90)
            self.cut(d, beacon, 150 if ready else 84, 150 if ready else 100)
            for drone in g.drones:
                self.cut(d, drone.pos, 60, 70)
            b.blit(d, (0, 0))
        pulse = .5 + .5 * math.sin(t * 3)
        for pad in stage.pads:
            self.glow(b, center(pad), 62 + 10 * pulse, CYAN, .45)
        for i, core in enumerate(stage.cores):
            if i not in g.collected:
                self.glow(b, center(core), 54 + 8 * math.sin(t * 3 + i * 2), GOLD, .6)
        for k in g.sparks:
            self.glow(b, center(stage.sparks[k]), 30, ICE, .5)
        if g.clear:
            self.glow(b, beacon, 140 + 120 * celebrate, WARM, .75)
        else:
            self.glow(b, beacon, 100 + 14 * pulse if ready else 54, GOLD if ready else CYAN, .6 if ready else .35)
        if light_r:
            self.glow(b, g.player, light_r + 34, AMBER, .62)
        else:
            self.glow(b, g.player, 46, CYAN, .2)
        for d in g.drones:
            color = CYAN if d.frozen else ORANGE if d.state == 'alert' else RED
            self.glow(b, d.pos, 44 + (10 if d.state == 'chase' else 0), color, .45)
        # Translucent layer: patrol hints, light field, vision cones, beacon beams.
        lay = self.layer
        lay.fill((0, 0, 0, 0))
        if g.clear:
            lamp = (beacon[0], beacon[1] - 33)
            for k in range(2):
                a = t * 1.5 + k * math.pi
                for spread, a0 in ((.11, 34), (.05, 60)):
                    pygame.draw.polygon(lay, (*WARM, int(a0 * celebrate)),
                                        [lamp, polar(lamp, a - spread, 1150), polar(lamp, a + spread, 1150)])
        if session.show_routes and not g.clear:
            self.routes(lay, g, t)
        if light_r:
            pygame.draw.circle(lay, (255, 186, 96, 16), g.player, light_r)
        for drone in g.drones:
            self.vision(lay, g, drone)
        if light_r:
            self.beam(lay, g, light_r)
            for k in range(18):
                a0 = t * .9 + k * math.tau / 18
                rect = pygame.Rect(0, 0, light_r * 2, light_r * 2)
                rect.center = g.player
                pygame.draw.arc(lay, (*GOLD, 170), rect, a0, a0 + .2, 2)
        if ready and not g.clear:
            for k in range(3):
                phase = (t * .7 + k / 3) % 1
                pygame.draw.circle(lay, (*GOLD, int(150 * (1 - phase))), beacon, 26 + phase * 70, 2)
        b.blit(lay, (0, 0))
        # Objects, back to front.
        for pad in stage.pads:
            self.draw_pad(b, center(pad), g.charging and distance(center(pad), g.player) < 28, t)
        for k in sorted(g.sparks):
            self.draw_spark(b, center(stage.sparks[k]), k, t)
        for i, core in enumerate(stage.cores):
            if i not in g.collected:
                self.draw_core(b, center(core), i, t)
        self.draw_beacon(b, beacon, len(g.collected) - len(self.flyers), ready, g.clear, t)
        for i, drone in enumerate(g.drones):
            self.draw_drone(b, drone, i, t)
        if g.charging and g.battery < 99.5:
            pad = min(stage.pads, key=lambda p: distance(center(p), g.player))
            self.bolt(b, center(pad), g.player)
        self.draw_player(b, g, t)
        if light_r or (g.charging and g.battery < 99.5):
            self.battery_ring(b, g)
        if session.show_routes and session.scene == 'play':
            self.pointer(b, g, t)
        self.draw_particles(b)
        if self.rings:
            lay.fill((0, 0, 0, 0))
            for x, y, r0, r1, age, life, color, width in self.rings:
                if age >= 0:
                    k = age / life
                    pygame.draw.circle(lay, (*color, int(230 * (1 - k))), (x, y), r0 + (r1 - r0) * ease_out(k), width)
            b.blit(lay, (0, 0))
        b.blit(self.vignette, (0, 0))
        if g.remaining < 15 and session.scene == 'play':
            self.red_vignette.set_alpha(int(50 + 70 * max(0, math.sin(t * 6))))
            b.blit(self.red_vignette, (0, 0))
        if self.flash > 0:
            if self.flash_color == RED:
                self.red_vignette.set_alpha(int(255 * min(1, self.flash)))
                b.blit(self.red_vignette, (0, 0))
            else:
                k = min(1, self.flash) * .35
                b.fill(tuple(int(c * k) for c in self.flash_color), special_flags=pygame.BLEND_RGB_ADD)
        ox = random.uniform(-self.shake, self.shake) if self.shake else 0
        oy = random.uniform(-self.shake, self.shake) if self.shake else 0
        self.surface.set_clip(pygame.Rect(BOARD))
        self.surface.blit(b, (BOARD[0] + ox, BOARD[1] + oy))
        self.surface.set_clip(None)
        self.labels(session)

    def routes(self, lay, g, t):
        for d in g.drones:
            for i, a in enumerate(d.route):
                b = d.route[(i + 1) % len(d.route)]
                length = distance(a, b)
                offset = (t * 26) % 16
                s = offset
                while s < length:
                    k0, k1 = s / length, min(1, (s + 7) / length)
                    pygame.draw.line(lay, (255, 120, 128, 70), (a[0] + (b[0] - a[0]) * k0, a[1] + (b[1] - a[1]) * k0),
                                     (a[0] + (b[0] - a[0]) * k1, a[1] + (b[1] - a[1]) * k1), 2)
                    s += 16
                pygame.draw.circle(lay, (255, 120, 128, 80), a, 3)

    def vision(self, lay, g, d):
        if d.frozen:
            return
        if d.state == 'return':
            color, alpha = (255, 120, 130), 16
        elif d.state == 'alert':
            color, alpha = ORANGE, 44
        elif d.state == 'chase':
            color, alpha = RED, 50
        else:
            color, alpha = (255, 96, 110), 22 + int(46 * min(1, d.suspicion / SPOT_TIME))
        o = d.pos
        points = self.cone_points(g, o, d.heading, VISION_HALF, VISION_RANGE)
        for k, boost in ((1, 1), (.66, 1.5), (.36, 2.1)):
            pygame.draw.polygon(lay, (*color, min(255, int(alpha * boost))),
                                [o] + [(o[0] + (p[0] - o[0]) * k, o[1] + (p[1] - o[1]) * k) for p in points])
        pygame.draw.lines(lay, (*color, min(255, alpha * 3)), False, [o] + points + [o], 1)

    def beam(self, lay, g, length):
        o = g.player
        points = self.cone_points(g, o, g.facing, math.radians(26), length)
        for k, alpha in ((1, 30), (.68, 44), (.38, 60)):
            pygame.draw.polygon(lay, (255, 196, 104, alpha),
                                [o] + [(o[0] + (p[0] - o[0]) * k, o[1] + (p[1] - o[1]) * k) for p in points])

    def draw_pad(self, b, p, active, t):
        x, y = p
        rect = pygame.Rect(0, 0, 48, 48)
        rect.center = (round(x), round(y))
        pygame.draw.rect(b, (12, 38, 48), rect, border_radius=10)
        pygame.draw.rect(b, CYAN if active else (60, 150, 160), rect, 2, border_radius=10)
        for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            cx, cy = x + sx * 19, y + sy * 19
            pygame.draw.line(b, GOLD, (cx, cy), (cx - sx * 6, cy), 2)
            pygame.draw.line(b, GOLD, (cx, cy), (cx, cy - sy * 6), 2)
        spin = t * (5 if active else 1.4)
        ring = pygame.Rect(0, 0, 32, 32)
        ring.center = rect.center
        for k in range(6):
            a = spin + k * math.tau / 6
            pygame.draw.arc(b, CYAN, ring, a, a + .55, 2)
        bolt = [(x + 3, y - 11), (x - 6, y + 2), (x - 1, y + 2), (x - 3, y + 11), (x + 6, y - 2), (x + 1, y - 2)]
        pygame.draw.polygon(b, WHITE if active else (200, 250, 250), bolt)

    def draw_spark(self, b, p, k, t):
        x, y = p[0], p[1] + math.sin(t * 4 + k) * 2.5
        r = 5 + math.sin(t * 7 + k * 2) * 1.2
        for a in (t * 2 + k, t * 2 + k + math.pi / 2):
            pygame.draw.line(b, (120, 220, 230), polar((x, y), a, 10), polar((x, y), a + math.pi, 10), 1)
        pygame.draw.circle(b, (60, 170, 190), (x, y), r + 4, 1)
        pygame.draw.circle(b, ICE, (x, y), r)
        pygame.draw.circle(b, WHITE, (x, y), max(1, r - 3))

    def draw_core(self, b, p, i, t, scale=1.0, bob=True):
        x, y = p[0], p[1] + (math.sin(t * 3 + i * 2) * 3 * scale if bob else 0)
        if bob:
            self.shadow(b, (p[0], p[1] + 18 * scale), 22 * scale, 7 * scale)
        spin = math.cos(t * 2.4 + i * 1.3)
        w, h = (3 + 9 * abs(spin)) * scale, 15 * scale
        top, right, bottom, left = (x, y - h), (x + w, y), (x, y + h), (x - w, y)
        for k in range(2):
            a = t * 2.2 + i + k * math.pi
            if math.sin(a) < 0:
                pygame.draw.circle(b, (255, 236, 190), (x + math.cos(a) * 19 * scale, y + math.sin(a) * 7 * scale), 2)
        pygame.draw.polygon(b, GOLD, [top, right, bottom, left])
        pygame.draw.polygon(b, (255, 236, 176) if spin > 0 else (214, 140, 52), [top, bottom, left])
        pygame.draw.polygon(b, (255, 250, 228), [top, right, bottom, left], 1)
        for k in range(2):
            a = t * 2.2 + i + k * math.pi
            if math.sin(a) >= 0:
                pygame.draw.circle(b, WHITE, (x + math.cos(a) * 19 * scale, y + math.sin(a) * 7 * scale), 2)

    def draw_beacon(self, b, p, cores, ready, restored, t):
        x, y = p
        octagon = [polar(p, k * math.pi / 4 + math.pi / 8, 27) for k in range(8)]
        pygame.draw.polygon(b, (18, 32, 44), octagon)
        pygame.draw.polygon(b, GOLD if ready else (74, 104, 120), octagon, 2)
        for k in range(3):
            sp = polar(p, math.pi / 2 + (k - 1) * .8, 18)
            diamond = [(sp[0], sp[1] - 6), (sp[0] + 4, sp[1]), (sp[0], sp[1] + 6), (sp[0] - 4, sp[1])]
            pygame.draw.polygon(b, GOLD if k < cores else (40, 58, 70), diamond)
            if k >= cores:
                pygame.draw.polygon(b, (90, 116, 130), diamond, 1)
        tower = pygame.Rect(0, 0, 16, 30)
        tower.midbottom = (round(x), round(y - 2))
        pygame.draw.rect(b, (52, 72, 88), tower, border_radius=4)
        pygame.draw.rect(b, GOLD if ready else (112, 142, 154), tower, 2, border_radius=4)
        pygame.draw.line(b, (30, 44, 56), (tower.x + 3, tower.centery), (tower.right - 4, tower.centery), 2)
        lamp = (x, y - 33)
        color = WHITE if restored else mix(GOLD, WHITE, .5 + .5 * math.sin(t * 6)) if ready else (80, 170, 176)
        pygame.draw.circle(b, (20, 30, 40), lamp, 10)
        pygame.draw.circle(b, color, lamp, 7)
        spin = t * (3 if ready else 1)
        halo = pygame.Rect(0, 0, 30, 12)
        halo.center = (round(lamp[0]), round(lamp[1]))
        pygame.draw.arc(b, GOLD if ready else (90, 130, 140), halo, spin, spin + 2.4, 2)

    def draw_drone(self, b, d, i, t):
        x, y = d.pos
        frozen = d.frozen
        hover = 0 if frozen else math.sin(t * 3.2 + i * 1.7) * 2.2
        self.shadow(b, (x, y + 15), 34 - hover, 12)
        c = (x, y - 3 + hover)
        color = CYAN if frozen else ORANGE if d.state == 'alert' else RED
        h = d.heading
        for k in range(4):
            a = h + math.pi / 4 + k * math.pi / 2
            end = polar(c, a, 19)
            pygame.draw.line(b, (58, 74, 88), c, end, 4)
            pygame.draw.circle(b, (22, 34, 46), end, 9)
            if frozen:
                pygame.draw.circle(b, ICE, end, 9, 1)
                pygame.draw.line(b, (150, 220, 235), polar(end, a + 1, 7), polar(end, a + 1 + math.pi, 7), 2)
            else:
                pygame.draw.circle(b, (74, 90, 104), end, 9, 1)
                spin = t * (34 if d.state == 'chase' else 26) + k * 1.3
                pygame.draw.line(b, (196, 210, 218), polar(end, spin, 8), polar(end, spin + math.pi, 8), 2)
        pygame.draw.circle(b, (12, 24, 36), c, 15)
        pygame.draw.circle(b, color, c, 15, 2)
        pygame.draw.circle(b, (34, 50, 66), c, 10)
        eye = polar(c, h, 5)
        pygame.draw.circle(b, (120, 170, 180) if frozen else color, eye, 5)
        pygame.draw.circle(b, WHITE, polar(eye, h - 1.2, 2), 2)
        if frozen:
            shell = [polar(c, k * math.pi / 3 + t * .2, 26) for k in range(6)]
            pygame.draw.polygon(b, ICE, shell, 1)
            for point in shell:
                pygame.draw.line(b, (150, 230, 245), point, polar(point, math.atan2(c[1] - point[1], c[0] - point[0]), 5), 2)
        elif d.state in ('alert', 'chase'):
            size = 10 + (3 * math.sin(t * 14) if d.state == 'alert' else 0)
            pygame.draw.circle(b, color, (x, c[1] - 32), size)
            self.text('!', x, c[1] - 32 - 11, 17, BG, True, 'center', target=b)
        elif d.suspicion > 0:
            pygame.draw.circle(b, GOLD, (x, c[1] - 30), 8)
            self.text('?', x, c[1] - 30 - 9, 13, BG, True, 'center', target=b)

    def draw_player(self, b, g, t):
        x, y = g.player
        self.shadow(b, (x, y + 12), 34, 13)
        bob = math.sin(g.walk_time * 18) * 1.7 if g.moving else math.sin(t * 2.2) * .7
        if g.damage_timer > 0 and not g.lost:
            pygame.draw.circle(b, mix(CYAN, BG, .35), (x, y + bob), 27, 1)
        image = self.turned(bool(g.collected), g.facing)
        hurt_recently = self.clock - self.pops.get('hull', -9) < 1.35 and g.damage_timer > 0
        if hurt_recently and int(t * 14) % 2:
            image.set_alpha(110)
        b.blit(image, image.get_rect(center=(round(x), round(y + bob))))
        image.set_alpha(255)
        lamp = polar((x, y + bob), g.facing, 13)
        pygame.draw.circle(b, (255, 238, 196) if g.light else (150, 240, 240), lamp, 3)

    def battery_ring(self, b, g):
        color = CYAN if g.charging else RED if g.battery < 25 else GOLD
        self.arc(b, (34, 52, 64), g.player, 33, 4, 0, 1)
        self.arc(b, color, g.player, 33, 4, 0, g.battery / 100)

    def bolt(self, b, start, end):
        points = [start]
        for k in range(1, 6):
            f = k / 6
            points.append((start[0] + (end[0] - start[0]) * f + random.uniform(-7, 7),
                           start[1] + (end[1] - start[1]) * f + random.uniform(-7, 7)))
        points.append(end)
        pygame.draw.lines(b, CYAN, False, points, 3)
        pygame.draw.lines(b, WHITE, False, points, 1)

    def pointer(self, b, g, t):
        if len(g.collected) == 3:
            target, color = center(g.stage.beacon), GOLD
        else:
            options = [center(core) for i, core in enumerate(g.stage.cores) if i not in g.collected]
            target, color = min(options, key=lambda p: distance(p, g.player)), GOLD
        if distance(target, g.player) < 95:
            return
        a = math.atan2(target[1] - g.player[1], target[0] - g.player[0])
        r = 46 + 3 * math.sin(t * 5)
        tip = polar(g.player, a, r + 10)
        pygame.draw.polygon(b, color, [tip, polar(g.player, a + .2, r - 1), polar(g.player, a - .2, r - 1)])
        pygame.draw.polygon(b, WHITE, [tip, polar(g.player, a + .2, r - 1), polar(g.player, a - .2, r - 1)], 1)

    def draw_particles(self, b):
        for p in self.particles:
            k = 1 - p.age / p.life
            if p.kind == 'dust':
                self.glow(b, (p.x, p.y), p.size * 2.4, p.color, .5 * k)
            else:
                r = p.size * (.45 + .55 * k)
                self.glow(b, (p.x, p.y), r * 3.4, p.color, .75 * k)
                pygame.draw.circle(b, mix(p.color, WHITE, .45 * k), (p.x, p.y), max(1, r))

    def labels(self, session):
        g, t = session.game, self.clock
        ox, oy = BOARD[:2]
        for pad in g.stage.pads:
            p = center(pad)
            self.text('CHARGE', ox + p[0], oy + p[1] + 26, 9, CYAN, True, 'center')
        p = center(g.stage.beacon)
        bx, by = ox + p[0], oy + p[1]
        ready = len(g.collected) == 3
        near = distance(g.player, p) <= USE_RANGE
        if not g.clear:
            if ready and near and session.scene == 'play':
                lift = abs(math.sin(t * 5)) * 5
                rect = pygame.Rect(0, 0, 112, 32)
                rect.center = (round(bx), round(by - 70 - lift))
                self.box(rect, (12, 26, 38), GOLD, 9)
                pygame.draw.polygon(self.surface, GOLD, [(bx - 6, rect.bottom), (bx + 6, rect.bottom), (bx, rect.bottom + 7)])
                w = self.keycap('E', rect.x + 10, rect.y + 6, 12)
                self.text('Activate', rect.x + 18 + w, rect.y + 5, 14, GOLD, True)
            else:
                label = 'BEACON READY' if ready else f'BEACON  {len(g.collected)}/3'
                self.text(label, bx, by + 28, 10, GOLD if ready else MUTED, True, 'center')
        if g.level == 0 and session.scene == 'play' and not g.light and g.battery > 15:
            near_drone = min((distance(d.pos, g.player) for d in g.drones if not d.frozen), default=999)
            if near_drone < 170:
                px, py = ox + g.player[0], oy + g.player[1] - 56
                w = self.keycap('SPACE', px - 52, py, 11)
                self.text('hold', px - 46 + w, py + 1, 12, GOLD, True)
        for text, x, y, age, life, color, size in self.floaters:
            k = age / life
            self.text(text, ox + x, oy + y - 34 * ease_out(k), size, color, True, 'center',
                      alpha=255 * min(1, (1 - k) * 2.2))
        if g.toast_time > 0 and session.scene == 'play':
            image = self.render(g.toast, 14, GOLD, True)
            w = image.get_width() + 46
            card = pygame.Surface((w, 32), pygame.SRCALPHA)
            pygame.draw.rect(card, (9, 24, 36, 235), card.get_rect(), border_radius=16)
            pygame.draw.rect(card, (*EDGE, 255), card.get_rect(), 1, border_radius=16)
            pygame.draw.circle(card, GOLD, (17, 16), 4)
            card.blit(image, (30, 16 - image.get_height() // 2))
            card.set_alpha(int(255 * min(1, g.toast_time / .35)))
            self.surface.blit(card, (ox + BOARD[2] / 2 - w / 2, oy + 12))

    # ----- chrome -----------------------------------------------------------
    def top_bar(self, session, audio):
        g, t = session.game, self.clock
        self.glow(self.surface, (46, 56), 30, GOLD, .5)
        pygame.draw.rect(self.surface, (52, 72, 88), (41, 52, 10, 20), border_radius=3)
        pygame.draw.circle(self.surface, mix(GOLD, WHITE, .5 + .5 * math.sin(t * 3)), (46, 48), 6)
        self.text('LIGHTKEEPER', 68, 26, 28, WHITE, True)
        self.text('THE LAST BEACON', 70, 68, 11, CYAN, True)
        xs = (440, 600, 760)
        for i in range(len(STAGES) - 1):
            done = i < g.level or (i == g.level and g.clear)
            pygame.draw.line(self.surface, GOLD if done else EDGE, (xs[i] + 12, 50), (xs[i + 1] - 12, 50), 2)
        for i, stage in enumerate(STAGES):
            done = i < g.level or (i == g.level and g.clear)
            current = i == g.level and not g.clear
            if done:
                pygame.draw.circle(self.surface, GOLD, (xs[i], 50), 9)
                pygame.draw.lines(self.surface, BG, False, [(xs[i] - 4, 50), (xs[i] - 1, 54), (xs[i] + 5, 46)], 2)
            elif current:
                pygame.draw.circle(self.surface, CYAN, (xs[i], 50), 13 + 2 * math.sin(t * 4), 1)
                pygame.draw.circle(self.surface, CYAN, (xs[i], 50), 7)
            else:
                pygame.draw.circle(self.surface, EDGE, (xs[i], 50), 8, 2)
            self.text(stage.name, xs[i], 66, 11, WHITE if current else GOLD if done else FAINT, current, 'center')
        labels = (('Pause', 'pause', 'P'), ('Help', 'help', 'H'),
                  ('Muted' if session.muted else 'Sound', 'mute', 'M'),
                  ('Hints' if session.show_routes else 'Hints', 'routes', 'T'))
        for i, (label, action, key) in enumerate(labels):
            rect = (961 + i * 73, 38, 68, 38)
            self.button(label, rect, action)
            if action == 'routes' and not session.show_routes or action == 'mute' and session.muted:
                pygame.draw.line(self.surface, RED, (rect[0] + 12, rect[1] + 30), (rect[0] + 56, rect[1] + 8), 2)
            self.text(key, rect[0] + rect[2] - 9, rect[1] + 2, 9, FAINT, True, 'right')

    def board_frame(self):
        self.box((28, 128, 904, 624), (10, 22, 33), EDGE, 14)

    def divider(self, y):
        pygame.draw.line(self.surface, (28, 50, 64), (970, y), (1226, y))

    def hud(self, session):
        g, t, s = session.game, self.clock, self.surface
        self.box((948, 128, 300, 624), PANEL, EDGE, 16)
        L, R = 970, 1226
        self.text(f'STAGE {g.level + 1} OF {len(STAGES)}', L, 148, 12, CYAN, True)
        for i in range(len(STAGES)):
            cx = R - 6 - (len(STAGES) - 1 - i) * 18
            if i <= g.level:
                pygame.draw.circle(s, GOLD if i < g.level else CYAN, (cx, 156), 5)
            else:
                pygame.draw.circle(s, EDGE, (cx, 156), 5, 1)
        self.text(g.stage.name, L, 168, 22, WHITE, True)
        self.text(g.stage.subtitle, L, 202, 13, MUTED)
        self.divider(234)
        arrived = len(g.collected) - len(self.flyers)
        self.text('CORES', L, 246, 11, MUTED, True)
        self.text(f'{len(g.collected)} / 3', R, 243, 15, GOLD if g.collected else MUTED, True, 'right')
        for i in range(3):
            rect = pygame.Rect(L + i * 90, 270, 76, 52)
            have = i < arrived
            self.box(rect, (9, 22, 33), GOLD if have else (30, 52, 66), 10)
            cx, cy = rect.center
            if have:
                pop = ease_back((t - self.pops.get(f'core{i}', -9)) / .35)
                self.glow(s, (cx, cy), 34, GOLD, .45)
                self.draw_core(s, (cx, cy), i, t, .85 * (pop if pop > 0 else 1), bob=False)
            else:
                pygame.draw.polygon(s, (44, 70, 86), [(cx, cy - 12), (cx + 8, cy), (cx, cy + 12), (cx - 8, cy)], 2)
        if g.clear:
            goal, color = 'Beacon restored!', GOLD
        elif len(g.collected) == 3:
            goal, color = 'Return to the beacon and press E', mix(GOLD, WHITE, .5 + .5 * math.sin(t * 5))
        else:
            goal, color = f'Find {3 - len(g.collected)} more gold core{"s" if len(g.collected) < 2 else ""}', MUTED
        self.text(goal, L, 330, 13, color, True)
        self.divider(358)
        self.text('HULL', L, 370, 11, MUTED, True)
        self.text('SCORE', R, 370, 11, MUTED, True, 'right')
        jolt = max(0, 1 - (t - self.pops.get('hull', -9)) / .45)
        for i in range(3):
            dx = math.sin(t * 60 + i) * 4 * jolt
            if i < g.hp:
                self.heart(s, (L + 14 + i * 36 + dx, 402), 30, (255, 96, 112))
                pygame.draw.circle(s, (255, 190, 196), (L + 9 + i * 36 + dx, 396), 3)
            else:
                self.heart(s, (L + 14 + i * 36 + dx, 402), 30, (40, 60, 74))
        self.text(f'{int(round(self.shown_score)):,}', R, 386, 27, GOLD, True, 'right')
        self.divider(438)
        battery = self.shown_battery
        low = g.battery < 25
        self.text('BATTERY', L, 450, 11, MUTED, True)
        self.text(f'{g.battery / DRAIN:.1f} s of light', R, 447, 14, RED if low else GOLD, True, 'right')
        color = CYAN if g.charging else (RED if int(t * 4) % 2 else (150, 60, 70)) if low else GOLD
        for k in range(4):
            seg = pygame.Rect(L + k * 65, 474, 61, 20)
            pygame.draw.rect(s, (24, 42, 54), seg, border_radius=5)
            fill = clamp((battery - k * 25) / 25)
            if fill > 0:
                part = seg.copy()
                part.width = max(4, round(seg.width * fill))
                pygame.draw.rect(s, mix(color, WHITE, .25) if g.light else color, part, border_radius=5)
                if g.light or g.charging:
                    shine = int((t * 140 + k * 30) % 90) - 15
                    if 0 < shine < part.width - 4:
                        pygame.draw.line(s, WHITE, (part.x + shine, part.y + 3), (part.x + shine, part.bottom - 4), 2)
        if g.charging:
            status, color = 'Charging... stay on the pad', CYAN
        elif g.light:
            status, color = 'Light on: drones in the ring freeze', GOLD
        elif g.battery <= 0:
            status, color = 'Empty! Find a blue pad or a spark', RED
        else:
            status, color = 'Hold SPACE to shine your light', MUTED
        self.text(status, L, 502, 13, color)
        self.divider(532)
        cx, cy = L + 42, 594
        frac = g.remaining / STAGE_TIME
        hurry = g.remaining < 15
        ring_color = RED if hurry else GOLD if g.remaining < 30 else CYAN
        self.arc(s, (24, 42, 54), (cx, cy), 42, 8, 0, 1)
        self.arc(s, ring_color, (cx, cy), 42, 8, 1 - frac, 1)
        beat = 1 + (.08 * max(0, math.sin(t * 6)) if hurry and not g.clear else 0)
        number = self.render(f'{math.ceil(g.remaining)}', 30, RED if hurry else WHITE, True)
        if beat != 1:
            number = pygame.transform.rotozoom(number, 0, beat)
        s.blit(number, number.get_rect(center=(cx, cy - 2)))
        self.text('sec', cx, cy + 16, 10, MUTED, True, 'center')
        self.text('TIME LEFT', L + 100, 556, 11, MUTED, True)
        if g.clear:
            note, color = 'Stage complete', GOLD
        elif hurry:
            note, color = 'Hurry to the beacon!', RED
        elif g.remaining >= g.stage.par:
            note, color = 'Star time still possible', GREEN
        else:
            note, color = 'Star time missed', MUTED
        self.text(note, L + 100, 576, 13, color, True)
        self.text(f'Finish with {g.stage.par}s or more', L + 100, 598, 12, MUTED)
        self.text('left for a star', L + 100, 614, 12, MUTED)
        self.divider(648)
        self.text('STAR GOALS', L, 658, 11, MUTED, True)
        goals = ((g.clear, not g.clear, 'Restore the beacon'),
                 (g.damage_taken == 0, g.damage_taken == 0, 'Take no hull damage'),
                 (g.remaining >= g.stage.par, g.remaining >= g.stage.par, f'Finish with {g.stage.par}s left'))
        for k, (earned, possible, label) in enumerate(goals):
            y = 690 + k * 21
            if earned and g.clear or (earned and k > 0):
                self.star(s, (L + 8, y), 8, GOLD)
            else:
                self.star(s, (L + 8, y), 8, (60, 84, 100) if possible else (90, 60, 70), 1)
            self.text(label, L + 24, y - 9, 13, WHITE if possible or earned else FAINT)

    def bottom_bar(self):
        x = 32
        for key, label in (('WASD', 'Move'), ('SPACE', 'Light'), ('E', 'Beacon'), ('P', 'Pause'),
                           ('R', 'Retry'), ('T', 'Hints'), ('H', 'Help')):
            x += self.keycap(key, x, 770, 11) + 7
            x += self.text(label, x, 770, 12, MUTED) + 20
        self.text('Made by Shirsha Mitra', 1248, 771, 12, FAINT, False, 'right')

    def draw_flyers(self):
        for sx, sy, ex, ey, age, life, slot in self.flyers:
            k = clamp(age / life)
            k = k * k * (3 - 2 * k)
            x, y = sx + (ex - sx) * k, sy + (ey - sy) * k - math.sin(math.pi * k) * 110
            self.glow(self.surface, (x, y), 30, GOLD, .7)
            self.draw_core(self.surface, (x, y), slot, self.clock, .9, bob=False)

    # ----- overlays ---------------------------------------------------------
    def card(self, w, h, appear, cy=None):
        a = ease_out(appear)
        rect = pygame.Rect(0, 0, w, h)
        rect.center = (WIDTH // 2, (cy or HEIGHT // 2) + round((1 - a) * 34))
        pygame.draw.rect(self.surface, (2, 7, 13), rect.move(0, 8), border_radius=22)
        self.box(rect, PANEL, EDGE, 20)
        return rect

    def intro(self, session):
        g, st = session.game, session.scene_time
        a = ease_out(st / .45)
        self.shade(130 * a, BOARD)
        rect = pygame.Rect(0, 0, 580, 284)
        rect.center = (BOARD[0] + BOARD[2] // 2, BOARD[1] + BOARD[3] // 2 + round((1 - a) * 30))
        pygame.draw.rect(self.surface, (2, 7, 13), rect.move(0, 8), border_radius=22)
        self.box(rect, PANEL, EDGE, 20)
        cx = rect.centerx
        self.text(f'STAGE {g.level + 1} OF {len(STAGES)}', cx, rect.y + 24, 13, CYAN, True, 'center')
        self.text(g.stage.name, cx, rect.y + 44, 40, WHITE, True, 'center')
        self.text(g.stage.subtitle, cx, rect.y + 100, 16, MUTED, False, 'center')
        x = cx - 237
        for icon, label in (('core', '3 gold cores'), ('time', f'{int(STAGE_TIME)} seconds'), ('heart', '3 hull points')):
            chip = pygame.Rect(x, rect.y + 136, 150, 40)
            self.box(chip, (9, 22, 33), (30, 52, 66), 10)
            if icon == 'core':
                self.draw_core(self.surface, (chip.x + 22, chip.centery), 0, self.clock, .7, bob=False)
            elif icon == 'time':
                pygame.draw.circle(self.surface, CYAN, (chip.x + 22, chip.centery), 10, 2)
                pygame.draw.line(self.surface, CYAN, (chip.x + 22, chip.centery), (chip.x + 22, chip.centery - 6), 2)
                pygame.draw.line(self.surface, CYAN, (chip.x + 22, chip.centery), (chip.x + 27, chip.centery), 2)
            else:
                self.heart(self.surface, (chip.x + 22, chip.centery + 1), 24, (255, 96, 112))
            self.text(label, chip.x + 42, chip.y + 10, 14, WHITE, True)
            x += 162
        self.text('TIP  ' + g.stage.tip, cx, rect.y + 196, 14, GOLD, True, 'center')
        blink = 150 + 105 * math.sin(self.clock * 5)
        self.text('Press ENTER or start moving to begin', cx, rect.y + 228, 13, MUTED, False, 'center', alpha=blink)
        bar = pygame.Rect(rect.x + 40, rect.bottom - 22, rect.width - 80, 4)
        pygame.draw.rect(self.surface, (24, 42, 54), bar, border_radius=2)
        bar.width = round(bar.width * clamp(st / INTRO_TIME))
        pygame.draw.rect(self.surface, CYAN, bar, border_radius=2)

    def pause(self, session):
        self.buttons.clear()
        self.shade(190)
        rect = self.card(460, 444, session.scene_time / .3)
        x, cx = rect.x + 40, rect.centerx
        self.text('PAUSED', cx, rect.y + 26, 12, CYAN, True, 'center')
        self.text('Take a breath.', cx, rect.y + 46, 30, WHITE, True, 'center')
        self.text('Timer, drones and battery are frozen.', cx, rect.y + 92, 14, MUTED, False, 'center')
        self.button('Resume', (x, rect.y + 134, 380, 50), 'resume', True, 'P')
        self.button('Retry stage', (x, rect.y + 196, 380, 44), 'retry', key='R')
        self.button('How to play', (x, rect.y + 250, 380, 44), 'help', key='H')
        self.button('Main menu', (x, rect.y + 304, 380, 44), 'menu', key='ESC', danger=True)
        self.button('Sound: Off' if session.muted else 'Sound: On', (x, rect.y + 372, 185, 42), 'mute', key='M')
        self.button('Hints: On' if session.show_routes else 'Hints: Off', (x + 195, rect.y + 372, 185, 42),
                    'routes', key='T')

    def icon(self, kind, pos):
        s, t = self.surface, self.clock
        if kind == 'core':
            self.glow(s, pos, 30, GOLD, .5)
            self.draw_core(s, pos, 0, t, 1, bob=False)
        elif kind == 'pad':
            self.draw_pad(s, pos, False, t)
        elif kind == 'spark':
            self.glow(s, pos, 24, ICE, .5)
            self.draw_spark(s, pos, 0, t)
        elif kind == 'heart':
            self.heart(s, pos, 32, (255, 96, 112))
        else:
            art = pygame.Surface((100, 100), pygame.SRCALPHA)
            if kind == 'beacon':
                self.draw_beacon(art, (50, 64), 3, True, False, t)
                scale = .68
            else:
                drone = Drone(((36, 54), (37, 54)), 0)
                drone.frozen = kind == 'frozen'
                if not drone.frozen:
                    cone = [drone.pos] + [polar(drone.pos, a, 60) for a in (-.5, -.25, 0, .25, .5)]
                    pygame.draw.polygon(art, (150, 50, 64, 200), cone)
                self.draw_drone(art, drone, 0, t)
                scale = .58 if kind == 'drone' else .66
            size = round(100 * scale)
            art = pygame.transform.smoothscale(art, (size, size))
            s.blit(art, art.get_rect(center=pos))

    def help(self, session):
        self.buttons.clear()
        self.shade(205)
        rect = self.card(990, 650, session.scene_time / .3, 412)
        x = rect.x + 40
        self.text('FIELD GUIDE', x, rect.y + 26, 12, CYAN, True)
        self.text('How to restore a beacon', x, rect.y + 44, 30, WHITE, True)
        self.text('WHAT YOU WILL SEE', x, rect.y + 104, 11, MUTED, True)
        for k, (kind, name, line) in enumerate(HELP_ROWS):
            y = rect.y + 128 + k * 62
            self.box((x, y, 54, 54), (9, 22, 33), (30, 52, 66), 10)
            self.icon(kind, (x + 27, y + 27))
            self.text(name, x + 70, y + 6, 15, GOLD if kind in ('core', 'beacon') else WHITE, True)
            self.text(line, x + 70, y + 28, 13, MUTED)
        rx = rect.x + 580
        self.text('CONTROLS', rx, rect.y + 104, 11, MUTED, True)
        for k, (key, label) in enumerate(CONTROLS):
            y = rect.y + 128 + k * 32
            self.keycap(key, rx, y, 12)
            self.text(label, rx + 76, y, 14, WHITE)
        self.text('EARN THREE STARS ON EVERY STAGE', rx, rect.y + 432, 11, MUTED, True)
        for k, label in enumerate(('Restore the beacon', 'Take no hull damage', 'Finish with the par time left')):
            y = rect.y + 460 + k * 26
            self.star(self.surface, (rx + 9, y + 9), 9, GOLD)
            self.text(label, rx + 28, y, 14, WHITE)
        self.button('Back', (rect.right - 260, rect.bottom - 66, 220, 46), 'help', True, 'H')

    def banner(self, text, color, st, sub=None):
        k = ease_back(st / .45)
        if k <= 0:
            return
        image = self.render(text, 46, color, True)
        if k != 1:
            image = pygame.transform.rotozoom(image, 0, max(.05, k))
        cx, cy = BOARD[0] + BOARD[2] // 2, BOARD[1] + BOARD[3] // 2 - 20
        self.surface.blit(image, image.get_rect(center=(cx, cy)))
        if sub:
            self.text(sub, cx, cy + 34, 16, WHITE, True, 'center', alpha=255 * clamp((st - .3) / .3))

    def results(self, session):
        g, st = session.game, session.scene_time
        won = session.scene == 'win'
        delay = 1.7
        if st < delay:
            self.banner('BEACON RESTORED', GOLD, st, 'The light returns to the city')
            return
        self.buttons.clear()
        at = st - delay
        a = ease_out(at / .45)
        self.shade(185 * a)
        rect = self.card(700, 540, at / .45)
        cx = rect.centerx
        self.text('ALL STAGES COMPLETE' if won else f'STAGE {g.level + 1} COMPLETE', cx, rect.y + 26, 12, CYAN, True, 'center')
        self.text('The city shines again!' if won else 'Beacon restored!', cx, rect.y + 44, 34, WHITE, True, 'center')
        self.text('All three beacons are lit. Every core made a difference.' if won
                  else 'A new part of the city has power again.', cx, rect.y + 96, 15, MUTED, False, 'center')
        labels = ('Beacon restored', 'No hull damage', f'{g.stage.par}s left')
        for k in range(3):
            x, y = cx + (k - 1) * 110, rect.y + 172
            p = ease_back((at - .35 - k * .3) / .35)
            earned = g.goals[k]
            self.star(self.surface, (x, y), 30, (40, 60, 74))
            if p > 0 and earned:
                if self.stars_heard <= k:
                    self.stars_heard = k + 1
                    session.sounds.append('star')
                self.glow(self.surface, (x, y), 60, GOLD, .5 * min(1, p))
                self.star(self.surface, (x, y), 30 * p, GOLD)
                self.star(self.surface, (x, y), 30 * p, (255, 240, 200), 2)
            elif p > 0 and self.stars_heard <= k:
                self.stars_heard = k + 1
            self.text(labels[k], x, y + 40, 12, GOLD if earned and p > 0 else MUTED, True, 'center')
        y = rect.y + 248
        pygame.draw.line(self.surface, (28, 50, 64), (rect.x + 60, y), (rect.right - 60, y))
        if won:
            rows = [(f'{stage.name}', session.best[i], session.best_stars[i]) for i, stage in enumerate(STAGES)]
            for k, (label, value, stars) in enumerate(rows):
                ry = y + 14 + k * 30
                self.text(label, rect.x + 70, ry, 15, WHITE)
                for j in range(3):
                    self.star(self.surface, (rect.x + 330 + j * 20, ry + 10), 8, GOLD if j < stars else (50, 72, 88))
                self.text(f'{value:,}', rect.right - 70, ry, 15, WHITE, True, 'right')
            total_stars = sum(session.best_stars)
            self.text(f'Stars collected: {total_stars} / {3 * len(STAGES)}', rect.x + 70, y + 110, 15, GOLD, True)
        else:
            rows = (('Cores and sparks', g.points), (f'Time bonus  ({int(g.remaining)} s x 10)', g.bonus[0]),
                    (f'Hull bonus  ({g.hp} x 100)', g.bonus[1]))
            for k, (label, value) in enumerate(rows):
                ry = y + 14 + k * 28
                self.text(label, rect.x + 70, ry, 15, MUTED)
                self.text(f'+{value:,}', rect.right - 70, ry, 15, WHITE, True, 'right')
            count = int(g.last_stage_score * ease_out((at - 1.2) / .9))
            self.text('Stage score', rect.x + 70, y + 110, 16, WHITE, True)
            self.text(f'{count:,}', rect.right - 70, y + 108, 20, GOLD, True, 'right')
        pygame.draw.line(self.surface, (28, 50, 64), (rect.x + 60, y + 144), (rect.right - 60, y + 144))
        self.text('TOTAL SCORE', rect.x + 70, y + 162, 12, MUTED, True)
        self.text(f'{g.score:,}', rect.right - 70, y + 152, 28, GOLD, True, 'right')
        by = rect.bottom - 74
        if won:
            self.button('New adventure', (rect.x + 60, by, 360, 50), 'start', True, 'ENTER')
            self.button('Main menu', (rect.x + 436, by, 204, 50), 'menu', key='ESC')
        else:
            self.button('Next stage', (rect.x + 60, by, 300, 50), 'next', True, 'ENTER')
            self.button('Retry', (rect.x + 372, by, 130, 50), 'retry', key='R')
            self.button('Menu', (rect.x + 514, by, 126, 50), 'menu', key='ESC')

    def defeat(self, session):
        g, st = session.game, session.scene_time
        timeout = g.remaining <= 0
        delay = .9
        if st < delay:
            self.banner('SIGNAL LOST', RED, st, 'Out of time' if timeout else 'Hull destroyed')
            return
        self.buttons.clear()
        at = st - delay
        self.shade(190 * ease_out(at / .4))
        rect = self.card(660, 400, at / .4)
        cx = rect.centerx
        self.text('MISSION ENDED', cx, rect.y + 26, 12, RED, True, 'center')
        self.text('The beacon is still waiting.', cx, rect.y + 44, 32, WHITE, True, 'center')
        self.text('The timer ran out before the beacon was restored.' if timeout
                  else 'Your hull took three hits.', cx, rect.y + 94, 15, MUTED, False, 'center')
        stats = ((f'{len(g.collected)} / 3', 'CORES'), (f'{g.remaining:.1f}s', 'TIME LEFT'), (f'{g.score:,}', 'SCORE'))
        for k, (value, label) in enumerate(stats):
            x = cx + (k - 1) * 180
            self.text(value, x, rect.y + 138, 28, WHITE, True, 'center')
            self.text(label, x, rect.y + 178, 11, MUTED, True, 'center')
        tips = ('Plan a loop: sweep up the cores in one pass, then head straight for the beacon.',
                'Drones only see inside their cones. Circle behind them, or hold SPACE to freeze them.')
        tip = tips[0] if timeout else tips[1]
        box = pygame.Rect(rect.x + 40, rect.y + 216, rect.width - 80, 76)
        self.box(box, (24, 30, 30), (110, 90, 50), 12)
        self.text('TIP', box.x + 20, box.y + 14, 11, GOLD, True)
        words, line, lines = tip.split(), '', []
        for word in words:
            if self.font(14, True).size(line + ' ' + word)[0] > box.width - 110:
                lines.append(line)
                line = word
            else:
                line = (line + ' ' + word).strip()
        lines.append(line)
        for k, line in enumerate(lines):
            self.text(line, box.x + 64, box.y + 14 + k * 22, 14, WHITE, True)
        by = rect.bottom - 76
        self.button('Retry stage', (rect.x + 40, by, 360, 50), 'retry', True, 'ENTER')
        self.button('Main menu', (rect.x + 416, by, 204, 50), 'menu', key='ESC')

    # ----- menu -------------------------------------------------------------
    def menu(self, session, audio):
        s, t = self.surface, self.clock
        mx, my = pygame.mouse.get_pos()
        ox = -32 - (mx / WIDTH - .5) * 26 + math.sin(t * .15) * 6
        oy = -21 - (my / HEIGHT - .5) * 16 + math.cos(t * .12) * 4
        s.blit(self.cover, (ox, oy))
        s.blit(self.menu_shade, (0, 0))
        for x, y, speed, size, phase in self.motes:
            xx = x + math.sin(t * .8 + phase) * 14
            self.glow(s, (xx, y), size * 4, GOLD if phase > 3 else CYAN, .5)
            pygame.draw.circle(s, (255, 240, 214), (xx, y), size * .45)
        a = ease_out(session.scene_time / .9) if session.scene == 'menu' else 1
        slide = (1 - a) * 46
        self.text('A SMALL ROBOT. ONE LAST BEACON.', 64 - slide, 60, 13, CYAN, True)
        s.blit(self.title_glow, (28 - slide, 84), special_flags=pygame.BLEND_RGB_ADD)
        self.text('LIGHT', 58 - slide, 104, 92, WHITE, True)
        self.text('KEEPER', 58 - slide, 196, 92, WHITE, True)
        self.text('The Last Beacon', 64 - slide, 310, 30, GOLD)
        self.text('Recover three gold cores, slip past the patrol drones', 66 - slide, 370, 18, WHITE)
        self.text('and relight the beacon before the timer runs out.', 66 - slide, 396, 18, MUTED)
        self.button('Begin adventure', (66, 446, 385, 56), 'start', True, 'ENTER')
        self.button('How to play', (66, 514, 185, 46), 'help', key='H')
        sound = 'Sound: Off' if session.muted else 'Sound: On' if audio.ready else 'No audio'
        self.button(sound, (266, 514, 185, 46), 'mute', key='M')
        self.text('STAGE SELECT', 66, 580, 12, MUTED, True)
        self.text('press 1-3', 451, 581, 11, FAINT, False, 'right')
        for i, stage in enumerate(STAGES):
            rect = pygame.Rect(66 + i * 132, 602, 121, 98)
            unlocked = i < session.unlocked
            slot = (f'stage{i}', rect.topleft)
            h = self.hover.get(slot, 0.0)
            h += ((1.0 if unlocked and rect.collidepoint(mx, my) else 0.0) - h) * min(1, self.dt * 14)
            self.hover[slot] = h
            r = rect.move(0, round(-3 * h))
            self.box(r, mix((10, 24, 36), (24, 50, 66), h), mix(EDGE, CYAN, h) if unlocked else (28, 44, 56), 12)
            self.text(f'STAGE {i + 1}', r.x + 12, r.y + 10, 10, CYAN if unlocked else FAINT, True)
            first, _, rest = stage.name.partition(' ')
            self.text(first, r.x + 12, r.y + 26, 14, WHITE if unlocked else FAINT, True)
            self.text(rest, r.x + 12, r.y + 44, 14, WHITE if unlocked else FAINT, True)
            if unlocked:
                for k in range(3):
                    self.star(s, (r.x + 18 + k * 18, r.bottom - 14), 7,
                              GOLD if k < session.best_stars[i] else (50, 72, 88))
                self.buttons.append((rect, f'stage{i}'))
            else:
                lock = pygame.Rect(r.x + 12, r.bottom - 20, 12, 10)
                pygame.draw.rect(s, FAINT, lock, border_radius=2)
                pygame.draw.arc(s, FAINT, (lock.x + 2, lock.y - 7, 8, 12), 0, math.pi, 2)
                self.text('Locked', r.x + 30, r.bottom - 25, 12, FAINT)
        self.text('3 STAGES   /   90 SECONDS EACH   /   LIMITED LIGHT', 66, 718, 12, MUTED, True)
        self.text('Made by Shirsha Mitra', 66, 750, 13, WHITE)
        self.text('Kenney PNGs + Space Arp music / CC0. Menu illustration: AI concept art.', 66, 778, 10, MUTED)

    def draw(self, session, audio):
        self.buttons.clear()
        scene = session.scene
        if scene == 'menu' or (scene == 'help' and session.back == 'menu'):
            self.menu(session, audio)
        else:
            self.surface.fill(BG)
            self.top_bar(session, audio)
            self.board_frame()
            self.world(session)
            self.hud(session)
            self.bottom_bar()
            self.draw_flyers()
            if scene == 'intro':
                self.intro(session)
            elif scene == 'pause':
                self.pause(session)
            elif scene in ('clear', 'win'):
                self.results(session)
            elif scene == 'lose':
                self.defeat(session)
        if scene == 'help':
            self.help(session)
        for p in self.confetti:
            a = p.spin * p.age
            w, h = p.size * 1.6, p.size * .7
            corners = [polar((p.x, p.y), a + d, r) for d, r in ((0.4, w), (math.pi - .4, w), (math.pi + .4, w), (-.4, w))]
            pygame.draw.polygon(self.surface, p.color, corners)
        if self.fade > 0:
            self.shade(255 * self.fade)


session = Session()
renderer = None
audio = None
frames = 0
pending_use = False


def draw():
    global renderer
    if renderer is None:
        renderer = Renderer(screen.surface)
    renderer.draw(session, audio)


def update(dt):
    global frames, pending_use
    frames += 1
    if frames > 8:
        session.focus(bool(pygame.key.get_focused()))
    move = (int(keyboard.d or keyboard.right) - int(keyboard.a or keyboard.left),
            int(keyboard.s or keyboard.down) - int(keyboard.w or keyboard.up))
    before = session.game.elapsed
    session.advance(dt, move, bool(keyboard.space), pending_use)
    if session.scene != 'play' or session.game.elapsed != before:
        pending_use = False
    events = session.game.events[:]
    session.game.events.clear()
    if renderer:
        renderer.tick(dt, session, events)
    audio.sync(session, [event[0] for event in events])
    if options.smoke_test and frames >= options.smoke_test:
        pygame.event.post(pygame.event.Event(pygame.QUIT))


def on_key_down(key):
    global pending_use
    scene = session.scene
    starters = (keys.RETURN, keys.SPACE, keys.W, keys.A, keys.S, keys.D,
                keys.UP, keys.DOWN, keys.LEFT, keys.RIGHT)
    if scene == 'intro' and key in starters:
        session.action('go')
    elif key == keys.RETURN:
        session.action({'menu': 'start', 'clear': 'next', 'pause': 'resume', 'help': 'help',
                        'lose': 'retry', 'win': 'start'}.get(scene, ''))
    elif key == keys.SPACE and scene == 'menu':
        session.action('start')
    elif key in (keys.K_1, keys.K_2, keys.K_3) and scene == 'menu':
        session.action(f'stage{(keys.K_1, keys.K_2, keys.K_3).index(key)}')
    elif key == keys.E and scene == 'play':
        pending_use = True
    elif key == keys.P:
        session.action('pause')
    elif key == keys.R and scene != 'menu':
        session.action('retry')
    elif key == keys.H:
        session.action('help')
    elif key == keys.M:
        session.action('mute')
    elif key == keys.T:
        session.action('routes')
    elif key == keys.ESCAPE:
        if scene == 'menu':
            pygame.event.post(pygame.event.Event(pygame.QUIT))
        elif scene == 'help':
            session.action('help')
        elif scene in ('play', 'intro'):
            session.action('pause')
        else:
            session.action('menu')


def on_mouse_down(pos, button):
    if renderer and button == mouse.LEFT:
        action = renderer.hit(pos)
        if action:
            session.sounds.append('click')
            session.action(action)


def path_to(start, target, walls):
    """Shortest tile path (BFS). Used by validation and by drones walking home."""
    queue, parent = deque([start]), {start: None}
    while queue:
        node = queue.popleft()
        if node == target:
            result = []
            while parent[node] is not None:
                result.append(node)
                node = parent[node]
            return list(reversed(result))
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nxt = node[0] + dx, node[1] + dy
            if 0 <= nxt[0] < COLS and 0 <= nxt[1] < ROWS and nxt not in walls and nxt not in parent:
                queue.append(nxt)
                parent[nxt] = node
    raise AssertionError(f'No path from {start} to {target}')


def on_route(drone):
    """Distance from a drone to the closest point of its patrol loop."""
    best = math.inf
    for i, a in enumerate(drone.route):
        b = drone.route[(i + 1) % len(drone.route)]
        length = distance(a, b) ** 2 or 1
        k = clamp(((drone.pos[0] - a[0]) * (b[0] - a[0]) + (drone.pos[1] - a[1]) * (b[1] - a[1])) / length)
        best = min(best, distance(drone.pos, (a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k)))
    return best


def self_test():
    checks = 0
    def check(condition, label):
        nonlocal checks
        checks += 1
        if not condition:
            raise AssertionError(label)
    for level, stage in enumerate(STAGES):
        g = Game()
        g.load(level)
        for objective in (*stage.cores, *stage.pads, *stage.sparks, stage.beacon):
            check(objective not in stage.walls, f'Objective inside a wall: {objective}')
            check(objective == START_CELL or bool(path_to(START_CELL, objective, stage.walls)),
                  f'Objective unreachable: {objective}')
        check(len({*stage.cores, *stage.pads, *stage.sparks, stage.beacon}) == 3 + len(stage.pads) + len(stage.sparks) + 1,
              'Two objectives share a tile')
        for drone in g.drones:
            check(drone.speed * CHASE_BOOST < MOVE_SPEED, 'A chasing drone can outrun the player')
            for i, begin in enumerate(drone.route):
                end = drone.route[(i + 1) % len(drone.route)]
                for step in range(31):
                    point = (begin[0] + (end[0] - begin[0]) * step / 30,
                             begin[1] + (end[1] - begin[1]) * step / 30)
                    check(not g.blocked(*point), 'Patrol intersects a wall')
        g.player = list(center(START_CELL))
        for _ in range(600):
            g.step(STEP, (-1, 0))
        check(g.player[0] >= TILE + RADIUS - .01, 'Player crossed outer wall')
        g.load(level)
        g.player = list(center(stage.beacon))
        g.interact()
        check(not g.clear, 'Beacon opened without cores')
    g = Game()
    g.player = list(center((7, 5)))
    d = g.drones[-1]
    d.pos = [g.player[0] + 40, g.player[1]]
    before = tuple(d.pos)
    g.step(STEP, light=True)
    check(tuple(d.pos) == before and d.frozen, 'Light did not freeze a nearby drone')
    g.step(STEP, light=False)
    check(tuple(d.pos) != before and not d.frozen, 'Drone did not resume')
    g.player = list(center((7, 5)))
    g.battery = 100
    g.damage_timer = 999
    for _ in range(480):
        g.step(STEP, light=True)
    check(g.battery == 0 and not g.light, 'Battery did not last four seconds')
    g.step(STEP, light=True)
    check(not g.light, 'Empty battery still enabled light')
    g.player = list(center(g.stage.pads[0]))
    g.step(1, light=False)
    check(g.charging and g.battery == 55, 'Pad did not recharge battery')
    g.damage_timer = 0
    g.hurt()
    g.hurt()
    check(g.hp == 2, 'Damage protection failed')
    g.load(0)
    g.remaining = .001
    g.step(STEP)
    check(g.lost and not g.clear, 'Timer did not end attempt')
    g.load(0)
    g.hp = 1
    g.damage_timer = 0
    g.hurt()
    check(g.lost and g.hp == 0, 'Health did not end attempt')
    # Vision: drones see only inside their cone, never through walls or behind themselves.
    g = Game()
    d = g.drones[0]
    g.damage_timer = 999
    g.player = list(center((4, 3)))
    check(g.can_see(d), 'Drone missed a player inside its cone')
    g.player = list(center((1, 3)))
    check(not g.can_see(d), 'Drone saw behind itself')
    check(not g.line_clear(center((4, 3)), center((6, 3))), 'Vision passed through a wall')
    check(g.ray(center((4, 3)), 0, 200) < TILE, 'Vision cone ray passed through a wall')
    g.player = list(center((4, 3)))
    for _ in range(int((SPOT_TIME + ALERT_TIME + .1) / STEP)):
        g.step(STEP)
    check(d.state == 'chase', 'Spotted drone did not give chase')
    for _ in range(int((GIVE_UP + .05) / STEP)):
        g.step(STEP, light=True)
    check(d.state == 'return' and d.frozen, 'Light did not break the chase')
    g.player = list(center((13, 9)))
    for _ in range(int(8 / STEP)):
        g.step(STEP)
        if d.state == 'patrol':
            break
    check(d.state == 'patrol' and on_route(d) < 1.5, 'Drone did not return to its patrol')
    for _ in range(240):
        g.step(STEP)
        check(on_route(d) < 1.5, 'Drone left its patrol loop')
    # A drone that lands a hit retreats instead of camping on the player.
    g = Game()
    d = g.drones[0]
    g.damage_timer = 0
    g.player = [d.pos[0] - 20, d.pos[1] + 10]
    g.step(STEP)
    check(g.hp == 2 and d.state == 'return', 'Hit drone did not retreat')
    for _ in range(60):
        g.step(STEP)
    check(not g.blocked(*g.player), 'Knockback pushed the robot into a wall')
    g = Game()
    g.player = list(center((1, 1)))
    g.damage_timer = 0
    g.hurt((g.player[0] + 20, g.player[1] + 20))
    for _ in range(60):
        g.step(STEP)
    check(not g.blocked(*g.player) and g.hp == 2, 'Knockback entered a corner wall')
    # Sparks refill battery and add score.
    g = Game()
    g.battery = 50
    g.player = list(center(g.stage.sparks[0]))
    g.step(STEP)
    check(0 not in g.sparks and g.battery > 69 and g.points == 25, 'Spark pickup failed')
    # Stars: a clean, fast clear earns three; a slow, damaged clear earns one.
    g = Game()
    g.collected = {0, 1, 2}
    g.player = list(center(g.stage.beacon))
    g.interact()
    check(g.clear and g.stars == 3, 'Perfect clear did not earn 3 stars')
    g = Game()
    g.collected, g.damage_taken, g.remaining = {0, 1, 2}, 1, 10
    g.player = list(center(g.stage.beacon))
    g.interact()
    check(g.clear and g.stars == 1, 'Star goals miscounted')
    # A physically simulated full route uses normal speed/time and real wall
    # collision. Damage is protected to isolate reachability from patrol timing.
    g = Game()
    for level in range(3):
        g.load(level)
        for dest in (*g.stage.cores, g.stage.beacon):
            for tile in path_to(cell_at(g.player), dest, g.stage.walls):
                goal = center(tile)
                for _ in range(100):
                    if distance(g.player, goal) < 1.6:
                        break
                    direction = (goal[0] - g.player[0], goal[1] - g.player[1])
                    g.damage_timer = 999
                    g.step(STEP, direction)
                check(distance(g.player, goal) < 1.6, 'Route movement stuck')
        check(len(g.collected) == 3 and g.remaining > 0, 'Cores not collected in time')
        score = g.score
        g.interact()
        check(g.clear, 'Stage cannot be completed')
        bank = g.bank
        g.interact()
        check(g.bank == bank and g.score >= score, 'Beacon awarded score twice')
    check(g.won, 'Three-stage victory missing')
    s = Session()
    s.action('stage2')
    check(s.scene == 'menu', 'A locked stage opened')
    s.action('start')
    check(s.scene == 'intro', 'Stage intro missing')
    s.advance(INTRO_TIME + .1)
    check(s.scene == 'play', 'Intro did not hand over to play')
    s.game.collected = {0, 1, 2}
    s.game.player = list(center(s.game.stage.beacon))
    s.advance(STEP * 2, use=True)
    check(s.scene == 'clear' and s.unlocked == 2 and s.best_stars[0] == s.game.stars,
          'Clearing a stage did not unlock the next')
    s.action('menu')
    s.action('stage1')
    check(s.scene == 'intro' and s.game.level == 1, 'Unlocked stage could not be selected')
    s.action('pause')
    old = (s.game.remaining, s.game.battery, tuple(s.game.player))
    s.advance(1, (1, 1), True)
    check(old == (s.game.remaining, s.game.battery, tuple(s.game.player)), 'Pause changed world')
    s.action('resume')
    s.action('help')
    s.focus(False)
    s.focus(True)
    s.action('help')
    check(s.scene == 'pause', 'Help/focus returned to active game')
    s.game.collected.add(0)
    s.game.hp = 1
    s.action('retry')
    check(s.game.hp == 3 and not s.game.collected and s.game.remaining == STAGE_TIME, 'Retry left old state')
    s.game.bank, s.game.last_stage_score, s.game.clear = 1400, 400, True
    s.action('retry')
    check(s.game.bank == 1000, 'Retrying a cleared stage duplicated its reward')
    print(f'PASS: {checks} checks; reachable objectives, solid walls, patrols, vision cones, chase and return, '
          f'light, battery, charging, sparks, damage, knockback, time, stars, full three-stage traversal, '
          f'score, unlocks, pause and retry.')


def preview(scene):
    """Stage a representative moment for --screenshot."""
    session.action('start')
    session.set_scene('play')
    g = session.game
    if scene in ('stage2', 'stage3', 'chase'):
        g.load(1 if scene == 'stage2' else 2)
    g.player = list(center((6, 5) if g.level == 2 else (7, 5)))
    g.elapsed, g.remaining = 13, 77
    g.collected = {0}
    g.points = 100
    g.damage_timer = 0
    g.facing = g.angle = 0.3
    g.drones[-1].pos = [g.player[0] + 72, g.player[1] + 22]
    events = []
    if scene == 'light':
        g.damage_timer = 999
        g.step(STEP, light=True)
        g.battery = 63
    if scene == 'chase':
        g.player = list(center((2, 7)))
        d = g.drones[0]
        d.pos = list(center((2, 5)))
        d.state, d.timer = 'chase', 2
        d.heading = d.angle = math.pi / 2
        g.drones[1].frozen = False
        g.toast_time = 0
    if scene == 'game':
        g.toast, g.toast_time = 'Core recovered: 1 / 3', 2
    if scene in ('clear', 'win'):
        if scene == 'win':
            g.load(2)
            g.bank = 3460
            session.best[:2], session.best_stars[:2] = [1530, 1310], [3, 2]
        g.collected = {0, 1, 2}
        g.points = 375
        g.player = list(center(g.stage.beacon))
        g.player[1] += 40
        g.remaining = 51
        g.interact()
        session.finish()
        events = g.events[:]
    if scene == 'lose':
        g.hp, g.lost = 0, True
        session.set_scene('lose')
    if scene in ('menu', 'pause', 'help', 'intro'):
        session.set_scene(scene)
        if scene == 'help':
            session.back = 'pause'
    renderer.tick(1 / 60, session, events)
    for _ in range(40):
        renderer.tick(1 / 60, session)
    session.scene_time = {'clear': 4.0, 'win': 4.5, 'lose': 2.0, 'intro': 1.2}.get(scene, 2.0)
    renderer.stars_heard = 3


def main():
    global pygame, options, renderer, audio
    parser = argparse.ArgumentParser(description=TITLE)
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--smoke-test', type=int, default=0)
    parser.add_argument('--screenshot')
    parser.add_argument('--scene', default='game', choices=('game', 'light', 'chase', 'stage2', 'stage3', 'menu',
                                                            'intro', 'pause', 'help', 'clear', 'win', 'lose'))
    parser.add_argument('--silent', action='store_true')
    options = parser.parse_args()
    if options.self_test:
        self_test()
        return
    if options.smoke_test < 0:
        parser.error('Frame count must be positive.')
    os.environ.setdefault('SDL_VIDEO_CENTERED', '1')
    os.environ.setdefault('PYGAME_HIDE_SUPPORT_PROMPT', '1')
    try:
        import pygame as pg
        pygame = pg
        if options.screenshot:
            pygame.init()
            surface = pygame.display.set_mode((WIDTH, HEIGHT))
            renderer = Renderer(surface)
            audio = Audio(False)
            preview(options.scene)
            renderer.draw(session, audio)
            path = Path(options.screenshot)
            path.parent.mkdir(parents=True, exist_ok=True)
            pygame.image.save(surface, path)
            pygame.quit()
            print('Saved', path)
            return
        import pgzrun
        audio = Audio(not options.silent)
        if options.smoke_test:
            session.action('start')
        pgzrun.go()
        if options.smoke_test:
            print(f'PASS: {frames} Pygame Zero window updates; audio {"available" if audio.ready else "unavailable / disabled"}.')
    except ModuleNotFoundError as error:
        raise SystemExit('Install pygame and Pygame Zero: python -m pip install pygame pgzero') from error
    except FileNotFoundError as error:
        raise SystemExit(f'Missing asset: {error.filename}. Keep the assets folder next to lightkeeper.py.') from error


if __name__ == '__main__':
    main()
