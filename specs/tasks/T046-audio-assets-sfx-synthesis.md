# T046: audio assets sfx synthesis

## Status: done

## Phase: 6

## Critical: false

## Goal

Synthesize all eight shipped sound effects in-process at load time and
cache them as raylib `Sound`s keyed by their existing stems (`chest`,
`coins`, `deal-card`, `equip`, `hit`, `lose`, `shield`, `win`), with
**zero shipped audio bytes**: no `assets/audio/` files, no encoder, no
code generator at build time. A pure-C++ synthesizer
(`src/logic/sfx_synth.h/.cpp`, stdlib only, zero raylib) renders each
16-bit mono 44.1 kHz PCM buffer from fixed recipes; `ResourceManager`
hands each buffer to raylib via `LoadSoundFromWave` during `loadAll`
(both desktop and Android) and `playSfx` plays the cached buffers
exactly as today. This replaces the current hand-supplied MP3s
(untracked in git; rights unverified per `NOTICE`, with
freesound/website ID3 tags still embedded in `lose.mp3`/`win.mp3`)
with first-party code, and fixes clean-checkout builds silently
shipping soundless on audio (desktop: the scan finds nothing and
`playSfx` no-ops silently — warn-and-continue fires only for
present-but-corrupt files; Android script: dies on its required-dir
check when `assets/audio/` is absent — after this task that directory
is not required at all).

Hidden project objectives driving this design (stated 2026-12-11):
**maximal performance at minimal app size.** Runtime synthesis is the
only option that takes shipped audio size to ~zero (~10-30 KB of code
in the binary vs 114 KiB for the smallest MP3 set and 838 KiB for
WAV 44.1k files; APK audio entries are STORED uncompressed, so file
bytes count 1:1 in the 4.9 MB APK). Startup synthesis of ~440k samples
costs a few ms once — comparable to MP3 decode, noise next to texture
loading — and playback is thereafter identical PCM buffer playback
for every approach. The earlier "generated files before building"
requirement (Python generator, WAV or MP3) is explicitly dropped in
favor of this; see Notes for the superseded alternatives.

Scope note: this fixes *audio* on a clean checkout only.
`assets/img/` and `assets/fonts/` are likewise gitignored/absent
clean, so a true clean checkout still cannot produce a complete
build until those assets are sourced.

Decisions locked during planning (2026-12-11), final revision:

- **Runtime synthesis, cached at load.** Synthesize all 8 buffers
  once in `loadAll` (after `InitAudioDevice`, the existing
  precondition) via `LoadSoundFromWave`; never synthesize per-play
  (retriggered `deal-card` every 120 ms must be a buffer replay, not
  work) and never stream procedurally (no audio-thread callbacks —
  complexity/glitch risk buys nothing for one-shot SFX).
- **Synthesizer is pure logic** (`game::logic`, zero raylib includes,
  like the rest of `src/logic/`), so it is unit-testable headless in
  `run_tests` and reusable by the debug WAV dump. Only
  `resource.cpp` touches raylib audio types.
- **Determinism:** no per-sample libm transcendentals in the render
  path (embedded sine table + integer phase accumulator + repeated-
  multiplication envelopes; fixed xorshift32 RNG per stem — details
  in Step 1), so identical recipe code yields byte-identical PCM on
  any IEEE-754 host.
- **No build-time generation machinery:** no Python/FFmpeg
  requirement, no CMake custom commands, no `make audio`, no
  `AUTO/ON/OFF` option. `run_tests` gains synth tests but gains no
  new tool dependency.
- **Tuning by ear via debug dump:** under `CARDGAME_DEBUG_TOOLS`
  (desktop only), an env-gated dump re-runs the deterministic synth
  and writes the 8 WAVs to a directory for listening/ffprobe checks.
  Ships nothing; never compiled into Android `main`.

## Depends On

(None)

Builds on the existing playback path (`Sfx` enum in
`src/core/types.h`, stem map in `src/core/sfx.cpp`,
`ResourceManager::loadAll` in `src/core/resource.cpp`), whose
stem-keyed `_sounds` map is populated from synthesis instead of
files. `sfx.cpp`/`types.h` themselves are untouched.

## Spec References

- `AGENTS.md` — build commands, task system, key conventions,
  namespaces (`game::logic` = pure, zero raylib), testing rules
- `CMakeLists.txt` — `GAME_SOURCES` / `LOGIC_AND_DATA_SOURCES` lists,
  `run_tests` sources, Android `main` target, desktop POST_BUILD
  staging, `CARDGAME_DEBUG_TOOLS` source gating (`src/debug/*`)
