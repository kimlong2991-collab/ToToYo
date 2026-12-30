#pragma once

#include <memory>
#include <string>
#include <vector>

#include "game/host.h"
#include "platform/content_store.h"

namespace totoyo {

// Gets one address with the network of iOS. It blocks, so it is only for the thread of ContentStore.
WebGet iosWebGet();

// Keeps one WebSocket to the game server open while the app is on the screen, and measures the ping. The same as
// OnlineSocket.kt. The connection is always encrypted.
class IosSocket {
public:
    explicit IosSocket(const std::string& host);
    ~IosSocket();
    IosSocket(const IosSocket&) = delete;
    IosSocket& operator=(const IosSocket&) = delete;

    void start();
    void stop();
    bool send(const std::string& message);
    std::vector<std::string> take();
    NetStatus status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// True on mobile data or a hotspot. The first answer comes a moment after the start of the app.
class IosPath {
public:
    IosPath();
    ~IosPath();
    IosPath(const IosPath&) = delete;
    IosPath& operator=(const IosPath&) = delete;
    bool costsMoney() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace totoyo
