// Draws the current Game state with the Renderer: baked zone geometry, rigs (player / monsters / NPCs /
// wanderers / gather nodes), spell effects, drops and the sky. Pure presentation: reads Game, never mutates it.
#pragma once
#include "../core/game.hpp"
#include "renderer.hpp"

namespace mesa {

SceneLighting scene_lighting(const Game& g);
void draw_sky(const Game& g, const SceneLighting& L);
void draw_game_world(Renderer& r, const Game& g, const Json& art_meta);
// Project a world (Ursina-space) point to screen; returns false when behind the camera.
bool world_to_screen(const Renderer& r, V3 p, Vector2& out);

}  // namespace mesa
