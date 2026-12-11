# T047: typography & fonts

## Status: done
## Phase: 6
## Critical: false

## Goal

Replace the pixel fonts (`PearSoda.ttf` display, `Zepto-Regular.ttf` body)
with a free/open-source font system, as the first step away from the
pixel-art aesthetic and toward readable typography. No image/art changes
in this task — fonts only.

**Decision locked 2026-12-11: the "2+1" pairing.** Two working families
plus one title-only accent, assigned by semantic layer:

- **Cinzel = ceremonial** — epic, carved, used rarely (titles only)
- **Fredoka = tangible game objects** — cards, numbers, buttons, names
- **Alegreya Sans = quiet information** — all reading text

Final style mapping (sizes are starting points to confirm by screenshot
after the swap; final sizes recorded in Notes):

| TextStyle | Font (static instance) | Size | Was |
|---|---|---|---|
| Title | Cinzel Bold (700) | 64 | PearSoda 64 |
| HomeTitle | Cinzel Bold (700) | 36 | Zepto 32 |
| Heading | Fredoka SemiBold (600) | 24 | Zepto 24 |
| Body | Alegreya Sans Regular (400) | 17 | Zepto 16 |
| Label | Alegreya Sans Bold (700) | 13 | Zepto 12 |
| CardStat | Fredoka SemiBold (600) | 32 | PearSoda 32 |
| CardName | Fredoka SemiBold (600) | 18 | PearSoda 20 |

Four font files total: `Cinzel-Bold.ttf`, `Fredoka-SemiBold.ttf`,
`AlegreyaSans-Regular.ttf`, `AlegreyaSans-Bold.ttf` — each SIL Open Font
License 1.1, shipped **subsetted to the Step 6 charset** (see Step 3 for
the decision and size budget), with its `OFL.txt` alongside.

This resolves the **font** licence blockers in `NOTICE`: Zepto-Regular
embeds "Do not redistribute or modify" (local-study builds only, must
never enter git) and PearSoda's redistribution rights are unverified.
OFL fonts may be committed to git, so a clean checkout will have working
*fonts* for the first time. It does **not** clear production
redistribution: `assets/img/` and `assets/data/` rights remain
unverified (see T046 scope note) and a clean checkout still lacks
images — "fonts cleared" is not "build cleared."

### Measured constraints driving the retune (2026-12-11 research)

Advance-width measurements from the actual font files, replaying the
current layout math (540×960 virtual canvas, board cards 148×194,
name width ≈111px, value badge ≈39.3×37px at board scale, description
wrap 460px):

- At the current CardName 20px, **every** normal font wraps
  "Minor healing potion" (longest displayed name, 20 chars) to 3 lines;
  PearSoda only fits 2 because its advances are unusually narrow
  (0.31–0.44em). Fredoka SemiBold fits 2 lines at ≤18px, breaks at 19px.
- 2-digit CardStat at 32px, **worst-case digit pairs** (Fredoka
  SemiBold recomputed: "22"/"88"/"20" ≈36.9px + 1.5px×2 outline against
  the 39.3px badge — fits with ~0–1px slack, *not* the comfort a sample
  pair like "14" (29.8px) suggests). Acceptance must screenshot the
  worst pairs. (Cinzel worst pair ≈41.8px — correctly excluded.)
- Cinzel is the widest display font measured ("Victory!" @64 = 301px,
  "Drop the volunteer" @36 = 399px — both fit the 540px canvas) but has
  no lowercase: lowercase keys render as small caps at ~0.71× cap
  height (OS/2 capHeight 700 / sxHeight 500 per 1000upem). Title/
  HomeTitle only, never CardName/CardStat/Body. Note the vertical
  squeeze: HomeTitle at y=44 with 36px + subtitle at 17px ends nominally
  at y≈99 against `HOME_DROP_Y=100` — capture must prove the gap
  (Step 7 allowance).
- X-heights: Fredoka ≈0.50em, Alegreya Sans ≈0.46em (smallest of the
  shortlist) — hence Body 17 and Label 13 instead of the current 16/12.
- Longest hero description @16px: Alegreya Sans 319px vs current Zepto
  360px — the +1px Body bump (339px @17) still fits the 460px wrap in
  one line.
- All four chosen fonts contain the full French test set
  (é è ê ë à â ä î ï ô ö ù û ü ç œ æ ÿ + capitals) — verified in the
  font files' cmaps. Charset caveats (review 2026-12-11): U+202F
  (narrow NBSP, correct before French `;:!?`) is absent from **all
  three** families — specify U+00A0 NBSP instead and test its spacing;
  €, curly quotes, dashes, ellipsis, bullet (U+2013/2014/2018/2019/
  201C/201D/2022/2026/20AC) are present and must be in the charset;
  data must be NFC-precomposed (raylib does no shaping/composition);
  missing glyphs render as "?" (raylib fallback), not blanks. Data
  files are ASCII-only today, but the UI has an `EN FR` indicator and
  `en`/`fr` account language (`src/render/menu_draw.cpp`,
  `src/logic/account.cpp`).
- raylib text path limitations (accepted, judged by screenshots):
  advances only — no kerning/ligatures/shaping, no hinting in
  stb_truetype, proportional figures everywhere (the hero "/max"
  suffix visibly shifts as HP digits change). Typography spacing is
  currently hardcoded 0.0f (`typography.cpp`); Cinzel tracking is a
  Step 8 decision.
- Physical-size disclosure: on a 393dp-wide phone the 540px canvas
  scales ≈0.728 dp/virtual-px, so Label 13 ≈ 9.5sp-equivalent and
  Body 17 ≈ 12.4sp-equivalent — Label remains below Android's 12sp
  body-text minimum, and system font scaling cannot reach a fixed
  render texture. The task makes no accessibility-compliance claim
  for Label; equivalents are recorded in Notes. Pre-existing contrast
  exceptions (DescriptionText ≈3.0:1, SmallStatGray "/max" ≈2.25:1,
  computed from `colors.h`) are out of scope and must not be silently
  certified by "legible" criteria.

## Depends On

(None)

Builds on: T033 (centralized typography system — this task only remaps
it), T040 (portrait 540×960 layout and current sizes), T039
(`check_assets.py` gate), T046 (precedent for replacing
rights-unverified shipped assets with committable replacements, and the
minimal-app-size objective this task must budget against).

## Spec References

- `specs/raylib-cpp/03-ui-systems.md` — Typography / Font Assignment /
  Text Styles tables (to be updated by this task)
- `specs/raylib-cpp/00-project-setup.md` — font asset layout/tree
  (`:47` "2 TTF fonts (PearSoda, Zepto)" — to be updated)
- `specs/tasks/T033-typography.md` — typography system this task remaps
- `specs/tasks/T002-asset-acquisition.md` — origin of PearSoda/Zepto
- `NOTICE`, `ASSETS.md`, `THIRD_PARTY_LICENSES` — licence status and
  inventory (to be updated)
