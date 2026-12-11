#!/usr/bin/env python3
"""Asset gate for Drop the Volunteer (T039 slice b, T046, T047).

Cross-checks three views of the shipped binary assets that must agree:
  1. files present under assets/img|fonts (desktop directory scan),
  2. the checked-in Android manifest arrays in src/core/resource.cpp,
  3. the sha256 licence/inventory freeze in ASSETS.md.

Audio is not an asset any more (T046): all eight SFX are synthesized
at load time by src/logic/sfx_synth.cpp and gated by
src/logic/test_sfx_synth.cpp, so no audio kind appears in any view.

Fonts are tracked OFL statics (T047): the two subsetted Alegreya TTFs
and their OFL text under assets/fonts/ must be tracked by git,
the directory must contain exactly those files, and every FntKeys
value in src/core/res_keys.h / key used in typography.cpp
getStyleDef() must resolve to a tracked file present in both the
desktop scan set and the Android manifest.

Modes:
  (default)        verify everything, exit 1 on errors
  --freeze         rewrite ASSETS.md with current sha256 sums (after the
                   licence inventory in NOTICE has been reviewed)

Exit 0 = pass (warnings allowed), 1 = errors, 2 = usage/IO error.
"""

import argparse
import hashlib
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_data import collect_sprite_refs, load_json, png_size  # noqa: E402

EXPECTED_FONTS = {
    "assets/fonts/Alegreya-Regular.ttf",
    "assets/fonts/Alegreya-Bold.ttf",
    "assets/fonts/OFL-Alegreya.txt",
}
EXPECTED_FONT_TTFS = {p for p in EXPECTED_FONTS if p.endswith(".ttf")}
# resource.cpp fontSpecForKey branch -> codepoint array name, per font stem.
EXPECTED_FONT_CODEPOINT_ARRAYS = {
    "Alegreya-Regular": "kAlegreyaRegularCodepoints",
    "Alegreya-Bold": "kAlegreyaBoldCodepoints",
}


def android_manifest(source):
    text = (source / "src" / "core" / "resource.cpp").read_text(encoding="utf-8")
    entries = {}
    for kind, var in (("img", "kAndroidTextures"), ("fonts", "kAndroidFonts")):
        match = re.search(var + r"[^=]*=\s*\{(.*?)\};", text, re.S)
        entries[kind] = re.findall(r'"([^"]+)"', match.group(1)) if match else []
    return entries


def disk_assets(source):
    found = {}
    for kind, pattern in (("img", "*.png"), ("fonts", "*.ttf")):
        directory = source / "assets" / kind
        found[kind] = {
            f"assets/{kind}/{p.name}" for p in sorted(directory.glob(pattern))
        } if directory.exists() else set()
    return found


def font_dir_files(source):
    directory = source / "assets" / "fonts"
    if not directory.exists():
        return set()
    return {
        f"assets/fonts/{p.relative_to(directory).as_posix()}"
        for p in sorted(directory.rglob("*")) if p.is_file()
    }


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def inventory_rows(source):
    rows = {}
    duplicates = []
    inventory = source / "ASSETS.md"
    if not inventory.exists():
        return rows, duplicates
    for line in inventory.read_text(encoding="utf-8").splitlines():
        match = re.match(r"\|\s*`(assets/[^`]+)`\s*\|\s*([0-9a-f]{64})\s*\|", line)
        if match:
            if match.group(1) in rows:
                duplicates.append(match.group(1))
            rows[match.group(1)] = match.group(2)
    return rows, duplicates


def strip_line_comments(text):
    return re.sub(r"//[^\n]*", "", text)


def stray_audio_files(source):
    """T046: audio is synthesized code, so assets/audio must not exist.

    A stray directory (gitignored, easy to recreate locally) would
    otherwise be silently staged into the APK / ignored by --freeze
    while violating the zero-shipped-audio-bytes constraint.
    """
    directory = source / "assets" / "audio"
    if not directory.exists():
        return []
    files = sorted(p.name for p in directory.rglob("*") if p.is_file())
    return files if files else ["<empty directory>"]


def font_subdirs(source):
    directory = source / "assets" / "fonts"
    if not directory.exists():
        return []
    return [
        f"assets/fonts/{d.relative_to(directory).as_posix()}"
        for d in sorted(directory.rglob("*")) if d.is_dir()
    ]