- `src/core/resource.cpp` — `loadAll` (desktop scan + Android
  `kAndroidSounds` manifest), `validSound`, debug `reloadSound`
  (file-based today; becomes resynthesis)
- `src/core/sfx.cpp` — `playSfx` hard-stops the previous instance
  before replaying (matters for `deal-card`, below)
- `src/screens/game_screen.cpp` / `game_screen.h` — `deal-card`
  retriggered every 120 ms while dealing (`DEAL_SOUND_INTERVAL`);
  also played from `game_screen.cpp:302,736`, `home_screen.cpp:349,430`
- `src/main.cpp` — debug watcher extension check (audio ext dropped;
  no audio files to watch)
- `src/logic/test_*.cpp` — doctest conventions for the new synth tests
- `tools/lab/check_assets.py` — asset gate: disk vs Android manifest
  vs `ASSETS.md` sha256 freeze (audio entries removed by this task)
- `scripts/build-android-apk.sh` — required-dir loop (`:215-217`),
  forbidden-file rejection (`:228-230`), manifest diff (`:288-302`),
  source-tree staging (`:377`)
- `docs/android.md`, `docs/cardgame-lab.md` (validation-gate section),
  `NOTICE`, `ASSETS.md`, `README.md` (asset tree)
- raylib 6.0 audio: `LoadSoundFromWave` copies/converts the `Wave`
  into a device-format `Sound` (caller frees the `Wave` with
  `UnloadWave` after the call, per `raudio.c:935-937,944-975`);
  WAV/OGG/MP3 file decoding via bundled dr_* is no longer used

## Files to Create/Modify

- Create: `src/logic/sfx_synth.h` / `src/logic/sfx_synth.cpp` — pure
  synthesizer: recipe table + `synthesizeSfx(stem)` returning
  `std::vector<std::int16_t>` PCM (empty for unknown stem), plus
  `synthStems()` accessor for iteration/tests
- Create: `src/logic/test_sfx_synth.cpp` — doctest coverage (Step 2)
- Create: `src/debug/sfx_dump.cpp` (+ declaration in the debug
  header(s)) — `CARDGAME_DEBUG_TOOLS`-only WAV dump (Step 3);
  compiled only into desktop lab builds via the existing
  `src/debug/*` gating
- Create: `docs/audio.md` — runtime-synthesis design, recipe/loudness
  budgets, tuning via dump, performance/size rationale; linked from
  README/AGENTS/`docs/android.md`
- Modify: `src/core/resource.cpp` — replace both sound-loading paths
  (desktop `.mp3` directory scan, Android `kAndroidSounds` loop) with
  one synthesis loop: for each stem, build a raylib `Wave` from the
  synth buffer, `LoadSoundFromWave`, `UnloadWave`, insert into
  `_sounds` if `validSound`; delete `kAndroidSounds`; debug
  `reloadSound` re-synthesizes by stem instead of loading a path
- Modify: `src/main.cpp` — debug watcher: drop the `.mp3` extension
  trigger (no audio files exist to watch)
- Modify: `CMakeLists.txt` — add `src/logic/sfx_synth.cpp` to both
  `GAME_SOURCES` and `LOGIC_AND_DATA_SOURCES`;
  `src/logic/test_sfx_synth.cpp` to `run_tests`; `src/debug/sfx_dump.cpp`
  to the `CARDGAME_DEBUG_TOOLS` sources. No generation targets/options.
- Modify: `scripts/build-android-apk.sh` — remove `assets/audio` from
  the required-dir loop (`:215-217`); nothing else (manifest diff and
  staging already derive audio absence consistently once
  `kAndroidSounds` is deleted)
- Modify: `tools/lab/check_assets.py` — remove audio from all three
  views: Android-manifest kinds, disk glob kinds, MP3 signature
  check, and the per-kind verify loops (audio is code now, gated by
  unit tests, not by the asset freeze)
- Modify: `ASSETS.md` — re-freeze after the change (audio rows drop
  out; precondition: run from repo root with the full local img/font
  tree present, or `--freeze` drops their rows too)
- Modify: `NOTICE` — audio is first-party synthesized code; remove
  *audio only* from the unverified-rights list (images/data remain
  unverified; the do-not-redistribute warning at `NOTICE:20-22` and
  the Zepto font block stay); synthesizer falls under the
  all-rights-reserved placeholder license