- `docs/cardgame-lab.md` — Zepto no-redistribution gate (to be updated)
- `docs/android.md` — Zepto redistribution note (to be updated)
- Upstream fonts (SIL OFL 1.1):
  - https://fonts.google.com/specimen/Cinzel
  - https://fonts.google.com/specimen/Fredoka
  - https://fonts.google.com/specimen/Alegreya+Sans
  - `google/fonts` repo: `ofl/alegreyasans` ships true statics;
    `ofl/cinzel` and `ofl/fredoka` ship **variable fonts only** — do
    not look for statics there (see Step 2)

## Files to Create/Modify

### Create

- `assets/fonts/Cinzel-Bold.ttf` — static Bold instance (not variable),
  subsetted per Step 3
- `assets/fonts/Fredoka-SemiBold.ttf` — static SemiBold instance,
  subsetted per Step 3
- `assets/fonts/AlegreyaSans-Regular.ttf` — static Regular instance,
  subsetted per Step 3
- `assets/fonts/AlegreyaSans-Bold.ttf` — static Bold instance,
  subsetted per Step 3
- `assets/fonts/OFL-Cinzel.txt`, `assets/fonts/OFL-Fredoka.txt`,
  `assets/fonts/OFL-AlegreyaSans.txt` — upstream licence texts + copyright

### Modify

- `src/core/res_keys.h` — `FntKeys`: replace `PearSoda`/`Zepto` with the
  four new keys (exact filename stems via `keyFromPath`)
- `src/core/typography.h` — style comments (font + size per style)
- `src/core/typography.cpp` — `getStyleDef()` remap + retuned sizes
  (fallback style → `AlegreyaSansRegular`); public `TextStyle` API
  unchanged (per-style letterspacing only if the Step 8 decision adds it)
- `src/core/resource.cpp` — `kAndroidFonts` 2 → 4 entries; one shared
  `loadGameFont()` helper (beside `validFont()`) used at all three load
  sites (Android list, desktop scan, debug-tools reload):
  `LoadFontEx` with per-font atlas size + per-font codepoint lists,
  then mipmaps + trilinear filtering
- `src/render/card_draw.cpp` — CardName `lineHeight` (`22.0f * sf + 2.0f`)
  recalibrated for Fredoka 18px (target ≈ `19.0f * sf + 2.0f` =
  23.97px at board scale ≈1.33em); stale "PearSoda ink" comment fixed
- `src/render/hero_draw.cpp` — stale "(PearSoda)" comment fixed (no
  behaviour change; "/max" in CardName and scaled-HP clearance are
  acceptance checks, not code changes)
- `src/debug/debug_overlay.cpp` — `:252` currently loads
  `FntKeys::PearSoda` as primary font (default-font fallback only on
  failure): remap to `AlegreyaSansRegular`, keep the fallback. This was
  mislisted as "untouched" in the first draft of this task.
- `src/core/constants.h` — *conditional*: only if the Step 11 home
  capture shows the subtitle touching the drop card, adjust
  `HOME_TITLE_Y`/`HOME_DROP_Y` (see Step 7 allowance)
- `scripts/build-android-apk.sh` — restrict the fonts side of the
  manifest==disk diff (`:300-306`) to `-name '*.ttf'` so `OFL-*.txt`
  files pass the gate while still staging via `cp -R assets/.`
  (`:385`). **Was wrongly listed "verify, no change expected" in the
  first draft** — as written, OFL texts in `assets/fonts/` fail the build.
- `.gitignore` — replace blanket `assets/fonts/` with contents-rule +
  tracked exceptions (Step 4 exact pattern)
- `NOTICE` — replace Zepto/PearSoda entries (OFL entries incl.
  modification provenance for subsetted/instanced files, Condition 5
  carve-out from the project ARR `LICENSE`, Condition 4 endorsement
  sentence); amend the production prohibition to remove "font" and add
  the "fonts cleared ≠ images/data cleared" sentence
- `THIRD_PARTY_LICENSES` — append font entries (copyright, OFL 1.1,
  pointer to the full texts shipped in `assets/fonts/`); this file is
  staged into the APK's `assets/licences/`
- `ASSETS.md` — refreshed by `check_assets.py --freeze` after NOTICE
  review (TTFs + OFL texts hashed; see Step 10)
- `tools/lab/check_assets.py` — replace the Zepto rule at *every*
  touchpoint with the tracked-OFL-fonts policy (Step 10 enumerates them)
- `docs/cardgame-lab.md`, `docs/android.md`, `README.md` — font/licence
  notes and asset tree updates (`cardgame-lab.md:158` also misstates
  the `.gitignore` scope — fix while there)
- `specs/raylib-cpp/03-ui-systems.md` — Font Assignment + Text Styles
  tables, the embedded style snippet (also add the missing HomeTitle
  row), and the "PearSoda" mentions at `:117`, `:244`
- `specs/raylib-cpp/00-project-setup.md` — asset tree font line (`:47`)

### Conditional (only if the Step 8 RT-filter decision changes presentation)

- `src/core/layout.cpp` / `src/main.cpp` — render-texture filter change;
  otherwise record "NEAREST accepted" in Notes and touch nothing

### Remove (local files, gitignored — not a git deletion)

- `assets/fonts/PearSoda.ttf`, `assets/fonts/Zepto-Regular.ttf` — after
  archiving copies outside the repo (Step 1) and the new look is accepted

## Implementation Steps

1. **Baseline.** Native captures only (tools/compare cpp states:
   home/board/win/lose, animations settled) at 540×960 with current
   fonts. Record: pre-change font bytes (58,724 B total today), APK
   size if an APK is available (script prints it), and a cold-start /
   font-load log baseline for the Step 12 comparison. Archive
   `PearSoda.ttf` + `Zepto-Regular.ttf` outside the repo (rollback
   copies — both are gitignored, so deletion in Step 9 is otherwise
   irreversible).
2. **Acquire — pinned source per file, decided and recorded before
   download.** Accepted routes, in order: author-published static
   release; versioned `fonts.gstatic.com` TTF from the CSS2 API
   (`css2?family=…:wght@…` **without a browser UA** — a browser UA
   returns unicode-range woff2 subsets that silently drop latin-ext
   glyphs); or offline instancing of the `google/fonts` variable file
   with fontTools `varLib.instancer` (record tool version; Fredoka
   requires **both** axes pinned, `wght=600 wdth=100` — pinning wght
   alone leaves a partial variable font). Known state at planning
   (2026-12-11): `ofl/cinzel` and `ofl/fredoka` are variable-only;
   `ofl/alegreyasans` ships statics (~263,804 B / ~266,856 B, ~1,235
   cmap codepoints). CSS2-route sizes measured at planning: Cinzel
   Bold ≈46,124 B, Fredoka SemiBold ≈48,768 B, Alegreya Sans
   ≈163,460/166,900 B. Keep **all intermediates outside
   `assets/fonts/`** (e.g. `build/font-src/`) — the desktop scan loads
   every `*.ttf` there, so a leftover variable original becomes a stray
   shipped font. For each file record in Notes *before* copying in:
   URL, upstream version/commit, date, bytes, sha256 (verified by a
   second fetch), and the OFL.txt sha256. This mirrors the project's
   FetchContent `URL_HASH` policy (hash pinned before trust); the
   `check_assets.py --freeze` in Step 10 is the ongoing drift gate, not
   the authenticity proof.
