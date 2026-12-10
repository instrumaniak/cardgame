// src/debug/profile_zones.h — Coarse profiling zones (T039 slice f)
// No-op unless CARDGAME_TRACY is enabled with a matching Tracy 0.15.0
// client. Zones are deliberately coarse (frame/update/draw/board-gen):
// per-card zones only behind a measured hotspot. Busy-frame marking is
// the caller's job (continuous FrameMark saturates at the 60 FPS wait).
// Usage: CARDGAME_ZONE("update");  CARDGAME_FRAME_MARK();
#pragma once

#ifdef CARDGAME_TRACY
#include <tracy/Tracy.hpp>
#define CARDGAME_ZONE(name) ZoneScopedN(name)
#define CARDGAME_FRAME_MARK() FrameMark
#else
#define CARDGAME_ZONE(name) ((void)0)
#define CARDGAME_FRAME_MARK() ((void)0)
#endif
