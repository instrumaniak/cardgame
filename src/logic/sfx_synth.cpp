// src/logic/sfx_synth.cpp — Pure runtime SFX synthesizer (T046)
// Determinism rules for every sample loop below:
//   * oscillators read the embedded 256-entry sine table (literals
//     below; identical parse on every IEEE-754 host) with linear
//     interpolation, driven by an integer phase accumulator;
//   * pitch sweeps integrate phase and advance frequency by repeated
//     multiplication; envelopes decay by repeated multiplication;
//   * noise is a fixed-seed xorshift32 (per recipe, in the table);
//   * no libm transcendental is called inside a sample loop — every
//     coefficient (filter alphas, decay factors, RMS linears) is a
//     literal evaluated offline from the formula in its comment.
// The only libm call is one square root per rendered buffer (the RMS
// measurement, outside the render loops). Quantization is
// round-to-nearest with a hard PCM16 clamp that must never trigger
// (the peak-ceiling unit tests fail first if a recipe overshoots).
// CMake compiles this file with FP contraction disabled
// (-ffp-contract=off on GNU/Clang): without it, an FMA contraction in
// the interpolation/filter math can differ by 1 LSB across targets,
// which would break the byte-identical-across-hosts property above.
#include "logic/sfx_synth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace game::logic {
namespace {

// ---------------------------------------------------------------- RNG
// xorshift32 (13/17/5), 16-sample warm-up, output in [-1, 1).
// A zero seed is remapped to 1 (xorshift's zero state is degenerate and
// absorbing); every recipe seed in the table below is non-zero, so the
// remap never triggers in practice.
class XorShift32 {
public:
  explicit XorShift32(std::uint32_t seed) : _state(seed != 0u ? seed : 1u) {
    for (int i = 0; i < 16; ++i) {
      (void)nextRaw();
    }
  }

  float nextFloat() {
    const std::uint32_t raw = nextRaw();
    return static_cast<float>(raw >> 8) * (1.0f / 8388608.0f) - 1.0f;
  }

private:
  std::uint32_t nextRaw() {
    _state ^= _state << 13;
    _state ^= _state >> 17;
    _state ^= _state << 5;
    return _state;
  }