def tracked_font_errors(source):
    """Positive tracked check: each expected font must be in the git
    index as a regular file whose blob matches the on-disk content
    (a path-only check would let freeze/verify agree on bytes that
    were never staged)."""
    errors = []
    try:
        run = subprocess.run(
            ["git", "ls-files", "-s", "--"] + sorted(EXPECTED_FONTS),
            cwd=source, capture_output=True, text=True, check=False,
        )
    except FileNotFoundError:
        print("check-assets: git not found; cannot verify tracked-font rule", file=sys.stderr)
        raise SystemExit(2)
    if run.returncode != 0:
        return ["tracked-font check: git ls-files failed (not a git checkout?)"]
    indexed = {}
    for line in run.stdout.splitlines():
        meta, _, path = line.partition("\t")
        parts = meta.split()
        if len(parts) >= 2:
            indexed[path] = (parts[0], parts[1])
    for rel in sorted(EXPECTED_FONTS):
        if rel not in indexed:
            errors.append(f"{rel}: expected tracked OFL font is not tracked by git")
            continue
        mode, blob = indexed[rel]
        on_disk = source / rel
        if mode == "120000" or on_disk.is_symlink():
            errors.append(f"{rel}: tracked font must be a regular file, not a symlink")
            continue
        if on_disk.exists():
            hashed = subprocess.run(
                ["git", "hash-object", "--", rel],
                cwd=source, capture_output=True, text=True, check=False,
            )
            if hashed.returncode == 0 and hashed.stdout.strip() != blob:
                errors.append(
                    f"{rel}: on-disk content differs from the tracked (index) blob; stage the file"
                )
    return errors


def font_key_errors(source, manifest_fonts, disk_fonts):
    """T047: FntKeys definitions/usages must resolve to shipped fonts,
    every defined key must be used, fontSpecForKey must map each key to
    its own codepoint array, and each font's atlas size must cover the
    largest style size that uses it."""
    errors = []
    res_keys_path = source / "src" / "core" / "res_keys.h"
    if not res_keys_path.exists():
        return [f"{res_keys_path}: missing (FntKeys cross-check)"]
    text = strip_line_comments(res_keys_path.read_text(encoding="utf-8"))
    match = re.search(r"namespace game::FntKeys\s*\{(.*?)\}", text, re.S)
    defined = {}
    if match:
        for ident, value in re.findall(r'(\w+)\s*=\s*"([^"]+)"', match.group(1)):
            defined[ident] = value
    if not defined:
        return ["src/core/res_keys.h: no FntKeys values parsed"]
    for ident, value in sorted(defined.items()):
        rel = f"assets/fonts/{value}.ttf"
        if rel not in EXPECTED_FONT_TTFS:
            errors.append(f"FntKeys::{ident} = {value!r}: no such expected tracked font {rel}")
        if rel not in manifest_fonts:
            errors.append(f"FntKeys::{ident} ({rel}): missing from Android manifest kAndroidFonts")
        if rel not in disk_fonts:
            errors.append(f"FntKeys::{ident} ({rel}): missing from desktop scan set (assets/fonts/*.ttf)")
    defined_values = set(defined.values())
    for rel in sorted(EXPECTED_FONT_TTFS):
        stem = rel[len("assets/fonts/"):-len(".ttf")]
        if stem not in defined_values:
            errors.append(f"{rel}: no FntKeys value resolves to this tracked font")

    # Every FntKeys:: use in src/ must be defined; every defined key must
    # be used somewhere (a defined-but-unused alias is drift).
    used_anywhere = set()
    src_dir = source / "src"
    if src_dir.exists():
        for path in sorted(src_dir.rglob("*")):
            if path.is_file() and path.suffix in (".cpp", ".h"):
                found = set(re.findall(r"FntKeys::(\w+)", strip_line_comments(path.read_text(encoding="utf-8", errors="replace"))))
                used_anywhere |= found
                for ident in sorted(found - set(defined)):
                    errors.append(f"{path.relative_to(source).as_posix()}: uses undefined FntKeys::{ident}")
    for ident in sorted(set(defined) - used_anywhere):
        errors.append(f"FntKeys::{ident}: defined in res_keys.h but never used in src/")

    # Style sizes per key (typography.cpp getStyleDef) and per-key atlas
    # specs (resource.cpp fontSpecForKey branch -> atlas + codepoint array).
    typo_path = source / "src" / "core" / "typography.cpp"
    if not typo_path.exists():
        errors.append("src/core/typography.cpp: missing (FntKeys cross-check)")
        return errors
    typo_text = strip_line_comments(typo_path.read_text(encoding="utf-8"))
    style_sizes = {}
    for ident, size in re.findall(r"FntKeys::(\w+),\s*([0-9]*\.?[0-9]+)f", typo_text):
        style_sizes[ident] = max(style_sizes.get(ident, 0.0), float(size))
    resource_path = source / "src" / "core" / "resource.cpp"
    resource_text = strip_line_comments(resource_path.read_text(encoding="utf-8")) if resource_path.exists() else ""
    for ident, value in sorted(defined.items()):
        branch = re.search(
            r"FntKeys::" + re.escape(ident) + r"\)\s*\{.*?return\s*\{\s*(\d+),\s*(k\w+)",
            resource_text, re.S,
        )
        if not branch:
            errors.append(f"src/core/resource.cpp: fontSpecForKey has no branch for FntKeys::{ident}")
            continue
        atlas = int(branch.group(1))
        expected_array = EXPECTED_FONT_CODEPOINT_ARRAYS.get(value)
        if branch.group(2) != expected_array:
            errors.append(
                f"src/core/resource.cpp: FntKeys::{ident} maps to {branch.group(2)}, expected {expected_array}"
            )
        biggest = style_sizes.get(ident)
        if biggest is not None and atlas < biggest:
            errors.append(
                f"FntKeys::{ident}: atlas size {atlas} < largest style size {biggest:g} in typography.cpp"
            )
    return errors


