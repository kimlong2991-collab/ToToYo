#pragma once

#include <cstdint>
#include <utility>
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
    // The same in small pieces of work, so that a long search does not stop the picture. One search at a time.
    enum class Search { kWorking, kFound, kNone };
    void beginSearch(Vec3 from, Vec3 to);
    // Looks at no more than *budget places and takes what it used away from it.
    Search continueSearch(int* budget, std::vector<Vec3>* way);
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
    struct Job {
        Vec3 from;
        bool possible = false;
        int firstColumn = 0, firstRow = 0;
        int goalColumn = 0, goalRow = 0;
        int start = 0, goal = 0, best = 0, looked = 0;
        float bestGuess = 0.0f;
        std::vector<std::pair<float, int>> open;  // a heap, the nearest one first
    } job_;
};

}  // namespace totoyo
