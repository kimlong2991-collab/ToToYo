#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/color.h"

namespace totoyo {

// Everything that makes one island different from another. The first one is inside the app, others are
// text files from the download. The same plan always gives the same island.
struct MapPlan {
    enum class Kind { kTown, kHarbor, kTemple, kCamp, kFarm, kLighthouse, kSignal, kPhum, kLake, kMansion, kHaunted };
    struct Spot {
        Kind kind = Kind::kTown;
        std::string name;
        float x = 0.0f, z = 0.0f, radius = 30.0f, height = 5.0f;
        int houses = 12;  // towns only
        int storeys = 2;
    };
    struct Road {
        float x0, z0, x1, z1;
    };
    struct Lake {
        float x, z;
        float inner, outer;  // flat ground of the lake, and where the shore ends
        float stretch;       // how much shorter it is from north to south
        float depth;
    };
    // A flat bridge from west to east. Boats go below it.
    struct Bridge {
        float x, z;
        float half;  // from the middle to an end
    };
    enum class Tree { kSakura, kJacaranda };
    struct Avenue {
        Tree tree;
        Road along;
    };
    struct Field {
        float x, z;
        int columns, rows;
    };
    struct Lotus {
        float x, z, radius;
        int most;
    };
    struct Point {
        float x, z;
    };

    std::string id = "lighthouse";
    std::string name = "Lighthouse Island";
    std::string about = "Green hills and a violet street";
    uint32_t seed = 20261227u;
    float treeSize = 1.0f;   // of the usual height of a tree
    float houseSize = 1.0f;  // of the usual width of a house
    float scale = 1.0f;  // size of the whole island: everything is this much further apart
    std::array<float, 4> coast{318.0f, 26.0f, 15.0f, 8.0f};  // distance from the middle, and three waves
    float hillBase = 3.0f, hillMost = 46.0f, hillFrom = 0.28f;
    Color grass = rgb(0x4E9A35), grassLight = rgb(0x84B943), sand = rgb(0xD8C08C), sandLight = rgb(0xE8D3A0);
    Color road = rgb(0x9E8159), roadLight = rgb(0xB09068), rock = rgb(0x8C8A92), rockLight = rgb(0xA6A3AC);
    Color mountain = rgb(0x4E7048), mountainLight = rgb(0x6F7A86);
    bool grassGrows = true;
    std::vector<Spot> spots;
    std::vector<Road> roads;
    std::vector<Lake> lakes;
    std::vector<Point> river;    // its way from the north to the south. Empty: no river
    float riverWidth = 40.0f;
    std::string riverName = "Mekong River";
    std::vector<Bridge> bridges;
    std::vector<Avenue> avenues;
    std::vector<Field> tulips;
    std::vector<Point> rings;  // flowering trees around these points
    std::vector<Lotus> lotus;
    int lonelyHouses = 16;
    int trees = 950;
    float forest = 2.2f;     // how thick the woods are
    float pinesFrom = 0.52f;  // 0: only pines, 1: none
    float blossom = 0.16f;    // of the round trees
    float flowers = 0.13f;    // large flowering trees among them
    float palms = 0.0f;       // palms far from the beach
    float sugarPalms = 0.0f;
    int bushes = 430;
    int wildTulips = 130;

    static const MapPlan& lighthouse();
    // Damaged or extreme values are left out or limited. False if it is not a map.
    static bool parse(const std::string& text, MapPlan* plan);
};

}  // namespace totoyo
