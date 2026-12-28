// The part of SDL3 the runtime uses (app/main_sdl.cpp, core/input.cpp, audio/sdl_audio.cpp) on the PS5's own calls, so those files stay as
// they are. GPL-3.0-or-later. ABI of scePad/sceAudioOut/sceUserService as published by ps5-payload-dev/SDL (zlib) and
// TheSimpsonsGame-PS5-Builder.
namespace console { extern int g_refresh; }
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <volk.h>
#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {
struct Touch { std::uint16_t x, y; std::uint8_t finger, pad[3]; };
struct PadData {
    std::uint32_t buttons;
    std::uint8_t lx, ly, rx, ry, l2, r2;
    std::uint16_t padding;
    float orientation[4], angular[3], accel[3];
    struct { std::uint8_t fingers, pad[3]; std::uint32_t reserved; Touch touch[2]; } touch;
    std::uint8_t connected;
    std::uint64_t timestamp;
    std::uint8_t extension[16], count, unknown[15];
};
static_assert(offsetof(PadData, connected) == 76 && sizeof(PadData) == 120);
struct Vibration { std::uint8_t large, small; };
}
extern "C" {
int scePadInit(void);
int scePadOpen(int user, int type, int index, void *parameter);
int scePadGetHandle(int user, int type, int index);
int scePadReadState(int handle, PadData *state);
int scePadSetVibrationMode(int handle, int mode);
int scePadSetVibration(int handle, const Vibration *v);
int scePadClose(int handle);
int sceUserServiceInitialize(void *parameter);
int sceUserServiceGetLoginUserIdList(int ids[4]);
int sceUserServiceGetInitialUser(int *id);
std::int32_t sceAudioOutInit(void);
std::int32_t sceAudioOutOpen(std::int32_t user, std::int32_t type, std::int32_t index, std::uint32_t samples, std::uint32_t rate, std::uint32_t format);
std::int32_t sceAudioOutOutput(std::int32_t handle, const void *samples);
std::int32_t sceAudioOutClose(std::int32_t handle);
}

struct SDL_Window { int unused; };
struct SDL_Gamepad { int slot; };

namespace {
constexpr int kPads = 4;
struct Slot {
    int user = -1, handle = -1;
    bool connected = false;
    SDL_JoystickID instance = 0;
    PadData live{};
    SDL_Gamepad pad{};
};
Slot g_slots[kPads];
std::mutex g_pad_lock;  // the slots: the window's thread looks for controllers, the game's threads read them
SDL_JoystickID g_next_instance = 1;
Uint64 g_next_look = 0, g_last_read = 0;

std::mutex g_event_lock;
std::condition_variable g_event_here;
std::deque<SDL_Event> g_events;
Uint32 g_next_event = SDL_EVENT_USER;

SDL_Window g_window;
SDL_DisplayMode g_mode{};
std::string g_error;
const auto g_start = std::chrono::steady_clock::now();

bool fail(const char *text) { g_error = text; return false; }

Uint32 bit_of(SDL_GamepadButton b) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return 0x4000;
    case SDL_GAMEPAD_BUTTON_EAST: return 0x2000;
    case SDL_GAMEPAD_BUTTON_WEST: return 0x8000;
    case SDL_GAMEPAD_BUTTON_NORTH: return 0x1000;
    case SDL_GAMEPAD_BUTTON_BACK: return 0x100000;  // the touchpad: the console keeps Create for itself
    case SDL_GAMEPAD_BUTTON_START: return 0x0008;   // Options
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return 0x0002;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return 0x0004;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return 0x0400;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return 0x0800;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return 0x0010;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return 0x0020;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return 0x0040;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return 0x0080;
    default: return 0;
    }
}

void push(const SDL_Event &e) {
    { std::lock_guard lock(g_event_lock); g_events.push_back(e); }
    g_event_here.notify_all();
}
void pad_event(SDL_EventType type, SDL_JoystickID id) {
    SDL_Event e{};
    e.type = type;
    e.gdevice.which = id;
    push(e);
}

