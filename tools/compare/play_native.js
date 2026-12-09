#!/usr/bin/env node
'use strict';

// Capture the C++/raylib build under Xvfb using xdotool (XTEST) for mouse
// input and ImageMagick `import` for screenshots. No Python, no ctypes, and no
// self-re-exec: run_native.sh owns the Xvfb lifetime.

const fs = require('fs');
const path = require('path');
const { run, spawnManaged, delay } = require('./lib/child');

const SCRIPT_DIR = __dirname;
const REPO_ROOT = path.resolve(SCRIPT_DIR, '../..');

// Design coordinates from src/core/constants.h and src/screens/game_screen.cpp:
// web-style board: cards 128x168 + 8 gap at x=280, active row top y=184,
// hero pinned at bottom-center (480, 448).
const HOME_HERO = { x: 264, y: 384 };
const DROP_ZONE = { x: 480, y: 192 };
const BOARD_HERO = { x: 480, y: 448 };
const FIRST_CARD = { x: 480, y: 268 };

const WINDOW_TITLE = 'Drop the Volunteer';

const STATE_CAPTURES = {
  play: '03-play',
  level2: '04-level2',
  win: '05-win',
  lose: '06-lose',
};

function parseArgs(argv) {
  const args = {
    out: path.join(REPO_ROOT, 'build/compare/cpp'),
    game: path.join(REPO_ROOT, 'build/cardgame'),
    state: 'play',
  };
  for (let i = 2; i < argv.length; i++) {
    const flag = argv[i];
    const value = argv[i + 1];
    if (flag !== '--out' && flag !== '--game' && flag !== '--state') {
      throw new Error(`unknown argument: ${flag}`);
    }
    if (!value || value.startsWith('--')) {
      throw new Error(`missing value for ${flag}`);
    }
    if (flag === '--state') {
      if (!Object.hasOwn(STATE_CAPTURES, value)) {
        throw new Error(`unknown state: ${value}`);
      }
      args.state = value;
    } else {
      args[flag === '--out' ? 'out' : 'game'] = path.resolve(value);
    }
    i++;
  }
  return args;
}

function gameEnvironment(state) {
  const env = { ...process.env, LIBGL_ALWAYS_SOFTWARE: '1' };
  delete env.GAME_TEST_LEVEL;
  delete env.GAME_TEST_STATUS;
  if (state === 'level2') env.GAME_TEST_LEVEL = '2';
  if (state === 'win' || state === 'lose') env.GAME_TEST_STATUS = state;
  return env;
}

function requireVirtualDisplay() {
  if (process.env.COMPARE_XVFB !== '1' || !process.env.DISPLAY) {
    throw new Error('refusing to drive a real display; run via tools/compare/run_native.sh');
  }
}

async function checkTools() {
  await run('xdotool', ['--version'], { timeoutMs: 5000 });
  await run('import', ['-version'], { timeoutMs: 5000 });
  await run('identify', ['-version'], { timeoutMs: 5000 });
}

function prepareRunDir(outDir) {
  const runDir = path.join(outDir, 'run');
  fs.mkdirSync(runDir, { recursive: true });

  const assetsLink = path.join(runDir, 'assets');
  if (!fs.existsSync(assetsLink)) {
    fs.symlinkSync(path.join(REPO_ROOT, 'assets'), assetsLink, 'dir');
  }
  fs.rmSync(path.join(runDir, 'save.json'), { force: true });
  return runDir;
}

async function waitForWindow(timeoutMs = 20000) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    try {
      const result = await run(
        'xdotool',
        ['search', '--onlyvisible', '--name', WINDOW_TITLE],
        { timeoutMs: 2000, allowFailure: true },
      );
      if (result.stdout.trim()) return;
    } catch {
      // Window not mapped yet; retry.
    }
    await delay(200);
  }
  throw new Error(`game window "${WINDOW_TITLE}" did not appear`);
}

