#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "audio/voice.h"
#include "game/host.h"
#include "game/net_play.h"

namespace totoyo {

// Talking in a match: written messages and voice, with all or only with the own team. Nothing is recorded
// before the player turns the microphone on, and it is off again at the start of every match.
class Talk {
public:
    enum class Range { kOff = 0, kTeam = 1, kAll = 2 };
    static constexpr std::size_t kLongest = 80;  // letters of a message

    struct Line {
        int slot = -1;  // who wrote it, -1: a note of the game
        std::string name;
        std::string text;
        bool all = false;
        bool mine = false;
        bool friendly = false;
        float age = 0.0f;
    };
    // How loud a fighter is here, 0 to 1, and from which side it comes. Asked for voices that all can hear.
    struct Ear {
        float volume = 1.0f;
        float side = 0.0f;
    };

    // A new match. net: none in a match with bots only.
    void begin(NetPlay* net);
    // The match is over or was left.
    void end(Host& host);
    // ears: for each slot.
    void step(Host& host, Mixer& mixer, const std::array<Ear, NetPlay::kSlots>& ears, float stepSeconds);

    bool possible() const { return net_ != nullptr && net_->on(); }
    Range mic() const { return mic_; }
    // Takes effect with the next step.
    void setMic(Range range) { wanted_ = range; }
    MicState micState() const { return micState_; }
    // How loud the player speaks right now, 0 to 1.
    float micLevel() const { return mic_ == Range::kOff ? 0.0f : encoder_.level(); }
    bool speaking() const { return mic_ != Range::kOff && encoder_.speaking(); }

    Range listen() const { return listen_; }
    void setListen(Range range) { listen_ = range; }
    // True while a voice of this player is heard.
    bool speaks(int slot) const { return slot >= 0 && slot < NetPlay::kSlots && sinceVoice_[static_cast<std::size_t>(slot)] < 0.45f; }

    // Sends a message. False if there is nobody who could read it.
    bool say(const std::string& text, bool all);
    // Something that only this phone shows.
    void note(const std::string& text);
    const std::deque<Line>& lines() const { return lines_; }

    bool muted(int slot) const { return slot >= 0 && slot < NetPlay::kSlots && muted_[static_cast<std::size_t>(slot)]; }
    void mute(int slot, bool on);
    // Who wrote or spoke last, the newest first.
    const std::deque<int>& talkers() const { return talkers_; }
    std::string nameOf(int slot) const;
    bool friendly(int slot) const { return net_ != nullptr && net_->teamOf(slot) == 0; }

    // A message from another phone.
    void hear(int slot, bool all, const std::string& text);

private:
    struct Channel {
        int slot = -1;
        float silent = 100.0f;
    };

    void turnMic(Host& host, Range range);
    void add(Line line);
    void remember(int slot);

    NetPlay* net_ = nullptr;
    Range mic_ = Range::kOff;
    Range wanted_ = Range::kOff;
    Range listen_ = Range::kAll;
    MicState micState_ = MicState::kOff;
    VoiceEncoder encoder_;
    std::vector<int16_t> heard_;
    uint8_t count_ = 0;
    std::array<float, NetPlay::kSlots> sinceVoice_{};
    std::array<bool, NetPlay::kSlots> muted_{};
    std::array<Channel, Mixer::kSpeakers> channels_{};
    std::deque<Line> lines_;
    std::deque<int> talkers_;
};

}  // namespace totoyo
