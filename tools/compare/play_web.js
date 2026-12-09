#!/usr/bin/env node
'use strict';

// Play the offline web build with Playwright and capture screenshots.
//
// Usage: node tools/compare/play_web.js [--out DIR] [--url URL]
//
// Requires a running static server (see serve_web.sh). If
// `require('playwright')` fails, the npx cache is searched automatically.

const fs = require('fs');
const os = require('os');
const path = require('path');

function loadPlaywright() {
  try {
    return require('playwright');
  } catch (err) {
    const npxDir = path.join(os.homedir(), '.npm', '_npx');
    if (fs.existsSync(npxDir)) {
      for (const entry of fs.readdirSync(npxDir)) {
        const candidate = path.join(npxDir, entry, 'node_modules', 'playwright');
        if (fs.existsSync(candidate)) return require(candidate);
      }
    }
    throw new Error('playwright not found; run `npx playwright --version` once or set NODE_PATH');
  }
}

const { chromium } = loadPlaywright();

const STATE_CAPTURES = {
  play: '03-play',
  level2: '04-level2',
  win: '05-win',
  lose: '06-lose',
};

function parseArgs(argv) {
  const args = {
    out: path.resolve(__dirname, '../../build/compare/web'),
    url: 'http://127.0.0.1:8123/index.html',
    state: 'play',
  };
  for (let i = 2; i < argv.length; i++) {
    const flag = argv[i];
    const value = argv[i + 1];
    if (flag !== '--out' && flag !== '--url' && flag !== '--state') {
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
      args[flag === '--out' ? 'out' : 'url'] = flag === '--out' ? path.resolve(value) : value;
    }
    i++;
  }
  return args;
}

// The offline build exposes its Vue store via #app.__vue__, so comparison runs
// can jump to a level or end state without a long scripted play-through.
async function injectState(page, state) {
  if (state === 'play') return;
  await page.evaluate(async (target) => {
    const store = document.querySelector('#app').__vue__.$store;
    if (target === 'level2') {
      store.state.game.current.level = 2;
      await store.dispatch('init_level');
    } else {
      // Neutral numeric fixture matching the C++ test-state hook.
      if (store.state.game.player?.hero) store.state.game.player.hero.gold = 0;
      if (store.state.game.stats?.cards) {
        for (const key of Object.keys(store.state.game.stats.cards)) {
          store.state.game.stats.cards[key] = 0;
        }
      }
      store.state.game.current.status = target;
    }
  }, state);
  await page.waitForTimeout(1200);
}

// Deterministic Math.random so repeated web runs are comparable.
const SEEDED_RANDOM = `
  Math.random = (() => {
    let state = 42;
    return () => {
      state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
      return state / 4294967296;
    };
  })();
`;

let activeBrowser = null;
let shuttingDown = false;

async function shutdownOnSignal(code) {
  if (shuttingDown) return;
  shuttingDown = true;
  try {
    if (activeBrowser) await activeBrowser.close();
  } catch {
    // Best-effort browser teardown during signal shutdown.
  }
  process.exit(code);
}

// Node would otherwise exit without running async `finally`, leaking Chromium.
process.on('SIGINT', () => {
  void shutdownOnSignal(130);
});
process.on('SIGTERM', () => {
  void shutdownOnSignal(143);
});

