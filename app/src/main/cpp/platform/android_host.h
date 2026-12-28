#pragma once

#include <jni.h>

#include <string>
#include <vector>

#include "game/host.h"

struct GameActivity;

namespace totoyo {

// Connects the game to MainActivity.kt. Use it only on the game thread.
class AndroidHost : public Host {
public:
    explicit AndroidHost(GameActivity* activity);
    ~AndroidHost() override;
    AndroidHost(const AndroidHost&) = delete;
    AndroidHost& operator=(const AndroidHost&) = delete;

    std::vector<uint8_t> loadAsset(const char* name) override;
    std::string saveFile() const override;
    std::string contentFolder() const override;
    DownloadStatus downloadStatus() const override;
    void startDownload() override;
    void pauseDownload() override;
    void lookForUpdate() override;
    bool connectionCostsMoney() const override;
    int fastestScreen() const override;
    // Asks for a screen mode that fits this many pictures per second.
    void useFrameRate(int framesPerSecond) const;
    int64_t today() const override;
    uint32_t randomSeed() const override;
    void quit() override;
    NetStatus netStatus() const override;
    bool netSend(const std::string& message) override;
    std::vector<std::string> netTake() override;

    // True once for each press of the phone's Back button.
    static bool takeBackPress();

private:
    void call(const char* method) const;
    bool forget() const;

    GameActivity* activity_;
    JNIEnv* env_ = nullptr;
};

}  // namespace totoyo
