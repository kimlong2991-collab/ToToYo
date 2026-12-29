#include "world/map_plan.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace totoyo {
namespace {

constexpr const char* kKinds[] = {"town", "harbor", "temple", "camp", "farm", "lighthouse", "signal", "phum", "lake", "mansion", "haunted"};

// Reads numbers from the start of a text. False if one is missing or not a number.
bool numbers(std::istringstream& in, std::initializer_list<float*> into, float low = -560.0f, float high = 560.0f) {
    for (float* value : into) {
        if (!(in >> *value) || !std::isfinite(*value)) {
            return false;
        }
        *value = std::clamp(*value, low, high);
    }
    return true;
}

}  // namespace

const MapPlan& MapPlan::lighthouse() {
    static const MapPlan plan = [] {
        MapPlan p;
        p.spots = {{Kind::kTown, "Market Town", 20.0f, 40.0f, 62.0f, 7.0f, 17, 3},
                   {Kind::kHarbor, "Blue Harbor", -243.0f, 125.0f, 40.0f, 2.2f},
                   {Kind::kTemple, "Old Temple", 150.0f, -185.0f, 34.0f, 17.0f},
                   {Kind::kCamp, "Pine Camp", -175.0f, -180.0f, 28.0f, 12.0f},
                   {Kind::kFarm, "Sunny Farm", 82.0f, 196.0f, 36.0f, 6.0f},
                   {Kind::kLighthouse, "Lighthouse Point", 268.0f, 70.0f, 24.0f, 13.0f},
                   {Kind::kSignal, "Signal Hill", -66.0f, -100.0f, 18.0f, 40.0f},
                   {Kind::kPhum, "Khmer Phum", -106.0f, 208.0f, 47.0f, 5.0f},
                   {Kind::kLake, "Lotus Lake", 84.0f, -62.0f, 25.0f, -2.3f}};
        p.roads = {{20, 40, -150, 40},     {-150, 40, -222, 118},  {20, 40, 50, 115},     {50, 115, 78, 176},   {20, 40, 120, 40},
                   {120, 40, 215, 70},     {215, 70, 262, 70},     {120, 40, 160, -70},   {160, -70, 150, -150}, {-150, 40, -120, -90},
                   {-120, -90, -165, -165}, {-120, -90, -84, -94}, {-120, -90, -112, -150}, {-112, -150, 150, -150}, {-150, 40, -152, 112},
                   {-152, 112, -118, 172}, {112, 40, 96, -16},     {-88, 205, 64, 205}};
        p.lakes = {{-212.0f, -25.0f, 20.0f, 46.0f, 1.25f, -2.6f}};
        // The Mekong comes from the north, passes Signal Hill and the town, and leaves in the south.
        p.river = {{0, -345}, {8, -240}, {26, -160}, {30, -100}, {0, -45}, {-48, -10}, {-68, 40}, {-62, 100}, {-34, 150}, {-12, 205}, {-6, 270}, {4, 345}};
        p.bridges = {{-68, 40, 36}, {28, -150, 36}, {-12, 205, 36}};
        // The violet street from the market town to the lighthouse, and pink ones to the farm, the lake and the phum.
        p.avenues = {{Tree::kJacaranda, {84, 40, 120, 40}},    {Tree::kJacaranda, {120, 40, 215, 70}}, {Tree::kSakura, {48, 108, 70, 156}},
                     {Tree::kSakura, {111, 34, 98, -12}}, {Tree::kJacaranda, {-150, 100, -122, 164}}};
        p.tulips = {{78, -10, 16, 8}, {134, -48, 9, 12}, {116, 162, 16, 10}, {-62, 174, 12, 8}, {34, 118, 9, 10}};
        p.rings = {{84, -62}, {-212, -25}};
        p.lotus = {{84, -62, 62, 110}, {-212, -25, 50, 60}, {-68, 78, 34, 34}, {-10, 236, 34, 34}, {24, -122, 34, 30}};
        return p;
    }();
    return plan;
}

