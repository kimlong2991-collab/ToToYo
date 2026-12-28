#pragma once

#include <array>

#include "game/finishes.h"
#include "game/weapons.h"

namespace totoyo {

// The finishes a player has put on the own things. nullptr is the look from the factory.
struct Skins {
    std::array<const Finish*, kGunCount> guns{};
    const Finish* outfit = nullptr;
    const Finish* blade = nullptr;
    const Finish* pack = nullptr;
    const Finish* pet = nullptr;
    std::array<const Finish*, 2> rides{};  // car, motorcycle
    std::size_t charm = 0;                 // a place in kCharms
};

}  // namespace totoyo
