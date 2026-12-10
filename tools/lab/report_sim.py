#!/usr/bin/env python3
"""Offline Monte Carlo report (T039 slice h).

Reads balance_sim JSONL (header + run records) and reports the predeclared
primary metric (win rate, Wilson 95% CI), run-length stats, and per-level
at-risk reach rates (denominator = runs that reached that level's board).
With --compare it reports paired-seed A/B deltas with paired-bootstrap
CIs (deterministic resampling seed). Reports are offline by design; ImPlot-
style live plots are not used for aggregate claims.

Examples:
  python3 tools/lab/report_sim.py build/debug/sim-a.jsonl
  python3 tools/lab/report_sim.py build/debug/sim-a.jsonl \
      --compare build/debug/sim-b.jsonl --plot build/debug/sim.png
"""

import argparse
import json
import math
import random
import statistics
import sys
from pathlib import Path


def load_jsonl(path):
    header = None
    runs = []
    seen_seeds = set()
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line:
                continue
            rec = json.loads(line)
            if rec.get("record") == "header":
                header = rec
            elif rec.get("record") == "run":
                seed = rec.get("seed")
                if type(seed) is not int:
                    raise ValueError(f"{path}: run record without integer seed: {rec!r}")
                if seed in seen_seeds:
                    raise ValueError(f"{path}: duplicate seed {seed}")
                seen_seeds.add(seed)
                runs.append(rec)
    return header, runs


def wilson(successes, n, z=1.96):
    if n == 0:
        return (0.0, 0.0, 1.0)
    p = successes / n
    denom = 1.0 + z * z / n
    center = (p + z * z / (2 * n)) / denom
    half = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / denom
    return p, max(0.0, center - half), min(1.0, center + half)


def summarize(label, header, runs):
    lines = [f"== {label} =="]
    if header:
        lines.append(
            "hero={hero} bot={bot} runs={runs} seed_start={seed} "
            "streams={streams} v{rngv} overrides={ov}".format(
                hero=header.get("hero"),
                bot=header.get("bot"),
                runs=header.get("runs"),
                seed=header.get("seed_start"),
                streams=",".join(header.get("streams", [])),
                rngv=header.get("rng_streams_version"),
                ov=header.get("level_overrides"),
            )
        )
    n = len(runs)
    wins = sum(1 for r in runs if r.get("won"))
    stalls = sum(1 for r in runs if r.get("stalled"))
    p, lo, hi = wilson(wins, n)
    lines.append(f"primary win_rate: {wins}/{n} = {p:.3f}  Wilson95 [{lo:.3f}, {hi:.3f}]")
    lines.append(f"stalls: {stalls} ({stalls / n:.1%})" if n else "stalls: 0")
    if runs:
        steps = [r.get("steps", 0) for r in runs]
        lines.append(
            f"steps: mean {statistics.mean(steps):.1f} median {statistics.median(steps):.0f} "
            f"max {max(steps)}"
        )
        lines.append(
            f"final gold mean {statistics.mean(r.get('gold', 0) for r in runs):.1f}  "
            f"score mean {statistics.mean(r.get('score', 0) for r in runs):.1f}"
        )
    start_level = 1
    if header and type(header.get("start_level")) is int:
        start_level = header["start_level"]
    lines.append("per-level at-risk reach (denominator = runs reaching that level):")
    at_risk = n
    for level in range(6):
        if level + 1 < start_level:
            lines.append(f"  level {level + 1}: \u2014 (before start level {start_level})")
            continue
        reached = sum(1 for r in runs if (r.get("reached_levels") or [False] * 6)[level])
        if at_risk == 0:
            lines.append(f"  level {level + 1}: \u2014 (no runs reached previous level)")
        else:
            lines.append(f"  level {level + 1}: reached {reached}/{at_risk} ({reached / at_risk:.1%})")
        at_risk = reached
    return "\n".join(lines)


