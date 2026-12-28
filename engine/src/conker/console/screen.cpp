// The settings screen of the console title: the game's picture options, improvements, controls, buttons, sound and languages, worked with a
// controller, before the game starts and over it. Stands in for game/ui.cpp where XBE_CONSOLE is set. Drawn with ImGui's draw list alone: the
// rows, their focus and their repeats are its own, so that a controller works it as a console's own menu.
#include "common/ui.h"

#ifdef XBE_CONSOLE

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <imgui.h>

#include "app/app.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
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
#include "common/vignette.h"
#include "common/warp.h"
#include "common/water.h"
#include "console/console.h"
#include "core/input.h"
#include "gpu/backend.h"
#include "kernel/kernel.h"

namespace console {

bool g_language_auto = true;
uint32_t g_defaults = 0;
uint32_t g_render_height = 0;  // the PC builder's choice in lines; the runtime keeps a share of the television's
bool g_set_up = false, g_at_start = true, g_direct_hit = true, g_ps_icons = true, g_invert_x = false, g_invert_y = false, g_swap_sticks = false;
uint32_t g_sensitivity = 100, g_dead_zone = 10, g_vibration = 100, g_combo = 0, g_menu_language = 0;
uint32_t g_map[kButtons] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
int g_refresh = 120;

}  // namespace console