// g_pad_lock held for all three
void drop(Slot &s) {
    if (s.connected) pad_event(SDL_EVENT_GAMEPAD_REMOVED, s.instance);
    s.connected = false;
}
void look() {
    int ids[4] = {-1, -1, -1, -1};
    if (sceUserServiceGetLoginUserIdList(ids) != 0) return;
    if (std::all_of(std::begin(ids), std::end(ids), [](int id) { return id < 0; })) sceUserServiceGetInitialUser(&ids[0]);
    for (Slot &s : g_slots)
        if (s.user >= 0 && std::find(std::begin(ids), std::end(ids), s.user) == std::end(ids)) {
            drop(s);
            if (s.handle >= 0) scePadClose(s.handle);
            s = Slot{};
        }
    for (int id : ids) {
        if (id < 0) continue;
        Slot *mine = nullptr;
        for (Slot &s : g_slots) if (s.user == id) mine = &s;
        for (Slot &s : g_slots) if (!mine && s.user < 0) mine = &s, s.user = id;
        if (!mine || mine->handle >= 0) continue;
        int h = scePadOpen(id, 0, 0, nullptr);
        if (static_cast<std::uint32_t>(h) == 0x80920004u) h = scePadGetHandle(id, 0, 0);
        if (h >= 0) mine->handle = h;
    }
}
void read_pads() {
    const Uint64 now = SDL_GetTicks();
    if (now >= g_next_look) g_next_look = now + 1000, look();
    g_last_read = now;
    for (int i = 0; i < kPads; i++) {
        Slot &s = g_slots[i];
        if (s.handle < 0) continue;
        PadData d{};
        if (scePadReadState(s.handle, &d) != 0 || !d.connected) { drop(s); continue; }
        if (d.buttons & 0x80000000u) d.buttons = 0, d.lx = d.ly = d.rx = d.ry = 128, d.l2 = d.r2 = 0;  // the console's menu has it
        s.live = d;
        if (!s.connected) {
            s.connected = true, s.instance = g_next_instance++, s.pad.slot = i;
            scePadSetVibrationMode(s.handle, 2);  // the two ordinary motors
            pad_event(SDL_EVENT_GAMEPAD_ADDED, s.instance);
        }
    }
}
Slot *slot_of(SDL_JoystickID id) {
    for (Slot &s : g_slots) if (s.connected && s.instance == id) return &s;
    return nullptr;
}
PadData state(SDL_Gamepad *pad) {
    std::lock_guard lock(g_pad_lock);
    if (SDL_GetTicks() != g_last_read) read_pads();  // as it is now, once in a millisecond
    return g_slots[pad->slot].live;
}
}  // namespace

// --- sound: one stereo 48 kHz port ---
// One thread asks the mixer and keeps a few hundredths of a second ready, another gives them to the console: a moment in which the mixer is held up
// is not heard. sceAudioOutOutput waits until the block before is taken, which is the second thread's pace.
struct SDL_AudioStream {
    static constexpr int kBlock = 256, kReady = 48000 * 40 / 1000;  // frames
    SDL_AudioStreamCallback callback = nullptr;
    void *user = nullptr;
    int channels = 2;
    std::int32_t port = -1;
    std::mutex lock;
    std::condition_variable room;
    std::deque<std::int16_t> ready;
    std::atomic<bool> stop{false}, paused{true};
    std::atomic<unsigned> cuts{0};
    std::thread mixer, out;

    void mix() {
        while (!stop) {
            {
                std::unique_lock hold(lock);
                room.wait_for(hold, std::chrono::milliseconds(20), [&] { return stop || (!paused && ready.size() / 2 < kReady); });
                if (stop || paused || ready.size() / 2 >= kReady) continue;
            }
            callback(user, this, 480 * channels * int(sizeof(float)), 480 * channels * int(sizeof(float)));
        }
    }
    void play() {
        alignas(16) std::int16_t blocks[2][kBlock * 2] = {};
        int turn = 0;
        bool started = false;
        unsigned told = 0;
        Uint64 next_word = 0;
        while (!stop) {
            std::int16_t *b = blocks[turn];
            turn ^= 1;
            {
                std::lock_guard hold(lock);
                const size_t n = std::min<size_t>(ready.size(), kBlock * 2);
                std::copy_n(ready.begin(), n, b);
                std::fill(b + n, b + kBlock * 2, std::int16_t{0});
                ready.erase(ready.begin(), ready.begin() + long(n));
                if (n == kBlock * 2) started = true;
                else if (started && !paused) cuts++, started = false;
            }
            room.notify_one();
            if (const unsigned now = cuts; now != told && SDL_GetTicks() >= next_word) {
                std::fprintf(stderr, "[sound] %u cuts since the start: the mixer was held up\n", now);
                told = now, next_word = SDL_GetTicks() + 10000;
            }
            if (sceAudioOutOutput(port, b) < 0) std::this_thread::sleep_for(std::chrono::microseconds(5333));
        }
    }
};

