#pragma once

#include <cstdint>
#include <vector>

#include "world/world_map.h"

namespace totoyo {

// Finds ways for bots over open ground and through doors, on the lowest floor.
// What was found out about a place is kept, so later searches are quick.
class Navigation {
public:
    explicit Navigation(const WorldMap& world) : world_(world) {}

    // Way from one place to another as points to walk to. Far goals give only the first part.
    // Returns false if there is no way that comes closer.
    bool find(Vec3 from, Vec3 to, std::vector<Vec3>* way);
    // Somebody can stand here.
    bool isOpen(float x, float z) { return stateOf(cellOf(x), cellOf(z)) == kOpen; }
    // Nothing is in the way of a straight walk.
    bool isStraight(Vec3 from, Vec3 to);
    // Height of the lowest floor.
    float floorAt(float x, float z) const;

private:
    static constexpr float kCell = 0.5f;
    static constexpr int kWindow = 176;  // cells per side that one search looks at
    enum State : uint8_t { kUnknown, kOpen, kClosed };

    int cellOf(float at) const;
    float middleOf(int cell) const;
    uint8_t stateOf(int column, int row);
    float heightOf(int column, int row) const;

    const WorldMap& world_;
    int cells_ = 0;
    std::vector<uint8_t> states_;
    std::vector<int16_t> heights_;  // in centimeters

    // Only used during a search.
    struct Node {
        float cost = 0.0f;
        uint32_t search = 0;
        int16_t parent = -1;  // direction it was reached from
        bool done = false;
    };
    std::vector<Node> nodes_;
    uint32_t search_ = 0;
};

}  // namespace totoyo