def bootstrap_delta_ci(deltas, seed=42, iterations=2000):
    if not deltas:
        return (0.0, 0.0, 0.0)
    rng = random.Random(seed)
    means = []
    n = len(deltas)
    for _ in range(iterations):
        sample = [deltas[rng.randrange(n)] for _ in range(n)]
        means.append(sum(sample) / n)
    means.sort()
    lo = means[int(0.025 * (len(means) - 1))]
    hi = means[int(0.975 * (len(means) - 1))]
    return sum(deltas) / n, lo, hi


def compare(a_header, a_runs, b_header, b_runs):
    # Compatibility: paired deltas are only meaningful over the same hero,
    # stream version/mode and start level. Bot/overrides may differ — that
    # is the A/B variable being measured.
    for field in ("hero", "rng_streams_version", "legacy_single_stream", "start_level"):
        a_val = (a_header or {}).get(field, 1 if field == "start_level" else None)
        b_val = (b_header or {}).get(field, 1 if field == "start_level" else None)
        if a_val != b_val:
            raise ValueError(
                f"incompatible headers for paired compare: {field} {a_val!r} != {b_val!r}"
            )
    a_by_seed = {r["seed"]: r for r in a_runs}
    b_by_seed = {r["seed"]: r for r in b_runs}
    paired = sorted(set(a_by_seed) & set(b_by_seed))
    lines = [f"== paired A/B over {len(paired)} shared seeds =="]
    if not paired:
        lines.append("no shared seeds; paired deltas unavailable")
        return "\n".join(lines)
    win_deltas = [
        (1.0 if b_by_seed[s].get("won") else 0.0) - (1.0 if a_by_seed[s].get("won") else 0.0)
        for s in paired
    ]
    step_deltas = [
        float(b_by_seed[s].get("steps", 0)) - float(a_by_seed[s].get("steps", 0)) for s in paired
    ]
    mean, lo, hi = bootstrap_delta_ci(win_deltas)
    lines.append(f"primary delta win_rate (B-A): {mean:+.3f}  paired-bootstrap95 [{lo:+.3f}, {hi:+.3f}]")
    mean, lo, hi = bootstrap_delta_ci(step_deltas)
    lines.append(f"delta steps (B-A): {mean:+.1f}  paired-bootstrap95 [{lo:+.1f}, {hi:+.1f}]")
    return "\n".join(lines)


def plot_runs(runs_a, runs_b, out_path):
    try:
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("plot skipped: matplotlib unavailable (pip install matplotlib)", file=sys.stderr)
        return
    fig, axes = plt.subplots(1, 2, figsize=(10, 4))
    for ax, runs, label in ((axes[0], runs_a, "A"), (axes[1], runs_b or runs_a, "B" if runs_b else "A")):
        if not runs:
            continue
        steps = [r.get("steps", 0) for r in runs]
        ax.hist(steps, bins=20, alpha=0.7)
        ax.set_title(f"{label} steps (n={len(runs)})")
        ax.set_xlabel("steps")
        ax.set_ylabel("runs")
    fig.tight_layout()
    fig.savefig(out_path, dpi=120)
    print(f"plot written: {out_path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sim_jsonl")
    parser.add_argument("--compare", default=None, help="second JSONL for paired A/B")
    parser.add_argument("--plot", default=None, help="optional PNG output (matplotlib)")
    args = parser.parse_args()

    try:
        header_a, runs_a = load_jsonl(args.sim_jsonl)
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print(f"report_sim: cannot read {args.sim_jsonl}: {exc}", file=sys.stderr)
        return 2
    print(summarize(str(args.sim_jsonl), header_a, runs_a))

    runs_b = None
    if args.compare:
        try:
            header_b, runs_b = load_jsonl(args.compare)
        except (OSError, json.JSONDecodeError, ValueError) as exc:
            print(f"report_sim: cannot read {args.compare}: {exc}", file=sys.stderr)
            return 2
        print(summarize(str(args.compare), header_b, runs_b))
        try:
            print(compare(header_a, runs_a, header_b, runs_b))
        except ValueError as exc:
            print(f"report_sim: {exc}", file=sys.stderr)
            return 2

    if args.plot:
        plot_runs(runs_a, runs_b, args.plot)
    return 0


if __name__ == "__main__":
    sys.exit(main())
