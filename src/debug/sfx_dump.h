// src/debug/sfx_dump.h — Debug-only WAV dump of synthesized SFX (T046)
// Development-only: linked only when CARDGAME_DEBUG_TOOLS is ON (desktop
// lab builds, never Android). Re-runs the deterministic synthesizer and
// writes each buffer as a minimal PCM16 WAV for ear-tuning / ffprobe.
#pragma once

namespace game::debug {

// When env GAME_TEST_SFX_DUMP_DIR is set and non-empty, synthesizes all
// eight stems, writes <dir>/<stem>.wav for each, and logs the total
// synth time. Returns true only when every WAV was written; with the
// env var unset it is a no-op returning false.
bool dumpSynthWavsFromEnv();

} // namespace game::debug