  std::uint32_t _state;
};

// ------------------------------------------------------------- filters
// One-pole lowpass: y += alpha * (x - y), zero initial state.
// alpha = 1 - e^(-2*pi*fc/sr), evaluated offline per coefficient.
struct OnePoleLowpass {
  float alpha;
  float state = 0.0f;
  float process(float x) {
    state += alpha * (x - state);
    return state;
  }
};
constexpr float kLp400Alpha = 0.0553968086f;  // fc = 400 Hz
constexpr float kLp900Alpha = 0.1203474435f;  // fc = 900 Hz
constexpr float kLp1200Alpha = 0.1571540086f; // fc = 1200 Hz
constexpr float kLp1700Alpha = 0.2151078486f; // fc = 1700 Hz

// One-pole highpass: y = alpha * (y_prev + x - x_prev), zero state.
// alpha = e^(-2*pi*fc/sr), evaluated offline per coefficient.
struct OnePoleHighpass {
  float alpha;
  float prevInput = 0.0f;
  float prevOutput = 0.0f;
  float process(float x) {
    const float y = alpha * (prevOutput + x - prevInput);
    prevInput = x;
    prevOutput = y;
    return y;
  }
};
constexpr float kHp900Alpha = 0.8796525565f;  // fc = 900 Hz
constexpr float kHp1200Alpha = 0.8428459914f; // fc = 1200 Hz
constexpr float kHp3000Alpha = 0.6521846368f; // fc = 3000 Hz

// ------------------------------------------------------- decay factors
// Per-sample envelope factors: e^(-1/(tau*sr)) for the tau in the name,
// evaluated offline. Envelopes multiply by these once per sample.
constexpr float kDecay12ms = 0.9981121395f;
constexpr float kDecay28ms = 0.9991904801f;
constexpr float kDecay30ms = 0.9992444277f;
constexpr float kDecay45ms = 0.9994962217f;
constexpr float kDecay60ms = 0.9996221425f;
constexpr float kDecay90ms = 0.9997480791f;
constexpr float kDecay110ms = 0.9997938782f;
constexpr float kDecay120ms = 0.9998110534f;
constexpr float kDecay130ms = 0.9998255865f;
constexpr float kDecay150ms = 0.9998488398f;
constexpr float kDecay180ms = 0.9998740316f;
constexpr float kDecay220ms = 0.9998969338f;
constexpr float kDecay250ms = 0.9999093012f;
constexpr float kDecay260ms = 0.9999127894f;
constexpr float kDecay350ms = 0.9999352143f;
constexpr float kDecay380ms = 0.9999403288f;
constexpr float kDecay400ms = 0.9999433123f;
constexpr float kDecay420ms = 0.9999460116f;
constexpr float kDecay450ms = 0.9999496107f;
constexpr float kDecay500ms = 0.9999546496f;
constexpr float kDecay550ms = 0.9999587722f;
constexpr float kDecay600ms = 0.9999622078f;
constexpr float kDecay650ms = 0.9999651149f;
constexpr float kDecay700ms = 0.9999676066f;

// ------------------------------------------------------------ sine table
// sin(2*pi*i/256) for i in [0, 256), 8-decimal float literals.
constexpr std::array<float, 256> kSineTable = {
  +0.00000000f, +0.02454123f, +0.04906767f, +0.07356456f, +0.09801714f, +0.12241068f, +0.14673047f,
  +0.17096189f, +0.19509032f, +0.21910124f, +0.24298018f, +0.26671276f, +0.29028468f, +0.31368174f,
  +0.33688985f, +0.35989504f, +0.38268343f, +0.40524131f, +0.42755509f, +0.44961133f, +0.47139674f,
  +0.49289819f, +0.51410274f, +0.53499762f, +0.55557023f, +0.57580819f, +0.59569930f, +0.61523159f,
  +0.63439328f, +0.65317284f, +0.67155895f, +0.68954054f, +0.70710678f, +0.72424708f, +0.74095113f,
  +0.75720885f, +0.77301045f, +0.78834643f, +0.80320753f, +0.81758481f, +0.83146961f, +0.84485357f,
  +0.85772861f, +0.87008699f, +0.88192126f, +0.89322430f, +0.90398929f, +0.91420976f, +0.92387953f,
  +0.93299280f, +0.94154407f, +0.94952818f, +0.95694034f, +0.96377607f, +0.97003125f, +0.97570213f,
  +0.98078528f, +0.98527764f, +0.98917651f, +0.99247953f, +0.99518473f, +0.99729046f, +0.99879546f,
  +0.99969882f, +1.00000000f, +0.99969882f, +0.99879546f, +0.99729046f, +0.99518473f, +0.99247953f,
  +0.98917651f, +0.98527764f, +0.98078528f, +0.97570213f, +0.97003125f, +0.96377607f, +0.95694034f,
  +0.94952818f, +0.94154407f, +0.93299280f, +0.92387953f, +0.91420976f, +0.90398929f, +0.89322430f,
  +0.88192126f, +0.87008699f, +0.85772861f, +0.84485357f, +0.83146961f, +0.81758481f, +0.80320753f,
  +0.78834643f, +0.77301045f, +0.75720885f, +0.74095113f, +0.72424708f, +0.70710678f, +0.68954054f,
  +0.67155895f, +0.65317284f, +0.63439328f, +0.61523159f, +0.59569930f, +0.57580819f, +0.55557023f,
  +0.53499762f, +0.51410274f, +0.49289819f, +0.47139674f, +0.44961133f, +0.42755509f, +0.40524131f,
  +0.38268343f, +0.35989504f, +0.33688985f, +0.31368174f, +0.29028468f, +0.26671276f, +0.24298018f,
  +0.21910124f, +0.19509032f, +0.17096189f, +0.14673047f, +0.12241068f, +0.09801714f, +0.07356456f,
  +0.04906767f, +0.02454123f, +0.00000000f, -0.02454123f, -0.04906767f, -0.07356456f, -0.09801714f,
  -0.12241068f, -0.14673047f, -0.17096189f, -0.19509032f, -0.21910124f, -0.24298018f, -0.26671276f,
  -0.29028468f, -0.31368174f, -0.33688985f, -0.35989504f, -0.38268343f, -0.40524131f, -0.42755509f,
  -0.44961133f, -0.47139674f, -0.49289819f, -0.51410274f, -0.53499762f, -0.55557023f, -0.57580819f,
  -0.59569930f, -0.61523159f, -0.63439328f, -0.65317284f, -0.67155895f, -0.68954054f, -0.70710678f,
  -0.72424708f, -0.74095113f, -0.75720885f, -0.77301045f, -0.78834643f, -0.80320753f, -0.81758481f,
  -0.83146961f, -0.84485357f, -0.85772861f, -0.87008699f, -0.88192126f, -0.89322430f, -0.90398929f,
  -0.91420976f, -0.92387953f, -0.93299280f, -0.94154407f, -0.94952818f, -0.95694034f, -0.96377607f,
  -0.97003125f, -0.97570213f, -0.98078528f, -0.98527764f, -0.98917651f, -0.99247953f, -0.99518473f,
  -0.99729046f, -0.99879546f, -0.99969882f, -1.00000000f, -0.99969882f, -0.99879546f, -0.99729046f,
  -0.99518473f, -0.99247953f, -0.98917651f, -0.98527764f, -0.98078528f, -0.97570213f, -0.97003125f,
  -0.96377607f, -0.95694034f, -0.94952818f, -0.94154407f, -0.93299280f, -0.92387953f, -0.91420976f,
  -0.90398929f, -0.89322430f, -0.88192126f, -0.87008699f, -0.85772861f, -0.84485357f, -0.83146961f,
  -0.81758481f, -0.80320753f, -0.78834643f, -0.77301045f, -0.75720885f, -0.74095113f, -0.72424708f,
  -0.70710678f, -0.68954054f, -0.67155895f, -0.65317284f, -0.63439328f, -0.61523159f, -0.59569930f,
  -0.57580819f, -0.55557023f, -0.53499762f, -0.51410274f, -0.49289819f, -0.47139674f, -0.44961133f,
  -0.42755509f, -0.40524131f, -0.38268343f, -0.35989504f, -0.33688985f, -0.31368174f, -0.29028468f,
  -0.26671276f, -0.24298018f, -0.21910124f, -0.19509032f, -0.17096189f, -0.14673047f, -0.12241068f,
  -0.09801714f, -0.07356456f, -0.04906767f, -0.02454123f
};

// ------------------------------------------------------------- helpers
int framesForMs(int ms) {
  return (ms * kSynthSampleRate) / 1000;
}

// Sine from an integer phase (top 8 bits index the table, next 8 bits
// drive linear interpolation to the following entry).
float sineFromPhase(std::uint32_t phase) {
  const std::uint32_t index = phase >> 24;
  const float frac = static_cast<float>((phase >> 16) & 0xFFu) * (1.0f / 256.0f);
  const float a = kSineTable[index];
  const float b = kSineTable[(index + 1u) & 0xFFu];
  return a + (b - a) * frac;
}

std::uint32_t phaseIncrement(double freqHz) {
  return static_cast<std::uint32_t>(freqHz * (4294967296.0 / 44100.0));
}

// Raised-cosine ramps via the sine table: 0.5 -/+ 0.5*cos(pi*i/len),
// with cos(x) read as sin(x + pi/2) so no transcendental is evaluated.
float raisedCosineAttack(int i, int len) {
  if (len <= 0) {
    return 1.0f;
  }
  const std::uint32_t phase =
    static_cast<std::uint32_t>(i) * (2147483648ULL / static_cast<unsigned>(len)) + 0x40000000u;
  return 0.5f - 0.5f * sineFromPhase(phase);
}

float raisedCosineRelease(int i, int len) {
  if (len <= 0) {
    return 1.0f;
  }
  const std::uint32_t phase =
    static_cast<std::uint32_t>(i) * (2147483648ULL / static_cast<unsigned>(len)) + 0x40000000u;
  return 0.5f + 0.5f * sineFromPhase(phase);
}

// Band-limited Fourier content: harmonic k is included only while
// k*f0 < 20000 Hz (at 44.1 kHz this keeps every partial alias-free).
// The square wavetable sums odd harmonics at 1/k (x 4/pi) in
// buildWaveTable below, never per output sample. (Triangle remains a
// NoteSpec waveform tag for the melodic recipes, which render as the
// additive partial stack in renderNotes since the v2 warmth pass.)
float oscSine(std::uint32_t phase) {
  return sineFromPhase(phase);
}

enum class Waveform { Sine, Square, Triangle };

struct NoteSpec {
  float freqHz;
  int startMs;
  int durationMs;
  float decayPerSample;
  float gain;
  // ADSR sustain/release stage (v3): the decay envelope approaches
  // `sustain` instead of zero (0 = classic exponential decay, right
  // for percussive one-shots), and the final release fall spans
  // `releaseMs` instead of the default 5 ms. Melodic long notes use
  // sustain 0.15–0.35 with 25–90 ms releases; short/percussive notes
  // keep the defaults.
  float sustain = 0.0f;
  int releaseMs = 5;
};

// Band-limited square wavetable for one note (coins only since the
// v2 warmth pass — melodic notes render additively in renderNotes):
// the Fourier sum is evaluated once per table entry (2048 per turn)
// instead of once per output sample, keeping the same band-limited
// harmonic content (< 20 kHz) at one lookup per sample. Linear
// interpolation between table entries is a resampling step, so
// playback deviates from the ideal per-sample Fourier sum by up to
// ~2e-4 FS (measured in the T046 review; sub-LSB after scaling).
constexpr int kWaveTableSize = 2048;

// Harmonic-outer accumulation: each harmonic's reciprocal gain is
// computed once (one division per harmonic, not per table entry) and
// every entry receives its per-harmonic additions in the same
// ascending-k order a per-sample sum would produce.
std::vector<float> buildWaveTable(float freqHz) {
  std::vector<float> table(static_cast<size_t>(kWaveTableSize), 0.0f);
  constexpr float kNorm = 1.2732395447f; // 4/pi
  for (int k = 1; k * freqHz < 20000.0f; k += 2) {
    const float gain = 1.0f / static_cast<float>(k);
    for (int i = 0; i < kWaveTableSize; ++i) {
      const std::uint32_t phase =
        (static_cast<std::uint32_t>(i) << 21) * static_cast<std::uint32_t>(k); // turn/2048 * k
      table[static_cast<size_t>(i)] += sineFromPhase(phase) * gain;
    }
  }
  for (float& v : table) {
    v *= kNorm;
  }
  return table;
}

float waveTableSample(const std::vector<float>& table, std::uint32_t phase) {
  const std::uint32_t index = phase >> 21;
  const float frac = static_cast<float>(phase & 0x1FFFFFu) * (1.0f / 2097152.0f);
  const float a = table[index];
  const float b = table[(index + 1u) & 0x7FFu];
  return a + (b - a) * frac;
}

// Sub-octave + fundamental cluster table for additive notes: spans
// two fundamental turns (4096 entries) so the sub-octave sine completes
// exactly one turn while the fundamental completes two. One lookup per
// sample replaces two oscillator evaluations; the detuned partner
// cannot live in a periodic table (its beat period is ~0.5 s), so it
// stays a live voice in renderNotes.
float clusterSample(const std::vector<float>& table, std::uint32_t phase) {
  const std::uint32_t index = phase >> 20;
  const float frac = static_cast<float>((phase >> 12) & 0xFFu) * (1.0f / 256.0f);
  const float a = table[index];
  const float b = table[(index + 1u) & 0xFFFu];
  return a + (b - a) * frac;
}

// Additive partial voice riding on a note (v2 warmth pass, 2026-12-11):
// spectral analysis of the v1 dump showed melodic notes at 94-98%
// fundamental-only energy (pure triangle hollowness — the "toy" quality).
// Triangle notes now render as a warm partial stack instead of a bare
// triangle wavetable: sub-octave body, a +6-cent detuned fundamental
// partner (slow beating), and a full harmonic series whose higher
// partials decay faster (tau/k), so the attack is bright and the tail
// settles warm and pure — the drawbar/additive recipe behind organ and
// plucked-string richness. Square notes keep their wavetable core and
// gain inharmonic metallic partials; sine notes gain an octave partial.
struct PartialVoice {
  std::uint32_t inc = 0;
  std::uint32_t phase = 0;
  float gain = 0.0f;
  float decay = 1.0f;
  float env = 1.0f;
};

// decayPerSample^power by repeated multiplication (setup-time only).
float decayPowered(float base, int power) {
  float d = base;
  for (int i = 1; i < power; ++i) {
    d *= base;
  }
  return d;
}

// Note sequencer with a per-note ADSR envelope: raised-cosine attack
// (4 ms), exponential decay by repeated multiplication toward the
// note's sustain level (0 for percussive notes = classic decay to
// silence; >0 holds a warm sustained core), and a raised-cosine
// release over the note's final releaseMs. A fresh integer phase
// accumulator per note. Adds into the buffer at the note offset, so
// overlapping tails sum naturally. Triangle (additive)
// notes also carry a delayed, growing vibrato (5.2 Hz, up to ±0.35% ≈
// ±6 cents, starting 200 ms into the note over a 300 ms ramp) applied
// to the shared fundamental phase — harmonics read off that phase
// inherit it proportionally, which is the "left hand" motion that
// keeps long notes expressive instead of static.
void renderNotes(std::vector<float>& buffer, const NoteSpec* notes, int count, Waveform wave) {
  constexpr int kAttackSamples = 176; // ~4 ms (>= the 3 ms floor)
  // Harmonics k=2..5 (gains/offsets; higher partials measured inaudible
  // in the v2 profile and dropped for render budget). Pre-spread
  // phases control crest, as in the shield modal table.
  constexpr float kHarmonicGains[4] = {0.65f, 0.38f, 0.24f, 0.16f};
  constexpr std::uint32_t kHarmonicPhases[4] = {
    0x20000000u,
    0x5A000000u,
    0x10000000u,
    0x75000000u,
  };
  for (int n = 0; n < count; ++n) {
    const NoteSpec& note = notes[n];
    const int start = framesForMs(note.startMs);
    const int length = framesForMs(note.durationMs);
    const int attackLen = std::min(kAttackSamples, length / 4);
    const int releaseLen = std::min(framesForMs(note.releaseMs), length / 4);
    const std::uint32_t inc = phaseIncrement(note.freqHz);
    const bool additive = wave == Waveform::Triangle;
    const std::vector<float> table =
      wave == Waveform::Square ? buildWaveTable(note.freqHz) : std::vector<float>{};

    std::array<PartialVoice, 12> voices{};
    int voiceCount = 0;
    auto addVoice = [&](float freq, float gain, int decayPow, std::uint32_t phase) {
      if (voiceCount >= static_cast<int>(voices.size())) {
        return;
      }
      PartialVoice& v = voices[static_cast<size_t>(voiceCount++)];
      v.inc = phaseIncrement(freq);
      v.phase = phase;
      v.gain = gain;
      v.decay = decayPowered(note.decayPerSample, decayPow);
      v.env = 1.0f;
    };
    // Additive-note state: cluster table (sub+fundamental, same decay),
    // detuned partner voice, and one harmonic-stack wavetable (k=2..5
    // with their gains/phases baked in) whose mix decays at tau/1.5 —
    // a brightness morph from bright attack to warm tail at one lookup
    // per sample instead of per-harmonic voices (profiling showed
    // per-voice harmonics blew the render budget; the morph is
    // perceptually equivalent at these gains).
    std::vector<float> cluster;
    std::vector<float> harmTable;
    std::uint32_t detuneInc = 0;
    // Brightness morph decays at tau/1.5 (sqrt of the tau/3 factor):
    // setup-time square root, once per note, outside sample loops.
    const float harmDecay = std::sqrt(decayPowered(note.decayPerSample, 3));
    float harmEnv = 1.0f;
    float detuneEnv = 1.0f;
    std::uint32_t detunePhase = 0;
    if (additive) {
      cluster.assign(4096, 0.0f);
      for (int j = 0; j < 4096; ++j) {
        const std::uint32_t fundPhase = static_cast<std::uint32_t>(j) << 21;
        const std::uint32_t subPhase = static_cast<std::uint32_t>(j) << 20;
        cluster[static_cast<size_t>(j)] =
          sineFromPhase(subPhase) * 0.28f + sineFromPhase(fundPhase);
      }
      harmTable.assign(2048, 0.0f);
      for (int j = 0; j < 2048; ++j) {
        const std::uint32_t fundPhase = static_cast<std::uint32_t>(j) << 21;
        float sum = 0.0f;
        for (int h = 0; h < 4; ++h) {
          const int k = h + 2;
          if (k * note.freqHz < 9000.0f) {
            sum +=
              sineFromPhase(
                fundPhase * static_cast<std::uint32_t>(k) + kHarmonicPhases[static_cast<size_t>(h)]
              ) *
              kHarmonicGains[static_cast<size_t>(h)];
          }
        }
        harmTable[static_cast<size_t>(j)] = sum;
      }
      detuneInc = phaseIncrement(note.freqHz * 1.0034717f); // +6 cents
    } else if (wave == Waveform::Square) {
      addVoice(note.freqHz * 2.0f, 0.30f, 2, 0x20000000u);
      if (note.freqHz * 4.2f < 12000.0f) {
        addVoice(note.freqHz * 4.2f, 0.22f, 5, 0x5A000000u);
      }
      if (note.freqHz * 7.1f < 12000.0f) {
        addVoice(note.freqHz * 7.1f, 0.12f, 9, 0x10000000u);
      }
    } else { // Sine: one octave partial for body
      addVoice(note.freqHz * 2.0f, 0.25f, 2, 0x20000000u);
    }

    const std::uint32_t lfoInc = phaseIncrement(5.2);
    std::uint32_t lfoPhase = 0;
    std::uint32_t phase = 0;
    // Half-rate phase for the 2-turn cluster table: it traverses all
    // 4096 entries over two fundamental cycles (sub completes one,
    // fundamental two). Reading the cluster with the fundamental phase
    // would traverse it in one cycle and double the pitch — caught by
    // spectral analysis of the first v2 dump (k=2 at ~80% energy).
    std::uint32_t clusterPhase = 0;
    const std::uint32_t clusterInc = inc >> 1;
    float decayEnv = 1.0f;
    // Hoist the bounds clamp out of the sample loop (every recipe note
    // ends inside its buffer; this guard only keeps a future recipe
    // from writing out of bounds).
    const int clampedLength = start >= static_cast<int>(buffer.size())
                                ? 0
                                : std::min(length, static_cast<int>(buffer.size()) - start);
    for (int i = 0; i < clampedLength; ++i) {
      const int at = start + i;
      float attackRel = 1.0f;
      if (i < attackLen) {
        attackRel *= raisedCosineAttack(i, attackLen);
      }
      if (i >= length - releaseLen) {
        attackRel *= raisedCosineRelease(i - (length - releaseLen), releaseLen);
      }
      float value = 0.0f;
      if (additive) {
        double vibFactor = 1.0;
        if (i > 8820) { // vibrato speaks 200 ms after the note, grows over 300 ms
          const double ramp = std::min(1.0, static_cast<double>(i - 8820) / 13230.0);
          vibFactor = 1.0 + 0.0035 * ramp * static_cast<double>(sineFromPhase(lfoPhase));
        }
        lfoPhase += lfoInc;
        value = clusterSample(cluster, clusterPhase) * decayEnv +
                sineFromPhase(detunePhase) * 0.38f * detuneEnv;
        if (harmEnv > 0.008f) {
          value += waveTableSample(harmTable, phase) * harmEnv;
        }
        phase += static_cast<std::uint32_t>(static_cast<double>(inc) * vibFactor);
        clusterPhase += static_cast<std::uint32_t>(static_cast<double>(clusterInc) * vibFactor);
        detunePhase += static_cast<std::uint32_t>(static_cast<double>(detuneInc) * vibFactor);
        // (double multiply per voice is the accurate path; the two
        // casts above are the only vibrato cost per sample.)
        decayEnv = note.sustain + (decayEnv - note.sustain) * note.decayPerSample;
        detuneEnv = note.sustain + (detuneEnv - note.sustain) * note.decayPerSample;
        harmEnv *= harmDecay; // brightness morph always decays to silence
      } else {
        const float base = wave == Waveform::Sine ? oscSine(phase) : waveTableSample(table, phase);
        value = base * decayEnv;
        for (int vIdx = 0; vIdx < voiceCount; ++vIdx) {
          PartialVoice& v = voices[static_cast<size_t>(vIdx)];
          value += sineFromPhase(v.phase) * v.gain * v.env;
          v.phase += v.inc;
          v.env *= v.decay;
        }
        phase += inc;
        decayEnv = note.sustain + (decayEnv - note.sustain) * note.decayPerSample;
      }
      buffer[static_cast<size_t>(at)] += value * attackRel * note.gain;
    }
  }
}

// Final 10 ms raised-cosine fall to exactly zero (click-free end even
// when a recipe's own tail has not fully decayed).
void applyGlobalFadeOut(std::vector<float>& buffer) {
  constexpr int kFadeSamples = 441; // 10 ms
  const int len = static_cast<int>(buffer.size());
  const int fade = std::min(kFadeSamples, len);
  for (int i = 0; i < fade; ++i) {
    const int at = len - fade + i;
    buffer[static_cast<size_t>(at)] *= raisedCosineRelease(i, fade);
  }
}

// Scales the float render so its measured RMS lands on the recipe
// target (rmsLinear is 10^(targetRmsDbfs/20), evaluated offline) and
// quantizes. Deliberately no peak limiting: if the scaled peak would
// exceed the recipe ceiling the recipe is wrong, and the unit tests
// asserting the ceiling are what catch it.
std::vector<std::int16_t> quantizeToPcm16(const std::vector<float>& buffer, float rmsLinear) {
  // Four independent accumulators (fixed order, deterministic): breaks
  // the single FP add-latency chain over up to 137k samples.
  double sum0 = 0.0;
  double sum1 = 0.0;
  double sum2 = 0.0;
  double sum3 = 0.0;
  size_t i = 0;
  for (; i + 3 < buffer.size(); i += 4) {
    const double a = buffer[i];
    const double b = buffer[i + 1];
    const double c = buffer[i + 2];
    const double d = buffer[i + 3];
    sum0 += a * a;
    sum1 += b * b;
    sum2 += c * c;
    sum3 += d * d;
  }
  double sumSq = (sum0 + sum1) + (sum2 + sum3);
  for (; i < buffer.size(); ++i) {
    const double v = buffer[i];
    sumSq += v * v;
  }
  const double rms = std::sqrt(sumSq / static_cast<double>(buffer.size()));
  std::vector<std::int16_t> pcm(buffer.size());
  if (rms <= 0.0) {
    return pcm;
  }
  const float scale = static_cast<float>(static_cast<double>(rmsLinear) / rms);
  for (size_t i = 0; i < buffer.size(); ++i) {
    const long q = std::lround(buffer[i] * scale * 32767.0f);
    const long clamped = std::max(-32768L, std::min(32767L, q));
    pcm[i] = static_cast<std::int16_t>(clamped);
  }
  return pcm;
}

// --------------------------------------------------------------- recipes
void renderDealCard(std::vector<float>& buffer, std::uint32_t seed) {
  // Short highpassed noise swipe. playSfx hard-stops the previous
  // instance at the 120 ms retrigger while dealing, so this recipe is
  // silent by 115 ms: the 100-115 ms raised-cosine fall reaches zero
  // exactly there and the remaining buffer frames stay zero.
  XorShift32 rng(seed);
  OnePoleHighpass hp{kHp900Alpha};
  const int attackLen = 176;
  const int silentFrom = framesForMs(115);
  const int fadeFrom = framesForMs(100);
  // A short upward sine sweep under the noise gives the swipe a card-
  // flick body (v2: pure HP noise measured flat .51 spectrally flat,
  // harsh and characterless on its own).
  constexpr float kSweepRatio = 1.0002135228f; // (2100/900)^(1/(0.09*sr))
  const int sweepSamples = framesForMs(90);
  float sweepFreq = 900.0f;
  std::uint32_t sweepPhase = 0;
  float decayEnv = 1.0f;
  for (size_t i = 0; i < buffer.size(); ++i) {
    const float filtered = hp.process(rng.nextFloat());
    const float sweep = sineFromPhase(sweepPhase);
    sweepPhase += phaseIncrement(sweepFreq);
    if (static_cast<int>(i) < sweepSamples) {
      sweepFreq *= kSweepRatio;
    }
    float env = decayEnv;
    if (static_cast<int>(i) < attackLen) {
      env *= raisedCosineAttack(static_cast<int>(i), attackLen);
    }
    if (static_cast<int>(i) >= silentFrom) {
      env = 0.0f;
    } else if (static_cast<int>(i) >= fadeFrom) {
      env *= raisedCosineRelease(static_cast<int>(i) - fadeFrom, silentFrom - fadeFrom);
    }
    buffer[i] = (filtered + sweep * 0.22f) * env;
    decayEnv *= kDecay28ms;
  }
}

void renderHit(std::vector<float>& buffer, std::uint32_t seed) {
  // Sine pitch drop 180 -> 50 Hz (exponential sweep over 350 ms, then
  // held at 50 Hz) under an exponential decay, plus a lowpassed noise
  // thump. Sweep advances by repeated multiplication per sample and
  // phase is integrated, never recomputed from elapsed time.
  constexpr float kSweepRatio = 0.9999170145f; // (50/180)^(1/(0.35*sr))
  XorShift32 rng(seed);
  OnePoleLowpass lpLow{kLp400Alpha};
  OnePoleLowpass lpMid{kLp1200Alpha};
  OnePoleHighpass hpCrack{kHp3000Alpha};
  const int attackLen = 176;
  const int sweepSamples = framesForMs(350);
  const float harmDecay = decayPowered(kDecay220ms, 2); // octave partial, tau/2
  float freqHz = 180.0f;
  std::uint32_t phase = 0;
  float sineEnv = 1.0f;
  float harmEnv = 1.0f;
  float noiseEnv = 1.0f;
  float crackEnv = 1.0f;
  for (size_t i = 0; i < buffer.size(); ++i) {
    const float sine = sineFromPhase(phase);
    const float harm = sineFromPhase(phase * 2u);
    phase += phaseIncrement(freqHz);
    if (static_cast<int>(i) < sweepSamples) {
      freqHz *= kSweepRatio;
    }
    float sEnv = sineEnv;
    float hEnv = harmEnv;
    float nEnv = noiseEnv;
    float cEnv = crackEnv;
    if (static_cast<int>(i) < attackLen) {
      const float attack = raisedCosineAttack(static_cast<int>(i), attackLen);
      sEnv *= attack;
      hEnv *= attack;
      nEnv *= attack;
      cEnv *= attack;
    }
    // One noise stream through three bands (v2: v1's single LP400
    // thump measured 100% of energy below 250 Hz — a soft toy boom
    // with no crack). Mid band carries the body, HP band the attack
    // crack; the octave partial gives the pitch drop a growl.
    const float noiseIn = rng.nextFloat();
    const float low = lpLow.process(noiseIn);
    const float mid = lpMid.process(noiseIn);
    const float crack = hpCrack.process(noiseIn);
    buffer[i] = sine * sEnv * 0.75f + harm * hEnv * 0.35f + low * nEnv * 0.45f + mid * nEnv * 0.8f +
                crack * cEnv * 0.9f;
    sineEnv *= kDecay220ms;
    harmEnv *= harmDecay;
    noiseEnv *= kDecay90ms;
    crackEnv *= kDecay45ms;
  }
}

void renderChest(std::vector<float>& buffer, std::uint32_t seed) {
  // Lowpassed noise creak/whoosh (40 ms raised attack, then decay)
  // with a low sine thud under the lid end. V2: the whoosh cutoff
  // rises 900 -> 1700 Hz and gains a slow amplitude wobble (creak
  // modulation), and two short wood-knock partials join the thud —
  // v1 measured 95% of energy below 250 Hz (muffled boom, the noise
  // layer inaudible under the thud after RMS scaling).
  XorShift32 rng(seed);
  OnePoleLowpass lp{kLp1700Alpha};
  const int attackLen = framesForMs(40);
  const std::uint32_t lfoInc = phaseIncrement(6.5);
  std::uint32_t lfoPhase = 0;
  float decayEnv = 1.0f;
  for (size_t i = 0; i < buffer.size(); ++i) {
    const float filtered = lp.process(rng.nextFloat());
    float env = 0.0f;
    if (static_cast<int>(i) < attackLen) {
      env = raisedCosineAttack(static_cast<int>(i), attackLen);
    } else {
      env = decayEnv * (0.78f + 0.22f * sineFromPhase(lfoPhase));
      decayEnv *= kDecay150ms;
    }
    lfoPhase += lfoInc;
    buffer[i] = filtered * env;
  }
  static const NoteSpec kThud[] = {
    {210.0f, 90, 160, kDecay90ms, 0.50f},
    {340.0f, 190, 140, kDecay90ms, 0.40f},
    {78.0f, 260, 240, kDecay120ms, 0.45f},
  };
  renderNotes(buffer, kThud, 3, Waveform::Sine);
}

struct PartialSpec {
  float freqHz;
  float gain;
  std::uint32_t initialPhase; // fraction of a turn, pre-spread (crest)
  float decayPerSample;
};

void renderShield(std::vector<float>& buffer, std::uint32_t seed) {
  // Inharmonic modal clang: a fixed partial table (all < 20 kHz,
  // phases pre-spread to control crest factor, higher partials decay
  // faster) plus a short highpassed attack tick. V2: the two lowest
  // modes are detuned pairs (±0.125%, gains 0.62/0.38) so they beat and
  // shimmer instead of ringing statically, and a short 4.2 kHz ping
  // joins the tick.
  static const PartialSpec kPartials[] = {
    {659.25f, 0.50f, 0x00000000u, kDecay650ms},
    {1806.60f, 0.32f, 0x2147ae14u, kDecay420ms}, // 659.25 * 2.74, phase 0.13
    {3103.90f, 0.22f, 0x5eb851ebu, kDecay260ms}, // 659.25 * 4.71, phase 0.37
    {4477.90f, 0.14f, 0x9c28f5c2u, kDecay180ms}, // 659.25 * 6.79, phase 0.61
    {6091.50f, 0.09f, 0xd47ae147u, kDecay110ms}, // 659.25 * 9.24, phase 0.83
    {8570.30f, 0.05f, 0x35c28f5cu, kDecay90ms},  // 659.25 * 13.0, phase 0.21
  };
  constexpr int kSpecCount = 6;
  // Detuned pairs on the two lowest modes only (where beating is
  // audible); higher modes stay single for render budget.
  constexpr int kVoiceCount = 2 * 2 + (kSpecCount - 2);
  std::array<std::uint32_t, kVoiceCount> phases{};
  std::array<std::uint32_t, kVoiceCount> increments{};
  std::array<float, kVoiceCount> gains{};
  std::array<float, kVoiceCount> decays{};
  std::array<float, kVoiceCount> envs{};
  int voiceIdx = 0;
  for (int p = 0; p < kSpecCount; ++p) {
    const int pairCount = p < 2 ? 2 : 1;
    for (int pair = 0; pair < pairCount; ++pair) {
      const size_t idx = static_cast<size_t>(voiceIdx++);
      const float freq =
        kPartials[p].freqHz * (pairCount == 1 ? 1.0f : (pair == 0 ? 0.99875f : 1.00125f));
      phases[idx] = kPartials[p].initialPhase + (pair == 0 ? 0u : 0x10000000u);
      increments[idx] = phaseIncrement(freq);
      gains[idx] = kPartials[p].gain * (pairCount == 1 ? 1.0f : (pair == 0 ? 0.62f : 0.38f));
      decays[idx] = kPartials[p].decayPerSample;
      envs[idx] = 1.0f;
    }
  }
  XorShift32 rng(seed);
  OnePoleHighpass hp{kHp3000Alpha};
  const int attackLen = 176;
  const std::uint32_t pingInc = phaseIncrement(4200.0);
  std::uint32_t pingPhase = 0;
  float pingEnv = 1.0f;
  float tickEnv = 1.0f;
  for (size_t i = 0; i < buffer.size(); ++i) {
    float modal = 0.0f;
    for (int p = 0; p < kVoiceCount; ++p) {
      const size_t idx = static_cast<size_t>(p);
      modal += sineFromPhase(phases[idx]) * envs[idx] * gains[idx];
      phases[idx] += increments[idx];
      envs[idx] *= decays[idx];
    }
    const float tick = hp.process(rng.nextFloat()) * tickEnv * 0.38f;
    tickEnv *= kDecay12ms;
    const float ping = sineFromPhase(pingPhase) * pingEnv * 0.15f;
    pingPhase += pingInc;
    pingEnv *= kDecay30ms;
    float attack = 1.0f;
    if (static_cast<int>(i) < attackLen) {
      attack = raisedCosineAttack(static_cast<int>(i), attackLen);
    }
    buffer[i] = (modal * 0.8f + tick + ping) * attack;
  }
}

void renderCoins(std::vector<float>& buffer) {
  // Classic two-note square pickup: B5 short, E6 ringing out, with
  // inharmonic metallic partials over the square core (v2).
  static const NoteSpec kNotes[] = {
    {987.77f, 0, 90, kDecay110ms, 0.9f},
    {1318.51f, 90, 280, kDecay130ms, 1.0f, 0.12f, 40}, // sustain+release (ADSR)
  };
  renderNotes(buffer, kNotes, 2, Waveform::Square);
}

void renderEquip(std::vector<float>& buffer) {
  // Three-note ascending warm additive arpeggio (C5-E5-G5).
  static const NoteSpec kNotes[] = {
    {523.25f, 0, 200, kDecay180ms, 0.9f, 0.15f, 15},
    {659.25f, 180, 220, kDecay180ms, 0.9f, 0.15f, 15},
    {783.99f, 360, 320, kDecay220ms, 1.0f, 0.30f, 40},
  };
  renderNotes(buffer, kNotes, 3, Waveform::Triangle);
}

void renderWin(std::vector<float>& buffer) {
  // Major-key ascending warm additive jingle, final note ringing out.
  static const NoteSpec kNotes[] = {
    {523.25f, 0, 300, kDecay350ms, 0.9f, 0.10f, 10},
    {659.25f, 280, 320, kDecay350ms, 0.9f, 0.10f, 10},
    {783.99f, 580, 340, kDecay380ms, 0.9f, 0.12f, 15},
    {1046.50f, 900, 380, kDecay420ms, 0.95f, 0.18f, 20},
    {1318.51f, 1260, 420, kDecay500ms, 0.95f, 0.22f, 30},
    {1567.98f, 1660, 840, kDecay650ms, 1.0f, 0.35f, 90},
  };
  renderNotes(buffer, kNotes, 6, Waveform::Triangle);
}

void renderLose(std::vector<float>& buffer) {
  // Minor-key descending warm additive jingle, final note ringing out.
  static const NoteSpec kNotes[] = {
    {440.00f, 0, 420, kDecay400ms, 0.9f, 0.10f, 15},
    {349.23f, 380, 440, kDecay400ms, 0.9f, 0.12f, 15},
    {293.66f, 780, 460, kDecay450ms, 0.9f, 0.15f, 20},
    {220.00f, 1200, 500, kDecay500ms, 0.95f, 0.18f, 25},
    {174.61f, 1660, 540, kDecay550ms, 0.95f, 0.22f, 35},
    {146.83f, 2160, 950, kDecay700ms, 1.0f, 0.32f, 100},
  };
  renderNotes(buffer, kNotes, 6, Waveform::Triangle);
}

// ---------------------------------------------------------- recipe table
// rmsLinear = 10^(targetRmsDbfs/20), evaluated offline (the dB value
// lives in SynthInfo; the linear twin avoids a per-call conversion).
// Seeds are fixed integer constants per recipe (no string hashing).
struct Recipe {
  SynthInfo info;
  float rmsLinear;
  std::uint32_t seed;
};

constexpr std::array<Recipe, 8> kRecipes = {{
  {{"chest", 500, -25.0f, -3.0f}, 0.0562341325f, 0x9E3779B9u},
  {{"coins", 370, -19.0f, -1.0f}, 0.1122018454f, 0x85EBCA6Bu},
  {{"deal-card", 150, -30.0f, -6.0f}, 0.0316227766f, 0x27D4EB2Fu},
  {{"equip", 680, -21.0f, -2.0f}, 0.0891250938f, 0x165667B1u},
  {{"hit", 1380, -23.0f, -1.0f}, 0.0707945784f, 0xD3A2646Cu},
  {{"lose", 3110, -23.0f, -2.0f}, 0.0707945784f, 0xFD7046C5u},
  {{"shield", 1040, -20.0f, -1.0f}, 0.1000000000f, 0xB55A4F09u},
  {{"win", 2500, -21.0f, -1.0f}, 0.0891250938f, 0x9E3779B1u},
}};

const Recipe* findRecipe(std::string_view stem) {
  for (const Recipe& recipe : kRecipes) {
    if (stem == recipe.info.stem) {
      return &recipe;
    }
  }
  return nullptr;
}

} // namespace