- Modify: `README.md` (remove audio from the asset tree, fix the
  stale "shipped assets are tracked" claim at `:54` and the file
  count at `:102`; note runtime-synthesized audio), `AGENTS.md`
  (testing section: synth tests live in `src/logic/test_sfx_synth.cpp`),
  `docs/android.md` (no audio assets; APK carries no audio entries),
  `docs/cardgame-lab.md` (gate section: audio covered by unit tests)
- Remove (untracked/gitignored): `assets/audio/` directory entirely.
  First **move** the 8 old `*.mp3` to `build/audio-legacy-backup/`
  (gitignored via `build*/`) for A/B ear comparison until acceptance
  passes; deleting them earlier is irreversible (untracked in git).
  `.gitignore` entry for `assets/audio/` may stay (harmless) or be
  removed with the directory — either way `git status` stays clean.
  `THIRD_PARTY_LICENSES` unchanged (no audio codec shipped or used).

## Implementation Steps

1. Write the synthesizer (`src/logic/sfx_synth.h/.cpp`, namespace
   `game::logic`, stdlib only — `<cstdint>`, `<vector>`, `<string_view>`,
   `<array>`, `<cmath>` for setup-time constants only, `<cstring>`):
   - **API:** `struct SynthInfo { const char* stem; int durationMs;
     float targetRmsDbfs; float peakCeilingDbfs; };` (recipe table,
     exposed for tests/dump), `std::vector<std::int16_t>
     synthesizeSfx(std::string_view stem)` (mono 44.1 kHz PCM16,
     empty on unknown stem), `const std::array<SynthInfo, 8>&
     synthInfos()`. Snake-free per house style: camelCase functions,
     PascalCase types.
   - **Determinism rules (render path):** no per-sample libm
     transcendentals (`std::sin/exp/pow` differ by <=1 LSB across
     libm implementations). Oscillators read an embedded 256-entry
     sine table (static `constexpr` float literals — generate the
     literals once offline, paste them in; identical parse on every
     IEEE-754 host) with linear interpolation, driven by an
     **integer phase accumulator** (e.g. uint32 phase += freq<<32/sr).
     Pitch sweeps integrate phase and advance frequency by repeated
     multiplication. Envelopes decay by repeated multiplication by a
     constant. Setup-time filter coefficients may use `std::exp` once
     per filter if documented, or be literals — but no transcendentals
     inside sample loops. (A grep acceptance item enforces this.)
   - **Deterministic RNG:** xorshift32 masked to 32 bits
     (`x ^= x<<13; x ^= x>>17; x ^= x<<5`), seeded per stem with a
     fixed numeric seed per recipe (integer constant in the table —
     no string hashing at runtime), 16-sample warm-up, output
     `(state >> 8) / 2**23 - 1` in [-1, 1). Never `std::rand`/`random`
     (implementation-defined sequences).
   - **DSP kit:** sine from the table; triangle/square as Fourier
     sums including harmonic `k` only while `k*f0 < 20000` Hz
     (band-limited, no aliasing at 44.1 kHz); exponential pitch
     sweeps via phase integration; exponential-decay envelopes;
     seeded noise through one-pole low/highpass (`alpha =
     1 - exp(-2*pi*fc/sr)`, zero initial state); inharmonic modal
     partials for metallic strikes from a fixed table of
     fundamental/ratios/phases (partials < 20 kHz, phases pre-spread
     to control crest factor); note-sequencer helper rendering
     per-note raised-cosine attack/release >= 3 ms (global fades
     alone click at note boundaries). PCM16 quantization:
     round-to-nearest via `std::lround`, no dither, hard-clamp to
     [-32768, 32767] (clamping must never trigger — validation below
     fails first if a recipe exceeds its ceiling).
   - **Loudness:** no blanket normalization. Each recipe's
     `targetRmsDbfs`/`peakCeilingDbfs` in the table preserves the
     current hierarchy (measured on the legacy MP3s today: peaks
     -17.9 dB `deal-card` .. 0.0 dB `coins`/`shield`; means
     -38.9 .. -13.1 dBFS — reference, not targets). Measured RMS is
     scaled to target after rendering; if the resulting peak would
     exceed the ceiling (-1.0 dBFS max), the recipe is wrong, not
     the scaler — tests assert both.
   - **Recipes** (PCM durations matching the current files' audible
     lengths, tolerance +-10 ms in tests): coins 0.37 s, chest
     0.50 s, equip 0.68 s, shield 1.04 s, hit 1.38 s, win 2.50 s,
     lose 3.11 s — and the exception: **`deal-card` <= 0.15 s with
     its envelope below -40 dB by 115 ms.** It is retriggered every
     120 ms and `playSfx` hard-stops the previous instance
     (`sfx.cpp:29-32`), so a 0.39 s recipe is cut at arbitrary phase
     (click) every card and 270 ms of tail is never heard while
     dealing. Recipes: `deal-card` short highpassed noise swipe;
     `hit` sine pitch-drop 180->50 Hz + lowpassed noise thump;
     `shield` modal clang partials + attack tick; `equip` 3-note
     ascending triangle arpeggio; `coins` classic 2-note square
     "pickup"; `chest` lowpassed noise creak/whoosh + low thud;
     `win` major-key arpeggio jingle; `lose` minor descending
     jingle. Note sequences/pitch curves are `constexpr` tables in
     the `.cpp`, not runtime-computed strings.
   - **Performance budget:** rendering all 8 (< 450k samples) must
     take < 10 ms total in a Release desktop build (measure in the
     test/dump path and log it); no allocation beyond the returned
     buffers; no per-play synthesis anywhere (buffers are rendered
     once in `loadAll`).
