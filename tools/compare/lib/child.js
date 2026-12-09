'use strict';

// Bounded child processes: every command has a timeout and every process is
// killed as a process group (TERM, then KILL) so no orphan or zombie survives a
// failed comparison run.

const { spawn } = require('child_process');

const DEFAULT_TIMEOUT_MS = 15000;
const KILL_GRACE_MS = 3000;
const MAX_OUTPUT_BYTES = 64 * 1024;

function delay(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function isRunning(child) {
  return child.exitCode === null && child.signalCode === null;
}

function signalGroup(child, signal) {
  try {
    process.kill(-child.pid, signal);
  } catch (err) {
    if (err.code === 'ESRCH') return;
    try {
      child.kill(signal);
    } catch {
      // The process is already gone; nothing left to signal.
    }
  }
}

function waitForClose(child, timeoutMs) {
  return new Promise((resolve) => {
    if (!isRunning(child)) {
      resolve();
      return;
    }
    const timer = setTimeout(() => {
      child.removeListener('close', onClose);
      resolve();
    }, timeoutMs);
    function onClose() {
      clearTimeout(timer);
      resolve();
    }
    child.once('close', onClose);
  });
}

// Run a short-lived command with a hard timeout. Kills the whole process group
// on timeout or error so helpers such as xdotool cannot linger.
function run(command, args, options = {}) {
  const {
    timeoutMs = DEFAULT_TIMEOUT_MS,
    cwd,
    env,
    maxOutputBytes = MAX_OUTPUT_BYTES,
    allowFailure = false,
  } = options;

  return new Promise((resolve, reject) => {
    let child;
    try {
      child = spawn(command, args, {
        cwd,
        env,
        detached: true,
        stdio: ['ignore', 'pipe', 'pipe'],
      });
    } catch (err) {
      reject(err);
      return;
    }

    let stdout = '';
    let stderr = '';
    let settled = false;
    let timedOut = false;
    let timeoutTimer;
    let killTimer;

    const append = (current, chunk) => {
      const text = current + chunk.toString('utf8');
      return text.length > maxOutputBytes ? text.slice(-maxOutputBytes) : text;
    };
    child.stdout.on('data', (chunk) => {
      stdout = append(stdout, chunk);
    });
    child.stderr.on('data', (chunk) => {
      stderr = append(stderr, chunk);
    });

    const settle = (err) => {
      if (settled) return;
      settled = true;
      clearTimeout(timeoutTimer);
      clearTimeout(killTimer);
      if (err) reject(err);
      else resolve({ code: child.exitCode ?? 0, stdout, stderr });
    };

    child.on('error', (err) => settle(err));
    child.on('close', (code, signal) => {
      if (timedOut) {
        settle(new Error(`${command} timed out after ${timeoutMs}ms${signal ? ` (${signal})` : ''}`));
      } else if (signal) {
        settle(new Error(`${command} exited on signal ${signal}`));
      } else if (code !== 0 && !allowFailure) {
        const detail = stderr.trim() || stdout.trim();
        settle(new Error(`${command} exited with code ${code}${detail ? `: ${detail}` : ''}`));
      } else {
        settle(null);
      }
    });

    timeoutTimer = setTimeout(() => {
      timedOut = true;
      signalGroup(child, 'SIGTERM');
      killTimer = setTimeout(() => {
        if (isRunning(child)) signalGroup(child, 'SIGKILL');
      }, KILL_GRACE_MS);
    }, timeoutMs);
  });
}

// Spawn a long-lived process (the game) with an explicit stop() that always
// reaps it: graceful TERM first, KILL if it does not exit in time.
function spawnManaged(command, args, options = {}) {
  const child = spawn(command, args, {
    cwd: options.cwd,
    env: options.env,
    detached: true,
    stdio: 'ignore',
  });

  let spawnError = null;
  child.on('error', (err) => {
    spawnError = err;
  });

  const ready = new Promise((resolve, reject) => {
    child.once('spawn', () => resolve());
    child.on('error', reject);
  });

  let stopping = false;
  return {
    child,
    ready,
    spawnError: () => spawnError,
    async stop(graceMs = KILL_GRACE_MS) {
      if (stopping) return;
      stopping = true;
      if (spawnError || !isRunning(child)) return;
      signalGroup(child, 'SIGTERM');
      await waitForClose(child, graceMs);
      if (isRunning(child)) {
        signalGroup(child, 'SIGKILL');
        await waitForClose(child, 2000);
      }
    },
  };
}

module.exports = { run, spawnManaged, delay, DEFAULT_TIMEOUT_MS };
