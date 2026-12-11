# Audio — runtime-synthesized SFX (T046)

All eight sound effects are **synthesized in-process at load time**
from fixed recipes in `src/logic/sfx_synth.cpp` and cached as raylib
`Sound`s. There are no shipped audio bytes — no `assets/audio/`, no
encoder, no build-time generation anywhere in the build.

| Stem | Length | Recipe |
|---|---|---|
| `hit` | 1.38 s | sine pitch drop 180→50 Hz + octave growl + 3-band noise thump/crack |
| `shield` | 1.04 s | inharmonic modal clang (detuned pairs on low modes) + tick + ping |
| `equip` | 0.68 s | 3-note ascending warm additive arpeggio (C5–E5–G5) |
| `deal-card` | 0.15 s | highpassed noise swipe + sine flick sweep, silent by 115 ms (below) |
| `chest` | 0.50 s | amplitude-wobbled noise creak/whoosh + wood knocks + low thud |
| `coins` | 0.37 s | classic 2-note square pickup (B5→E6) + metallic partials |
| `lose` | 3.11 s | minor-key descending warm additive jingle |
| `win` | 2.50 s | major-key ascending warm additive jingle |

The melodic recipes (equip/win/lose) render as an additive partial
stack — sub-octave body, a +6-cent detuned fundamental partner, and a
harmonic stack (k=2..5) whose mix decays at tau/1.5 so attacks are
bright and tails settle warm — plus a delayed, growing vibrato on
long notes. Note envelopes are ADSR-shaped: raised-cosine attack,
exponential decay toward a per-note sustain level (0 for percussive
one-shots, 0.1–0.35 for melodic notes) held until a raised-cosine
release over the note's final 10–100 ms; the harmonic brightness
morph always decays to silence over the sustained core. This replaced plain triangle waves in a tuning pass
after spectral analysis (numpy/scipy Welch) of the first dump showed
94–98% fundamental-only energy on melodic notes, a sub-250 Hz-only
hit, and a muffled chest; the additive stack measures roughly
70% fundamental / 15% 2nd / 5% 3rd harmonic energy with whole-file
RMS/peak budgets unchanged (the RMS scaler re-normalizes every
render, so loudness hierarchy is preserved by construction).

## Design

- `game::logic::synthesizeSfx(stem)` (pure C++, stdlib only, zero
  raylib) renders mono 44.1 kHz PCM16 from a fixed recipe table and
  returns an empty vector for unknown stems. `synthInfos()` exposes
  the table (stem, duration, loudness budget) for tests and tooling.
- `ResourceManager::loadAll()` runs the same synthesis loop on desktop
  and Android, hands each buffer to raylib via
  `LoadSoundFromWave` (malloc-owned temporary `Wave`, freed with
  `UnloadWave` right after conversion), and caches the resulting
  `Sound` under its stem. `playSfx` and the `Sfx` enum are unchanged:
  playback is a plain buffer replay, exactly as with decoded files.
- Synthesis happens **once, at load** (after `InitAudioDevice()`,
  which `LoadSoundFromWave` needs because it converts to the device
  format). Never per play: `deal-card` is retriggered every 120 ms
  while dealing and must be a buffer replay, not work.
- Memory: the cached `Sound`s are device-format conversions made by
  raylib (f32, device rate/channels) — about 9.73 s × 48 kHz × 4 B ×
  2 ch ≈ 3.7 MB for a stereo 48 kHz device, same in kind as the old
  decoded MP3 `Sound`s. The temporary mono s16 buffers are freed
  immediately.

## Determinism

Identical recipe code yields byte-identical PCM on any IEEE-754 host
built with this project's flags (`sfx_synth.cpp` is compiled with FP
contraction disabled — `-ffp-contract=off` on GNU/Clang — because an
FMA contraction in the interpolation/filter math can otherwise differ
by 1 LSB across targets):

- oscillators read an embedded 256-entry sine table (checked-in float
  literals) with linear interpolation, driven by an **integer phase
  accumulator**; pitch sweeps integrate phase and advance frequency
  by repeated multiplication;
