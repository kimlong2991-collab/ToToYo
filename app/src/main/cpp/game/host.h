#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totoyo {

struct DownloadStatus {
    // Same numbers as in GameDataDownloader.kt.
    enum class State { kIdle = 0, kRunning = 1, kPaused = 2, kChecking = 3, kReady = 4, kFailed = 5 };
    State state = State::kIdle;
    int64_t done = 0;
    int64_t total = 0;
};

// What the game needs from the phone. Desktop tests use a simple stand-in.
class Host {
public:
    virtual ~Host() = default;

    // Reads a file that ships inside the app. Empty if it is missing.
    virtual std::vector<uint8_t> loadAsset(const char* name) = 0;
    virtual std::string saveFile() const = 0;

    virtual std::string dataFile() const = 0;
    virtual DownloadStatus downloadStatus() const = 0;
    virtual void startDownload() = 0;
    virtual void pauseDownload() = 0;
    // True on mobile data or another connection that may cost money.
    virtual bool connectionCostsMoney() const = 0;

    // Pictures per second of the screen at its fastest, for example 60, 90, 120 or 144.
    virtual int fastestScreen() const = 0;

    // Days since 1970 in the player's time zone.
    virtual int64_t today() const = 0;
    virtual uint32_t randomSeed() const = 0;
    virtual void quit() = 0;
};

}  // namespace totoyo