namespace ui {

bool g_fps_overlay = false;
bool g_fps_title = false;

namespace {

using namespace console;

struct Text {
    const char* t[6];
};
#define T(key, ...) constexpr Text k_##key{{__VA_ARGS__}};
#include "console/text.inc"
#undef T

int Language() {
    static const int system = [] {
        const char* l = std::getenv("CK_LANG");
        const char* codes[] = {"en", "es", "fr", "de", "it", "pt"};
        for (int i = 0; l && i < 6; i++)
            if (!std::strncmp(l, codes[i], 2)) return i;
        return 0;
    }();
    return g_menu_language >= 1 && g_menu_language <= 6 ? int(g_menu_language) - 1 : system;
}
// the game's own texts in the console's language, English for one the disc does not have
const char* ConsoleLanguage() {
    const char* l = std::getenv("CK_GAME_LANG");
    return l && *l ? l : "english";
}
const char* S(const Text& t) { return t.t[Language()]; }

std::atomic<bool> g_open{false}, g_quit{false}, g_first{false};
std::atomic<int> g_owner{-1};
std::atomic<int> g_page_target{-1};
bool g_muzzled[input::kPorts] = {};
uint32_t g_stuck[input::kPorts] = {};

void Hold() { kernel::Hold((g_open.load() || g_quit.load()) && !warp::Multiplayer()); }

void Shut() {
    for (int port = 0; port < input::kPorts; port++) ui::Muzzle(port);
    g_open.store(false);
    g_quit.store(false);
    g_first.store(false);
    g_owner.store(-1);
    Hold();
}

// ---- the controllers, for the screen

enum : uint32_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kA = 16, kB = 32, kL = 64, kR = 128, kStart = 256, kY = 512, kBack = 1024, kLS = 2048, kRS = 4096, kLB = 8192, kRB = 16384 };

uint32_t Held(const input::Pad& p) {
    uint32_t h = 0;
    if (!p.connected) return 0;
    if (p.buttons & 1 || p.ly > 18000) h |= kUp;
    if (p.buttons & 2 || p.ly < -18000) h |= kDown;
    if (p.buttons & 4 || p.lx < -18000) h |= kLeft;
    if (p.buttons & 8 || p.lx > 18000) h |= kRight;
    if (p.buttons & 16) h |= kStart;
    if (p.buttons & 32) h |= kBack;
    if (p.buttons & 64) h |= kLS;
    if (p.buttons & 128) h |= kRS;
    if (p.analog[0] > 64) h |= kA;
    if (p.analog[1] > 64) h |= kB;
    if (p.analog[3] > 64) h |= kY;
    if (p.analog[4] > 64) h |= kR | kRB;
    if (p.analog[5] > 64) h |= kL | kLB;
    return h;
}

bool Combo(uint32_t h) {
    constexpr uint32_t k[] = {kLS | kRS, kBack | kStart, kLS | kStart, kLB | kRB | kStart};
    const uint32_t c = k[std::min<uint32_t>(g_combo, 3)];
    return (h & c) == c;
}

// what was pressed since the last frame, a direction held again and again
uint32_t Pressed(uint32_t held, double now) {
    static uint32_t last = ~0u;
    static double again = 0;
    uint32_t down = held & ~last;
    constexpr uint32_t kDirections = kUp | kDown | kLeft | kRight;
    if (down & kDirections) again = now + 0.38;
    else if (held & kDirections && now >= again) down |= held & kDirections, again = now + 0.075;
    last = held;
    return down;
}

// ---- the rows

struct Row {
    const char* label = "";
    std::string value;
    const char* hint = nullptr;
    std::function<void(int)> change;  // -1 or 1; cross is 1
    std::function<void()> pick;       // a row that does something rather than hold a value
    float bar = -1;                   // 0 to 1: a bar beside the value
    int button = -1, does = -1;       // a button's picture before the label and as the value
    bool heading = false;
};

struct Page {
    const Text* name;
    std::vector<Row> rows;
};

uint32_t Near(const uint32_t* list, int n, uint32_t v) {
    int best = 0;
    for (int i = 0; i < n; i++)
        if (std::abs(int(list[i]) - int(v)) < std::abs(int(list[best]) - int(v))) best = i;
    return uint32_t(best);
}

Row Toggle(const Text& label, bool& v, const Text* hint = nullptr) {
    Row r;
    r.label = S(label);
    r.value = S(v ? k_on : k_off);
    r.hint = hint ? S(*hint) : nullptr;
    r.change = [&v](int) { v = !v; };
    return r;
}
Row Percent(const Text& label, uint32_t& v, uint32_t lo, uint32_t hi, uint32_t step, const char* unit = "%", bool zero_is_off = false) {
    Row r;
    r.label = S(label);
    r.value = zero_is_off && !v ? S(k_off) : std::to_string(v) + " " + unit;
    r.bar = std::clamp(float(int(v) - int(lo)) / float(hi - lo), 0.0f, 1.0f);
    r.change = [&v, lo, hi, step](int d) { v = uint32_t(std::clamp(int(v) + d * int(step), int(lo), int(hi))); };
    return r;
}
// one of a list of values, by their names
Row Choice(const Text& label, std::vector<std::string> names, int now, std::function<void(int)> set, const Text* hint = nullptr) {
    Row r;
    r.label = S(label);
    r.value = names[size_t(std::clamp(now, 0, int(names.size()) - 1))];
    r.hint = hint ? S(*hint) : nullptr;
    const int n = int(names.size());
    r.change = [now, n, set](int d) { set((now + d + n) % n); };
    return r;
}

struct Preset {
    uint32_t height, msaa, aniso, ao;
    bool smaa;
};
constexpr Preset kPresets[] = {{720, 1, 0, 0, false}, {1080, 2, 8, 30, true}, {1440, 4, 16, 40, true}, {2160, 4, 16, 50, true}};

uint32_t PercentOf(uint32_t height) {
    const uint32_t out = std::max(app::Output().height, 1u);
    return (std::min(height, std::max(out, 1080u) * 2) * 100 + out / 2) / out;
}
int PresetNow() {
    const app::Settings& s = app::Get();
    for (int i = 0; i < 4; i++) {
        const Preset& p = kPresets[i];
        if (s.render_percent == PercentOf(p.height) && s.msaa == p.msaa && s.aniso == p.aniso && s.ambient_occlusion == p.ao && s.smaa == p.smaa) return i;
    }
    return 4;
}
void SetPreset(int i) {
    app::Settings& s = app::Get();
    const Preset& p = kPresets[i];
    s.render_percent = PercentOf(p.height), s.msaa = p.msaa, s.aniso = p.aniso, s.ambient_occlusion = p.ao, s.smaa = p.smaa;
}

void Defaults() {
    app::Settings& s = app::Get();
    SetPreset(2);
    s.aspect = "auto", s.film_grain = s.chromatic_aberration = 0, s.ambient_occlusion_radius = 30, s.volume = 100, s.menu_sounds = true;
    gpu::g_look = gpu::Look{};
    gpu::g_look.sharpness = 100;
    gpu::g_auto_scale = true;
    display::SetFrameRate(60);
    vignette::g_on = true;
    lighting::g_per_pixel = fur::g_shading = fur::g_distant = characters::g_max_lod = grass::g_wind = grass::g_max_lod = grass::g_fade = true;
    water::g_dynamic = reflection::g_floor_depth = cutscenes::g_skippable = rope::g_physics = true;
    gameplay::g_bat_10x_damage = fpv::g_allow_toggle = false;
    cutscenes::g_volume_db = 0;
    g_invert_x = g_invert_y = g_swap_sticks = g_fps_overlay = false, g_ps_icons = g_at_start = g_direct_hit = true;
    g_language_auto = true, s.language = ConsoleLanguage();
    g_sensitivity = 100, g_dead_zone = 10, g_vibration = 100, g_combo = 0;
    for (uint32_t i = 0; i < kButtons; i++) g_map[i] = i;
}

std::vector<Page> Pages() {
    app::Settings& s = app::Get();
    std::vector<Page> pages;
    {
        Page p{&k_tab_image, {}};
        p.rows.push_back(Toggle(k_at_start, g_at_start));
        const int now = PresetNow();
        Row q = Choice(k_preset, {S(k_p_original), S(k_p_balanced), S(k_p_high), S(k_p_max), S(k_p_custom)}, now, {}, &k_preset_h);
        q.change = [now](int d) { SetPreset(now == 4 ? (d > 0 ? 0 : 3) : (now + d + 4) % 4); };
        p.rows.push_back(q);
        static constexpr uint32_t kHeights[] = {480, 720, 1080, 1440, 1800, 2160, 2880};
        const uint32_t out = app::Output().height;
        std::vector<std::string> names;
        int count = 0;
        for (uint32_t h : kHeights)
            if (h <= std::max(out, 1080u) * 2) names.push_back(std::to_string(h) + "p" + (h == out ? "  =  TV" : "")), count++;
        const int at = int(Near(kHeights, count, (out * s.render_percent + 50) / 100));
        p.rows.push_back(Choice(k_res, names, at, [&s](int i) { s.render_percent = PercentOf(kHeights[i]); }, &k_res_h));
        p.rows.push_back(Toggle(k_auto_res, gpu::g_auto_scale, &k_auto_res_h));
        static constexpr uint32_t kRates[] = {30, 60, 120};
        const int rates = g_refresh >= 100 ? 3 : 2;
        p.rows.push_back(Choice(k_fps, rates == 3 ? std::vector<std::string>{"30", "60", "120"} : std::vector<std::string>{"30", "60"},
                                int(Near(kRates, rates, display::g_frame_rate)), [](int i) { display::SetFrameRate(kRates[i]); }, &k_fps_h));
        static const char* const kShapes[] = {"auto", "4:3", "16:9", "21:9", "32:9"};
        int shape = 0;
        for (int i = 0; i < 5; i++)
            if (s.aspect == kShapes[i]) shape = i;
        p.rows.push_back(Choice(k_aspect, {S(k_aspect_auto), "4:3", "16:9", "21:9", "32:9"}, shape, [&s](int i) { s.aspect = kShapes[i]; }));
        static constexpr uint32_t kSamples[] = {1, 2, 4, 8};
        p.rows.push_back(Choice(k_msaa, {S(k_off), "2x", "4x", "8x"}, int(Near(kSamples, 4, s.msaa)), [&s](int i) { s.msaa = kSamples[i]; }));
        p.rows.push_back(Toggle(k_smaa, s.smaa));
        static constexpr uint32_t kAniso[] = {0, 2, 4, 8, 16};
        p.rows.push_back(Choice(k_aniso, {S(k_aniso_game), "2x", "4x", "8x", "16x"}, int(Near(kAniso, 5, s.aniso)), [&s](int i) { s.aniso = kAniso[i]; }));
        p.rows.push_back(Percent(k_sharp, gpu::g_look.sharpness, 0, 100, 5, "%", true));
        p.rows.push_back(Percent(k_bright, gpu::g_look.brightness, 50, 150, 5));
        p.rows.push_back(Percent(k_contrast, gpu::g_look.contrast, 50, 150, 5));
        p.rows.push_back(Percent(k_satur, gpu::g_look.saturation, 0, 200, 5));
        p.rows.push_back(Percent(k_ao, s.ambient_occlusion, 0, 100, 5, "%", true));
        if (s.ambient_occlusion) p.rows.push_back(Percent(k_ao_reach, s.ambient_occlusion_radius, 5, 200, 5, ""));
        p.rows.push_back(Toggle(k_vignette, vignette::g_on));
        p.rows.push_back(Percent(k_grain, s.film_grain, 0, 100, 5, "%", true));
        p.rows.push_back(Percent(k_aberr, s.chromatic_aberration, 0, 100, 5, "%", true));
        pages.push_back(std::move(p));
    }
    {
        Page p{&k_tab_extra, {}};
        p.rows.push_back(Toggle(k_light, lighting::g_per_pixel, &k_light_h));
        p.rows.push_back(Toggle(k_fur, fur::g_shading));
        p.rows.push_back(Toggle(k_fur_far, fur::g_distant));
        p.rows.push_back(Toggle(k_models, characters::g_max_lod, &k_models_h));
        p.rows.push_back(Toggle(k_grass, grass::g_max_lod));
        p.rows.push_back(Toggle(k_grass_wind, grass::g_wind));
        p.rows.push_back(Toggle(k_grass_fade, grass::g_fade));
        p.rows.push_back(Toggle(k_water, water::g_dynamic));
        p.rows.push_back(Toggle(k_floor, reflection::g_floor_depth));
        p.rows.push_back(Toggle(k_rope, rope::g_physics));
        p.rows.push_back(Toggle(k_skip, cutscenes::g_skippable));
        p.rows.push_back(Toggle(k_pov, fpv::g_allow_toggle));
        p.rows.push_back(Toggle(k_damage, gameplay::g_bat_10x_damage));
        pages.push_back(std::move(p));
    }
    {
        Page p{&k_tab_pad, {}};
        p.rows.push_back(Choice(k_icons, {"Xbox", "PlayStation"}, g_ps_icons, [](int i) { g_ps_icons = i; }));
        p.rows.push_back(Toggle(k_hit, g_direct_hit, &k_hit_h));
        p.rows.push_back(Toggle(k_inv_y, g_invert_y));
        p.rows.push_back(Toggle(k_inv_x, g_invert_x));
        p.rows.push_back(Percent(k_sens, g_sensitivity, 30, 250, 5));
        p.rows.push_back(Percent(k_dead, g_dead_zone, 0, 40, 1));
        p.rows.push_back(Toggle(k_swap, g_swap_sticks));
        p.rows.push_back(Percent(k_rumble, g_vibration, 0, 100, 5, "%", true));
        p.rows.push_back(Choice(k_combo, {"L3 + R3", "Touchpad + Options", "L3 + Options", "L1 + R1 + Options"}, int(g_combo), [](int i) { g_combo = uint32_t(i); }));
        pages.push_back(std::move(p));
    }
    {
        Page p{&k_tab_buttons, {}};
        Row h;
        h.heading = true, h.label = S(k_acts);
        p.rows.push_back(h);
        for (int i = 0; i < kButtons; i++) {
            Row r;
            r.button = i, r.does = int(g_map[i]);
            r.change = [i](int d) {
                const uint32_t want = (g_map[i] + uint32_t(d + kButtons)) % kButtons;
                for (uint32_t& m : g_map)
                    if (m == want) m = g_map[i];  // the two trade places: no button of the game is lost
                g_map[i] = want;
            };
            p.rows.push_back(r);
        }
        Row r;
        r.label = S(k_reset_b);
        r.pick = [] { for (uint32_t i = 0; i < kButtons; i++) g_map[i] = i; };
        p.rows.push_back(r);
        pages.push_back(std::move(p));
    }
    {
        Page p{&k_tab_sound, {}};
        p.rows.push_back(Percent(k_volume, s.volume, 0, 100, 5));
        p.rows.push_back(Percent(k_cut_vol, cutscenes::g_volume_db, 0, 12, 1, "dB", true));
        p.rows.push_back(Toggle(k_menu_snd, s.menu_sounds));
        pages.push_back(std::move(p));
    }
    {
        Page p{&k_tab_general, {}};
        static const char* const kGame[] = {"english", "spanish", "french", "german", "italian", "japanese"};
        int lang = 0;
        for (int i = 0; i < 6; i++)
            if (!g_language_auto && s.language == kGame[i]) lang = i + 1;
        p.rows.push_back(Choice(k_lang, {S(k_as_console), "English", "Español", "Français", "Deutsch", "Italiano", "Japanese"}, lang, [&s](int i) {
            g_language_auto = i == 0;
            s.language = i ? kGame[i - 1] : ConsoleLanguage();
        }, &k_lang_h));
        p.rows.push_back(Choice(k_mlang, {S(k_as_console), "English", "Español", "Français", "Deutsch", "Italiano", "Português"}, int(g_menu_language), [](int i) { g_menu_language = uint32_t(i); }));
        p.rows.push_back(Toggle(k_counter, g_fps_overlay));
        Row r;
        r.label = S(k_reset), r.pick = Defaults;
        p.rows.push_back(r);
        pages.push_back(std::move(p));
    }
    return pages;
}

// ---- drawing

constexpr ImU32 kInk = IM_COL32(242, 240, 234, 255), kDim = IM_COL32(170, 166, 158, 255), kGold = IM_COL32(246, 178, 52, 255), kDark = IM_COL32(20, 17, 14, 255);

ImU32 Fade(ImU32 c, float a) { return (c & 0x00FFFFFF) | ImU32(float(c >> 24) * a) << 24; }

struct Pen {
    ImDrawList* dl;
    ImFont* font;
    float u;  // a 1080th of the height
    float Width(const char* s, float size) const { return font->CalcTextSizeA(size * u, FLT_MAX, 0, s).x; }
    void Write(float x, float y, float size, ImU32 c, const char* s, float wrap = 0) const { dl->AddText(font, size * u, ImVec2(std::round(x), std::round(y)), c, s, nullptr, wrap); }
};

// a button as drawn on the controller; x, y its middle, r half its height
float DrawButton(const Pen& p, float x, float y, float r, int button) {
    ImDrawList* dl = p.dl;
    const float w = std::max(2.0f, r * 0.17f), k = r * 0.46f;
    const char* names[] = {"", "", "", "", "R1", "L1", "L2", "R2", "Options", "Touchpad", "L3", "R3"};
    if (button < 4) {
        dl->AddCircleFilled(ImVec2(x, y), r, IM_COL32(38, 40, 48, 255), 48);
        dl->AddCircle(ImVec2(x, y), r, IM_COL32(120, 124, 140, 255), 48, std::max(1.0f, r * 0.06f));
        if (button == 0) {
            const ImU32 c = IM_COL32(124, 170, 240, 255);
            dl->AddLine(ImVec2(x - k, y - k), ImVec2(x + k, y + k), c, w);
            dl->AddLine(ImVec2(x + k, y - k), ImVec2(x - k, y + k), c, w);
        } else if (button == 1) {
            dl->AddCircle(ImVec2(x, y), k * 1.12f, IM_COL32(240, 98, 98, 255), 40, w);
        } else if (button == 2) {
            dl->AddRect(ImVec2(x - k, y - k), ImVec2(x + k, y + k), IM_COL32(232, 142, 200, 255), 0, 0, w);
        } else {
            dl->AddTriangle(ImVec2(x, y - k * 1.2f), ImVec2(x + k * 1.12f, y + k * 0.8f), ImVec2(x - k * 1.12f, y + k * 0.8f), IM_COL32(92, 206, 168, 255), w);
        }
        return r * 2;
    }
    const float size = r * 1.12f / p.u, tw = p.Width(names[button], size), half = tw * 0.5f + r * 0.55f;
    dl->AddRectFilled(ImVec2(x - half, y - r * 0.85f), ImVec2(x + half, y + r * 0.85f), IM_COL32(38, 40, 48, 255), r * 0.4f);
    dl->AddRect(ImVec2(x - half, y - r * 0.85f), ImVec2(x + half, y + r * 0.85f), IM_COL32(120, 124, 140, 255), r * 0.4f, 0, std::max(1.0f, r * 0.06f));
    p.Write(x - tw * 0.5f, y - size * p.u * 0.58f, size, kInk, names[button]);
    return half * 2;
}

void Sound(bool select) {
    if (app::Get().menu_sounds) audio::Play(select ? audio::Cue::Select : audio::Cue::Move);
}

int g_page = 0, g_row[8] = {1}, g_quit_choice = 0;
float g_scroll = 0, g_shown = 0, g_focus_y = -1;

void DrawScreen(uint32_t press) {
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const Pen p{ImGui::GetForegroundDrawList(), ImGui::GetFont(), std::min(size.y / 1080.0f, size.x / 1700.0f)};
    const float u = p.u, dt = std::min(ImGui::GetIO().DeltaTime, 0.05f);
    const bool first = g_first.load();
    g_shown = std::min(1.0f, g_shown + dt * 7);
    const float a = g_shown * g_shown * (3 - 2 * g_shown);
    if (const int t = g_page_target.exchange(-1); t >= 0) g_page = t;

    std::vector<Page> pages = Pages();
    if (press & (kL | kR)) {
        g_page = (g_page + (press & kR ? 1 : int(pages.size()) - 1)) % int(pages.size());
        g_scroll = 0, g_focus_y = -1;
        Sound(true);
    }
    // the last row of every page: play, or back to the game; and in the game a way out of it
    for (Page& page : pages) {
        Row r;
        r.label = S(first ? k_play : k_resume), r.pick = Shut;
        page.rows.push_back(r);
        r.label = S(k_quit), r.pick = [] { g_quit_choice = 0, g_quit.store(true); };
        page.rows.push_back(r);
    }
    const std::vector<Row>& rows = pages[size_t(g_page)].rows;
    const int n = int(rows.size());
    int& at = g_row[g_page];
    at = std::clamp(at, 0, n - 1);
    if (rows[size_t(at)].heading) at++;
    if (press & (kUp | kDown)) {
        do at = (at + (press & kDown ? 1 : n - 1)) % n;
        while (rows[size_t(at)].heading);
        Sound(false);
    }

    p.dl->AddRectFilled(ImVec2(0, 0), size, Fade(IM_COL32(17, 13, 10, first ? 255 : 226), a));
    p.dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(size.x, 250 * u), Fade(IM_COL32(120, 66, 18, 150), a), Fade(IM_COL32(74, 40, 14, 120), a), IM_COL32(17, 13, 10, 0), IM_COL32(17, 13, 10, 0));
    const float left = (size.x - 1480 * u) * 0.5f, right = size.x - left;
    p.Write(left, 54 * u, 46, Fade(kInk, a), "Conker: Live & Reloaded");