3. **Validate + subset (one-time, offline — no build-time tooling).**
   Validate each source file with fontTools and record output: no
   `fvar` table (proves static), name IDs 1/2/4/14 match the claimed
   family/weight + OFL licence, `OS/2.fsType == 0`, cmap covers the
   French test set. This validation is a **security control**, not
   hygiene: the pinned raylib 6.0 bundles stb_truetype **v1.26**,
   affected by CVE-2026-18497 (CERT VU#987105, heap OOB read in
   `stbtt_GetGlyphShapeTT` on malformed TTF; stb upstream states no
   security guarantee for untrusted fonts). Once committed, these bytes
   are parsed on every install, so they must be proven benign *before*
   Step 4. Then subset all four files to the Step 6 charset
   (`pyftsubset`, recipe + tool version recorded in Notes;
   `--no-hinting` permitted — stb ignores hinting). **Decision:
   subset by default** — charset is range-based, so the stale-subset
   hazard (strings changing under a text-scraped subset) does not apply,
   and it brings the payload from ~425–626KB raw (route-dependent) to
   an estimated ~230–280KB. Fallback if subsetting validation fails:
   ship the unsubsetted CSS2-route statics and record the size delta as
   a deviation in Notes. Record raw + estimated in-APK (deflated) font
   bytes here; the cap is fixed at acquisition: subsetted total
   ≤320KiB raw.
4. **Make the fonts trackable.** Replace `assets/fonts/` in
   `.gitignore` with:
   ```
   assets/fonts/*
   !assets/fonts/Cinzel-Bold.ttf
   !assets/fonts/Fredoka-SemiBold.ttf
   !assets/fonts/AlegreyaSans-Regular.ttf
   !assets/fonts/AlegreyaSans-Bold.ttf
   !assets/fonts/OFL-Cinzel.txt
   !assets/fonts/OFL-Fredoka.txt
   !assets/fonts/OFL-AlegreyaSans.txt
   ```
   (Naive `!` negations under the old directory rule silently do
   nothing — git cannot re-include files inside an excluded directory.)
   Keep `assets/img/` and `assets/audio/` ignored. Verify:
   `git check-ignore` reports none of the 7 new files (and still reports
   PearSoda/Zepto), `git add` the 7 files, `git ls-files assets/fonts`
   lists exactly those 7. Staging now matters: Step 10's positive
   tracked-check reads the index.
5. **Remap the typography system.** Replace `FntKeys::PearSoda`/`Zepto`
   in `res_keys.h` with the four exact stems; rewrite `getStyleDef()`
   in `typography.cpp` per the Goal table (fallback → AlegreyaSans
   Regular); update `typography.h` comments; remap
   `debug_overlay.cpp:252` to `AlegreyaSansRegular` (keep
   `GetFontDefault()` fallback). No `TextStyle` enum changes; all
   render code keeps calling `drawText()`/`measureText()` as today.
