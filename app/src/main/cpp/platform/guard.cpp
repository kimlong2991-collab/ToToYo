#include "platform/guard.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <thread>

namespace totoyo {
namespace {

std::atomic<int> found{0};
std::atomic<bool> started{false};

int look() {
    int bits = 0;
    char line[512];
    if (std::FILE* file = std::fopen("/proc/self/status", "re")) {
        while (std::fgets(line, sizeof(line), file) != nullptr) {
            if (std::strncmp(line, "TracerPid:", 10) == 0 && std::atoi(line + 10) != 0) {
                bits |= 1;
            }
        }
        std::fclose(file);
    }
    if (std::FILE* file = std::fopen("/proc/self/maps", "re")) {
        while (std::fgets(line, sizeof(line), file) != nullptr) {
            const char* name = std::strchr(line, '/');
            if (name == nullptr) {
                continue;
            }
            for (const char* word : {"frida", "gum-js", "XposedBridge", "liblspd", "libsubstrate", "libsandhook", "libwhale"}) {
                bits |= std::strstr(name, word) != nullptr ? 2 : 0;
            }
            for (const char* word : {"gameguardian", "catch_.me_.if_.you_.can_", "libspeedhack", "cheatengine", "libGGspeed"}) {
                bits |= std::strstr(name, word) != nullptr ? 4 : 0;
            }
        }
        std::fclose(file);
    }
    return bits;
}

}  // namespace

void startGuard() {
    if (started.exchange(true)) {
        return;
    }
    found.store(look());
    std::thread([] {
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(25));
            found.fetch_or(look());
        }
    }).detach();
}

int guardBits() { return found.load(); }

}  // namespace totoyo