    // the pages' names; the one shown is underlined, and the line slides to it
    float x = left;
    static float line_x = 0, line_w = 0;
    for (size_t i = 0; i < pages.size(); i++) {
        const char* name = S(*pages[i].name);
        const float w = p.Width(name, 30);
        const bool on = int(i) == g_page;
        p.Write(x, 136 * u, 30, Fade(on ? kGold : kDim, a), name);
        if (on) {
            const float k = line_w == 0 ? 1 : 1 - std::exp(-dt * 18);
            line_x += (x - line_x) * k, line_w += (w - line_w) * k;
        }
        x += w + 46 * u;
    }
    p.dl->AddRectFilled(ImVec2(line_x, 178 * u), ImVec2(line_x + line_w, 182 * u), Fade(kGold, a), 2 * u);

    // the rows
    const float top = 214 * u, bottom = size.y - 176 * u, h = 56 * u;
    const float want = std::clamp((float(at) + 0.5f) * h - (bottom - top) * 0.5f, 0.0f, std::max(0.0f, float(n) * h - (bottom - top)));
    g_scroll += (want - g_scroll) * (1 - std::exp(-dt * 16));
    const float focus = float(at) * h;
    g_focus_y = g_focus_y < 0 ? focus : g_focus_y + (focus - g_focus_y) * (1 - std::exp(-dt * 26));
    p.dl->PushClipRect(ImVec2(0, top), ImVec2(size.x, bottom), true);
    {
        const float y = top + g_focus_y - g_scroll;
        p.dl->AddRectFilled(ImVec2(left - 24 * u, y + 2 * u), ImVec2(right + 24 * u, y + h - 2 * u), Fade(IM_COL32(246, 178, 52, 40), a), 10 * u);
        p.dl->AddRectFilled(ImVec2(left - 24 * u, y + 10 * u), ImVec2(left - 18 * u, y + h - 10 * u), Fade(kGold, a), 3 * u);
    }
    for (int i = 0; i < n; i++) {
        const Row& r = rows[size_t(i)];
        const float y = top + float(i) * h - g_scroll, mid = y + h * 0.5f;
        if (y > bottom || y + h < top) continue;
        const bool on = i == at;
        const float ty = mid - 28 * u * 0.6f;
        if (r.heading) {
            p.Write(left, ty, 25, Fade(kDim, a), r.label);
            continue;
        }
        if (r.button >= 0) {
            const float bw = r.button < 4 ? 40 * u : 0;
            (void)bw;
            DrawButton(p, left + 70 * u, mid, 20 * u, r.button);
        } else {
            p.Write(left, ty, 28, Fade(on ? kInk : IM_COL32(214, 210, 202, 255), a), r.label);
        }
        if (r.pick) continue;
        const float vx = right - 170 * u;  // the value's middle
        if (r.does >= 0) DrawButton(p, vx, mid, 20 * u, r.does);
        else p.Write(vx - p.Width(r.value.c_str(), 28) * 0.5f, ty, 28, Fade(on ? kGold : kDim, a), r.value.c_str());
        if (r.bar >= 0) {
            const float bx = right - 700 * u, bw = 320 * u;
            p.dl->AddRectFilled(ImVec2(bx, mid - 4 * u), ImVec2(bx + bw, mid + 4 * u), Fade(IM_COL32(255, 255, 255, 34), a), 4 * u);
            p.dl->AddRectFilled(ImVec2(bx, mid - 4 * u), ImVec2(bx + bw * r.bar, mid + 4 * u), Fade(on ? kGold : kDim, a), 4 * u);
        }
        if (on) {
            const ImU32 c = Fade(kGold, a);
            const float k = 8 * u, l = right - 330 * u, rr = right - 10 * u;
            p.dl->AddTriangleFilled(ImVec2(l + k, mid - k), ImVec2(l + k, mid + k), ImVec2(l - k * 0.4f, mid), c);
            p.dl->AddTriangleFilled(ImVec2(rr - k, mid - k), ImVec2(rr + k * 0.4f, mid), ImVec2(rr - k, mid + k), c);
        }
    }
    p.dl->PopClipRect();
    if (float(n) * h > bottom - top) {  // where in the page
        const float len = (bottom - top) * (bottom - top) / (float(n) * h), y = top + g_scroll / (float(n) * h) * (bottom - top);
        p.dl->AddRectFilled(ImVec2(right + 38 * u, y), ImVec2(right + 42 * u, y + len), Fade(IM_COL32(255, 255, 255, 70), a), 2 * u);
    }
    const Row& row = rows[size_t(at)];
    if (row.hint) p.Write(left, bottom + 14 * u, 24, Fade(kDim, a), row.hint, right - left);