const std::array<SynthInfo, 8>& synthInfos() {
  static const std::array<SynthInfo, 8> infos = [] {
    std::array<SynthInfo, 8> out{};
    for (size_t i = 0; i < kRecipes.size(); ++i) {
      out[i] = kRecipes[i].info;
    }
    return out;
  }();
  return infos;
}

const std::array<const char*, 8>& synthStems() {
  static const std::array<const char*, 8> stems = [] {
    const std::array<SynthInfo, 8>& infos = synthInfos();
    std::array<const char*, 8> out{};
    for (size_t i = 0; i < infos.size(); ++i) {
      out[i] = infos[i].stem;
    }
    return out;
  }();
  return stems;
}

std::vector<std::int16_t> synthesizeSfx(std::string_view stem) {
  const Recipe* recipe = findRecipe(stem);
  if (recipe == nullptr) {
    return {};
  }
  std::vector<float> buffer(static_cast<size_t>(framesForMs(recipe->info.durationMs)), 0.0f);
  if (stem == "chest") {
    renderChest(buffer, recipe->seed);
  } else if (stem == "coins") {
    renderCoins(buffer);
  } else if (stem == "deal-card") {
    renderDealCard(buffer, recipe->seed);
  } else if (stem == "equip") {
    renderEquip(buffer);
  } else if (stem == "hit") {
    renderHit(buffer, recipe->seed);
  } else if (stem == "lose") {
    renderLose(buffer);
  } else if (stem == "shield") {
    renderShield(buffer, recipe->seed);
  } else if (stem == "win") {
    renderWin(buffer);
  }
  applyGlobalFadeOut(buffer);
  return quantizeToPcm16(buffer, recipe->rmsLinear);
}

} // namespace game::logic