extern "C" {
bool SDL_Init(SDL_InitFlags) {
    static bool once = [] {
        const int user = sceUserServiceInitialize(nullptr);
        if (user != 0 && static_cast<std::uint32_t>(user) != 0x80960003u) std::fprintf(stderr, "[pad] sceUserServiceInitialize: %08x\n", user);
        if (const int pad = scePadInit(); pad != 0) std::fprintf(stderr, "[pad] scePadInit: %08x\n", pad);
        g_mode.displayID = 1, g_mode.w = 3840, g_mode.h = 2160, g_mode.pixel_density = 1, g_mode.refresh_rate = 60;
        return true;
    }();
    return once;
}
bool SDL_InitSubSystem(SDL_InitFlags flags) { return SDL_Init(flags); }
const char *SDL_GetError(void) { return g_error.c_str(); }
int SDL_GetVersion(void) { return SDL_VERSION; }
bool SDL_SetHint(const char *, const char *) { return true; }
void SDL_free(void *p) { std::free(p); }
Uint64 SDL_GetTicks(void) { return Uint64(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_start).count()) + 1; }
void SDL_GUIDToString(SDL_GUID g, char *out, int size) {
    if (size > 0) *out = 0;
    for (int i = 0; i < 16 && size >= 33; i++) std::snprintf(out + i * 2, 3, "%02x", g.data[i]);
}

// events
Uint32 SDL_RegisterEvents(int n) { const Uint32 first = g_next_event; g_next_event += Uint32(n); return first; }
bool SDL_PushEvent(SDL_Event *e) { push(*e); return true; }
void SDL_PumpEvents(void) { std::lock_guard lock(g_pad_lock); read_pads(); }
int SDL_PeepEvents(SDL_Event *out, int n, SDL_EventAction action, Uint32 lo, Uint32 hi) {
    if (action != SDL_GETEVENT) return 0;
    std::lock_guard lock(g_event_lock);
    int got = 0;
    for (auto it = g_events.begin(); it != g_events.end() && got < n;)
        if (it->type >= lo && it->type <= hi) out[got++] = *it, it = g_events.erase(it);
        else ++it;
    return got;
}
bool SDL_WaitEventTimeout(SDL_Event *e, Sint32 ms) {
    SDL_PumpEvents();
    std::unique_lock lock(g_event_lock);
    if (!g_event_here.wait_for(lock, std::chrono::milliseconds(ms), [] { return !g_events.empty(); })) return false;
    *e = g_events.front();
    g_events.pop_front();
    return true;
}

