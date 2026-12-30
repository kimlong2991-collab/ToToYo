#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>

#include "platform/ios/ios_host.h"

#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <time.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <thread>

#include "audio/voice.h"
#include "core/log.h"

namespace totoyo {
namespace {

std::atomic<int> micAnswer{0};  // 1 yes, 2 no
std::atomic<int> found{0};

std::string trimmed(std::string text) {
    while (!text.empty() && static_cast<unsigned char>(text.back()) <= ' ') {
        text.pop_back();
    }
    return text;
}

// 1 a debugger holds the game, 2 a tool that hooks functions is in it, 4 a tool for cheats is in it. It only reads what
// iOS tells every app about itself.
int lookAround() {
    int bits = 0;
    int question[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc info;
    std::memset(&info, 0, sizeof(info));
    size_t size = sizeof(info);
    if (sysctl(question, 4, &info, &size, nullptr, 0) == 0 && (info.kp_proc.p_flag & P_TRACED) != 0) {
        bits |= 1;
    }
    for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
        const char* name = _dyld_get_image_name(i);
        if (name == nullptr) {
            continue;
        }
        for (const char* word : {"FridaGadget", "frida-agent", "cycript"}) {
            bits |= std::strstr(name, word) != nullptr ? 2 : 0;
        }
        for (const char* word : {"iGameGod", "H5GG", "GameGem", "DLGMemor"}) {
            bits |= std::strstr(name, word) != nullptr ? 4 : 0;
        }
    }
    return bits;
}

}  // namespace

IosHost::IosHost() {
    bundle_ = std::string([NSBundle mainBundle].resourcePath.UTF8String) + "/assets/";
    NSURL* support = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    NSURL* own = [support URLByAppendingPathComponent:@"ToToYo" isDirectory:YES];
    NSURL* content = [own URLByAppendingPathComponent:@"content" isDirectory:YES];
    [[NSFileManager defaultManager] createDirectoryAtURL:content withIntermediateDirectories:YES attributes:nil error:nil];
    // The game data can be downloaded again, so it does not fill the iCloud of the player. The save file is kept there.
    [content setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
    folder_ = own.path.UTF8String;
    fastest_ = static_cast<int>([UIScreen mainScreen].maximumFramesPerSecond);

    const std::vector<uint8_t> address = loadAsset("server.txt");
    const std::string server = trimmed({address.begin(), address.end()});
    std::set<std::string> needed;
    const std::vector<uint8_t> names = loadAsset("needed.txt");
    std::string line;
    for (const uint8_t c : names) {
        if (c == '\n') {
            if (!trimmed(line).empty()) {
                needed.insert(trimmed(line));
            }
            line.clear();
        } else {
            line.push_back(static_cast<char>(c));
        }
    }
    if (!trimmed(line).empty()) {
        needed.insert(trimmed(line));
    }
    socket_ = std::make_unique<IosSocket>(server);
    store_ = std::make_unique<ContentStore>(contentFolder(), "https://" + server + "/content", needed, iosWebGet());
    // The game reads the status at its start, so look before it runs.
    store_->refresh();
    std::thread([] {
        while (true) {
            found.fetch_or(lookAround());
            std::this_thread::sleep_for(std::chrono::seconds(25));
        }
    }).detach();
}

std::vector<uint8_t> IosHost::loadAsset(const char* name) {
    std::ifstream file(bundle_ + name, std::ios::binary);
    if (!file) {
        return {};
    }
    return {std::istreambuf_iterator<char>(file), {}};
}

int64_t IosHost::today() const {
    const time_t now = time(nullptr);
    tm local{};
    localtime_r(&now, &local);
    return (static_cast<int64_t>(now) + local.tm_gmtoff) / 86400;
}

uint32_t IosHost::randomSeed() const { return arc4random(); }

int64_t IosHost::clock() const {
    return static_cast<int64_t>(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000);
}

int IosHost::guardBits() const { return found.load(); }

// The game has saved everything before it asks for this.
void IosHost::quit() { _exit(0); }

void IosHost::setMic(bool on) {
    if (!on) {
        if (sound_ != nullptr) {
            sound_->closeMic();
        }
        micState_ = MicState::kOff;
        return;
    }
    if (micState_ == MicState::kOn || micState_ == MicState::kAsking) {
        return;
    }
    // iOS shows its question only the first time. After that it answers at once.
    micAnswer.store(0);
    micState_ = MicState::kAsking;
    [[AVAudioSession sharedInstance] requestRecordPermission:^(BOOL allowed) {
        micAnswer.store(allowed ? 1 : 2);
    }];
}

void IosHost::micTake(std::vector<int16_t>* to, int* rate) {
    if (paused_ || sound_ == nullptr) {
        return;
    }
    if (micState_ == MicState::kAsking) {
        const int answer = micAnswer.load();
        if (answer == 0) {
            return;
        }
        micState_ = answer == 2 ? MicState::kRefused : sound_->openMic() ? MicState::kOn : MicState::kBroken;
    }
    if (micState_ != MicState::kOn) {
        return;
    }
    if (!sound_->micOpen() && !sound_->openMic()) {
        micState_ = MicState::kBroken;
        return;
    }
    sound_->micTake(to);
    *rate = kVoiceRate;
}

void IosHost::pauseMic() {
    paused_ = true;
    if (sound_ != nullptr) {
        sound_->closeMic();
    }
}

void IosHost::shown() { socket_->start(); }

// In the background the player is offline, and the phone can rest.
void IosHost::hidden() {
    socket_->stop();
    store_->pause();
}

}  // namespace totoyo