2. Unit tests (`src/logic/test_sfx_synth.cpp`, doctest, `CHECK` not
   `REQUIRE`, deterministic — no seeding beyond the fixed table):
   per stem — buffer non-empty; frame count within +-10 ms of
   `durationMs`; no sample exceeds the recipe peak ceiling; measured
   RMS within +-0.5 dB of `targetRmsDbfs`; no NaN-equivalent garbage
   (all-zero buffer fails); `deal-card` samples after 115 ms are
   below -40 dBFS; two consecutive `synthesizeSfx` calls return
   byte-identical buffers (determinism); unknown stem returns empty.
   Register the test file in `run_tests` sources and
   `sfx_synth.cpp` in `LOGIC_AND_DATA_SOURCES` (Step: Files).
3. Debug WAV dump (`src/debug/sfx_dump.cpp`, `CARDGAME_DEBUG_TOOLS`
   only): when env `GAME_TEST_SFX_DUMP_DIR` is set (desktop lab
   builds only, following the `GAME_TEST_*` hook pattern), after
   synthesis write each buffer as a minimal WAV (44-byte
   RIFF/fmt/data header written manually — stdlib only, no new deps)
   to `$GAME_TEST_SFX_DUMP_DIR/<stem>.wav`, and log the total synth
   time. This is the ear-tuning/ffprobe path; it is never compiled
   into Android `main` (existing `src/debug/*` gating) and must not
   appear in shipping binaries (`make check-shipping`).
4. Wire `ResourceManager` (`src/core/resource.cpp`):
   - In `loadAll`, replace the desktop `.mp3` scan and the Android
     `kAndroidSounds` loop with one platform-independent loop over
     `synthInfos()`: `auto pcm = synthesizeSfx(stem);` build
     `Wave{ .data = malloc'd copy of pcm (raylib Wave ownership is
     malloc/free — the one sanctioned use), .frameCount = pcm.size(),
     .sampleRate = 44100, .sampleSize = 16, .channels = 1 }`;
     `Sound snd = LoadSoundFromWave(wave); UnloadWave(wave);`
     (ownership pattern from `raudio.c:935-937`); if `validSound`,
     insert under the stem key, else record failure as today.
     Delete `kAndroidSounds` and the `extFromPath` audio use.
   - Debug `reloadSound(key)`: re-run `synthesizeSfx(key)` and swap
     the sound (keep-last-good on failure, mirroring current
     semantics); `reloadByPath` drops its `.mp3` branch (audio is
     re-rendered by stem from the debug overlay, not by file path).
   - `src/main.cpp` watcher: remove `.mp3` from the watched
     extensions (only `.png`/`.ttf` remain file-watched).
   - Precondition unchanged and newly important: `InitAudioDevice()`
     must precede `loadAll` (`resource.cpp:2`) because
     `LoadSoundFromWave` converts to the *device* format
     (see Constraints: cached-Sound memory).
5. Gate/script updates: `scripts/build-android-apk.sh` — delete
   `assets/audio` from the required-dir loop only. `check_assets.py`
   — remove the audio kind from manifest parsing, disk globbing,
   signature checks, and verify loops; audio correctness is now
   owned by `test_sfx_synth.cpp`. `ASSETS.md` — re-freeze from repo
   root with the full local img/font tree present (precondition:
   `--freeze` rewrites the whole inventory from disk,
   `check_assets.py:72-93`); audio rows disappear.
