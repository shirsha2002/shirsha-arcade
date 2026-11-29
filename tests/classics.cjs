'use strict';

// Pure model checks: no browser, assets, package install or display required.
// Run from any directory: node tests/classics.cjs
const assert = require('node:assert/strict');
const { Model: Skyline } = require('../docs/play/skyline-strike/game.js');
const { Model: Prism } = require('../docs/play/prism-breaker/game.js');
const { Model: Descent } = require('../docs/play/deep-descent/game.js');

function skylineChecks() {
  const game = new Skyline();
  game.scene = 'play';
  for (let i = 0; i < 100; i++) game.step(1 / 120, new Set(['Space']));
  assert.ok(game.bullets.filter(bullet => !bullet.enemy).length >= 4,
    'Repeated fire must leave multiple independent bullets in flight');

  game.foes = [{ x: 200, y: 200, hp: 1, v: 0, fire: 9, phase: 0 }];
  game.bullets = [{ x: 200, y: 200, vx: 0, vy: 0, enemy: false }];
  game.step(0.001);
  assert.equal(game.score, 100, 'An enemy kill awards score');
  assert.equal(game.foes.length, 0, 'Destroyed enemies are removed');

  game.bullets = [{ ...game.player, vx: 0, vy: 0, enemy: true }];
  game.step(0.001);
  assert.equal(game.hp, 80, 'An enemy projectile damages the player');
  game.bullets = [{ ...game.player, vx: 0, vy: 0, enemy: true }];
  game.step(0.001);
  assert.equal(game.hp, 80, 'Damage protection blocks repeated immediate hits');

  game.scene = 'pause';
  const pausedTime = game.time;
  game.step(1);
  assert.equal(game.time, pausedTime, 'Pause freezes simulation time');

  game.scene = 'play';
  game.time = 48;
  game.step(0.001);
  assert.ok(game.boss, 'The Sky Fortress arrives after the survival waves');
  game.boss.hp = 1;
  game.bullets = [{ x: game.boss.x, y: game.boss.y, vx: 0, vy: 0, enemy: false }];
  game.step(0.001);
  assert.equal(game.scene, 'win', 'Defeating the boss finishes the game');
  console.log('Skyline Strike: multiple shots, kill score, damage, protection, pause, boss and victory passed');
}

function prismChecks() {
  const game = new Prism();
  game.scene = 'play';
  game.press('Space');
  assert.equal(game.ready, false, 'Space launches a waiting ball');

  game.ball = { x: 30, y: 350, vx: -200, vy: 0 };
  game.step(0.02);
  assert.ok(game.ball.vx > 0, 'The left wall reflects the ball');
  game.ball = { x: 450, y: 589, vx: 0, vy: 300 };
  game.step(0.02);
  assert.ok(game.ball.vy < 0, 'A downward ball bounces upward from the paddle');

  game.bricks = [{ x: 400, y: 150, w: 90, h: 30, hp: 1, row: 0 }];
  game.ball = { x: 440, y: 145, vx: 0, vy: 100 };
  game.step(0.01);
  assert.equal(game.level, 2, 'Clearing a board advances to the next stage');
  assert.equal(game.ready, true, 'A new stage waits for the next launch');

  game.level = 3;
  game.bricks = [{ x: 400, y: 150, w: 90, h: 30, hp: 1, row: 0 }];
  game.ready = false;
  game.ball = { x: 440, y: 145, vx: 0, vy: 100 };
  game.step(0.01);
  assert.equal(game.scene, 'win', 'Clearing stage three wins');

  const loss = new Prism();
  loss.scene = 'play';
  loss.ready = false;
  loss.lives = 1;
  loss.ball = { x: 440, y: 670, vx: 0, vy: 100 };
  loss.step(0.01);
  assert.equal(loss.scene, 'lose', 'Losing the final ball ends the attempt');
  console.log('Prism Breaker: launch, wall and paddle bounce, stage progression, final win and defeat passed');
}

function descentChecks() {
  const game = new Descent();
  game.scene = 'play';
  assert.equal(game.jump(), true, 'A grounded player can jump');
  assert.equal(game.jump(), false, 'Air jumping is blocked');
  const startY = game.player.y;
  for (let i = 0; i < 12; i++) game.step(1 / 120);
  assert.ok(game.player.y < startY, 'A jump initially moves upward');
  for (let i = 0; i < 180 && !game.grounded; i++) game.step(1 / 120);
  assert.equal(game.grounded, true, 'Gravity returns the player to a platform');
  assert.equal(game.support, 0, 'The original platform supports the landing');

  const landing = new Descent();
  landing.scene = 'play';
  landing.player = { x: 300, y: 250, vy: 100 };
  landing.grounded = false;
  landing.support = null;
  landing.platforms = [
    { x: 30, y: 150, w: 180, id: 0 },
    { x: 200, y: 320, w: 180, id: 1 },
    { x: 200, y: 440, w: 180, id: 2 }
  ];
  for (let i = 0; i < 120 && !landing.grounded; i++) landing.step(1 / 120);
  assert.equal(landing.score, 1, 'Landing on a deeper platform updates the level score');
  assert.equal(landing.grounded, true, 'A one-way landing restores grounded state');
  landing.scene = 'pause';
  const pausedTime = landing.time;
  landing.step(1);
  assert.equal(landing.time, pausedTime, 'Pause freezes the descent');

  const loss = new Descent();
  loss.scene = 'play';
  loss.player.y = 720;
  loss.grounded = false;
  loss.support = null;
  loss.step(0.02);
  assert.equal(loss.scene, 'lose', 'Falling below the playfield ends the attempt');

  const win = new Descent();
  win.scene = 'play';
  win.player = { x: 300, y: 190, vy: 100 };
  win.grounded = false;
  win.support = null;
  win.platforms[0].id = 100;
  for (let i = 0; i < 60 && win.scene !== 'win'; i++) win.step(1 / 120);
  assert.equal(win.scene, 'win', 'Landing on platform 100 wins');
  assert.equal(win.score, 100);
  console.log('Deep Descent: jump, blocked air jump, landing, score, pause, defeat and floor-100 victory passed');
}

skylineChecks();
prismChecks();
descentChecks();
console.log('All browser classic model checks passed.');