    // what the controller does here
    float fx = left;
    const float fy = size.y - 58 * u;
    auto legend = [&](std::initializer_list<int> buttons, const char* text) {
        for (int b : buttons) {
            const float r = 16 * u, w = b < 4 ? r * 2 : p.Width(b == 5 ? "L1" : "R1", r * 1.12f / u) + r * 1.1f;
            DrawButton(p, fx + w * 0.5f, fy, r, b);
            fx += w + 8 * u;
        }
        p.Write(fx + 4 * u, fy - 24 * u * 0.6f, 24, Fade(kDim, a), text);
        fx += p.Width(text, 24) + 44 * u;
    };
    legend({5, 4}, S(k_h_tab));
    legend({0}, S(k_h_pick));
    legend({1}, S(first ? k_play : k_resume));
    p.Write(right - p.Width(S(k_h_saved), 24), fy - 24 * u * 0.6f, 24, Fade(kDim, a), S(k_h_saved));

    if (row.change && press & (kLeft | kRight | kA)) row.change(press & kLeft ? -1 : 1), Sound(true);
    else if (row.pick && press & kA) Sound(true), row.pick();
    else if (press & (kB | kStart)) Shut();
}

void DrawQuit(uint32_t press) {
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const Pen p{ImGui::GetForegroundDrawList(), ImGui::GetFont(), std::min(size.y / 1080.0f, size.x / 1700.0f)};
    const float u = p.u, w = 860 * u, h = 300 * u, x = (size.x - w) * 0.5f, y = (size.y - h) * 0.5f;
    p.dl->AddRectFilled(ImVec2(0, 0), size, IM_COL32(0, 0, 0, 150));
    p.dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(34, 27, 21, 255), 18 * u);
    p.Write(x + 48 * u, y + 40 * u, 38, kInk, S(k_quit_q));
    p.Write(x + 48 * u, y + 98 * u, 25, kDim, S(k_quit_h), w - 96 * u);
    if (press & (kLeft | kRight | kUp | kDown)) g_quit_choice ^= 1, Sound(false);
    for (int i = 0; i < 2; i++) {
        const float bx = x + (48 + float(i) * 392) * u, by = y + 198 * u;
        const bool on = i == g_quit_choice;
        p.dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + 372 * u, by + 62 * u), on ? kGold : IM_COL32(255, 255, 255, 22), 10 * u);
        const char* t = S(i ? k_yes : k_no);
        p.Write(bx + 186 * u - p.Width(t, 28) * 0.5f, by + 14 * u, 28, on ? kDark : kInk, t);
    }
    if (press & kB || (press & kA && !g_quit_choice)) {
        g_quit.store(false);
        if (!g_open.load()) Shut();
    } else if (press & kA) {
        app::SaveChanged();
        app::Quit();
    }
}

}  // namespace