6. Move the 8 legacy MP3s to `build/audio-legacy-backup/` and remove
   `assets/audio/`; update `NOTICE` (audio first-party synthesized;
   images/data still unverified), `README.md` (asset tree/count,
   tracked-assets claim at `:54`), `AGENTS.md`, `docs/android.md`,
   `docs/cardgame-lab.md`, and write `docs/audio.md`.
7. Verify per Acceptance Criteria; tune recipes by ear against the
   dumped WAVs and the legacy backup (delete the backup only after
   ear-check passes). No encoder-delay compensation exists or is
   needed — buffers play at PCM position; tests/dump measure attack
   position directly instead of trusting ears.

## Constraints

- **Zero shipped audio bytes and zero build-time generation:** no
  `assets/audio/`, no Python/FFmpeg/CMake generation step, no new
  build tool. The synthesizer is ordinary shipped C++ in
  `src/logic/`; the WAV dump is debug-tools-only and must not leak
  into shipping binaries (`make check-shipping` gates this, dump
  symbols/strings included).
- **Performance:** synthesis happens once, at load, on the main
  thread (never the audio thread, never per-play, no stream
  processors). All-8 render < 10 ms Release desktop (acceptance
  measures and logs it; Android arm64 number recorded where a
  device/emulator is available, hard cap 50 ms). Playback is pure
  buffer replay via the existing `playSfx` path — no runtime DSP.
- **Memory:** cached `Sound`s are device-format conversions made by
  raylib (f32, device sample rate, device channels — roughly
  9.73 s × 48 kHz × 4 B × 2 ch ≈ 3.7 MB if the device is 48 kHz
  stereo). Accepted: negligible next to texture memory, and
  identical in kind to today's decoded MP3 `Sound`s. The temporary
  mono s16 `Wave` buffers are freed immediately after conversion.
- **Determinism:** Step 1 render rules (embedded sine-table
  literals, integer phase, repeated-multiplication envelopes,
  fixed-seed xorshift32, round-to-nearest quantization) => identical
  recipe code yields byte-identical PCM on any IEEE-754 host;
  byte-identical synth twice is a unit test, and a grep for
  `std::sin/exp/pow` inside sample loops is an acceptance item.
- **Pure logic boundary:** `sfx_synth.*` includes no raylib headers
  and links into `run_tests` unmodified (doctest, `CHECK`,
  deterministic — house testing rules). Raylib conversion lives
  only in `resource.cpp`.
- **Single source of truth:** recipes exist once, in C++. No Python
  twin, no generated tables at build time (sine-table literals are
  checked-in constants). If a future tool generates the table, it
  generates the literal and the diff is reviewable.
- `playSfx`, `Sfx` enum, stem keys, and loudness hierarchy are
  preserved; only the *source* of the buffers changes. No AI
  text-to-audio, no samples, no audio middleware (SoLoud/FMOD/Wwise),
  no runtime file decoding of audio anywhere.

## Acceptance Criteria

- [x] `make test` passes including `test_sfx_synth` (determinism,
  durations +-10 ms, peak ceilings, RMS +-0.5 dB, `deal-card`
  -40 dB-by-115 ms, unknown-stem empty); grep shows no
  `std::sin/std::exp/std::pow` calls inside synth sample loops.
- [x] Desktop: `make run` plays all 8 SFX in game (ear-check sub-item:
  objective comparison against `build/audio-legacy-backup/` done in
  this environment — dumps/ffprobe/RMS/peak/spectra/click-jump
  analysis, see Notes; preserved WAVs + backup await a human listen);
  with `GAME_TEST_SFX_DUMP_DIR` set in a lab build, 8 WAVs are dumped —
  `ffprobe` shows pcm_s16le / 44100 Hz / mono, durations within
  tolerance; total synth time logged < 10 ms (Release).
- [x] No `assets/audio/` directory exists; `git status` shows no
  audio files untracked/modified; `ASSETS.md` (post-freeze) has no
  audio rows and `make check-assets` passes; `NOTICE` no longer
  lists audio as rights-unverified (images/data still listed);
  `make check-shipping` passes (dump code absent from shipping
  binary).
- [x] Android: with `assets/audio/` absent (the new normal),
  `./scripts/build-android-apk.sh arm64-v8a` passes its
  required-dir and manifest pre-checks and builds (full APK where
  the NDK is present); `unzip -l` on the APK shows **no**
  `assets/audio/*` entries; synth time on device/emulator recorded
  (< 50 ms cap) — DEFERRED sub-item: no real device was attached and
  emulator testing is prohibited by AGENTS.md (added during this
  task); see Notes.