// the window: the whole screen, always in front; nobody has a keyboard or a mouse here
SDL_Window *SDL_CreateWindow(const char *, int, int, SDL_WindowFlags) { return &g_window; }
bool SDL_ShowWindow(SDL_Window *) { return true; }
bool SDL_RaiseWindow(SDL_Window *) { return true; }
bool SDL_SetWindowTitle(SDL_Window *, const char *) { return true; }
bool SDL_SetWindowSize(SDL_Window *, int, int) { return true; }
bool SDL_SetWindowPosition(SDL_Window *, int, int) { return true; }
bool SDL_SetWindowFullscreen(SDL_Window *, bool) { return true; }
bool SDL_SetWindowFullscreenMode(SDL_Window *, const SDL_DisplayMode *) { return true; }
bool SDL_SetWindowRelativeMouseMode(SDL_Window *, bool) { return true; }
bool SDL_GetWindowRelativeMouseMode(SDL_Window *) { return false; }
SDL_WindowFlags SDL_GetWindowFlags(SDL_Window *) { return SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_FULLSCREEN; }
bool SDL_GetWindowSize(SDL_Window *, int *w, int *h) { if (w) *w = g_mode.w; if (h) *h = g_mode.h; return true; }
bool SDL_GetWindowSizeInPixels(SDL_Window *window, int *w, int *h) { return SDL_GetWindowSize(window, w, h); }
SDL_DisplayID SDL_GetPrimaryDisplay(void) { return 1; }
SDL_DisplayID SDL_GetDisplayForWindow(SDL_Window *) { return 1; }
const SDL_DisplayMode *SDL_GetDesktopDisplayMode(SDL_DisplayID) { return &g_mode; }
SDL_DisplayMode **SDL_GetFullscreenDisplayModes(SDL_DisplayID, int *n) {
    auto **list = static_cast<SDL_DisplayMode **>(std::malloc(2 * sizeof(SDL_DisplayMode *)));
    list[0] = &g_mode, list[1] = nullptr;
    if (n) *n = 1;
    return list;
}
bool SDL_GetClosestFullscreenDisplayMode(SDL_DisplayID, int, int, float, bool, SDL_DisplayMode *) { return false; }
SDL_KeyboardID *SDL_GetKeyboards(int *n) { *n = 0; return nullptr; }
SDL_MouseID *SDL_GetMice(int *n) { *n = 0; return nullptr; }
const char *SDL_GetKeyboardNameForID(SDL_KeyboardID) { return nullptr; }
const char *SDL_GetMouseNameForID(SDL_MouseID) { return nullptr; }
const bool *SDL_GetKeyboardState(int *n) { static const bool none[SDL_SCANCODE_COUNT] = {}; if (n) *n = SDL_SCANCODE_COUNT; return none; }
SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y) { if (x) *x = 0; if (y) *y = 0; return 0; }
SDL_Window *SDL_GetMouseFocus(void) { return nullptr; }
bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags, const char *title, const char *text, SDL_Window *) {
    std::fprintf(stderr, "[window] %s: %s\n", title, text);
    return true;
}
bool SDL_ShowMessageBox(const SDL_MessageBoxData *box, int *button) {
    std::fprintf(stderr, "[window] %s: %s\n", box->title, box->message);
    *button = 0;
    return true;
}

// controllers
SDL_JoystickID *SDL_GetGamepads(int *n) {
    std::lock_guard lock(g_pad_lock);
    read_pads();
    { std::lock_guard events(g_event_lock); std::erase_if(g_events, [](const SDL_Event &e) { return e.type == SDL_EVENT_GAMEPAD_ADDED; }); }  // told here
    auto *ids = static_cast<SDL_JoystickID *>(std::calloc(kPads + 1, sizeof(SDL_JoystickID)));
    int count = 0;
    for (Slot &s : g_slots) if (s.connected) ids[count++] = s.instance;
    if (n) *n = count;
    return ids;
}
SDL_JoystickID *SDL_GetJoysticks(int *n) { return SDL_GetGamepads(n); }
bool SDL_IsGamepad(SDL_JoystickID) { return true; }
SDL_Gamepad *SDL_OpenGamepad(SDL_JoystickID id) {
    std::lock_guard lock(g_pad_lock);
    Slot *s = slot_of(id);
    return s ? &s->pad : (fail("no such controller"), nullptr);
}
void SDL_CloseGamepad(SDL_Gamepad *) {}
SDL_JoystickID SDL_GetGamepadID(SDL_Gamepad *pad) { return g_slots[pad->slot].instance; }
SDL_GUID SDL_GetGamepadGUIDForID(SDL_JoystickID id) { SDL_GUID g{}; g.data[0] = 0x4c, g.data[1] = 0x05, g.data[2] = 0xe6, g.data[3] = 0x0c, g.data[15] = Uint8(id); return g; }
SDL_GUID SDL_GetJoystickGUIDForID(SDL_JoystickID id) { return SDL_GetGamepadGUIDForID(id); }
const char *SDL_GetGamepadNameForID(SDL_JoystickID) { return "DualSense"; }
const char *SDL_GetJoystickNameForID(SDL_JoystickID) { return "DualSense"; }
Uint16 SDL_GetJoystickVendorForID(SDL_JoystickID) { return 0x054c; }
Uint16 SDL_GetJoystickProductForID(SDL_JoystickID) { return 0x0ce6; }
const char *SDL_GetGamepadName(SDL_Gamepad *) { return "DualSense"; }
const char *SDL_GetGamepadPath(SDL_Gamepad *) { return nullptr; }
char *SDL_GetGamepadMapping(SDL_Gamepad *) { return nullptr; }
Uint16 SDL_GetGamepadVendor(SDL_Gamepad *) { return 0x054c; }
Uint16 SDL_GetGamepadProduct(SDL_Gamepad *) { return 0x0ce6; }
SDL_GamepadType SDL_GetGamepadType(SDL_Gamepad *) { return SDL_GAMEPAD_TYPE_PS5; }
const char *SDL_GetGamepadStringForType(SDL_GamepadType) { return "ps5"; }
SDL_JoystickConnectionState SDL_GetGamepadConnectionState(SDL_Gamepad *) { return SDL_JOYSTICK_CONNECTION_WIRELESS; }
bool SDL_GetGamepadButton(SDL_Gamepad *pad, SDL_GamepadButton b) { return state(pad).buttons & bit_of(b); }
Sint16 SDL_GetGamepadAxis(SDL_Gamepad *pad, SDL_GamepadAxis a) {
    const PadData d = state(pad);
    const auto stick = [](Uint8 v) { return Sint16(v < 128 ? (v - 128) * 256 : (v - 128) * 32767 / 127); };
    switch (a) {
    case SDL_GAMEPAD_AXIS_LEFTX: return stick(d.lx);
    case SDL_GAMEPAD_AXIS_LEFTY: return stick(d.ly);
    case SDL_GAMEPAD_AXIS_RIGHTX: return stick(d.rx);
    case SDL_GAMEPAD_AXIS_RIGHTY: return stick(d.ry);
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return Sint16(d.l2 * 32767 / 255);
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return Sint16(d.r2 * 32767 / 255);
    default: return 0;
    }
}
bool SDL_RumbleGamepad(SDL_Gamepad *pad, Uint16 low, Uint16 high, Uint32) {
    const Vibration v{Uint8(low >> 8), Uint8(high >> 8)};
    std::lock_guard lock(g_pad_lock);
    const int h = g_slots[pad->slot].handle;
    return h >= 0 && scePadSetVibration(h, &v) == 0;
}