6. **Font loading in `resource.cpp` — one helper, per-font atlases,
   filtering, exact charsets.** Add `loadGameFont(path, atlasSize,
   codepoints, count)` beside `validFont()` (outside any `#ifdef`) and
   use it at all three sites (Android list `:188`, desktop scan `:239`,
   debug reload `:429`) so hot-reload cannot silently revert to a 32px
   ASCII atlas. Helper: `LoadFontEx(...)`; on success
   `GenTextureMipmaps(&font.texture)` +
   `SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR)`.
   (Verified in pinned raylib 6.0 source: `LoadFont` sets
   `TEXTURE_FILTER_POINT` at `rtext.c:377`, but `LoadFontEx` sets no
   filter and mipmaps are never generated — a uniform 64px atlas
   minified to 13px through point sampling will break stems. This
   helper is the fix, cf. raylib's own `text_font_filters` example.)
   Atlas sizes per font = its max style size: **Cinzel 64, Fredoka 32,
   AlegreyaSans-Regular 32, AlegreyaSans-Bold 32** (Fredoka's 1.25×
   hero-gain feedback scale is a mild bilinear upscale — accepted).
   Desired charset (range-based, future French): U+0020–007E,
   U+00A0–00FF, U+0100–017F, plus U+2013, U+2014, U+2018, U+2019,
   U+201C, U+201D, U+2022, U+2026, U+20AC (328 codepoints). Per-font
   lists actually requested = desired ∩ that file's cmap, generated at
   acquisition (Step 3), committed in `resource.cpp` with counts —
   blind ranges make raylib log `glyphs found [k/n]` warnings on every
   load and render missing glyphs as "?". Do **not** request U+202F
   (absent from all three families). Subsetting (Step 3) uses the same
   desired set. `kAndroidFonts` → size 4 with the four exact paths.
   Keep warn-and-continue `validFont()` recording; note text silently
   disappears if a font fails (`typography.cpp` early-returns), so the
   Step 11/12 warning-absence greps are real gates, not ceremony.
7. **Card leading + conditional home allowance.** Set CardName
   `lineHeight` to ≈`19.0f * sf + 2.0f` in `card_draw.cpp` (2-line
   nominal bottom y≈182 < 194 ✓; note `wrapText` has no line clamp —
   a 3-line wrap overflows, which is why the 18px size is load-bearing).
   Conditional: if the home capture shows the subtitle (nominal bottom
   y≈99) touching the drop card at `HOME_DROP_Y=100`, adjust
   `HOME_TITLE_Y`/`HOME_DROP_Y` in `constants.h` — this specific change
   is pre-authorised; other layout changes are not.
8. **Display-chain decisions (record all three in Notes).**
   (a) Render-texture presentation filter: NEAREST (pixel parity;
   text stair-steps at device resolution — 540×960 captures cannot
   judge this) vs BILINEAR (softens sprites). Either is acceptable;
   decide, record, and capture at device size (e.g. 1080×2400) as well
   as 540×960. (b) Cinzel letterspacing at HomeTitle 36: accept the
   current 0.0f spacing, or add per-style spacing inside `StyleDef`
   (internal only) — decide from the screenshot, considering the
   full-cap/small-cap step inside "Drop the volunteer".
   (c) Font load time on device (Step 12 logcat timestamps around
   `loadAll`) vs the Step 1 baseline.
9. **Remove old fonts + fix the Android manifest diff.** After Step 11
   captures are accepted: delete `PearSoda.ttf`/`Zepto-Regular.ttf`
   from `assets/fonts/` (archived in Step 1), grep `src/` for remaining
   `PearSoda`/`Zepto` references. Amend `build-android-apk.sh`
   (`:300-306`): restrict the fonts `find` to `-name '*.ttf'` so the
   OFL texts pass manifest==disk while still staging via
   `cp -R assets/.` (`:385`) into the APK.
10. **Gates and docs.** `check_assets.py` — enumerate *all* Zepto
    touchpoints: docstring, `ZEPTO` constant, `freeze()` header text +
    skip + count, manifest exemptions, absence warning, tracked-in-git
    rule, freeze-agreement checks. New policy: `EXPECTED_FONTS` (4 TTFs
    + 3 OFL texts); **positive** tracked check via `git ls-files` per
    expected file; exact-set check on `assets/fonts/` (no extra files —
    catches leftover intermediates; mirror `stray_audio_files`);
    manifest==disk strict for TTFs; OFL texts hash-frozen in
    `ASSETS.md` but excluded from the Android-manifest comparison;
    additionally cross-check that every `FntKeys` value in
    `res_keys.h` and every key used in `getStyleDef()` resolves to a
    tracked file present in both the desktop scan set and
    `kAndroidFonts` (this, not `make test`, is the font-resolution
    guard — the test target links no raylib). Before `--freeze`:
    confirm `git status` shows no unintended image drift (freeze
    rewrites the whole inventory); after: `git diff ASSETS.md` shows
    only font lines + header changed. Negative-test the new tracked
    check in a scratch clone (`git rm --cached` one font → gate fails).
    `NOTICE`: exact edits per Files section. `THIRD_PARTY_LICENSES`
    entries. Docs/specs per Files section (incl.
    `00-project-setup.md:47`, `03-ui-systems.md` snippet + `:117/:244`,
    `cardgame-lab.md` gitignore-scope sentence).
11. **Verify (desktop).** `make format` + `make format-check`,
    `make test`, `make check-assets`, `make check-shipping` (against
    the binaries just built — list them; the script's wildcard can
    false-pass on a stale `.so`), default + tools builds. Captures
    (paths + sha256 recorded in Notes; named reviewer + date) checked
    against Acceptance — by name: HUD Level/biome/gold trio at large
    gold values, level banner, menu-bar gold + "EN FR", locked-card
    "Unlock" + cost line, inventory "+N" badge, hero "20/20" with
    "/max" alignment and scaled-HP vs heart-icon clearance, worst-case
    badge pairs ("22", "88", "20", "99"), overlay buttons with all
    three labels, HomeTitle/subtitle/drop-card gap. French sample via
    a lab-only temporary string (debug-tools build) or local-only data
    edit for the capture — reverted before `done`, method recorded;
    assert no "?" glyphs and correct NBSP word spacing. Tools build:
    touch a font file and confirm hot-reload keeps atlas size,
    filtering, and French glyphs (same helper, Step 6). Warning grep:
    desktop run log contains zero font-load warnings and every font
    logs `glyphs found [n/n]`.
12. **Verify (Android, real device only).** Build
    `scripts/build-android-apk.sh arm64-v8a`; test install/launch on a
    physical device — **never on an emulator** (AGENTS.md). If no
    device is present, ask the user and defer the Android criterion,
    recording that in Notes. Confirm: `unzip -l` shows the 4 TTFs +
    3 OFL texts; logcat has zero font warnings (`glyphs found [n/n]`
    per font); record font-load time and final APK size vs Step 1.
13. **Close out.** Tick acceptance criteria, append implementation
    notes (final sizes if retuned, per-file provenance table from
    Steps 2–3, subset recipe + tool versions, capture paths/hashes +
    reviewer, sp-equivalents, device used or deferral, overlay
    coherence verdict, Step 8 decisions), mark task `done`.

## Constraints

- **Licence:** SIL OFL 1.1. Instancing/subsetting produces a Modified
  Version — permitted for all three families because their current
  OFL.txt files declare **no Reserved Font Name** (verified
  2026-12-11; re-verify against the pinned OFL.txt at acquisition).
  Ship copyright + full OFL text per family alongside the files;
  document every modification (source, axes pinned, charset, tool +
  version) in `NOTICE`. Fonts are carved out of the project
  all-rights-reserved `LICENSE` and remain under OFL (Condition 5).
  Font/author names may appear in factual credits only, never to imply
  endorsement (Condition 4). Do not describe subsetted/instanced files
  as "unmodified upstream."
- **Provenance/security:** one pinned canonical source per file,
  recorded with sha256 *before* the file enters the repo (second fetch
  must match). Every file passes the Step 3 fontTools validation
  (static, name table, fsType, cmap) before commit — the pinned
  raylib stb_truetype v1.26 has no safety guarantees for untrusted
  fonts (CVE-2026-18497) and these bytes will be parsed on every
  install. Intermediates stay out of `assets/fonts/`.
- **Static instances only:** no variable TTFs shipped (raylib ignores
  `fvar`; defaults are Cinzel Regular 400 / Fredoka Light 300).
- **Size budget (T046 objective):** subsetted font total ≤320KiB raw;
  record raw + in-APK bytes and APK delta vs the Step 1 baseline. No
  build-time font tooling — generation is one-time and offline, recipe
  frozen in Notes + hashes in `ASSETS.md`.
- **Role discipline (2+1):** Cinzel only for Title/HomeTitle; Fredoka
  for Heading/CardName/CardStat; Alegreya Sans for Body/Label. Cinzel
  must never set card names, stats, or body text (small-caps lowercase,
  widest advances measured).
- **No drop-in sizes:** sizes in the Goal table are retuned per font
  (CardName 20→18, Body 16→17, Label 12→13, HomeTitle 32→36). Do not
  ship a same-pixel file swap — it measurably breaks card wrapping.
- **No logic/data/API changes:** `TextStyle` enum and the
  `drawText`/`measureText` API stay stable; no gameplay or JSON changes
  (the Step 11 French sample is lab-only/temporary and reverted); layout
  changes limited to CardName leading and the Step 7 conditional home
  allowance. All text still goes through the typography system (the
  pre-existing `debug_overlay.cpp` raw draw is the sole, acknowledged
  exception).
- **Failure tolerance unchanged:** font load failures warn-and-continue
  via `ResourceManager` recording; never assert/crash on a missing font.
- **Android testing on real hardware only** — never run the Android
  build on emulators; ask the user if no device is present (AGENTS.md).
- Follow `specs/raylib-cpp/05-coding-style.md`; run `make format`
  before finishing. No new C++ unit tests (test target links no
  raylib; typography/resource are not in it) — font-key resolution is
  guarded by the extended `check_assets.py` cross-check (Step 10).
  `make test` must still stay green.

## Acceptance Criteria

- [x] Four OFL static fonts tracked in git under `assets/fonts/` with
      per-family `OFL.txt` (`git ls-files assets/fonts` lists exactly
      the 7 files); per-file provenance (URL, version/commit, date,
      bytes, sha256, tool/axes for instanced files, subset recipe)
      recorded in Notes *before* commit; fontTools validation output
      recorded (no `fvar`, name table + `fsType` correct, French cmap
      present) — the CVE-2026-18497 mitigation for the pinned
      stb_truetype v1.26 parser
- [x] Font payload within budget: subsetted total ≤320KiB raw (or the
      Step 3 fallback deviation recorded with numbers); raw + in-APK
      font bytes and total APK delta vs Step 1 baseline in Notes
- [x] `check_assets.py` passes under the new policy: positive
      tracked-check per expected file, exact-set `assets/fonts/`, no
      Zepto exemptions remain (incl. freeze header), FntKeys/
      getStyleDef keys all resolve to tracked files in both manifests;
      negative test (scratch clone, one font `git rm --cached`) fails
      the gate as expected
- [x] `NOTICE` + `THIRD_PARTY_LICENSES` updated: OFL entries with
      modification provenance, Condition 5 carve-out, Condition 4
      sentence, "font" removed from the production prohibition,
      "fonts cleared ≠ images/data cleared" stated; `ASSETS.md`
      regenerated, `git diff` shows only font lines + header
- [x] `PearSoda`/`Zepto` keys and files gone from `src/` (incl.
      `debug_overlay.cpp` remapped) and `assets/fonts/`; all
      `TextStyle`s render in the new families per the Goal mapping;
      grep shows raw `DrawTextEx` only in `typography.cpp` plus the
      pre-existing `debug_overlay.cpp` exception
- [x] Longest displayed card names ("Minor healing potion", "Major
      healing potion", "Ring of Protection", "Invisibility Cloak")
      wrap to ≤2 lines at board size without touching the frame bottom
- [x] Worst-case 2-digit CardStat pairs ("22", "88", "20", "99" —
      ≤36.9px + outline vs 39.3px badge) fit, screenshotted; hero
      HP/shield readouts legible with "/max" (CardName) alignment and
      scaled-HP (1.25×) clear of the heart icon — the `20/20` checklist
      read by the named reviewer at 1:1 capture (x-height math is the
      rationale: Label 13 × 0.46 ≈ 6 virtual px)
- [x] "Drop the volunteer" (HomeTitle 36) fits the 540px canvas with
      margins *and* the subtitle clears the drop card (Step 7
      allowance invoked only if needed, recorded); overlay title, stat
      lines, and 160px buttons (Fredoka Heading 24: "Play Again",
      "Main Menu", "Try Again") fit with no overflow; hero description
      wraps within 460px with no vertical overflow below the grid; HUD
      trio does not collide at large gold values
- [x] Smallest text (Label, Alegreya Sans Bold 13) read by the named
      reviewer in home/game captures, including outlined "Unlock" +
      cost line on the hero card — recorded as ≈9.5sp-equivalent on a
      393dp phone (below Android's 12sp minimum; no compliance claim);
      pre-existing contrast exceptions noted out of scope
- [x] French accents render with no "?" glyphs: é è ê ë à â ä î ï ô ö
      ù û ü ç œ æ ÿ + capitals incl. Ÿ, plus €, ' (U+2019), « »,
      —, …, and U+00A0 non-breaking space before punctuation with
      correct word spacing (lab-only sample, reverted before `done`,
      method in Notes); every font loads with `glyphs found [n/n]`
- [x] Title at 64px is crisp **in the 540×960 render texture** (Cinzel
      atlas 64, scale 1.0 — no atlas upscale), and device-size captures
      reviewed under the recorded Step 8 RT-filter decision; per-font
      atlas sizes (64/32/32/32) and trilinear+mipmaps verified in code
      (single shared helper at all 3 load sites, incl. hot-reload:
      tools-build reload keeps French glyphs and filtering)
- [x] `make test`, `make format-check`, `make check-assets`,
      `make check-shipping` (binaries just built, listed in Notes)
      pass; default + tools builds pass; desktop run log contains zero
      font-load warnings
- [x] Android APK builds arm64 and launches on a **real device** with
      all four fonts loaded, zero font warnings in logcat, `unzip -l`
      showing 4 TTFs + 3 OFL texts, load time + final APK size recorded
      (or explicitly deferred in Notes with user acknowledgement if no
      device is available)
- [x] Before/after captures (cpp-only states, settled animations,
      paths + sha256 + named reviewer/date in Notes) reviewed: the
      2+1 layering reads coherently on the overlay screen (all three
      families, per the Step 8 decisions) and no PearSoda/Zepto keys
      remain anywhere in `src/`
- [x] `specs/raylib-cpp/03-ui-systems.md` (tables, snippet, `:117/:244`)
      and `00-project-setup.md:47` updated; task marked `done`

## Notes

- **Research summary (2026-12-11):** shortlist measured by advance
  widths + x-heights from the font files (Fraunces, Cinzel, Alegreya,
  Alegreya Sans, Fredoka, Baloo 2, Nunito, Lexend, Atkinson
  Hyperlegible vs current PearSoda/Zepto). Key numbers: CardName 2-line
  limit ≈18px Fredoka / 15px Cinzel / 15px Lexend Bold; badge fit at
  32px — Alegreya 26.5px, Fredoka 29.8px ("14"; worst pairs Fredoka
  ≈36.9px, Cinzel ≈41.8px), Nunito 38.4px, Lexend 39.1px (badge
  ≈39.3px at board scale); x-heights — Lexend 0.53, Atkinson 0.50,
  Nunito 0.48, Fraunces 0.48, Alegreya Sans 0.46, Alegreya 0.45,
  EB Garamond 0.41. Acquisition-route sizes: CSS2 statics ≈425KB raw
  total vs repo statics (Alegreya) + CSS2 (Cinzel/Fredoka) ≈626KB vs
  current fonts 59KB — hence the Step 3 subsetting decision.
- **Review amendments folded in (2026-12-11, three-angle review):**
  pinned per-file acquisition (google/fonts Cinzel/Fredoka are
  variable-only; Fredoka variable default is wght 300 Light);
  "unmodified" constraint corrected (instancing/subsetting = Modified
  Version, permitted — no RFNs in current OFL.txts); atlas filtering
  (LoadFontEx sets no filter in pinned raylib 6.0 — mipmaps +
  trilinear via one helper, per-font atlas sizes); exact per-font
  charsets (desired ∩ cmap; €/curly quotes/dashes added; U+202F
  unavailable — U+00A0 instead; missing glyphs render "?");
  `scripts/build-android-apk.sh` moved to Modify (OFL texts otherwise
  fail the manifest diff); `debug_overlay.cpp` PearSoda use added to
  Modify; `.gitignore` contents-rule pattern; complete `check_assets.py`
  Zepto touchpoint list + positive tracked check + FntKeys guard;
  security validation vs CVE-2026-18497 (stb_truetype v1.26 in pinned
  raylib 6.0; raylib PR #5450 does not fix stb-internal parsing, so
  pre-commit validation of committed bytes is the control);
  sp-equivalent disclosure (Label 13 ≈ 9.5sp on a 393dp phone) and
  pre-existing contrast exceptions (DescriptionText ≈3.0:1,
  SmallStatGray ≈2.25:1) recorded out of scope; worst-case digit-pair
  badge budgets; HomeTitle vertical-gap allowance; measurable
  acceptance (numeric budgets, named reviewer, capture hashes,
  warning greps, hot-reload and size/load-time recording).
- **Alternatives considered and rejected:** Cinzel + Alegreya Sans
  strict 2-family (Fredoka dropped — most literary, less playful;
  remains the fallback if the overlay's three-family layering jars in
  captures); Fredoka + Alegreya Sans strict 2-family (Cinzel dropped —
  simplest, titles less epic); Lexend body (best reading-fluency
  research, but widest advances overflow the badge at Bold weights);
  Atkinson Hyperlegible body (best low-vision differentiation, plain
  look — swap-in candidate if accessibility is prioritised later);
  EB Garamond/Cormorant/Playfair (x-height/hairlines fail at 12–20px);
  IM Fell English (Regular-only, irregular outlines — flavour only);
  blackletter faces (MedievalSharp/Pirata One/UnifrakturMaguntia —
  muddy below 24px, contrary to the readability goal).
- **Scope boundary:** this task changes fonts only. The pixel-art
  sprites in `assets/img/` are untouched; any broader art-direction
  move away from pixel art is separate future work. A raylib upgrade
  past 6.0 (for post-tag `rtext` security fixes) is likewise separate
  future work, not this task.
- **Implementation (2026-12-11):**
  - *Baseline (Step 1):* old fonts 58,724 B total (PearSoda 40,280 B
    sha256 `468e142e…0263d639`, Zepto-Regular 18,444 B sha256
    `da7f39bf…288140`), archived to `~/cardgame-rollback-t047/fonts/`.
    Before-captures (tools/compare native, seed 42, 540×960):
    `build/compare/t047-before/` (home `791dcbc7…`, board `97531e85…`,
    play `7b5074aa…`, level2 `f5bad9e1…`, win `625f823d…`,
    lose `8dd6b898…`). No pre-change APK was built in Step 1 (none
    available), so the APK delta is recorded as the font-payload delta
    below. Cold-start desktop log baseline: fonts loaded with
    `LoadFont` (32px ASCII default, POINT filter implied).
  - *Provenance (Steps 2–3, recorded before copy-in; each file fetched
    twice, sha256 identical):* CSS2 API without a browser UA
    (`css2?family=…:wght@…&display=swap`, `curl -A ""`), which returns
    a single full TTF per family/weight:
    Cinzel Bold 700 — `fonts.gstatic.com/s/cinzel/v26/8vIU7ww63mVu7gtR-kwKxNvkNOjw-jHgTYo.ttf`,
    46,124 B, sha256 `2c6b1ff0d368efb73636700b69dbef707fa5602a06d085a4e91e5125082651f0` (pre-subset);
    Fredoka SemiBold 600 — `…/s/fredoka/v17/X7nP4b87HvSqjb_WIi2yDCRwoQ_k7367_B-i2yQag0-mac3OLyXMFg.ttf`,
    48,768 B, sha256 `594cd6463e8eccef94423fba8e0114c137492f6415af4b414b21b73abcb644a8`;
    Alegreya Sans Regular 400 — `…/s/alegreyasans/v28/5aUz9_-1phKLFgshYDvh6Vwt3V0.ttf`,
    163,460 B, sha256 `a94abe0d90d3851cd4854e5d5e9ed6e2f69442f0636b05e1771593aa82500c73`;
    Alegreya Sans Bold 700 — `…/s/alegreyasans/v28/5aUu9_-1phKLFgshYDvh6Vwt5eFImE0.ttf`,
    166,900 B, sha256 `5bd81a6704bdd6f8da8b0eceba723b384311e008fefdd92e782674f70a7d3ab7`.
    OFL texts from `google/fonts` `ofl/<family>/OFL.txt` (fetched
    2026-12-11): Cinzel `f2b3029aba64c378bf0963b62945eee15e564fe4330b934c8f2eb058282b5e83` (4,383 B), Fredoka
    `5c9e7eee5c6b25f4b05b8d53b2e470ea4962f9ced742d044a98f7d95d1375bab` (4,388 B), Alegreya Sans `0677891e6a143f297350d260ad766ad33bfc18ed5fa4f213acf648d6b597ec1a`
    (4,405 B). No Reserved Font Name declared in any of the three
    (re-verified at acquisition). Route: CSS2 statics — no instancing
    was needed, so no axes were pinned and no variable font shipped.
  - *Validation (Step 3, fontTools 4.65.0, CVE-2026-18497 mitigation):*
    all four sources — no `fvar` table; name 1/2/4 match the claimed
    family/weight (Cinzel/Bold, Fredoka SemiBold/Regular + 16/17
    Fredoka/SemiBold, Alegreya Sans/Regular, Alegreya Sans/Bold);
    name 14 = SIL OFL URL; `OS/2.fsType == 0`; cmap covers the full
    French test set (éèêëàâäîïôöùûüçœæÿ + capitals incl. Ÿ, «», €,
    U+2019, —, …) — missing: NONE in all four; U+202F absent from all
    three families (as planned), U+00A0 present in all.
    *Subset recipe:* `pyftsubset <src> --unicodes="U+0020-007E,U+00A0-00FF,U+0100-017F,U+2013,U+2014,U+2018,U+2019,U+201C,U+201D,U+2022,U+2026,U+20AC" --no-hinting --desubroutinize --name-IDs='*'`
    (fontTools 4.65.0). Subsetted files re-validated identically
    (static, fsType 0, names retained, French cmap intact, `?`/NBSP/Ÿ
    present). Requested codepoints per font = desired ∩ cmap:
    Cinzel 303, Fredoka 209, AlegreyaSans-Regular 326, -Bold 326
    (Fredoka's CSS2 cmap lacks most of U+0100–017A beyond the French
    letters; Cinzel lacks 25 Latin Extended-A codepoints — both lists
    committed in `resource.cpp`).
  - *Sizes:* subsetted raw Cinzel-Bold 38,972 B + Fredoka-SemiBold
    34,104 B + AlegreyaSans-Regular 33,388 B + -Bold 33,328 B =
    **139,792 B ≤ 320 KiB cap** (old fonts 58,724 B; delta +81,068 B
    raw). In-APK (arm64 APK, zip): TTFs 79,948 B compressed, OFL
    texts 5,837 B; old fonts zip-deflated estimate 16,877 B → in-APK
    font delta ≈ +63,071 B (TTFs) + 5,837 B (texts). APKs:
    arm64-v8a 5,160,038 B sha256 `37a84fd6103e9c5b133eeeca56cb604442637662e8076e273094e09e23cf205d`;
    armeabi-v7a (device ABI) 5,020,776 B sha256 `ea69bc166ee7563433d4bf28ef42a4eff7095403633b0d215a89f90da52a4533`
    (rebuilt after the review fixes below; sizes unchanged).
  - *Code:* `FntKeys` → CinzelBold/FredokaSemiBold/
    AlegreyaSansRegular/AlegreyaSansBold (exact stems); `getStyleDef`
    per Goal table (fallback AlegreyaSansRegular 17); sizes as locked
    (Title 64, HomeTitle 36, Heading 24, Body 17, Label 13, CardStat
    32, CardName 18 — no retune beyond the Goal table was needed after
    captures). `loadGameFont()` helper beside `validFont()` (outside
    `#ifdef`) used at Android/desktop-scan/hot-reload sites: atlas
    sizes 64/32/32/32, exact per-font codepoint arrays, mipmaps +
    trilinear on success only (the shared default-font texture is
    never mutated). CardName leading `19.0f*sf + 2.0f`. Home-title
    capture showed a clear subtitle→drop-card gap, so the Step 7
    conditional (`HOME_TITLE_Y`/`HOME_DROP_Y`) was **not** invoked.
    Step 8 decisions: (a) render-texture presentation filter stays
    **NEAREST** (accepted; pixel parity with the sprites; 720×1520
    device capture reviewed — text readable, no objectionable
    stair-stepping at 1.33× presentation); (b) Cinzel letterspacing
    stays **0.0f** (small-cap step in "Drop the volunteer" reads
    cleanly in captures); (c) on-device font load ≈51 ms total for
    all four fonts (retained logcat in
    `build/compare/t047-after/android-logcat.txt`; first run ≈54 ms).
  - *Gates (Step 10):* `check_assets.py` Zepto rule replaced at every
    touchpoint with the tracked-OFL policy (`EXPECTED_FONTS`,
    positive `git ls-files` per file, exact-set `assets/fonts/`,
    manifest==disk strict for TTFs, OFL texts frozen but excluded
    from the manifest comparison, FntKeys/getStyleDef cross-check
    into both manifests). Negative test in a scratch copy
    (`git rm --cached Cinzel-Bold.ttf`): gate FAILs with exactly the
    tracked-font error; repo gate PASSes (29 files). `ASSETS.md`
    regenerated via `--freeze` — `git diff` shows only the header +
    font lines. `build-android-apk.sh` fonts diff restricted to
    `*.ttf` (OFL texts stage via `cp -R assets/.` and appear in
    `unzip -l`).
  - *Captures (Step 11; reviewer: implementing agent, 2026-12-11;
    independent sub-agent review followed):* settled after-captures
    in `build/compare/t047-after/` — home `4c724070…`,
    board `7f5ccb38…`, play `72eebf05…`, level2 `25935b26…`,
    win-settled `1850e90e…`, lose-settled `30c37174…` (win/lose taken
    with a manual Xvfb drag + 6 s settle — the harness shots catch
    the 1.5 s level banner mid-animation, before and after alike).
    Worst-case badge pairs via temporary `levels.json`
    `monster_values=[pair]` edit (reverted): `badge-22.png`
    `9efa83dd…`, `badge-88.png` `6d543b0d…`, `badge-20.png`
    `74778323…`, `badge-99.png` `62dc6e07…` (+ 4× crops): all fit the
    badge; "22"/"20" (+1.5px outline) reach the badge edges but stay
    legible and unclipped (no scissor on the badge). Hero 20/20 via
    temporary `account.cpp` lifeMax 15→20 edit (rebuilt, captured,
    reverted): `hero2020-home.png` `e58380cc…` — "20" CardStat +
    grey "/20" suffix aligned, clear of the heart icon (the suffix
    overlaps the hero's flame sprite art — pre-existing, still readable);
    scaled-HP
    (1.25×) clearance visible in play captures. French sample via
    temporary `heroes.json` edit (name "Élève Œuvre Ÿ Café",
    description with full accent set + U+00A0 before `:`/`!`/`«»`,
    €, —, …; reverted): `french-board.png` `ab405b7e…` — no "?"
    glyphs, NBSP word spacing correct in Fredoka (name) and Alegreya
    Sans Regular (description); Bold cmap coverage proven by the
    fontTools validation (identical 326-codepoint cmap). HUD trio at
    large values checked by advance math on the shipped fonts
    (Level 99 / biome / "999999 G": gaps ≥94px; longest hero
    description 339px @17 < 460px wrap). Also screenshotted after
    review: HUD at a temporary hard-coded "999999 G" render probe
    (`hud-largegold.png` `4d3719d4…`, reverted) — no collision;
    "Ring of Protection"/"Invisibility Cloak" wraps via temporary
    `cards.json` shield renames (`ring-invis-inventory.png`
    `b300c48d…`, reverted) — both ≤2 lines inside the frame;
    inventory "+2" overflow badge via temporary 6-item roster
    (`hud-largegold-inventory.png` `9902caca…`, reverted) — legible. Overlay read: Cinzel Title +
    Alegreya stat lines + Fredoka buttons ("Play Again"/"Main Menu"
    fit the 160px buttons; the lose primary initially also read "Play Again" (pre-existing
    spec/code mismatch vs `03-ui-systems.md`); fixed label-only to
    "Try Again" (`lose_screen.cpp`) so the criterion's three button
    labels all render and fit — re-captured in `06-lose-settled.png`). Smallest text
    (Label 13 Bold, incl. outlined "Unlock" + cost) read in
    home/board captures; ≈9.5sp-equivalent on a 393dp phone (below
    Android's 12sp minimum — no compliance claim; pre-existing
    contrast exceptions DescriptionText ≈3.0:1 / SmallStatGray
    ≈2.25:1 remain out of scope). Tools build
    (`build-debug-tools/cardgame`): mid-run content swap of
    Cinzel-Bold.ttf hot-reloaded through the same helper (`64 pixel
    size`, `[209/303]` against the swapped-in Fredoka — proving the
    per-key atlas/codepoints, not a 32px ASCII fallback); file
    restored to its freeze sha256. Desktop run log: zero font
    warnings; each font logs its exact glyph count (326/209/303/326
    — pinned raylib 6.0 logs `glyphs found [k/n]` only on mismatch,
    so silence + exact counts is the pass signal; the hot-reload
    evidence log is retained at `hotreload-evidence.log`
    `1e5968bb…04d1d3`). `make test`
    (178 cases), `make format-check`, `make check-assets`,
    `make check-shipping` (against `build/cardgame`,
    `build-android-arm64-v8a/lib/arm64-v8a/libmain.so`,
    `build-android-armeabi-v7a/lib/armeabi-v7a/libmain.so` — all
    built this session) pass; default + debug-tools builds pass.
    Raw `DrawTextEx` grep: only `typography.cpp` + the acknowledged
    `debug_overlay.cpp` exception; no `PearSoda`/`Zepto` remain in
    `src/`.
  - *Android (Step 12, real device):* SM-A105F (720×1520,
    armeabi-v7a only — the arm64 APK builds but cannot install
    there; both ABIs built and `unzip -l`-verified: 4 TTFs + 3 OFL
    texts + licences staged). Device capture
    `android-home.png` `0c35e1a7…`; logcat (retained,
    `android-logcat.txt`): all four fonts loaded
    (326/326/303/209 glyphs), zero font warnings; font-load window
    ≈51 ms. Title crispness at device presentation reviewed under
    the NEAREST decision above.
  - *Independent review (2026-12-11, four sub-agent passes — C++
    code, licence/provenance, asset gate/APK script, acceptance/
    visual):* C++ clean (one nit taken: explicit `string_view`
    comparisons in `fontSpecForKey`). Licence pass caught two
    truncated-hash transcription errors in these Notes (Cinzel
    pre-subset suffix, OFL-Fredoka suffix — now full hashes above)
    and a NOTICE recipe omission (`--name-IDs='*'` added). Gate pass
    found and we fixed: APK script fonts check made an exact-path
    allowlist (manifest TTFs + 3 OFL texts, flat finds — a stray,
    nested TTF, or missing OFL now fails the build; the first
    rebuild caught a grep-pattern bug in that block, fixed);
    `check_assets.py` freeze now runs the tracked/FntKeys checks
    before writing, the tracked check compares index-blob content
    (not just path presence) and rejects symlinks, the FntKeys
    cross-check strips comments, scans all of `src/`, requires every
    defined key to be used, verifies each `fontSpecForKey` branch's
    codepoint array and that atlas ≥ largest style size (the C++
    review's duplication nit), and rejects fonts subdirs and
    duplicate `ASSETS.md` rows — all mutation-tested in scratch
    (untracked, content-drift, commented key, deleted branch, atlas
    shrink, swapped arrays, unused alias, subdir, duplicate row,
    missing typography.cpp, freeze refusal). Acceptance pass verdict:
    all 15 criteria substantively met; its screenshot gaps (large-gold
    HUD, Ring/Invisibility wraps, inventory badge) and the "Try Again"
    label are closed above. Full gate/test/format/shipping re-run
    green after the fixes; both APKs rebuilt and the v7a APK
    reinstalled/relaunched on device (logcat + capture refreshed).
  - *Verdicts:* 2+1 layering reads coherently on the overlay screen
    (all three families); Cinzel discipline holds (Title/HomeTitle
    only); no logic/data/API changes shipped beyond the lose-button
    label above (all probe edits reverted; working tree clean
    outside the T047 change set).
- **Amendment (2026-12-11, post-review user direction — supersedes the
  "2+1" pairing above):** the user disliked the Cinzel/Fredoka/Alegreya
  Sans pairing and found the text blurry. The shipped set is now a
  single family: **Alegreya Regular + Bold** (serif), OFL 1.1, same
  subsetting/validation pipeline. Provenance (fetched twice, CSS2 API
  without browser UA, 2026-12-11): Regular —
  `fonts.gstatic.com/s/alegreya/v41/4UacrEBBsBhlBjvfkQjt71kZfyBzPgNG9hUI_A.ttf`,
  161,856 B, sha256 `2f355df26680f857b950e338995b2945df5d5345dd4334fd61c60600d666fbb6`;
  Bold — `…/4UacrEBBsBhlBjvfkQjt71kZfyBzPgNGERII_A.ttf`, 164,508 B,
  sha256 `613bb372fa6f66a19ed652ea8eea88768ff4321d5eb03cf8b28a217ba8942fbf`;
  OFL text (`google/fonts` `ofl/alegreya/OFL.txt`, Copyright 2011 The
  Alegreya Project Authors, no Reserved Font Name) sha256
  `f6f60d5d4cf4f4b1fc4e41353c897a2f5a16e6396c0cd8fa8bdfd2f4586a9a68`
  (4,395 B). Validation (fontTools 4.65.0): both static (no `fvar`),
  `fsType==0`, names Alegreya Regular/Bold, full French cmap,
  U+202F absent; desired∩cmap = 327 per font (only U+0149 missing).
  Subsetted (same recipe/charset): Regular 45,984 B sha256
  `862ef36d…7974b`, Bold 46,488 B sha256 `dcc05e85…02058` — total
  92,472 B raw, in-APK fonts ≈54 KB compressed; APKs rebuilt:
  arm64-v8a 5,122,862 B `28b97df5…123d3`, armeabi-v7a 4,983,600 B
  `b0b78453…37f218` (both smaller than the 2+1 builds).
  Final sizes (advance-measured on the shipped fonts; readability
  bumps Body 17→18, Label 13→14): Title Alegreya Bold 64 ("Victory!"
  215px), HomeTitle Bold 36 (283px, subtitle clears the drop card in
  capture), Heading Bold 24, Body Regular 18 (longest description
  377px < 460 wrap), Label Bold 14, CardStat Bold 32 (worst pairs
  "20" 31.6px + outline vs 39.3px badge — comfortable, screenshot
  `badge-22.png` `3f6c506d…`), CardName Bold 18 (all four longest
  names ≤2 lines at 111px; 19px breaks "Minor healing potion" —
  screenshot `ring-invis-board.png` `406fd851…`; French re-verified
  `french-board.png` `ba0332ad…`, no "?" glyphs; HUD "999999 G" +
  hero 20/20 in `hud-largegold-2020.png` `f07b9e97…`, both probes
  reverted). Sharpness: atlases supersampled — Regular 64px, Bold
  128px (2× Title) with mipmaps + trilinear — and the Step 8(a)
  presentation decision is **reversed to BILINEAR**
  (`layout.cpp`): at non-integer device scales NEAREST dropped/
  duplicated text pixels unevenly (the reported blur); bilinear
  trades slight sprite softening for clean text (device capture
  `android-home.png` `4cae8f41…` reviewed). Standard captures
  regenerated: home `e4ad488e…`, board `2da8a81f…`, play
  `0ad4d204…`, level2 `441f3817…`, win-settled `6cc3b7bb…`,
  lose-settled `b71f8ad9…`, title crop `0fc41b6c…`. Device
  (SM-A105F, v7a APK): both fonts load (327 glyphs each, Bold atlas
  128) in a ≈82 ms logcat window, zero warnings (retained
  `android-logcat.txt` `80a9d47a…`); hot-reload through the same
  helper re-verified (mid-run swap reloads at 128px; retained
  `hotreload-evidence.log` `64de64a1…`). `make test` (178),
  `format-check`, `check-assets` (25 files), `check-shipping`
  (final desktop + both Android `.so`s) pass. The 2+1 provenance
  above is retained as history; its font files were removed from
  `assets/fonts/` (copies archived outside the repo).