async function main() {
  const args = parseArgs(process.argv);
  fs.mkdirSync(args.out, { recursive: true });

  let browser;
  let context;
  try {
    browser = await chromium.launch();
    activeBrowser = browser;
    context = await browser.newContext({ viewport: { width: 960, height: 540 } });
    const page = await context.newPage();
    page.setDefaultTimeout(15000);
    await page.addInitScript(SEEDED_RANDOM);
    await page.goto(args.url);
    // The web build shows a fullscreen hint at a 540px viewport. Hide it so it
    // does not appear in captures or alter layout.
    await page.addStyleTag({ content: '.wrong-height { display: none !important; }' });
    await page.waitForSelector('.home-hero-wrap.unlocked', { timeout: 15000 });
    await page.waitForTimeout(1200);

    // 'disabled' fast-forwards finite animations so captures are not taken
    // at an arbitrary point in a transition.
    const shot = async (name) => {
      const file = path.join(args.out, `${name}.png`);
      await page.screenshot({ path: file, animations: 'disabled' });
      console.log('captured', file);
    };

    // Two consecutive home frames give a self-control noise baseline.
    if (args.state === 'play') {
      await shot('01-home');
      await shot('01-home-repeat');
    }

    // Drag the first unlocked hero onto the drop zone to start a run.
    const hero = await page.locator('.home-hero-wrap.unlocked').first().boundingBox();
    const drop = await page.locator('.home-drop').boundingBox();
    await page.mouse.move(hero.x + hero.width / 2, hero.y + hero.height / 2);
    await page.mouse.down();
    await page.mouse.move(drop.x + drop.width / 2, drop.y + drop.height / 2, { steps: 12 });
    await page.mouse.up();
    await page.waitForSelector('.screen.game', { timeout: 15000 });
    await page.waitForTimeout(1500);

    if (args.state !== 'play') {
      await injectState(page, args.state);
      await shot(STATE_CAPTURES[args.state]);
    } else {
      // Board.
      await shot('02-board');

      // Play a card: drag the hero onto a card in the bottom visible row that
      // actually exists. Assert the board changed instead of trusting a fixed
      // wait — a missed drag previously produced a duplicate board capture.
      const boardBefore = await page.locator('.board-content').innerText();
      const heroBox = await page.locator('.hero').boundingBox();
      // Prefer the card directly above the hero, then fall back to adjacent
      // slots if that column is empty or the drop is not accepted.
      const candidates = await page.evaluate(() => {
        const hero = document.querySelector('.hero')?.getBoundingClientRect();
        if (!hero) return [];
        const heroCenterX = hero.x + hero.width / 2;
        return [...document.querySelectorAll('.row.visible .slot')]
          .map((slot) => {
            const wrap = slot.querySelector('.card-wrap');
            if (!wrap || !wrap.querySelector('.card')) return null;
            const box = wrap.getBoundingClientRect();
            if (box.width <= 0 || box.height <= 0) return null;
            return {
              x: box.x,
              y: box.y,
              width: box.width,
              height: box.height,
              distance: Math.abs(box.x + box.width / 2 - heroCenterX),
            };
          })
          .filter(Boolean)
          .sort((a, b) => a.distance - b.distance);
      });
      if (candidates.length === 0) {
        throw new Error('no playable card found in the bottom visible row');
      }

      let changed = false;
      for (const cardBox of candidates) {
        await page.mouse.move(heroBox.x + heroBox.width / 2, Math.min(heroBox.y + heroBox.height / 2, 530));
        await page.mouse.down();
        await page.mouse.move(cardBox.x + cardBox.width / 2, cardBox.y + cardBox.height / 2, { steps: 15 });
        await page.mouse.up();
        try {
          await page.waitForFunction(
            (before) => document.querySelector('.board-content').innerText !== before,
            boardBefore,
            { timeout: 2500 },
          );
          changed = true;
          break;
        } catch {
          // Try the next candidate.
        }
      }
      if (!changed) throw new Error('no drop on the bottom visible row was accepted');
      await page.waitForTimeout(1500);
      await shot(STATE_CAPTURES[args.state]);
    }
  } finally {
    // Always close the browser, even if a selector times out or a drag fails.
    // Otherwise failed runs leave Chromium processes and memory behind.
    if (context) await context.close().catch(() => {});
    if (browser) await browser.close().catch(() => {});
    activeBrowser = null;
  }
}

main().catch((err) => {
  console.error(err && err.message ? err.message : err);
  process.exitCode = 1;
});