async function capture(outDir, name) {
  const file = path.join(outDir, `${name}.png`);
  // A window can exist before raylib draws its first frame. Retry while the
  // frame is blank instead of saving a useless all-black baseline.
  for (let attempt = 1; attempt <= 6; attempt++) {
    await run('import', ['-window', 'root', file], { timeoutMs: 15000 });
    if (fs.statSync(file).size === 0) {
      await delay(500);
      continue;
    }
    const meanResult = await run(
      'identify', ['-format', '%[fx:mean]', file], { timeoutMs: 5000 },
    );
    const mean = Number(meanResult.stdout.trim());
    if (Number.isFinite(mean) && mean > 0.005) {
      console.log('captured', file);
      return;
    }
    await delay(500);
  }
  throw new Error(`no rendered frame captured for ${name}`);
}

async function drag(from, to, steps = 12) {
  const args = [
    'mousemove', '--sync', String(from.x), String(from.y),
    'sleep', '0.2',
    'mousedown', '1',
    'sleep', '0.2',
  ];
  for (let i = 1; i <= steps; i++) {
    const x = Math.round(from.x + (to.x - from.x) * i / steps);
    const y = Math.round(from.y + (to.y - from.y) * i / steps);
    args.push('mousemove', String(x), String(y), 'sleep', '0.03');
  }
  args.push('sleep', '0.2', 'mouseup', '1', 'sleep', '0.4');
  await run('xdotool', args, { timeoutMs: 20000 });
}

async function releaseMouse() {
  // XTest fake button state is server-side; a killed xdotool can leave the
  // left button held down. Always release it before leaving the display.
  try {
    await run('xdotool', ['mouseup', '1'], { timeoutMs: 2000 });
  } catch {
    // Display may already be gone; nothing to release.
  }
}

let activeGame = null;
let shuttingDown = false;

async function shutdownOnSignal(code) {
  if (shuttingDown) return;
  shuttingDown = true;
  try {
    await releaseMouse();
  } catch {
    // Best-effort button release; display may already be gone.
  }
  if (activeGame) {
    try {
      await activeGame.stop();
    } catch {
      // Best-effort teardown during signal shutdown.
    }
  }
  process.exit(code);
}

// Node skips async `finally` on terminal signals. Because the game is spawned
// in its own process group, the shell's SIGINT would not reach it either.
process.on('SIGINT', () => {
  void shutdownOnSignal(130);
});
process.on('SIGTERM', () => {
  void shutdownOnSignal(143);
});

async function main() {
  requireVirtualDisplay();
  const args = parseArgs(process.argv);
  if (!fs.existsSync(args.game)) {
    throw new Error(`game binary not found at ${args.game}; run make first`);
  }
  await checkTools();

  const outDir = args.out;
  fs.mkdirSync(outDir, { recursive: true });
  const runDir = prepareRunDir(outDir);

  const game = spawnManaged(args.game, [], {
    cwd: runDir,
    env: gameEnvironment(args.state),
  });
  activeGame = game;

  try {
    await game.ready;
    await waitForWindow();
    await delay(500);

    if (args.state === 'play') {
      // Two consecutive home frames give a self-control noise baseline.
      await capture(outDir, '01-home');
      await capture(outDir, '01-home-repeat');
    }

    // Drag the first hero card onto the drop zone to start a run.
    await drag(HOME_HERO, DROP_ZONE);

    if (args.state === 'play') {
      await capture(outDir, '02-board');

      // Drag the hero onto the first card of the active row.
      await drag(BOARD_HERO, FIRST_CARD);
      await delay(2000);
      await capture(outDir, STATE_CAPTURES[args.state]);
    } else {
      await delay(1500);
      await capture(outDir, STATE_CAPTURES[args.state]);
    }
    // The home capture is skipped for state runs; the default run owns it.
  } finally {
    await releaseMouse();
    await game.stop();
    activeGame = null;
  }
}

main().catch((err) => {
  console.error(err && err.message ? err.message : err);
  process.exitCode = 1;
});
