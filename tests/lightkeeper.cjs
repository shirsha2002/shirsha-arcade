'use strict';
// Repeatable checks for the browser edition's pure gameplay model.
// The route checks extend damage protection to isolate geometry and timing.
// The normal game always uses its real three-hull-point rules.
const assert = require('node:assert/strict');
const { Game, stages, center, pathTo } = require('../docs/play/lightkeeper/game.js');
let checks = 0;
const check = (value, message) => { assert.ok(value, message); checks++; };
const distance = (a, b) => Math.hypot(a.x - b.x, a.y - b.y);

for (let level = 0; level < stages.length; level++) {
  const game = new Game();
  game.load(level);
  for (const target of [...game.stage.cores, ...game.stage.pads, game.stage.beacon]) {
    check(pathTo([2, 8], target, game.stage.walls) !== null, 'Objective must be reachable');
  }
  for (const drone of game.drones) {
    for (let i = 0; i < drone.route.length; i++) {
      for (let sample = 0; sample <= 30; sample++) {
        const a = drone.route[i];
        const b = drone.route[(i + 1) % drone.route.length];
        const t = sample / 30;
        check(!game.blocked(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, 16), 'Patrol must clear walls');
      }
    }
  }
  for (let i = 0; i < 500; i++) game.step(1 / 120, { x: -1, y: 0 });
  check(game.player.x >= 74, 'Outer wall must block movement');
  game.player = center(game.stage.beacon);
  game.interact();
  check(!game.clear, 'Beacon must stay locked without cores');

  game.load(level);
  for (const target of [...game.stage.cores, game.stage.beacon]) {
    const start = [Math.floor(game.player.x / 56), Math.floor(game.player.y / 56)];
    for (const tile of pathTo(start, target, game.stage.walls)) {
      const goal = center(tile);
      let count = 0;
      while (distance(game.player, goal) > 1.6 && count++ < 100) {
        game.damage = 999;
        game.step(1 / 120, { x: goal.x - game.player.x, y: goal.y - game.player.y });
      }
      check(distance(game.player, goal) <= 1.6, 'Normal-speed movement must traverse each route tile');
    }
  }
  check(game.collected.size === 3 && game.time > 0, 'Full route must finish within the deadline');
  game.interact();
  check(game.clear, 'Beacon must clear after core collection');
  const bank = game.bank;
  game.interact();
  check(game.bank === bank, 'Beacon must not award its reward twice');
  check(game.won === (level === 2), 'Only the last chapter grants final victory');
}

let game = new Game();
game.player = center([3, 8]);
game.drones = [];
for (let i = 0; i < 480; i++) game.step(1 / 120, { x: 0, y: 0 }, true);
check(game.battery === 0 && !game.light, 'Four seconds of continuous light must exhaust the battery');
game.player = center([2, 8]);
game.step(1, { x: 0, y: 0 });
check(game.battery === 55, 'Charging pad must recharge at 55 percent per second');

game = new Game();
const drone = game.drones[0];
game.player = { x: drone.x + 20, y: drone.y };
game.step(0, { x: 0, y: 0 }, true);
check(drone.frozen, 'Nearby light must freeze a drone');
const before = [drone.x, drone.y];
game.step(0.1, { x: 0, y: 0 }, true);
check(drone.x === before[0] && drone.y === before[1], 'Frozen drone must stay stationary');
game.damage = 0;
game.light = false;
game.hurt(drone);
check(game.hp === 2, 'One hit must cost one hull point');
game.hurt(drone);
check(game.hp === 2, 'Damage protection must block an immediate repeated hit');

game = new Game();
game.time = 0.001;
game.step(0.01);
check(game.lost, 'Running out of time must end the attempt');
game = new Game();
game.hp = 1;
game.damage = 0;
game.hurt(game.drones[0]);
check(game.lost, 'Losing the last hull point must end the attempt');

game = new Game();
game.collected = new Set([0, 1, 2]);
game.player = center(game.stage.beacon);
game.interact();
check(game.clear, 'Complete core collection must allow beacon activation');
game.retry();
check(game.bank === 0 && game.hp === 3 && game.time === 90 && game.collected.size === 0, 'Retry must remove the cleared reward and reset stage state');

console.log(`PASS: ${checks} Lightkeeper browser model checks (three maps, full routes, walls, light, recharge, health, timeout, completion, retry).`);
