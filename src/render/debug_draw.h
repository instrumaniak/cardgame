// src/render/debug_draw.h — Game-space debug outlines (T039, tools builds)
// Drawing only: reads GameState, never mutates it.
#pragma once

#include "core/entities.h"
#include "screens/game_screen.h"

namespace game::render {

// Draws slot outlines over the visible board: type colors for placed cards,
// gray for consumed, faint for empty, green legal targets, orange hover.
void drawDebugBoard(const GameState& state, const DebugAnimationInfo& anim, float x, float y);

} // namespace game::render
