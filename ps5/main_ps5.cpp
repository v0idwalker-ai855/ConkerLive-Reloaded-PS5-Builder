// The PS5 title's main: where things are, then the runtime's own main (app/main_sdl.cpp, built with -Dmain=conker_main). GPL-3.0-or-later.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

extern "C" void prospero_startup_log(const char *message);
extern "C" const char *prospero_state_root();
extern "C" int sceSystemServiceHideSplashScreen();
extern "C" [[noreturn]] void ab_end_title(int status);
extern "C" int sceSystemServiceParamGetInt(int id, int *value);
int conker_main(int argc, char **argv);
#include "kernel/kernel.h"
#include "core/log.h"
#include <thread>
namespace dsound { void LogState(); }

// CK_WATCH=n: what the game's threads are doing, n times, every 20 seconds of play (a game that stands still says where)
static void watch(int times) {
    std::thread([times] {
        for (int done = 0; done < times;) {
            sleep(20);
            if (kernel::Held()) continue;
            LOGE("watch %d", ++done);
            for (int look = 0; look < 3; look++, usleep(300000))
                for (auto &t : kernel::Threads())
                    if (t->ctx) {
                        LOGE("thread %X", t->id);
                        kernel::LogGuestStack(*t->ctx, 32);
                    }
            kernel::LogPendingIo();
            dsound::LogState();
        }
    }).detach();
}

// The player's saves and settings are kept outside the title's folder, so they outlive it: an update may replace the folder or delete it first.
// Versions up to 0.1.1 kept them in the folder; what is there is copied over once and left where it is. Where the console does not let the title
// write outside of its folder they stay in it, as before.
static std::string player_folder(const std::string &inside) {
    namespace fs = std::filesystem;
    const std::string outside = "/data/ConkerLive-Reloaded", saves = "/LiveAndRecompiled", probe = outside + "/.write";
    std::error_code error;
    fs::create_directories(outside, error);
    std::FILE *f = std::fopen(probe.c_str(), "wb");
    const bool writes = f && std::fputc('1', f) != EOF;
    if (f && std::fclose(f)) return inside;
    if (!writes) return inside;
    std::remove(probe.c_str());
    if (!fs::exists(outside + saves, error) && fs::exists(inside + saves, error)) {
        const fs::path part = outside + "/copying";  // renamed when all of it is there: half a copy is never taken for the saves
        fs::remove_all(part, error);
        error.clear();
        const fs::path from = inside + saves;
        fs::create_directories(part, error);
        for (fs::recursive_directory_iterator i(from, error), end; !error && i != end; i.increment(error)) {
            const fs::path there = part / i->path().lexically_relative(from);
            const std::string name = i->path().filename().string();
            if (i.depth() == 1 && (name == "X" || name == "Y" || name == "Z")) { i.disable_recursion_pending(); continue; }  // the game's own caches, hundreds of MB
            if (i->is_directory(error)) fs::create_directories(there, error);
            else if (!error) fs::copy_file(i->path(), there, error);
            if (error) break;
        }
        if (!error) fs::rename(part, outside + saves, error);
        if (error) {
            std::fprintf(stderr, "[ps5] the saves could not be copied to %s: %s\n", outside.c_str(), error.message().c_str());
            fs::remove_all(part, error);
            return inside;
        }
        fs::copy_file(inside + "/env.txt", outside + "/env.txt", fs::copy_options::skip_existing, error);
        std::fprintf(stderr, "[ps5] the saves were copied to %s\n", outside.c_str());
    }
    return outside;
}

extern "C" int main(int, char **) {
    prospero_startup_log("main: entered");
    int result = 1;
    try {
        const std::string root = prospero_state_root(), inside = root + "/userdata", cache = root + "/cache", logs = root + "/logs";
        std::error_code error;
        for (const std::string &folder : {inside, cache, logs}) std::filesystem::create_directories(folder, error);
        std::filesystem::rename(logs + "/console.log", logs + "/console.previous.log", error);
        std::freopen((logs + "/console.log").c_str(), "w", stderr);
        std::setvbuf(stderr, nullptr, _IOLBF, 4096);
        dup2(fileno(stderr), 1);
        const std::string user = player_folder(inside);
        std::fprintf(stderr, "[ps5] saves and settings: %s\n", user.c_str());
        // app/paths.cpp's four folders
        setenv("HOME", user.c_str(), 1);
        setenv("XDG_CONFIG_HOME", user.c_str(), 1);
        setenv("XDG_DATA_HOME", user.c_str(), 1);
        setenv("XDG_STATE_HOME", root.c_str(), 1);
        setenv("XDG_CACHE_HOME", cache.c_str(), 1);
        // the settings chosen in the PC builder, for the first start; from then on the player's own stay, also when a new folder is copied over
        std::filesystem::create_directories(user + "/LiveAndRecompiled", error);
        std::filesystem::copy_file("/app0/assets/first_settings.toml", user + "/LiveAndRecompiled/settings.toml", std::filesystem::copy_options::skip_existing, error);
        setenv("TMPDIR", cache.c_str(), 1);
        setenv("MESA_SHADER_CACHE_DIR", (cache + "/radv").c_str(), 1);
        setenv("SIMPSONS_VIDEOOUT_120HZ", "1", 0);  // the driver measures the display and falls back to 60
        int language = 1;
        if (sceSystemServiceParamGetInt(1, &language) == 0) {  // the settings screen speaks the console's language
            const char *code = language == 3 || language == 20 ? "es" : language == 2 || language == 22 ? "fr" : language == 4 ? "de"
                             : language == 5 ? "it" : language == 7 || language == 17 ? "pt" : "en";
            setenv("CK_LANG", code, 1);
            setenv("CK_GAME_LANG", language == 0 ? "japanese" : language == 3 || language == 20 ? "spanish" : language == 2 || language == 22 ? "french"
                                   : language == 4 ? "german" : language == 5 ? "italian" : "english", 1);
        }
        std::ifstream env(user + "/env.txt");  // NAME=value lines, for trying the runtime's XBE_ switches
        for (std::string line; std::getline(env, line);) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (const auto eq = line.find('='); eq != std::string::npos && line[0] != '#') {
                if (line.substr(eq + 1).empty()) unsetenv(line.substr(0, eq).c_str());
                else setenv(line.substr(0, eq).c_str(), line.c_str() + eq + 1, 1);
            }
        }
        setenv("CK_WATCH", "0", 0);
        watch(std::atoi(getenv("CK_WATCH")));
        sceSystemServiceHideSplashScreen();
        prospero_startup_log("main: starting the game");
        char name[] = "/app0/eboot.bin";
        char *argv[] = {name, nullptr};
        result = conker_main(1, argv);
        prospero_startup_log("main: the game returned");
    } catch (const std::exception &e) {
        prospero_startup_log(e.what());
        std::fprintf(stderr, "[ps5] stopped: %s\n", e.what());
    }
    ab_end_title(result);
}