void Draw(double fps) {
    const double now = ImGui::GetTime();
    uint32_t held = 0;
    static bool was_combo = false;
    bool combo = false;
    int by = -1;
    const bool match = warp::Multiplayer();
    for (int port = 0; port < input::kPorts; port++) {
        const uint32_t h = Held(input::Raw(port));
        if (Combo(h)) combo = true, by = port;
        if (!match || port == g_owner.load()) held |= h;
    }
    // a keyboard, for trying the screen on a computer
    constexpr struct { int vk; uint32_t does; } kKeys[] = {{0x26, kUp}, {0x28, kDown}, {0x25, kLeft}, {0x27, kRight}, {0x0D, kA}, {0x08, kB}, {0x21, kL}, {0x22, kR}};
    for (const auto& k : kKeys)
        if (app::KeyDown(k.vk)) held |= k.does;
    combo |= app::KeyDown(0x70);
    uint32_t press = Pressed(held, now);
    if (combo && !was_combo && !g_first.load()) {
        if (Open()) Shut();
        else Show(Tab::Last, by);
        press = 0;
    }
    was_combo = combo;

    const bool open = g_open.load();
    static bool was_open = false;
    static std::string seen;
    static double seen_at = 0;
    if (open && !was_open) g_shown = 0, g_focus_y = -1, press = 0;
    if ((open || g_quit.load()) && kernel::Held() == match) kernel::Hold(!match);
    if (g_fps_overlay) {
        char text[64];
        std::snprintf(text, sizeof text, "%.0f", fps);
        const float u = ImGui::GetIO().DisplaySize.y / 1080.0f;
        const Pen p{ImGui::GetBackgroundDrawList(), ImGui::GetFont(), u};
        p.Write(26 * u, 18 * u, 30, IM_COL32(0, 0, 0, 200), text);
        p.Write(24 * u, 16 * u, 30, kGold, text);
    }
    const bool quit = g_quit.load();
    if (open) DrawScreen(quit ? 0 : press);
    if (quit) DrawQuit(press);
    if (open) {  // it saves itself, once its settings have held still
        std::string text = app::SettingsText();
        if (text != seen) seen = std::move(text), seen_at = now;
        else if (now - seen_at > 0.5) app::SaveChanged();
    } else if (was_open) {
        app::SaveChanged();
    }
    was_open = open;
}

