#pragma once
// The console title's own settings screen and controller options (XBE_CONSOLE): shown before the game starts and over it.
#include <cstdint>

#include "core/input.h"

namespace console {

constexpr int kButtons = 12;  // cross circle square triangle R1 L1 L2 R2 options touchpad L3 R3, the order of the game's A B X Y black white LT RT start back LS RS

// settings.toml options
extern bool g_language_auto, g_set_up, g_at_start, g_direct_hit, g_ps_icons, g_invert_x, g_invert_y, g_swap_sticks;
extern uint32_t g_render_height, g_defaults, g_sensitivity, g_dead_zone, g_vibration, g_combo, g_menu_language;
extern uint32_t g_map[kButtons];

// before the title's first picture: holds the title when the screen is to be shown first
void AtStart();
// a controller as the player set it up, then the game's own hooks (keyboard::Pad)
void Pad(int port, input::Pad& pad);
// the television's rate; the platform layer sets it
extern int g_refresh;

}  // namespace console
