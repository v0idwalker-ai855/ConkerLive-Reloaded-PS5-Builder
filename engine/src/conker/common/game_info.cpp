#include "app/app.h"
#include "audio/audio.h"
#include "common/characters.h"
#include "common/cutscenes.h"
#include "common/display.h"
#include "common/fpv.h"
#include "common/fur.h"
#include "common/gamepad.h"
#include "common/gameplay.h"
#include "common/grass.h"
#include "common/keyboard.h"
#include "common/lighting.h"
#include "common/reflection.h"
#include "common/rope.h"
#include "common/ui.h"
#ifdef XBE_CONSOLE
#include "console/console.h"
#include "gpu/backend.h"
#endif
#include "common/vignette.h"
#include "common/water.h"

namespace {

// after the settings load: the fps cap follows frame_rate, the fur, water and grass programs get their shading,
// then the lit programs theirs, reflective floors their depth
void Init() {
    display::Init();
    fur::Init();
    water::Init();
    grass::Init();
    lighting::Init();
    reflection::Init();
    audio::g_title_gain = cutscenes::AudioGain;  // cutscene_volume
}

}  // namespace

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Live & Recompiled",        // window and splash
    .short_title = L"Live & Recompiled",  // message boxes
    .name = L"Conker",                    // window classes, crash dumps, handover event
    .log = "game",                        // log file prefix
    .settings = "settings.toml",          // settings file in app::ConfigDir
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .images = {{"default.xbe", "Game"}},  // each recompiled xbe and its exe, for title launches
    .options = {{"fps_overlay", &ui::g_fps_overlay, nullptr},  // ImGui settings menu options (src/conker/game/ui.cpp)
                {"fps_in_title", &ui::g_fps_title, nullptr},
                {"frame_rate", nullptr, &display::g_frame_rate},  // 30, 60, 120, 180 or 240 (src/conker/game/display.cpp)
                {"console_timing", &display::g_console_timing, nullptr},  // the game at 30, the rest interpolated (display.cpp)
                {"skippable_cutscenes", &cutscenes::g_skippable, nullptr},  // LT skips any cutscene (hooks.cpp)
                {"cutscene_volume", nullptr, &cutscenes::g_volume_db},  // in-engine cutscenes louder, 0 to 12 dB (hooks.cpp)
                {"rope_physics", &rope::g_physics, nullptr},  // ropes swing as a weighted chain (rope.cpp)
                {"grass_wind", &grass::g_wind, nullptr},  // distant grass sways too (hooks.cpp)
                {"grass_max_lod", &grass::g_max_lod, nullptr},  // distant grass keeps all its blades (hooks.cpp)
                {"grass_fade", &grass::g_fade, nullptr},  // distant grass fades out, else solid however far (hooks.cpp)
                {"fur_shading", &fur::g_shading, nullptr},  // lit, soft edged fur shells (src/conker/common/fur.cpp)
                {"fur_distant", &fur::g_distant, nullptr},  // distant fur keeps all its shells (hooks.cpp)
                {"character_max_lod", &characters::g_max_lod, nullptr},  // players keep their full model (hooks.cpp)
                {"dynamic_water", &water::g_dynamic, nullptr},  // flowing, rippling water (src/conker/common/water.cpp)
                {"per_pixel_lighting", &lighting::g_per_pixel, nullptr},  // lit per pixel (src/conker/common/lighting.cpp)
                {"floor_depth", &reflection::g_floor_depth, nullptr},  // floors over reflections blur by their own depth (reflection.cpp)
                {"bat_10x_damage", &gameplay::g_bat_10x_damage, nullptr},  // 10x damage for all of Conker's attacks (gameplay.cpp)
                {"fpv_toggle", &fpv::g_allow_toggle, nullptr},  // first-person POV mode toggle with LT / Q (fpv.cpp)
                {"fpv_look_speed", nullptr, &fpv::g_look_speed},  // first person's right stick turn, percent (fpv.cpp)
#ifdef XBE_CONSOLE
                {"sharpness", nullptr, &gpu::g_look.sharpness},  // the finished picture (gpu/vulkan.cpp BlitFrame), in %
                {"brightness", nullptr, &gpu::g_look.brightness},
                {"contrast", nullptr, &gpu::g_look.contrast},
                {"saturation", nullptr, &gpu::g_look.saturation},
                {"language_auto", &console::g_language_auto, nullptr},  // the game speaks the console's language
                {"defaults", nullptr, &console::g_defaults},
                {"render_height", nullptr, &console::g_render_height},
                {"set_up", &console::g_set_up, nullptr},
                {"screen_at_start", &console::g_at_start, nullptr},  // src/conker/console/screen.cpp
                {"ps_buttons", &console::g_ps_icons, nullptr},
                {"direct_hit", &console::g_direct_hit, nullptr},
                {"auto_resolution", &gpu::g_auto_scale, nullptr},
                {"invert_x", &console::g_invert_x, nullptr},
                {"invert_y", &console::g_invert_y, nullptr},
                {"swap_sticks", &console::g_swap_sticks, nullptr},
                {"sensitivity", nullptr, &console::g_sensitivity},
                {"dead_zone", nullptr, &console::g_dead_zone},
                {"vibration", nullptr, &console::g_vibration},
                {"screen_buttons", nullptr, &console::g_combo},
                {"screen_language", nullptr, &console::g_menu_language},
                {"button_cross", nullptr, &console::g_map[0]},
                {"button_circle", nullptr, &console::g_map[1]},
                {"button_square", nullptr, &console::g_map[2]},
                {"button_triangle", nullptr, &console::g_map[3]},
                {"button_r1", nullptr, &console::g_map[4]},
                {"button_l1", nullptr, &console::g_map[5]},
                {"button_l2", nullptr, &console::g_map[6]},
                {"button_r2", nullptr, &console::g_map[7]},
                {"button_options", nullptr, &console::g_map[8]},
                {"button_touchpad", nullptr, &console::g_map[9]},
                {"button_l3", nullptr, &console::g_map[10]},
                {"button_r3", nullptr, &console::g_map[11]},
#endif
                {"vignette", &vignette::g_on, nullptr}},  // the game's darkened screen edges (src/conker/game/vignette.cpp)
    // the [playerN] tables: each player's keyboard bindings, mouse look, invert aim and vibration
    // (src/conker/game/keyboard.cpp, mouse.cpp, hooks.cpp)
    .load = keyboard::Load,
    .save = keyboard::Save,               // writes them
    .init = Init,                         // after the settings load: the fps cap, fur and waves
    .loaded = nullptr,                    // image in memory, before its entry point runs
    .window = nullptr,                    // the game window is up
    .message = ui::Message,               // window messages first; true takes one
    .ui = ui::Draw,                       // ImGui drawing each frame
#ifdef XBE_CONSOLE
    .pad = console::Pad,
#else
    .pad = keyboard::Pad,                 // each player's keyboard and mouse as their pad (src/conker/game/keyboard.cpp)
#endif
    .rumble = gamepad::Rumble,            // each player's rumble at their vibration % (src/conker/game/hooks.cpp)
    .aspect = display::Aspect,            // the camera patch draws the display's shape (src/conker/game/display.cpp)
};
