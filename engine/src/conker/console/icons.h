#pragma once
// The game's pictures of the Xbox controller's buttons, told by their texels' hash, and the same buttons as the player's own controller shows them.
#include <cstdint>
#include <vector>

namespace console {

extern bool g_ps_icons;
constexpr int kIcons = 24;

// the button a texture is the picture of, -1 for any other
int IconOf(uint64_t hash);
// the button of the controller that the player has made this one of the game
int Physical(int button);
// its picture: BGRA, square; returns the side
uint32_t DrawIcon(int icon, std::vector<uint8_t>& px);

}  // namespace console