- [x] Size/perf recorded in task Notes after implementation: APK
  size delta vs the pre-task 4.9 MB baseline (audio contribution
  zero; binary delta from synth code reported), startup synth ms
  (desktop + Android), cached-audio memory estimate.
- [x] Debug hot-reload: in a lab build, re-running synth for a stem
  (debug overlay reload) swaps the sound with keep-last-good
  behavior (F8 lab run logged no reload failures; raylib's hard
  StopSound truncation caveat in Notes); no `.mp3` file watching
  remains.

## Notes

Planning research summary (2026-12-11) — decision record, final
revision after multi-angle review of the original draft and a
follow-up reframing around the project's hidden objectives
(maximal performance, minimal app size):

- Current state verified: 8 MP3s, ~10 s total, 182 KB, stereo (one at
  320 kbps), embedded provenance tags in `lose`/`win`; no audio is
  tracked in git (`git ls-files assets/audio` = 0; `.gitignore:48-50`
  "equivalent assets will be replaced later"), so a clean checkout
  currently builds *silently* soundless on desktop (absent files
  warn nothing; `playSfx` no-ops) and fails the Android required-dir
  check. `NOTICE:17-18` lists audio rights as unverified. Current
  APK: 4.9 MB, audio entries STORED uncompressed (~178 KiB, 3.6 %).
- **Superseded draft 1 (Python generator -> MP3 files):** rejected —
  hard unpinned FFmpeg dependency, cross-version byte drift defeating
  the `ASSETS.md` freeze on every non-author machine, MP3
  priming/pre-echo on transient SFX, source-tree generation races,
  set-atomicity and restaging gaps (full list in the review).
- **Superseded draft 2 (Python generator -> WAV files):** rejected
  after the hidden objectives were stated — WAV 44.1k mono is
  ~838 KiB stored in the APK (+13 % app size) to save a one-time
  decode measured in milliseconds; WAV 22.05k halves that at an
  audible bandwidth cost. Both pay file bytes for data the CPU can
  regenerate in ~ms.
- **Chosen (draft 3, runtime synthesis):** zero shipped audio bytes
  (synth code ~10-30 KB in the binary), no build tools, no generated
  artifacts to stage/freeze/race over, deterministic PCM under the
  Step 1 rules, headless-testable (`run_tests`), and ear-tunable via
  the debug-only WAV dump. Costs accepted: recipes live in C++
  (slower iteration than a script — mitigated by the dump), runtime
  behavior must be proven on-device (mitigated by unit tests +
  dump), debug file-reload for audio is replaced by resynthesis.
  Streaming synthesis via raylib stream processors was rejected:
  audio-thread constraints buy nothing for one-shot SFX whose
  buffers are ~3.7 MB cached.
- Generator/recognition notes carried over: stdlib-only ethos
  argued against NumPy/SciPy (unpinned), a C++ *host codegen tool*
  (cross-compile trap — moot now that synthesis is shipped code),
  and sfxr-family engines (opaque 24-parameter model, no real
  sequencer for jingles — borrow recipe *shapes* only). AI
  text-to-audio (Stable Audio Open/AudioGen/MusicGen) rejected as
  before: poor precision on <200 ms UI/impact sounds, prompt/seed
  brittleness, 8-16 GB VRAM, licensing — disproportionate for 10 s
  of blips, and antithetical to determinism.
- Loudness/DSP corrections vs draft 1: per-sound RMS targets instead
  of blanket -1 dBFS peak normalization (legacy peaks span
  -17.9..0.0 dB); `deal-card` envelope silent by 115 ms because
  `playSfx` hard-stops at the 120 ms retrigger; band-limited
  harmonics and phase-integrated sweeps behind the "aliasing-safe"
  claim; exact xorshift32 spec. (Draft 1's MP3-priming concern is
  moot: no encoder, and bundled dr_mp3 honours LAME Xing tags
  anyway.)
- Residual risks, consciously accepted: build-time code execution
  from the checkout itself is inherent to this repo's
  FetchContent/CMake build (hosted CI for untrusted PRs would need
  sandboxing regardless); synth quality is only as good as the
  on-device ear check (dump + backup originals mitigate);
  `libmain.so` size (15.5 MB raw unstripped today) dwarfs the synth
  code — stripping/symbol policy is a separate, larger size lever
  outside this task.