// sound
SDL_AudioDeviceID *SDL_GetAudioPlaybackDevices(int *n) { *n = 0; return nullptr; }
const char *SDL_GetAudioDeviceName(SDL_AudioDeviceID) { return "PS5"; }
const char *SDL_GetCurrentAudioDriver(void) { return "sceAudioOut"; }
bool SDL_GetAudioDeviceFormat(SDL_AudioDeviceID, SDL_AudioSpec *spec, int *) { *spec = {SDL_AUDIO_F32, 2, 48000}; return true; }
SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID, const SDL_AudioSpec *want, SDL_AudioStreamCallback callback, void *user) {
    if (want->freq != 48000 || want->channels != 2 || want->format != SDL_AUDIO_F32) return fail("48 kHz stereo only"), nullptr;
    const std::int32_t init = sceAudioOutInit();
    if (init < 0 && static_cast<std::uint32_t>(init) != 0x8026000eu) return fail("sceAudioOutInit failed"), nullptr;
    const std::int32_t port = sceAudioOutOpen(0xff, 0, 0, SDL_AudioStream::kBlock, 48000, 1);
    if (port < 0) return fail("sceAudioOutOpen failed"), nullptr;
    auto *s = new SDL_AudioStream;
    s->callback = callback, s->user = user, s->channels = want->channels, s->port = port;
    s->mixer = std::thread([s] { s->mix(); });
    s->out = std::thread([s] { s->play(); });
    return s;
}
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *s) { s->paused = false; s->room.notify_one(); return true; }
bool SDL_PutAudioStreamData(SDL_AudioStream *s, const void *data, int bytes) {
    const float *in = static_cast<const float *>(data);
    std::lock_guard hold(s->lock);
    for (int i = 0; i < bytes / int(sizeof(float)); i++) s->ready.push_back(std::int16_t(std::clamp(in[i], -1.0f, 1.0f) * 32767.0f));
    return true;
}
void SDL_DestroyAudioStream(SDL_AudioStream *s) {
    s->stop = true;
    s->room.notify_all();
    s->mixer.join(), s->out.join();
    sceAudioOutClose(s->port);
    delete s;
}

