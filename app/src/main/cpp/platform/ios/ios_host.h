#pragma once

#include <memory>
#include <string>
#include <vector>

#include "game/host.h"
#include "platform/content_store.h"
#include "platform/ios/ios_net.h"
#include "platform/ios/ios_sound.h"

namespace totoyo {

// Connects the game to iOS. Use it only on the main thread, where the whole game runs on iPhones.
class IosHost : public Host {
public:
    IosHost();
    void useSound(IosSound* sound) { sound_ = sound; }

    std::vector<uint8_t> loadAsset(const char* name) override;
    std::string saveFile() const override { return folder_ + "/totoyo.save"; }
    std::string contentFolder() const override { return folder_ + "/content"; }
    DownloadStatus downloadStatus() const override { return store_->status(); }
    void startDownload() override { store_->start(); }
    void pauseDownload() override { store_->pause(); }
    void lookForUpdate() override { store_->look(); }
    bool connectionCostsMoney() const override { return path_.costsMoney(); }
    int fastestScreen() const override { return fastest_; }
    int64_t today() const override;
    uint32_t randomSeed() const override;
    void quit() override;
    NetStatus netStatus() const override { return socket_->status(); }
    bool netSend(const std::string& message) override { return socket_->send(message); }
    std::vector<std::string> netTake() override { return socket_->take(); }
    // On iPhones the signature belongs to whoever installed the app, so it proves nothing. The server knows this word.
    std::string appKey() const override { return "ios"; }
    int guardBits() const override;
    int64_t clock() const override;
    void setMic(bool on) override;
    MicState micState() const override { return micState_; }
    void micTake(std::vector<int16_t>* to, int* rate) override;

    // The app comes to the screen or leaves it.
    void shown();
    void hidden();
    // Nothing is recorded behind a phone call or in the background.
    void pauseMic();
    void resumeMic() { paused_ = false; }

private:
    std::string bundle_;
    std::string folder_;
    int fastest_ = 60;
    std::unique_ptr<ContentStore> store_;
    std::unique_ptr<IosSocket> socket_;
    IosPath path_;
    IosSound* sound_ = nullptr;
    MicState micState_ = MicState::kOff;
    bool paused_ = false;
};

}  // namespace totoyo
