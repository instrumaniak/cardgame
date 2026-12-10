#!/usr/bin/env python3
"""Offline data gate for Drop the Volunteer (T039 slice b).

Canonical gate: Draft 2020-12 schemas in schemas/ validated with the
jsonschema library when available (pinned in tools/lab/requirements.txt),
plus hand-written semantic checks JSON Schema cannot express (cross-file
slugs, sprite bounds vs the atlas PNG, level/monster coverage).

Exit 0 = pass (warnings allowed), 1 = validation errors, 2 = usage/IO error
(missing jsonschema without --allow-semantic-only, unreadable inputs).
"""

import argparse
import json
import struct
import sys
from pathlib import Path


def is_int(value):
    return type(value) is int


def png_size(path):
    """Return (width, height) from a PNG IHDR, or None if not a PNG."""
    with open(path, "rb") as fh:
        header = fh.read(33)
    if len(header) < 33 or header[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    if header[12:16] != b"IHDR":
        return None
    width, height = struct.unpack(">II", header[16:24])
    return width, height


def collect_sprite_refs(cards, items, heroes):
    """Yield (where, sprite-dict) for every atlas rectangle in the data."""
    refs = []
    if isinstance(cards, dict):
        monsters = cards.get("monsters", {})
        if isinstance(monsters, dict):
            for biome, entries in monsters.items():
                for e in entries or []:
                    if isinstance(e, dict) and isinstance(e.get("sprite"), dict):
                        refs.append((f"cards.monsters.{biome} v{e.get('value')}", e["sprite"]))
        for section in ("shields", "heals", "golds"):
            for e in cards.get(section, []) or []:
                if isinstance(e, dict) and isinstance(e.get("sprite"), dict):
                    refs.append((f"cards.{section} v{e.get('value')}", e["sprite"]))
    if isinstance(items, list):
        for e in items:
            if isinstance(e, dict) and isinstance(e.get("sprite"), dict):
                refs.append((f"items.{e.get('slug')}", e["sprite"]))
    if isinstance(heroes, list):
        for e in heroes:
            if isinstance(e, dict) and isinstance(e.get("sprite"), dict):
                refs.append((f"heroes.{e.get('slug')}", e["sprite"]))
    return refs


def load_json(path, errors):
    try:
        with open(path, encoding="utf-8") as fh:
            return json.load(fh)
    except FileNotFoundError:
        errors.append(f"{path}: missing file")
    except json.JSONDecodeError as exc:
        errors.append(f"{path}: malformed JSON ({exc})")
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-dir", default=".", help="repository root")
    parser.add_argument(
        "--data-dir",
        default=None,
        help="data directory to validate (default: <source-dir>/assets/data)",
    )
    parser.add_argument(
        "--allow-semantic-only",
        action="store_true",
        help="skip the Draft 2020-12 schema layer even if jsonschema is absent",
    )
    parser.add_argument(
        "--atlas",
        default=None,
        help="atlas PNG for sprite bounds (default: <source-dir>/assets/img/cards.png)",
    )
    args = parser.parse_args()

    source = Path(args.source_dir)
    data_dir = Path(args.data_dir) if args.data_dir else source / "assets" / "data"
    schema_dir = source / "schemas"
    atlas = Path(args.atlas) if args.atlas else source / "assets" / "img" / "cards.png"

    errors = []
    warnings = []
    docs = {}
    for name in ("cards", "items", "heroes", "levels", "biomes"):
        docs[name] = load_json(data_dir / f"{name}.json", errors)

    # --- Schema layer (Draft 2020-12 when jsonschema is available) ---
    try:
        import importlib.metadata

        import jsonschema
        from jsonschema import Draft202012Validator

        try:
            validator_note = f"jsonschema {importlib.metadata.version('jsonschema')}"
        except importlib.metadata.PackageNotFoundError:
            validator_note = "jsonschema present"
    except ImportError:
        Draft202012Validator = None
        validator_note = "jsonschema unavailable"
        if not args.allow_semantic_only:
            print(
                "check-data: jsonschema is required for the canonical schema gate "
                "(pip install -r tools/lab/requirements.txt) or pass --allow-semantic-only",
                file=sys.stderr,
            )
            return 2

    for name, doc in docs.items():
        if doc is None or Draft202012Validator is None:
            continue
        schema_path = schema_dir / f"{name}.schema.json"
        if not schema_path.exists():
            errors.append(f"{schema_path}: missing schema")
            continue
        schema = load_json(schema_path, errors)
        if schema is None:
            continue
        validator = Draft202012Validator(schema)
        for err in sorted(validator.iter_errors(doc), key=lambda e: list(e.path)):
            where = "$" + "".join(
                f"[{p}]" if isinstance(p, int) else f".{p}" for p in err.path
            )
            errors.append(f"{data_dir}/{name}.json: {where} {err.message}")

    # --- Semantic layer ---
    cards, items, heroes = docs["cards"], docs["items"], docs["heroes"]
    levels, biomes = docs["levels"], docs["biomes"]

    atlas_size = png_size(atlas) if atlas.exists() else None
    if atlas_size is None:
        errors.append(f"{atlas}: missing or invalid PNG atlas")
    refs = collect_sprite_refs(cards, items, heroes)
    if atlas_size:
        aw, ah = atlas_size
        for where, sp in refs:
            x, y = sp.get("x"), sp.get("y")
            w, h = sp.get("w"), sp.get("h")
            if not is_int(x) or not is_int(y) or (w is not None and not is_int(w)) or (h is not None and not is_int(h)):
                errors.append(f"{where}: sprite fields must be integers")
                continue
            # w/h are optional in the schema (heroes): fall back to a point.
            w = w if is_int(w) else 0
            h = h if is_int(h) else 0
            if x < 0 or y < 0 or x >= aw or y >= ah or (w == 0 and h == 0 and "w" in sp) or w < 0 or h < 0 or x + w > aw or y + h > ah:
                errors.append(
                    f"{where}: sprite rect ({x},{y},{w},{h}) outside atlas {aw}x{ah}"
                )

    # Card value coverage + duplicates: shields/heals/golds must define
    # values 1..9 exactly once; monsters exactly once per (biome, value).
    if isinstance(cards, dict):
        for section in ("shields", "heals", "golds"):
            seen_values = set()
            for e in cards.get(section, []) or []:
                if not isinstance(e, dict):
                    continue
                v = e.get("value")
                if v in seen_values:
                    errors.append(f"cards.{section}: duplicate value {v}")
                seen_values.add(v)
            missing = [v for v in range(1, 10) if v not in seen_values]
            if missing:
                errors.append(f"cards.{section}: missing values {missing}")
        monsters = cards.get("monsters", {})
        if isinstance(monsters, dict):
            for biome, entries in monsters.items():
                seen_values = set()
                for e in entries or []:
                    if not isinstance(e, dict):
                        continue
                    v = e.get("value")
                    if v in seen_values:
                        errors.append(f"cards.monsters.{biome}: duplicate value {v}")
                    seen_values.add(v)

    # Item/hero slug uniqueness and starting-item references.
    item_by_slug = {}
    if isinstance(items, list):
        for e in items:
            if not isinstance(e, dict):
                continue
            slug = e.get("slug")
            if slug in item_by_slug:
                errors.append(f"items: duplicate slug '{slug}'")
            item_by_slug[slug] = e
    if isinstance(heroes, list):
        seen = set()
        for e in heroes:
            if not isinstance(e, dict):
                continue
            slug = e.get("slug")
            if slug in seen:
                errors.append(f"heroes: duplicate slug '{slug}'")
            seen.add(slug)
            counts = {}
            for item_slug in e.get("starting_items", []) or []:
                counts[item_slug] = counts.get(item_slug, 0) + 1
                if item_slug not in item_by_slug:
                    errors.append(f"heroes.{slug}: unknown starting item '{item_slug}'")
                elif counts[item_slug] > 1 and not item_by_slug[item_slug].get(
                    "allow_multiple", True
                ):
                    errors.append(
                        f"heroes.{slug}: repeated starting item '{item_slug}' but allow_multiple=false"
                    )

    # Levels: rates, cards-per-row, monster values, boss coverage.
    if isinstance(levels, list):
        if len(levels) != 6:
            errors.append(f"levels: expected 6 levels (MAX_LEVEL), got {len(levels)}")
        for idx, lvl in enumerate(levels, start=1):
            if not isinstance(lvl, dict):
                errors.append(f"levels[{idx}]: expected object")
                continue
            rates = [
                lvl.get(k) for k in ("monster_rate", "shield_rate", "heal_rate", "gold_rate", "item_rate")
            ]
            if not all(is_int(r) for r in rates):
                errors.append(f"levels[{idx}]: rates must be integers")
            elif any(r < 0 for r in rates) or sum(rates) <= 0:
                errors.append(f"levels[{idx}]: rates must be >= 0 with positive sum")
            rows = lvl.get("rows")
            if not is_int(rows) or not (1 <= rows <= 100):
                errors.append(f"levels[{idx}].rows: must be in [1,100]")
            nb = lvl.get("nb_cards_by_row", {})
            if not isinstance(nb, dict) or not nb:
                errors.append(f"levels[{idx}].nb_cards_by_row: expected object with weights")
            else:
                for k, v in nb.items():
                    if k not in ("1", "2", "3") or not is_int(v) or v < 0:
                        errors.append(f"levels[{idx}].nb_cards_by_row.{k}: invalid key/weight")
                if sum(v for v in nb.values() if is_int(v)) <= 0:
                    errors.append(f"levels[{idx}].nb_cards_by_row: weights must have positive sum")
            mv = lvl.get("monster_values")
            if isinstance(mv, dict):
                warnings.append(
                    f"levels[{idx}].monster_values: legacy object form; sorted keys used — migrate to array"
                )
                bad_keys = [k for k in mv.keys() if not str(k).isdigit()]
                bad_vals = [k for k, v in mv.items() if not is_int(v) or v < 0]
                if bad_keys or bad_vals or not mv:
                    errors.append(
                        f"levels[{idx}].monster_values: legacy keys/values must be non-negative ints (bad: {bad_keys + bad_vals})"
                    )
                mv_values = sorted(int(k) for k in mv.keys() if str(k).isdigit())
            elif isinstance(mv, list) and mv and all(is_int(v) and v >= 0 for v in mv):
                mv_values = mv
            elif isinstance(mv, list) and not mv:
                errors.append(f"levels[{idx}].monster_values: expected non-empty array")
            else:
                errors.append(f"levels[{idx}].monster_values: expected array of non-negative ints")
                mv_values = []
            if isinstance(cards, dict) and mv_values:
                # Exact-art coverage per fallback biome (warning only: the
                # closest-sprite fallback is an explicit ruling, not an error).
                monsters = cards.get("monsters", {})
                biome = {1: "forest", 2: "abyss"}.get(idx, "underworld")
                have = {e.get("value") for e in monsters.get(biome, []) if isinstance(e, dict)}
                for value in sorted(set(mv_values)):
                    if value not in have:
                        warnings.append(
                            f"levels[{idx}]: monster value {value} has no exact art in '{biome}' (closest-sprite fallback applies)"
                        )

    if isinstance(biomes, list):
        for e in biomes:
            if isinstance(e, dict) and not (is_int(e.get("level")) and e.get("level") in range(1, 7)):
                errors.append(f"biomes.{e.get('slug')}: level must be in [1,6]")

    for w in warnings:
        print(f"WARN  {w}")
    for e in errors:
        print(f"ERROR {e}")
    status = "FAIL" if errors else "PASS"
    print(
        f"check-data: {status} ({len(errors)} errors, {len(warnings)} warnings, "
        f"{len(refs)} sprite refs, atlas {atlas_size}, {validator_note})"
    )
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
