#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totoyo {

struct DownloadStatus {
    // Same numbers as in ContentDownloader.kt.
    // kIdle with a total of 0: nothing is known, for example without internet. kIdle with a total: there
    // is something new to download.
    enum class State { kIdle = 0, kRunning = 1, kPaused = 2, kChecking = 3, kReady = 4, kFailed = 5 };
    State state = State::kIdle;
    int64_t done = 0;
    int64_t total = 0;
    int revision = 0;  // of the newest download that is known
};

// A new version of the app itself, from the own server or from Google Play.
struct AppUpdate {
    // Same numbers as in AppUpdater.kt. kAllow: the player must allow this app to install, in the phone settings.
    enum class State { kNone = 0, kAvailable = 1, kRunning = 2, kPaused = 3, kChecking = 4, kReady = 5, kAllow = 6, kInstalling = 7, kFailed = 8 };
    State state = State::kNone;
    int64_t done = 0;
    int64_t total = 0;    // 0: not known
    std::string version;  // empty: not known
    bool must = false;    // the old version may not play any more
    bool store = false;   // Google Play does it
    std::string problem;  // one word, see AppUpdater.kt
    std::vector<std::string> news;
};

struct NetStatus {
    // Same numbers as in OnlineSocket.kt. kNone: this game has no server.
    enum class State { kNone = 0, kConnecting = 1, kOpen = 2 };
    State state = State::kNone;
    int ping = 0;  // in milliseconds, 0: not measured yet
};

// kAsking: the phone asks the player if the game may use the microphone. kRefused: the player said no.
enum class MicState { kOff = 0, kAsking = 1, kOn = 2, kRefused = 3, kBroken = 4 };

// What the game needs from the phone. Desktop tests use a simple stand-in.
class Host {
public:
    virtual ~Host() = default;

    // Reads a file that ships inside the app. Empty if it is missing.
    virtual std::vector<uint8_t> loadAsset(const char* name) = 0;
    virtual std::string saveFile() const = 0;

    // The folder of the download, see game/content.h. available.txt in it is the list of the newest one.
    virtual std::string contentFolder() const = 0;
    virtual DownloadStatus downloadStatus() const = 0;
    virtual void startDownload() = 0;
    virtual void pauseDownload() = 0;
    // Asks if there is something new, without getting it.
    virtual void lookForUpdate() {}
    virtual AppUpdate appUpdate() const { return {}; }
    virtual void lookForApp() {}
    virtual void startApp() {}
    virtual void pauseApp() {}
    virtual void installApp() {}
    // True on mobile data or another connection that may cost money.
    virtual bool connectionCostsMoney() const = 0;

    // Pictures per second of the screen at its fastest, for example 60, 90, 120 or 144.
    virtual int fastestScreen() const = 0;

    // Days since 1970 in the player's time zone.
    virtual int64_t today() const = 0;
    virtual uint32_t randomSeed() const = 0;
    virtual void quit() = 0;

    // The connection to the game server, which opens by itself. Without one the game is offline.
    virtual NetStatus netStatus() const { return {}; }
    virtual bool netSend(const std::string&) { return false; }
    // Everything that came since the last call.
    virtual std::vector<std::string> netTake() { return {}; }

    // For the anti-cheat of the server: the key that signed this app, and what guard.h has found in it.
    virtual std::string appKey() const { return {}; }
    virtual int guardBits() const { return 0; }
    // Milliseconds of a clock that only goes forward.
    virtual int64_t clock() const { return 0; }

    // The microphone records only between setMic(true) and setMic(false).
    virtual void setMic(bool) {}
    virtual MicState micState() const { return MicState::kOff; }
    // Adds what was recorded since the last call. rate: samples in a second.
    virtual void micTake(std::vector<int16_t>*, int*) {}
};

}  // namespace totoyo