bool MapPlan::parse(const std::string& text, MapPlan* plan) {
    MapPlan p;
    p.id.clear();
    p.name.clear();
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::size_t split = line.find('=');
        if (line.empty() || line[0] == '#' || split == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        std::istringstream in(value);
        const auto count = [&](int* into, int low, int high) {
            int n = 0;
            if (in >> n) {
                *into = std::clamp(n, low, high);
            }
        };
        const auto part = [&](float* into, float low, float high) {
            float n = 0.0f;
            if (numbers(in, {&n}, low, high)) {
                *into = n;
            }
        };
        const auto two = [&](Color* a, Color* b) {
            for (Color* color : {a, b}) {
                std::string word;
                unsigned hex = 0;
                if (in >> word && word.size() == 7 && std::sscanf(word.c_str(), "#%6x", &hex) == 1) {
                    *color = rgb(hex);
                }
            }
        };
        if (key == "id" || key == "name" || key == "about") {
            (key == "id" ? p.id : key == "name" ? p.name : p.about) = value.substr(0, 40);
        } else if (key == "seed") {
            p.seed = static_cast<uint32_t>(std::strtoul(value.c_str(), nullptr, 10)) | 1u;
        } else if (key == "size") {
            // Must stand before the coast. 1.6 is an island of more than one kilometer.
            part(&p.scale, 1.0f, 1.65f);
        } else if (key == "coast") {
            std::array<float, 4> c{};
            if (numbers(in, {&c[0], &c[1], &c[2], &c[3]}, 0.0f, 560.0f)) {
                c[0] = std::clamp(c[0], 160.0f, 345.0f * p.scale);
                // The sea must stay around it.
                const float waves = c[1] + c[2] + c[3];
                const float room = std::min(348.0f * p.scale - c[0], c[0] * 0.5f);
                for (std::size_t i = 1; i < 4 && waves > room; ++i) {
                    c[i] *= room / waves;
                }
                p.coast = c;
            }
        } else if (key == "hills") {
            float a = 0.0f, b = 0.0f, c = 0.0f;
            if (numbers(in, {&a, &b, &c}, 0.0f, 90.0f)) {
                p.hillBase = std::clamp(a, 0.5f, 12.0f);
                p.hillMost = b;
                p.hillFrom = std::clamp(c, 0.0f, 0.95f);
            }
        } else if (key == "grass") {
            two(&p.grass, &p.grassLight);
        } else if (key == "sand") {
            two(&p.sand, &p.sandLight);
        } else if (key == "road_colors") {
            two(&p.road, &p.roadLight);
        } else if (key == "rock") {
            two(&p.rock, &p.rockLight);
        } else if (key == "mountains") {
            two(&p.mountain, &p.mountainLight);
        } else if (key == "grass_grows") {
            p.grassGrows = value != "0";
        } else if (key == "place" && p.spots.size() < 26) {
            // place=town 20 40 62 7 17 3 Market Town
            Spot s;
            std::string kind;
            in >> kind;
            const auto* const found = std::find(std::begin(kKinds), std::end(kKinds), kind);
            if (found == std::end(kKinds) || !numbers(in, {&s.x, &s.z, &s.radius, &s.height}, -500.0f, 500.0f)) {
                continue;
            }
            s.kind = static_cast<Kind>(found - std::begin(kKinds));
            // Every kind needs its room.
            constexpr float kLeast[] = {30.0f, 36.0f, 30.0f, 26.0f, 34.0f, 22.0f, 16.0f, 44.0f, 12.0f, 34.0f, 36.0f};
            s.radius = std::clamp(s.radius, kLeast[static_cast<std::size_t>(s.kind)], 80.0f);
            s.height = s.kind == Kind::kLake ? std::clamp(s.height, -4.0f, -1.0f) : std::clamp(s.height, 1.8f, 60.0f);
            if (s.kind == Kind::kTown) {
                if (!(in >> s.houses >> s.storeys)) {
                    continue;
                }
                s.houses = std::clamp(s.houses, 1, 26);
                s.storeys = std::clamp(s.storeys, 1, 4);
            }
            std::getline(in >> std::ws, s.name);
            s.name = s.name.substr(0, 28);
            if (std::hypot(s.x, s.z) < p.coast[0] && !s.name.empty()) {
                p.spots.push_back(s);
            }
        } else if (key == "road" && p.roads.size() < 90) {
            Road r{};
            if (numbers(in, {&r.x0, &r.z0, &r.x1, &r.z1}) && std::hypot(r.x1 - r.x0, r.z1 - r.z0) > 2.0f) {
                p.roads.push_back(r);
            }
        } else if (key == "lake" && p.lakes.size() < 12) {
            Lake l{};
            if (numbers(in, {&l.x, &l.z, &l.inner, &l.outer, &l.stretch, &l.depth})) {
                l.inner = std::clamp(l.inner, 4.0f, 90.0f);
                l.outer = std::clamp(l.outer, l.inner + 8.0f, 150.0f);
                l.stretch = std::clamp(l.stretch, 0.5f, 2.0f);
                l.depth = std::clamp(l.depth, -5.0f, -0.6f);
                p.lakes.push_back(l);
            }
        } else if (key == "river") {
            // river=40 0 -345 8 -240 ...   the width, then points from the north to the south
            float width = 0.0f;
            if (numbers(in, {&width}, 24.0f, 70.0f)) {
                p.riverWidth = width;
                p.river.clear();
                Point at{};
                while (p.river.size() < 24 && numbers(in, {&at.x, &at.z}, -640.0f, 640.0f)) {
                    p.river.push_back(at);
                }
                if (p.river.size() < 2) {
                    p.river.clear();
                }
            }
        } else if (key == "river_name") {
            p.riverName = value.substr(0, 28);
        } else if (key == "bridge" && p.bridges.size() < 8) {
            Bridge b{};
            if (numbers(in, {&b.x, &b.z, &b.half})) {
                b.half = std::clamp(b.half, 20.0f, 60.0f);
                p.bridges.push_back(b);
            }
        } else if (key == "avenue" && p.avenues.size() < 24) {
            std::string tree;
            in >> tree;
            Road r{};
            if (numbers(in, {&r.x0, &r.z0, &r.x1, &r.z1}) && std::hypot(r.x1 - r.x0, r.z1 - r.z0) > 2.0f) {
                p.avenues.push_back({tree == "sakura" ? Tree::kSakura : Tree::kJacaranda, r});
            }
        } else if (key == "tulips" && p.tulips.size() < 10) {
            float x = 0.0f, z = 0.0f, c = 0.0f, r = 0.0f;
            if (numbers(in, {&x, &z, &c, &r})) {
                p.tulips.push_back({x, z, std::clamp(static_cast<int>(c), 1, 18), std::clamp(static_cast<int>(r), 1, 14)});
            }
        } else if (key == "ring" && p.rings.size() < 10) {
            Point at{};
            if (numbers(in, {&at.x, &at.z})) {
                p.rings.push_back(at);
            }
        } else if (key == "lotus" && p.lotus.size() < 10) {
            float x = 0.0f, z = 0.0f, r = 0.0f, most = 0.0f;
            if (numbers(in, {&x, &z, &r, &most})) {
                p.lotus.push_back({x, z, std::clamp(r, 5.0f, 100.0f), std::clamp(static_cast<int>(most), 1, 120)});
            }
        } else if (key == "tree_size") {
            part(&p.treeSize, 0.7f, 2.0f);
        } else if (key == "house_size") {
            part(&p.houseSize, 1.0f, 1.5f);
        } else if (key == "houses") {
            count(&p.lonelyHouses, 0, 44);
        } else if (key == "trees") {
            count(&p.trees, 0, 3200);
        } else if (key == "bushes") {
            count(&p.bushes, 0, 900);
        } else if (key == "wild_tulips") {
            count(&p.wildTulips, 0, 200);
        } else if (key == "forest") {
            part(&p.forest, 0.0f, 4.0f);
        } else if (key == "pines_from") {
            part(&p.pinesFrom, 0.0f, 1.0f);
        } else if (key == "blossom") {
            part(&p.blossom, 0.0f, 1.0f);
        } else if (key == "flowers") {
            part(&p.flowers, 0.0f, 0.6f);
        } else if (key == "palms") {
            part(&p.palms, 0.0f, 1.0f);
        } else if (key == "sugar_palms") {
            part(&p.sugarPalms, 0.0f, 1.0f);
        }
    }
    const bool homes = std::any_of(p.spots.begin(), p.spots.end(), [](const Spot& s) { return s.kind != Kind::kLake; });
    if (p.id.empty() || p.name.empty() || !homes || p.roads.empty()) {
        return false;
    }
    *plan = std::move(p);
    return true;
}

}  // namespace totoyo