- **Implementation record (2026-12-11):** `src/logic/sfx_synth.{h,cpp}`
  renders all 8 stems (embedded 256-entry sine table, integer phase,
  xorshift32 seeds per recipe, band-limited per-note wavetables,
  repeated-multiplication envelopes, RMS scaling to per-recipe
  targets: chest −25, coins −19, deal-card −30, equip −21, hit −23,
  lose −23, shield −20, win −21 dBFS; ceilings −1…−6). Recipes as
  specified; deal-card is exactly zero from 115 ms. `ResourceManager`
  has one platform-independent synthesis loop (`LoadSoundFromWave` +
  `UnloadWave`, malloc-owned Wave, invalid conversions unloaded);
  debug `reloadSound` re-synthesizes by stem keep-last-good;
  `sfx_dump` is lab-only behind `GAME_TEST_SFX_DUMP_DIR`.
  `check_assets.py` drops the audio kind and now errors on any stray
  `assets/audio/`; the APK script refuses a stray `assets/audio/`
  (see deviations). Docs: `docs/audio.md`, README/NOTICE/AGENTS/
  android/cardgame-lab updated; `ASSETS.md` refrozen (23 rows, no
  audio). Legacy MP3s moved to `build/audio-legacy-backup/`
  (182,726 B); dumped WAVs at `build/audio-dump/`.
- **Verification:** `make test` 178 cases / 11,234 assertions pass
  (incl. exact stem-set, endpoint-zero, determinism x2); ASan/UBSan
  `make sanitize` passes; `format-check`, `check-assets`,
  `check-data`, `check-shipping` pass. Grep: zero
  `std::sin/std::exp/std::pow` in the synth. ffprobe on all 8 dumped
  WAVs: pcm_s16le / 44100 Hz / mono, durations exact (deal-card
  0.150 s). Measured RMS within 0.001 dB of every target; peaks
  5.1–10.8 dB below ceilings (worst shield −6.08 vs −1.0). Lab F8
  manual reload run: no reload-failure records.
- **Perf/size (measured):** lab dump synth times (Release preset)
  4.93 / 4.95 / 7.07 ms across 3 runs (< 10 ms budget); standalone
  200-rep harness after the wavetable reciprocal optimization:
  min 4.38 / avg 5.86 / p95 7.84 ms. Audio bytes removed from APK:
  182,726 B stored (exact). APKs: arm64 5,094,584 → 5,073,627 B;
  armeabi-v7a 5,078,269 → 4,934,365 B (pre-task `dist/` artifacts vs
  rebuilt). Synth object: text+rodata ≈8 KB (arm64 .text 5,648 B;
  desktop object 13,794 B total); the unstripped Android `libmain.so`
  grows ~110 KB raw, ~112 KB of it DWARF debug info that deflates to
  a few KB — stripping policy remains the separate larger lever noted
  below. Cached device-format audio ≈3.7 MB (9.73 s × 48 kHz × f32 ×
  stereo) as estimated in Constraints.
- **Deferred (needs user / real device):** (1) human ear-check —
  this environment cannot listen; objective comparison vs legacy
  (durations, RMS/peak, spectra, first/last samples zero, max
  sample jumps waveform-intrinsic) is done and the WAVs + legacy
  backup are preserved for a human listen; delete the backup only
  after that passes. (2) Android on-device synth ms (< 50 ms cap)
  and runtime listening — no real device was attached (`adb devices`
  empty) and AGENTS.md now prohibits emulator testing (an x86_64
  AVD boot attempt begun before that instruction arrived was
  abandoned with the server restart; no install result is claimed).
  Both Android ABIs build/package-verify with audio absent.
- **Accepted deviations:** (a) per-note 2048-float wavetable scratch
  allocations (17 × 8 KiB per all-8 render, load/reload only) vs
  Step 1's literal "no allocation beyond the returned buffers" — the
  mechanism that meets the <10 ms budget for low triangle notes;
  scratch float buffer likewise. (b) APK script change beyond the
  required-dir loop: GNU find on a missing `assets/audio` under
  `set -euo pipefail` is fatal in the manifest-diff/duplicate-stem
  finds, so those now cover img/fonts only, plus an explicit
  stray-audio refusal (empirically necessary for the absent-dir
  acceptance build). (c) `check_shipping.py` gained the dump
  patterns; `resource.h` lost `_soundPaths`. (d) `reloadSound`
  during playback still hard-stops the old sound (raylib StopSound
  has no fade; pre-existing debug-only behavior, documented in
  code) — the swap itself is generation-identical. (e) Cross-host
  byte-identity held only after disabling FP contraction for
  `sfx_synth.cpp` in CMake (`-ffp-contract=off`, GNU/Clang): with
  `-mfma` contraction on, hit/shield differed by ≤5 samples × 1 LSB;
  with it off, `-mfma` output is hash-identical to the plain build.
  Wavetable playback deviates from the ideal Fourier sum by
  ≤~2×10⁻⁴ FS (sub-LSB after scaling), now stated in code/docs.
