// Window drawing entry points implemented in ui_panels.cpp (internal to the UI layer).
#pragma once
#include "ui.hpp"

namespace mesa {

void draw_character_window(Ui& ui, Game& g);
void draw_drag_ghost_and_tooltips(Ui& ui, Game& g);
void draw_shop(Ui& ui, Game& g);
void draw_merchant_dialog(Ui& ui, Game& g);
void draw_cooking(Ui& ui, Game& g);
void draw_catch_book(Ui& ui, Game& g, Renderer& r);
void draw_full_map(Ui& ui, Game& g);
void draw_minimap(Ui& ui, Game& g);
void draw_merc_inventory(Ui& ui, Game& g);

}  // namespace mesa
