#pragma once

#include <array>
#include <cstddef>
#include <cstring>
#include <vector>

namespace totoyo {

// A list of things with an id that starts with what is built in and can grow at the start of the game.
// Things never move in memory, so pointers to them stay valid until the next reset.
template <class T>
class Shelfful {
public:
    static constexpr std::size_t kMost = 120;

    template <std::size_t N>
    explicit Shelfful(const std::array<T, N>& first) : first_(first.begin(), first.end()) {
        static_assert(N < kMost);
        all_.reserve(kMost);
        reset();
    }
    void reset() { all_.assign(first_.begin(), first_.end()); }

    std::size_t size() const { return all_.size(); }
    const T& operator[](std::size_t i) const { return all_[i]; }
    // For what may change while the game runs, like prices.
    T& edit(std::size_t i) { return all_[i]; }
    const T* data() const { return all_.data(); }
    auto begin() const { return all_.begin(); }
    auto end() const { return all_.end(); }

    // size() if there is none.
    std::size_t find(const char* id) const {
        std::size_t i = 0;
        while (i < all_.size() && std::strcmp(all_[i].id, id) != 0) {
            ++i;
        }
        return i;
    }
    // Takes the place of the thing with the same id, or comes at the end.
    bool put(const T& thing) {
        const std::size_t at = find(thing.id);
        if (at < all_.size()) {
            all_[at] = thing;
            return true;
        }
        if (all_.size() >= kMost) {
            return false;
        }
        all_.push_back(thing);
        return true;
    }

private:
    std::vector<T> first_;
    std::vector<T> all_;
};

}  // namespace totoyo
