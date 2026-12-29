#include "game/talk.h"

#include <algorithm>

namespace totoyo {

void Talk::begin(NetPlay* net) {
    net_ = net;
    wanted_ = Range::kOff;
    encoder_.reset();
    sinceVoice_.fill(100.0f);
    muted_.fill(false);
    channels_.fill({});
    lines_.clear();
    talkers_.clear();
}

void Talk::end(Host& host) {
    turnMic(host, Range::kOff);
    net_ = nullptr;
}

void Talk::turnMic(Host& host, Range range) {
    if (range != Range::kOff && !possible()) {
        note("Voice works in matches with real players");
        range = Range::kOff;
    }
    if ((mic_ == Range::kOff) != (range == Range::kOff)) {
        encoder_.reset();
        host.setMic(range != Range::kOff);
    }
    mic_ = wanted_ = range;
}

void Talk::step(Host& host, Mixer& mixer, const std::array<Ear, NetPlay::kSlots>& ears, float stepSeconds) {
    for (Line& line : lines_) {
        line.age += stepSeconds;
    }
    for (float& since : sinceVoice_) {
        since += stepSeconds;
    }
    for (Channel& channel : channels_) {
        channel.silent += stepSeconds;
    }
    // The own voice.
    if (wanted_ != mic_) {
        turnMic(host, wanted_);
    }
    micState_ = host.micState();
    if (mic_ != Range::kOff) {
        if (micState_ == MicState::kRefused || micState_ == MicState::kBroken) {
            note(micState_ == MicState::kRefused ? "Please allow the microphone in the settings of your phone" : "The microphone does not work now");
            turnMic(host, Range::kOff);
        } else {
            int rate = 0;
            heard_.clear();
            host.micTake(&heard_, &rate);
            if (!heard_.empty()) {
                encoder_.feed(heard_.data(), heard_.size(), rate);
            }
            std::string piece;
            while (encoder_.take(&piece)) {
                if (possible()) {
                    net_->sendVoice(mic_ == Range::kAll, count_++, piece);
                }
            }
        }
    }
    // The others.
    if (!possible()) {
        return;
    }
    NetPlay::Voice voice;
    while (net_->takeVoice(&voice)) {
        const auto slot = static_cast<std::size_t>(voice.slot);
        const bool friendly = net_->teamOf(voice.slot) == 0;
        if (muted_[slot] || listen_ == Range::kOff || (listen_ == Range::kTeam && !friendly)) {
            continue;
        }
        const Ear ear = friendly ? Ear{1.0f, 0.0f} : ears[slot];
        std::array<int16_t, kVoicePiece> samples;
        if (ear.volume < 0.02f || !decodeVoice(reinterpret_cast<const uint8_t*>(voice.sound.data()), voice.sound.size(), &samples)) {
            continue;
        }
        // The own line of this speaker, or one that is free. The team takes the line of a stranger if it must.
        int at = -1;
        for (std::size_t i = 0; i < channels_.size(); ++i) {
            if (channels_[i].slot == voice.slot) {
                at = static_cast<int>(i);
                break;
            }
            if (at < 0 && channels_[i].silent > 0.6f) {
                at = static_cast<int>(i);
            }
        }
        for (std::size_t i = 0; at < 0 && friendly && i < channels_.size(); ++i) {
            if (net_->teamOf(channels_[i].slot) != 0) {
                at = static_cast<int>(i);
            }
        }
        if (at < 0) {
            continue;
        }
        channels_[static_cast<std::size_t>(at)] = {voice.slot, 0.0f};
        mixer.speaker(static_cast<std::size_t>(at)).place(ear.volume, ear.side);
        mixer.speaker(static_cast<std::size_t>(at)).push(samples);
        if (sinceVoice_[slot] > 3.0f) {
            remember(voice.slot);
        }
        sinceVoice_[slot] = 0.0f;
    }
    for (std::size_t i = 0; i < channels_.size(); ++i) {
        // They walk while they speak.
        if (const int slot = channels_[i].slot; slot >= 0 && net_->teamOf(slot) != 0) {
            const Ear ear = ears[static_cast<std::size_t>(slot)];
            mixer.speaker(i).place(muted_[static_cast<std::size_t>(slot)] ? 0.0f : ear.volume, ear.side);
        }
    }
}

bool Talk::say(const std::string& text, bool all) {
    std::string clean = text.substr(0, kLongest);
    clean.erase(0, std::min(clean.find_first_not_of(' '), clean.size()));
    while (!clean.empty() && clean.back() == ' ') {
        clean.pop_back();
    }
    if (clean.empty()) {
        return false;
    }
    if (!possible()) {
        note("Only bots play here. Nobody can read messages.");
        return false;
    }
    NetEvent e;
    e.kind = NetEvent::kChat;
    e.flags = all ? 1 : 0;
    e.text = clean;
    net_->send(e);
    add({net_->mySlot(), "You", clean, all, true, true, 0.0f});
    return true;
}

void Talk::note(const std::string& text) {
    if (!lines_.empty() && lines_.back().slot < 0 && lines_.back().text == text) {
        lines_.back().age = 0.0f;
        return;
    }
    add({-1, "", text, false, false, false, 0.0f});
}

void Talk::hear(int slot, bool all, const std::string& text) {
    if (net_ == nullptr || slot < 0 || slot >= NetPlay::kSlots || slot == net_->mySlot() || muted(slot)) {
        return;
    }
    add({slot, nameOf(slot), text, all, false, friendly(slot), 0.0f});
    remember(slot);
}

void Talk::mute(int slot, bool on) {
    if (slot >= 0 && slot < NetPlay::kSlots) {
        muted_[static_cast<std::size_t>(slot)] = on;
    }
}

std::string Talk::nameOf(int slot) const {
    return net_ == nullptr || slot < 0 || slot >= NetPlay::kSlots ? std::string() : net_->seats()[static_cast<std::size_t>(slot)].name;
}

void Talk::add(Line line) {
    lines_.push_back(std::move(line));
    while (lines_.size() > 40) {
        lines_.pop_front();
    }
}

void Talk::remember(int slot) {
    talkers_.erase(std::remove(talkers_.begin(), talkers_.end(), slot), talkers_.end());
    talkers_.push_front(slot);
    while (talkers_.size() > 6) {
        talkers_.pop_back();
    }
}

}  // namespace totoyo