- **Reviews:** four sub-agent reviews (DSP/determinism, integration/
  Android, acceptance/docs compliance, perf/memory/testing) found
  no blockers or majors; all minors/nits above were fixed and
  re-verified (tests, both APKs, gates, sanitize) before closing.
- **Post-close tuning pass (2026-12-11, user ear-check feedback
  "toy/cheap"):** user listened to the v1 dump (sounds OK but toy-like)
  and supplied a real armeabi-v7a device (Android 11): v1 APK installed
  and cold-launched clean (TotalTime 1904 ms incl. all asset loads, no
  RESOURCE failures in logcat) — on-device runtime thus verified for
  v1; a dedicated on-device synth-ms figure is still not separately
  instrumented (shipping build logs no synth timing). Spectral
  analysis of the v1 dump (numpy/scipy Welch) vs legacy showed: melodic
  notes 94–98% fundamental-only, hit 100% of whole-file energy below
  250 Hz, chest 95% below 250 Hz. V2 recipes: melodic notes became a
  warm additive stack (sub-octave + fundamental cluster wavetable,
  +6-cent detuned partner, k=2..5 harmonic-stack wavetable morphing
  at tau/1.5, delayed growing 5.2 Hz vibrato on long notes); hit
  gained an octave growl partial and mid/crack noise bands; chest
  gained a 1700 Hz wobble-modulated whoosh and wood-knock partials
  with a reduced thud; shield low modes became detuned beating pairs
  plus a 4.2 kHz ping; coins gained inharmonic metallic partials;
  deal-card gained a sine flick sweep. Analysis also caught (and the
  fix corrected) a cluster-table traversal bug that doubled melodic
  pitch in the first v2 render. After tuning: melodic harmonics
  measure ~70% fundamental / ~15% k2 / ~5% k3 energy, hit attack
  (0–60 ms) centroid 2308 Hz, chest attack 3368 Hz; RMS targets and
  peak ceilings unchanged and still asserted by tests (worst margin
  hit peak −3.2 dB vs −1 ceiling). Cost: all-8 harness avg ≈7.3 ms
  (min ≈5.8 ms; lab single-shots 6.6–9.6 ms under load-average ~3,
  one 10.8 ms spike recorded during measurement), vs ≈5.9 ms avg
  for v1. `make test` (178/11,234), sanitize, format-check,
  check-assets and check-shipping pass on the v2 code; both APKs
  rebuilt (arm64 5,085,915 B, armeabi-v7a 4,942,557 B), v2 dumped
  WAVs in `build/audio-dump/` for a fresh human ear-check (legacy
  backup still retained). The v2 armeabi-v7a APK was also installed
  on the same device (`adb install -r` Success), launched OK with
  the process alive and no RESOURCE/FATAL lines in logcat.
- **Follow-up fixes (2026-12-11, user feedback):** (1) ADSR envelopes:
  v1–v2 notes had attack + exponential decay-to-zero only. Melodic
  notes (equip/win/lose, coins ring-out) now decay toward a sustain
  level (0.10–0.35) held until a 10–100 ms raised-cosine release;
  percussive recipes keep decay-to-zero. Measured: win/lose tail
  100 ms RMS windows now hold ≈−20…−23 dB through the sustain then
  release; all RMS/peak budgets still asserted by tests. (2) Bugfix
  (pre-existing, user-reported): passive monster attacks below the
  hero played no sound — `checkMonsterPlay` discards the passive
  `resolveMonster` effect (and its Hit soundEffect) and the screen
  only played the played card's sound. `GameScreen::updatePhase` now
  plays `Sfx::Hit` at the exact lunge-landing frame where the
  deferred passive damage becomes visible (synced with the visual;
  cloak-dodged passives correctly stay silent). Verified: tests +
  sanitize pass, both APKs rebuilt, v3 armeabi-v7a installed on the
  user's device and cold-launched clean (TotalTime 1755 ms, no
  RESOURCE/FATAL logcat lines).
