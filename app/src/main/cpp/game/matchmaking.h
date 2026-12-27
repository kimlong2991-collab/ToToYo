#pragma once

#include <cstdint>

namespace totoyo {

// The waiting time before an offline match. Bots fill the match in small groups.
class Matchmaking {
public:
    static constexpr int kPlayers = 32;

    void start(uint32_t seed);
    void cancel() { searching_ = false; }
    // Returns true once, on the step that fills the match.
    bool update(float stepSeconds);

    bool searching() const { return searching_; }
    int found() const { return found_; }
    int waitedSeconds() const { return static_cast<int>(waited_); }

private:
    uint32_t random();

    bool searching_ = false;
    int found_ = 1;
    float waited_ = 0.0f;
    float nextGroup_ = 0.0f;
    uint32_t state_ = 1;
};

}  // namespace totoyo