- envelopes decay by repeated multiplication by offline-evaluated
  per-sample factors; filter coefficients and RMS targets are likewise
  checked-in literals derived from the formulas in the code comments;
- noise is a fixed-seed xorshift32 per recipe (16-sample warm-up,
  output `(state >> 8) / 2^23 − 1`);
- band-limited Fourier content (harmonic `k` only while `k·f0 < 20 kHz`)
  is evaluated into per-note wavetables (square core; additive-note
  sub+fundamental cluster over two turns; harmonic stack), so a note
  costs a few table lookups per sample instead of dozens of
  harmonics. Table playback deviates from the ideal per-sample
  Fourier sum by at most ~2×10⁻⁴ FS (sub-LSB after RMS scaling) — the
  linear-interpolation resampling error, measured against a
  double-precision reference sum during T046 review;
- no libm transcendental is called inside a sample loop (the only
  ones are one square root per rendered buffer for RMS scaling, and
  one per melodic note at setup for the brightness-decay factor). A
  unit test asserts byte-identical output across two consecutive
  renders.

## Loudness budgets

No blanket normalization. Each recipe carries a `targetRmsDbfs` and a
`peakCeilingDbfs` (≤ −1 dBFS); the render is scaled so its measured
RMS lands on target. If the scaled peak would exceed the ceiling the
recipe is wrong, not the scaler — `test_sfx_synth.cpp` asserts both
(RMS within ±0.5 dB, peaks under ceiling, durations within ±10 ms).

`deal-card` is the deliberate exception to the legacy lengths: it is
retriggered every 120 ms and `playSfx` hard-stops the previous
instance, so a 0.39 s recipe would be cut at arbitrary phase (click)
every card. The synthesized swipe is ≤ 0.15 s with its envelope at
zero by 115 ms, which the tests assert sample-by-sample.

## Tuning by ear (debug dump)

Lab builds only (`CARDGAME_DEBUG_TOOLS`, desktop — never Android or
shipping binaries; `make check-shipping` gates the strings/symbols):

```bash
cmake --preset debug-tools
cmake --build build-debug-tools --target cardgame
GAME_TEST_SFX_DUMP_DIR=build/audio-dump ./build-debug-tools/cardgame
ffprobe build/audio-dump/hit.wav   # pcm_s16le, 44100 Hz, mono
```

`src/debug/sfx_dump.cpp` re-runs the deterministic synth, writes the
eight WAVs (44-byte header, stdlib only), and logs the total synth
time. Compare against the legacy MP3s kept in
`build/audio-legacy-backup/` (preserved for the T046 ear-check). Recipe
constants (notes, decays, filter cutoffs, loudness targets) live in
`sfx_synth.cpp`; re-dump after any change and re-run `make test`.

Debug hot-reload for audio is re-synthesis, not file reload:
`ResourceManager::reloadSound(stem)` re-renders the recipe and swaps
the sound (keep-last-good on failure), and the polling watcher no
longer watches any audio files (only `.png` / `.ttf` remain).

## Performance / size rationale

Runtime synthesis is the option that takes shipped audio size to
~zero: ~10–30 KB of code in the binary (stripped/compressed terms —
the synth object's text+rodata is ~8 KB; the *unstripped* Android
`libmain.so` grows ~110 KB raw, almost all DWARF debug info, which
deflates to a few KB) versus 182 KB for the old MP3 set (stored
uncompressed in the APK, so file bytes counted 1:1 in the 4.9 MB APK)
or ~838 KB for WAV at 44.1 kHz. Rendering all eight
effects (~429k samples) takes a few ms once at startup — comparable
to MP3 decoding and noise next to texture loading — and playback
thereafter is identical PCM buffer playback for every approach. The
debug dump measures and logs the render time (see above); the budget
is < 10 ms total in a Release desktop build (< 50 ms cap on Android).
Measured after the v2 warmth pass: 200-rep harness avg ≈7.3 ms
(min ≈5.8 ms) and lab-dump single shots 6.6–9.6 ms on a loaded
desktop (load average ~3 during measurement); the plain-triangle v1
recipes measured ≈5.9 ms avg, so the richer stack costs ~1.5 ms for
the headroom the ear-check bought back.