bool Message(void*, uint32_t, uintptr_t, intptr_t, intptr_t*) { return false; }

bool Open() { return g_open.load() || g_quit.load(); }

void Show(Tab tab, int port) {
    if (tab == Tab::Controls) g_page_target.store(2);
    g_quit.store(false);
    g_owner.store(port);
    g_open.store(true);
    Hold();
}

int Owner() { return g_owner.load(); }

void ShowQuit() {
    if (Open()) return;
    g_quit_choice = 0;
    g_quit.store(true);
    Hold();
}

bool EscStart() { return !Open() && app::KeyDown(0x1B); }

static uint32_t Bits(const input::Pad& pad) {
    uint32_t bits = pad.buttons;
    for (int i = 0; i < 8; i++)
        if (pad.analog[i] > 0x40) bits |= 1u << (16 + i);
    return bits;
}
void Muzzle(int port) {
    if (port >= 0 && port < input::kPorts) g_muzzled[port] = true;
}
// what was held as the screen shut stays off the game until it is let go
void Unmuzzle(int port, input::Pad& pad) {
    if (port < 0 || port >= input::kPorts) return;
    const uint32_t held = Bits(pad);
    if (g_muzzled[port]) g_muzzled[port] = false, g_stuck[port] = held;
    g_stuck[port] &= held;
    if (!g_stuck[port]) return;
    pad.buttons &= uint16_t(~g_stuck[port]);
    for (int i = 0; i < 8; i++)
        if (g_stuck[port] & (1u << (16 + i))) pad.analog[i] = 0;
}

}  // namespace ui

