#!/usr/bin/env python3
"""Shipping-leak gate (T039 acceptance): fail if lab-only symbols/strings
appear in a shipping binary (default desktop Release or Android libmain.so).

Usage: check_shipping.py <binary> [binary...]
Exit 0 = clean, 1 = forbidden lab surface found, 2 = usage/IO error.
"""

import sys
from pathlib import Path

FORBIDDEN = [
    b"debugAddItem",
    b"debugInjectCard",
    b"debugClearCard",
    b"debugConsumeCard",
    b"debugSetPlayer",
    b"debugRegenerate",
    b"debugApplyScenario",
    b"debugReloadData",
    b"debugExportScenario",
    b"debugSnapshot",
    b"parseScenario",
    b"scenarioToJson",
    b"applyScenarioOperations",
    b"reloadTexture",
    b"reloadSound",
    b"reloadFont",
    b"reloadByPath",
    b"TraceWriter",
    b"DebugOverlay",
    b"PollingWatcher",
    b"drawDebugBoard",
    b"exported-board",
    b"failed to reload",
    b"addItem '",
    b"starting item '",
    b"CARDGAME_TRACE_FILE",
    b"build/debug/trace.jsonl",
    b"GAME_TEST_SFX_DUMP_DIR",
    b"dumpSynthWavsFromEnv",
    b"SFX_DUMP",
    b"lab ready (F3)",
    b"regenerated seed 42",
]


def main(argv):
    if len(argv) < 2:
        print("usage: check_shipping.py <binary> [binary...]", file=sys.stderr)
        return 2
    failures = 0
    for name in argv[1:]:
        path = Path(name)
        try:
            data = path.read_bytes()
        except OSError as exc:
            print(f"check-shipping: cannot read {name}: {exc}", file=sys.stderr)
            return 2
        hits = [pat.decode() for pat in FORBIDDEN if pat in data]
        if hits:
            failures += 1
            print(f"ERROR {name}: lab surface leaked into shipping binary: {hits}")
        else:
            print(f"OK {name}: no lab symbols/strings")
    print("check-shipping: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