def freeze(source):
    stray = stray_audio_files(source)
    if stray:
        print(
            "check-assets: refusing to freeze: stray audio files must not "
            f"exist under assets/audio/ (T046 synthesized audio): {stray}",
            file=sys.stderr,
        )
        return 1
    stray_fonts = sorted(font_dir_files(source) - EXPECTED_FONTS)
    missing_fonts = sorted(EXPECTED_FONTS - font_dir_files(source))
    subdirs = font_subdirs(source)
    if stray_fonts or missing_fonts or subdirs:
        print(
            "check-assets: refusing to freeze: assets/fonts/ must contain "
            f"exactly the tracked OFL fonts (T047); stray: {stray_fonts}, "
            f"missing: {missing_fonts}, subdirs: {subdirs}",
            file=sys.stderr,
        )
        return 1
    tracked_errors = tracked_font_errors(source)
    key_errors = font_key_errors(source, set(android_manifest(source)["fonts"]), disk_assets(source)["fonts"])
    if tracked_errors or key_errors:
        print(
            "check-assets: refusing to freeze: tracked-font/FntKeys checks failed: "
            f"{tracked_errors + key_errors}",
            file=sys.stderr,
        )
        return 1
    inventory = source / "ASSETS.md"
    disk = disk_assets(source)
    all_files = sorted(set().union(*disk.values(), EXPECTED_FONTS)) if disk else []
    lines = [
        "# Shipped asset inventory (checksum freeze)",
        "",
        "Generated by `python3 tools/lab/check_assets.py --freeze`.",
        "Licence review lives in NOTICE; fonts are tracked OFL subsetted",
        "statics with their licence texts (T047) and are frozen like images.",
        "",
        "| File | sha256 |",
        "|---|---|",
    ]
    for rel in all_files:
        lines.append(f"| `{rel}` | {sha256_of(source / rel)} |")
    lines.append("")
    inventory.write_text("\n".join(lines), encoding="utf-8")
    print(f"check-assets: froze {len(all_files)} files into ASSETS.md")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-dir", default=".", help="repository root")
    parser.add_argument("--freeze", action="store_true", help="rewrite ASSETS.md inventory")
    args = parser.parse_args()
    source = Path(args.source_dir)

    if args.freeze:
        return freeze(source)

    errors = []
    warnings = []

    stray_audio = stray_audio_files(source)
    if stray_audio:
        errors.append(
            "assets/audio/: must not exist (T046 synthesized audio, zero "
            f"shipped audio bytes); stray files: {stray_audio}"
        )

    manifest = android_manifest(source)
    disk = disk_assets(source)
    for kind in ("img", "fonts"):
        found_list = manifest[kind]
        if len(found_list) != len(set(found_list)):
            errors.append(f"Android manifest {kind}: duplicate entries")
        found = set(found_list)
        only_disk = disk[kind] - found
        only_manifest = found - disk[kind]
        for rel in sorted(only_disk):
            errors.append(f"{rel}: on disk but missing from Android manifest")
        for rel in sorted(only_manifest):
            errors.append(f"{rel}: in Android manifest but missing on disk")

    # T047 font policy: exact set under assets/fonts/, positive tracked
    # check per expected file, and FntKeys resolution into both manifests.
    fonts_on_disk = font_dir_files(source)
    for rel in sorted(fonts_on_disk - EXPECTED_FONTS):
        errors.append(f"{rel}: stray file under assets/fonts/ (only the tracked OFL fonts belong there)")
    for rel in sorted(EXPECTED_FONTS - fonts_on_disk):
        errors.append(f"{rel}: expected tracked OFL font missing from assets/fonts/")
    for rel in font_subdirs(source):
        errors.append(f"{rel}: subdirectory under assets/fonts/ (fonts are flat files only)")
    errors.extend(tracked_font_errors(source))
    errors.extend(font_key_errors(source, set(manifest["fonts"]), disk["fonts"]))

    # Format signatures.
    for rel in sorted(disk["img"]):
        if png_size(source / rel) is None:
            errors.append(f"{rel}: invalid PNG (bad signature/IHDR)")
    for rel in sorted(disk["fonts"]):
        with open(source / rel, "rb") as fh:
            head = fh.read(4)
        if head not in (b"\x00\x01\x00\x00", b"OTTO", b"true", b"ttcf"):
            errors.append(f"{rel}: invalid TTF sfnt version")

    # Sprite rectangles stay inside the atlas (shared with check-data).
    atlas = source / "assets" / "img" / "cards.png"
    atlas_size = png_size(atlas) if atlas.exists() else None
    if atlas_size is None:
        errors.append(f"{atlas}: missing or invalid PNG atlas")
    docs_errors = []
    cards = load_json(source / "assets/data/cards.json", docs_errors)
    items = load_json(source / "assets/data/items.json", docs_errors)
    heroes = load_json(source / "assets/data/heroes.json", docs_errors)
    errors.extend(docs_errors)
    refs = collect_sprite_refs(cards, items, heroes)
    if atlas_size:
        aw, ah = atlas_size
        for where, sp in refs:
            x, y = sp.get("x"), sp.get("y")
            w, h = sp.get("w"), sp.get("h")
            ints_ok = all(type(v) is int for v in (x, y)) and all(
                v is None or type(v) is int for v in (w, h)
            )
            wv = w if type(w) is int else 0
            hv = h if type(h) is int else 0
            if not ints_ok or x < 0 or y < 0 or x >= aw or y >= ah or wv < 0 or hv < 0 or x + wv > aw or y + hv > ah or (("w" in sp or "h" in sp) and (wv <= 0 or hv <= 0)):
                errors.append(f"{where}: sprite rect outside atlas {aw}x{ah}")

    # Inventory freeze agreement. The freeze covers images, font TTFs and
    # the OFL texts (the texts are excluded only from the Android
    # manifest comparison above, never from the freeze).
    frozen, frozen_duplicates = inventory_rows(source)
    for rel in sorted(set(frozen_duplicates)):
        errors.append(f"{rel}: duplicate row in ASSETS.md inventory freeze")
    all_disk = set().union(*disk.values(), fonts_on_disk) if disk else set()
    expected = all_disk
    if not frozen:
        errors.append("ASSETS.md: no inventory freeze found (run check_assets.py --freeze)")
    else:
        for rel in sorted(expected - set(frozen)):
            errors.append(f"{rel}: missing from ASSETS.md inventory freeze")
        for rel in sorted(set(frozen) - all_disk):
            errors.append(f"{rel}: in ASSETS.md but no longer on disk")
        for rel, digest in sorted(frozen.items()):
            if rel in all_disk and sha256_of(source / rel) != digest:
                errors.append(f"{rel}: sha256 drift vs ASSETS.md freeze")

    for w in warnings:
        print(f"WARN  {w}")
    for e in errors:
        print(f"ERROR {e}")
    status = "FAIL" if errors else "PASS"
    print(
        f"check-assets: {status} ({len(errors)} errors, {len(warnings)} warnings, "
        f"{len(all_disk)} files, {len(refs)} sprite refs)"
    )
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