namespace console {

int Physical(int button) {
    for (int i = 0; i < kButtons; i++)
        if (int(g_map[i]) == button) return i;
    return button;
}

void AtStart() {
    if (!g_set_up) ui::Defaults(), g_set_up = true;  // no settings yet, neither the player's nor the builder's
    if (g_defaults < 2) gpu::g_look.sharpness = 100, g_defaults = 2;  // new since the first version: the sharpest picture to begin with
    if (g_defaults < 3) gpu::g_auto_scale = true, g_defaults = 3;
    if (g_render_height) app::Get().render_percent = ui::PercentOf(std::clamp(g_render_height, 240u, 4320u)), g_render_height = 0;
    if (g_language_auto) app::Get().language = ui::ConsoleLanguage();
    if (g_dead_zone > 60) g_dead_zone = 10;
    bool used[kButtons] = {}, good = true;  // a map with a button missing or twice, from a file edited by hand
    for (uint32_t m : g_map) good = good && m < kButtons && !std::exchange(used[m], true);
    if (!good)
        for (uint32_t i = 0; i < kButtons; i++) g_map[i] = i;
    if (display::g_frame_rate > uint32_t(g_refresh) + 20) display::SetFrameRate(60);
    if (!g_at_start || std::getenv("CK_NO_SCREEN")) return;
    ui::g_first.store(true);
    ui::Show(ui::Tab::Last);
}

// "Hit straight away": Square alone takes the pan or the bat out, swings, and puts it away once the player stops, as on
// the N64; the title's own way is a button to take it out, another to swing and the first again. It presses those for
// the player, by what Conker is doing: [0x84A5F8] is him, +0xA4 his animation (0x8xx the ones with a pan or a bat in his
// hands: 0x834 taking it out, 0x836 standing, 0x83F and on the swings) and +0x17D not zero while a weapon comes out or goes
void Swing(input::Pad& pad) {
    using Clock = std::chrono::steady_clock;
    enum class Step { Idle, Draw, Out, Away };
    static Step step = Step::Idle;
    static Clock::time_point since, last, asked, b_until, rt_until;
    static int tries = 0;
    static bool was = false, mine = false, queued = false;
    const auto now = Clock::now();
    auto ms = [&](Clock::time_point t) { return std::chrono::duration<double, std::milli>(now - t).count(); };
    const bool x = pad.analog[2] > 0x40, hit = x && !was;
    was = x;
    const uint32_t chr = !g_direct_hit || warp::Multiplayer() ? 0 : kernel::R32(0x84A5F8);
    if (chr < 0x10000 || !mem::IsRangeCommitted(chr, 0x400)) {
        step = Step::Idle, mine = queued = false;
        return;
    }
    const uint16_t anim = kernel::R16(chr + 0xA4);
    const bool out = anim >> 8 == 8, busy = kernel::R32(chr + 0x17C) >> 8 & 0xFF;
    if (pad.analog[1] > 0x40 || pad.analog[3] > 0x40) mine = false;  // the player takes the weapon in hand himself
    const auto press = std::chrono::milliseconds(110);
    switch (step) {
        case Step::Idle:
            if (hit && out && !busy) rt_until = now + press, last = now, step = Step::Out;
            else if (hit && !out && !busy) b_until = now + press, since = now, queued = mine = true, step = Step::Draw;
            break;
        case Step::Draw:
            if (out && !busy) last = now, step = Step::Out;
            else if (!out && ms(since) > (busy ? 2500 : 450)) step = Step::Idle, mine = queued = false;  // nothing to hit with here
            break;
        case Step::Out:
            if (!out) {
                step = Step::Idle, mine = queued = false;
                break;
            }
            if (hit || queued) rt_until = now + press, last = asked = now, tries = queued ? 3 : 0, queued = false;
            if ((anim & 0xFF) >= 0x3F) last = now, tries = 0;  // still swinging
            else if (tries && ms(asked) > 260) rt_until = now + press, last = asked = now, tries--;  // too soon, it wasn't taken
            if (!mine && ms(last) > 300) step = Step::Idle;
            else if (mine && !busy && ms(last) > 900) b_until = now + press, since = now, step = Step::Away;
            break;
        case Step::Away:
            if (hit) queued = true;
            if (!out && !busy) {
                step = Step::Idle, mine = false;
                if (queued) b_until = now + press, since = now, mine = true, step = Step::Draw;
            } else if (ms(since) > 2500) step = Step::Idle, mine = queued = false;
            break;
    }
#ifndef __PROSPERO__
    static int said = -1;
    if (const int say = int(step) << 16 | anim | (busy ? 1 << 24 : 0); std::getenv("XBE_HELD") && std::exchange(said, say) != say)
        LOGR("swing: step %d anim %04X busy %d", int(step), anim, busy);
#endif
    if (step != Step::Idle || out) pad.analog[2] = 0;
    if (now < b_until) pad.analog[1] = 0xFF;
    if (now < rt_until) pad.analog[7] = 0xFF;
}

void Pad(int port, input::Pad& pad) {
#ifndef __PROSPERO__
    if (port == 0 && std::getenv("XBE_HELD")) {  // tests: the buttons named in a file are held
        if (std::FILE* f = std::fopen("/tmp/padnow", "rb")) {
            char c;
            while (std::fread(&c, 1, 1, f) == 1) {
                pad.connected = true;
                if (c >= '0' && c <= '7') pad.analog[c - '0'] = 0xFF;
                if (c == 'u') pad.ly = 32000;
                if (c == 'l') pad.lx = -32000;
            }
            std::fclose(f);
        }
    }
#endif
    if (pad.connected) {
        // the buttons, each as the one the player gave it
        const input::Pad raw = pad;
        constexpr int kBit[] = {4, 5, 6, 7};  // start back LS RS
        auto down = [&](int i) { return i < 8 ? raw.analog[i] : uint8_t(raw.buttons >> kBit[i - 8] & 1 ? 0xFF : 0); };
        std::memset(pad.analog, 0, sizeof pad.analog);
        pad.buttons = raw.buttons & 15;
        for (int i = 0; i < kButtons; i++) {
            const uint8_t v = down(i);
            const int to = int(g_map[i] % kButtons);
            if (to < 8) pad.analog[to] = std::max(pad.analog[to], to < 6 && i >= 6 ? uint8_t(v > 0x40 ? 0xFF : 0) : v);
            else if (v > 0x40) pad.buttons |= uint16_t(1 << kBit[to - 8]);
        }
        // the sticks: the dead zone taken off a stick's middle and the rest spread over it, the camera's scaled
        auto stick = [](int16_t& x, int16_t& y, float dead, float scale) {
            const float fx = float(x) / 32767.0f, fy = float(y) / 32767.0f, len = std::sqrt(fx * fx + fy * fy);
            if (len <= dead || len == 0) {
                x = y = 0;
                return;
            }
            const float to = std::min((std::min(len, 1.0f) - dead) / (1.0f - dead) * scale, 1.0f) / len;
            x = int16_t(std::clamp(fx * to, -1.0f, 1.0f) * 32767.0f), y = int16_t(std::clamp(fy * to, -1.0f, 1.0f) * 32767.0f);
        };
        if (g_swap_sticks) std::swap(pad.lx, pad.rx), std::swap(pad.ly, pad.ry);
        const float dead = float(std::min(g_dead_zone, 60u)) / 100.0f;
        stick(pad.lx, pad.ly, dead, 1.0f);
        stick(pad.rx, pad.ry, dead, float(g_sensitivity) / 100.0f);
        if (g_invert_x) pad.rx = int16_t(-pad.rx);
    }
    if (port >= 0 && port < input::kPorts) {
        gamepad::g_invert_aim[port] = g_invert_y;
        gamepad::g_vibration[port] = g_vibration != 0;
        gamepad::g_vibration_percent[port] = g_vibration;
    }
    keyboard::Pad(port, pad);
    if (port == 0) Swing(pad);
}

}  // namespace console

#endif  // XBE_CONSOLE