// the picture: no window system, the one display is VideoOut through VK_KHR_display (after PS5SX2 by swordpdf, GPL-3.0-or-later)
char const *const *SDL_Vulkan_GetInstanceExtensions(Uint32 *n) {
    static const char *const names[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME};
    *n = 2;
    return names;
}
bool SDL_Vulkan_CreateSurface(SDL_Window *, VkInstance instance, const VkAllocationCallbacks *, VkSurfaceKHR *surface) {
    if (!vkGetPhysicalDeviceDisplayPropertiesKHR || !vkGetPhysicalDeviceDisplayPlanePropertiesKHR || !vkGetDisplayModePropertiesKHR || !vkCreateDisplayPlaneSurfaceKHR)
        return fail("the driver has no VK_KHR_display");
    Uint32 n = 1;
    VkPhysicalDevice device = VK_NULL_HANDLE;
    vkEnumeratePhysicalDevices(instance, &n, &device);
    n = 0;
    if (device) vkGetPhysicalDeviceDisplayPropertiesKHR(device, &n, nullptr);
    std::vector<VkDisplayPropertiesKHR> displays(n);
    if (!n || vkGetPhysicalDeviceDisplayPropertiesKHR(device, &n, displays.data()) != VK_SUCCESS) return fail("no display");
    vkGetPhysicalDeviceDisplayPlanePropertiesKHR(device, &n, nullptr);
    std::vector<VkDisplayPlanePropertiesKHR> planes(n);
    if (!n || vkGetPhysicalDeviceDisplayPlanePropertiesKHR(device, &n, planes.data()) != VK_SUCCESS) return fail("no display plane");
    // the largest mode, and of equally large ones the nearest to the wanted rate
    const long long wanted = std::getenv("SIMPSONS_VIDEOOUT_120HZ") ? 120000 : 60000;
    const auto off = [&](const VkDisplayModePropertiesKHR &m) { return std::llabs(static_cast<long long>(m.parameters.refreshRate) - wanted); };
    const auto area = [](const VkDisplayModePropertiesKHR &m) { return Uint64(m.parameters.visibleRegion.width) * m.parameters.visibleRegion.height; };
    VkDisplayKHR display = VK_NULL_HANDLE;
    VkDisplayModePropertiesKHR best{};
    for (const VkDisplayPropertiesKHR &d : displays) {
        Uint32 count = 0;
        vkGetDisplayModePropertiesKHR(device, d.display, &count, nullptr);
        std::vector<VkDisplayModePropertiesKHR> modes(count);
        if (!count || vkGetDisplayModePropertiesKHR(device, d.display, &count, modes.data()) != VK_SUCCESS) continue;
        for (const auto &m : modes)
            if (!display || area(m) > area(best) || (area(m) == area(best) && off(m) < off(best))) display = d.display, best = m;
        if (display) break;
    }
    Uint32 plane = 0;
    while (plane < planes.size() && planes[plane].currentDisplay && planes[plane].currentDisplay != display) plane++;
    if (!display || plane == planes.size()) return fail("no display mode, or no plane for it");
    const VkDisplaySurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR, nullptr, 0, best.displayMode, plane, planes[plane].currentStackIndex,
                                             VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, 1.0f, VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR, best.parameters.visibleRegion};
    if (vkCreateDisplayPlaneSurfaceKHR(instance, &info, nullptr, surface) != VK_SUCCESS) return fail("vkCreateDisplayPlaneSurfaceKHR failed");
    g_mode.w = int(best.parameters.visibleRegion.width), g_mode.h = int(best.parameters.visibleRegion.height);
    g_mode.refresh_rate = float(best.parameters.refreshRate) / 1000.0f;
    console::g_refresh = int(g_mode.refresh_rate + 0.5f);
    std::fprintf(stderr, "[display] %dx%d at %.2f Hz\n", g_mode.w, g_mode.h, double(g_mode.refresh_rate));
    return true;
}
}  // extern "C"

// ImGui's side of the window: its size and the time; the menu feeds the controller itself (conker/game/ui.cpp)
bool ImGui_ImplSDL3_InitForVulkan(SDL_Window *) { ImGui::GetIO().BackendPlatformName = "ps5"; return true; }
bool ImGui_ImplSDL3_ProcessEvent(const SDL_Event *) { return false; }
void ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode, SDL_Gamepad **, int) {}
void ImGui_ImplSDL3_NewFrame() {
    static auto last = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(g_mode.w), float(g_mode.h));
    io.DisplayFramebufferScale = ImVec2(1, 1);
    io.DeltaTime = std::clamp(std::chrono::duration<float>(now - last).count(), 0.0001f, 0.25f);
    last = now;
}
