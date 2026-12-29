#include "world/world_map.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;

const Color kSeabed = rgb(0xCDBB88);

float smoothStep(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float hash(int x, int z, int seed) {
    auto n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u +
             static_cast<uint32_t>(seed) * 2147483647u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return static_cast<float>(n & 0xFFFFFFu) / 16777215.0f;
}

float noise(float x, float z, int seed) {
    const float fx = std::floor(x);
    const float fz = std::floor(z);
    const int ix = static_cast<int>(fx);
    const int iz = static_cast<int>(fz);
    const float u = smoothStep(0.0f, 1.0f, x - fx);
    const float v = smoothStep(0.0f, 1.0f, z - fz);
    const float a = hash(ix, iz, seed) + (hash(ix + 1, iz, seed) - hash(ix, iz, seed)) * u;
    const float b =
        hash(ix, iz + 1, seed) + (hash(ix + 1, iz + 1, seed) - hash(ix, iz + 1, seed)) * u;
    return a + (b - a) * v;
}

float hills(float x, float z) {
    return noise(x / 95.0f, z / 95.0f, 3) * 0.62f + noise(x / 42.0f, z / 42.0f, 5) * 0.27f +
           noise(x / 17.0f, z / 17.0f, 7) * 0.11f;
}

}  // namespace

// Puts blocks of one building at its place, turned in steps of 90 degrees.
constexpr float kStoreyHeight = 3.3f;
// All houses are much larger than people need, so that fights inside have room. kBig makes everything
// larger: doors, stairs, windows. kWide and kDeep only make the rooms wider.
constexpr float kBig = 1.22f;
constexpr float kWide = 1.24f;
constexpr float kDeep = 1.20f;
constexpr float kMansionBig = 1.20f;
constexpr float kHauntedBig = 1.20f;
constexpr float kBridgeHigh = 4.3f;  // of the road over the water
constexpr float kBridgeWide = 4.1f;  // from the middle to a side

class BuildingPlan {
public:
    BuildingPlan(WorldMap& world, Vec3 origin, int quarterTurns, float scale = 1.0f)
        : world_(world), origin_(origin), turns_(quarterTurns & 3), scale_(scale) {}

    void block(Vec3 low, Vec3 high, Color color) const {
        const Vec3 a = turned(low);
        const Vec3 b = turned(high);
        world_.addBlock({std::min(a.x, b.x), a.y, std::min(a.z, b.z)},
                        {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, color);
    }

    void trim(Vec3 low, Vec3 high, Color color, Material material) const {
        const Vec3 a = turned(low);
        const Vec3 b = turned(high);
        world_.trims_.push_back({{std::min(a.x, b.x), a.y, std::min(a.z, b.z)},
                                 {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, color, material});
    }

    void pane(bool alongX, float across, float from, float to, float bottom, float top) const {
        constexpr float kThin = 0.012f;
        const Vec3 a = turned(alongX ? Vec3{from, bottom, across - kThin} : Vec3{across - kThin, bottom, from});
        const Vec3 b = turned(alongX ? Vec3{to, top, across + kThin} : Vec3{across + kThin, top, to});
        world_.addPane({{std::min(a.x, b.x), a.y, std::min(a.z, b.z)},
                                 {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, rgb(0x9FD4F0), Material::kPlain});
    }

    Vec3 at(Vec3 place) const { return turned(place); }

    void loot(Vec3 place) const { world_.lootSpots_.push_back(turned(place)); }

    struct Opening {
        float from, to, bottom, top;
        int door = 0;  // 0: none, 1 to 4: how it looks
    };
    // A wide doorway gets two leaves. They open away from the outside.
    void door(bool alongX, float across, const Opening& o, float bottom) const {
        constexpr float kThin = 0.035f;
        const bool two = (o.to - o.from) * scale_ > 1.45f;
        const float middle = (o.from + o.to) * 0.5f;
        const float in = across > 0.0f ? -1.0f : 1.0f;
        const Vec3 inwards = turned(alongX ? Vec3{0.0f, 0.0f, in} : Vec3{in, 0.0f, 0.0f}) - turned({});
        for (int i = 0; i < (two ? 2 : 1); ++i) {
            const float hinge = i == 0 ? o.from + 0.02f : o.to - 0.02f;
            const float end = two ? middle : o.to - 0.02f;
            const auto place = [&](float along, float y, float off) { return turned(alongX ? Vec3{along, y, across + off} : Vec3{across + off, y, along}); };
            const Vec3 a = place(hinge, bottom + 0.015f, -kThin);
            const Vec3 b = place(end, bottom + o.top - 0.02f, kThin);
            Door leaf;
            leaf.low = {std::min(a.x, b.x), a.y, std::min(a.z, b.z)};
            leaf.high = {std::max(a.x, b.x), b.y, std::max(a.z, b.z)};
            leaf.hinge = place(hinge, bottom + 0.015f, 0.0f);
            const Vec3 way = normalize(place(end, bottom, 0.0f) - place(hinge, bottom, 0.0f));
            leaf.turn = std::atan2(-way.z, way.x);
            // A quarter turn to the left takes +x to -z.
            const Vec3 left{-std::sin(leaf.turn), 0.0f, -std::cos(leaf.turn)};
            leaf.swing = dot(left, inwards) > 0.0f ? 1.0f : -1.0f;
            leaf.width = std::fabs(end - hinge) * scale_;
            leaf.style = o.door - 1;
            leaf.other = !two ? -1 : static_cast<int>(world_.doors_.size()) + (i == 0 ? 1 : -1);
            world_.addDoor(leaf);
        }
    }
    // A wall along x (or z) with doors and windows cut out. Openings go from low to high.
    void wall(bool alongX, float across, float from, float to, float bottom, float top,
              const std::vector<Opening>& openings, Color color, bool shutters = false) const {
        constexpr float kHalf = 0.11f;
        const auto piece = [&](float a, float b, float y0, float y1) {
            if (b - a < 0.02f || y1 - y0 < 0.02f) {
                return;
            }
            if (alongX) {
                block({a, y0, across - kHalf}, {b, y1, across + kHalf}, color);
            } else {
                block({across - kHalf, y0, a}, {across + kHalf, y1, b}, color);
            }
        };
        float at = from;
        for (const Opening& o : openings) {
            piece(at, o.from, bottom, top);
            piece(o.from, o.to, bottom, bottom + o.bottom);
            piece(o.from, o.to, bottom + o.top, top);
            at = o.to;
            // Wooden frame that stands out a little on both sides.
            const auto frame = [&](float a, float b, float y0, float y1, float deep) {
                const Color paint = shutters ? rgb(0x6E3A22) : rgb(0xDCD6CA);
                if (alongX) {
                    trim({a, y0, across - deep}, {b, y1, across + deep}, paint, Material::kWood);
                } else {
                    trim({across - deep, y0, a}, {across + deep, y1, b}, paint, Material::kWood);
                }
            };
            constexpr float kEdge = 0.09f;
            frame(o.from - kEdge, o.from, bottom + o.bottom, bottom + o.top + kEdge, 0.16f);
            frame(o.to, o.to + kEdge, bottom + o.bottom, bottom + o.top + kEdge, 0.16f);
            frame(o.from, o.to, bottom + o.top, bottom + o.top + kEdge, 0.16f);
            if (o.door > 0) {
                door(alongX, across, o, bottom + o.bottom);
            }
            if (o.bottom > 0.0f && shutters) {
                // Two wooden shutters stand open beside the window.
                frame(o.from, o.to, bottom + o.bottom - 0.07f, bottom + o.bottom, 0.18f);
                const float half = (o.to - o.from) * 0.5f;
                const float out = across > 0.0f ? 0.17f : -0.17f;
                for (const float at : {o.from - half - 0.05f, o.to + 0.05f}) {
                    const Vec3 a = alongX ? Vec3{at, bottom + o.bottom, across + out - 0.025f} : Vec3{across + out - 0.025f, bottom + o.bottom, at};
                    const Vec3 b = alongX ? Vec3{at + half, bottom + o.top, across + out + 0.025f} : Vec3{across + out + 0.025f, bottom + o.top, at + half};
                    trim(a, b, rgb(0x8E4E2C), Material::kWood);
                    for (int i = 0; i < 6; ++i) {
                        const float y = bottom + o.bottom + (o.top - o.bottom) * (static_cast<float>(i) + 0.5f) / 6.0f;
                        const Vec3 grow = alongX ? Vec3{-0.05f, 0.0f, 0.012f} : Vec3{0.012f, 0.0f, -0.05f};
                        trim({a.x - grow.x, y - 0.03f, a.z - grow.z}, {b.x + grow.x, y + 0.03f, b.z + grow.z}, rgb(0x6E3A22), Material::kWood);
                    }
                }
            } else if (o.bottom > 0.0f) {
                frame(o.from - 0.15f, o.to + 0.15f, bottom + o.bottom - 0.08f, bottom + o.bottom, 0.22f);
                // A window: glass behind a cross of thin wood. Wide ones have more upright bars.
                const int parts = std::max(2, static_cast<int>((o.to - o.from) / 0.85f + 0.5f));
                for (int i = 1; i < parts; ++i) {
                    const float mid = o.from + (o.to - o.from) * static_cast<float>(i) / static_cast<float>(parts);
                    frame(mid - 0.025f, mid + 0.025f, bottom + o.bottom, bottom + o.top, 0.045f);
                }
                const float bar = bottom + o.bottom + (o.top - o.bottom) * 0.62f;
                frame(o.from, o.to, bar - 0.025f, bar + 0.025f, 0.045f);
                pane(alongX, across, o.from, o.to, bottom + o.bottom, bottom + o.top);
                // Curtains hang inside, a little to each side.
                const float in = across > 0.0f ? -0.19f : 0.19f;
                const Color cloths[] = {rgb(0xB9A88C), rgb(0x8C5A50), rgb(0x6C7E8C), rgb(0xC8C2B4)};
                const Color cloth = cloths[static_cast<std::size_t>(std::fabs(o.from * 3.7f + bottom + across)) % 4];
                const float wide = (o.to - o.from) * 0.20f;
                for (int side = 0; side < 2; ++side) {
                    for (int fold = 0; fold < 3; ++fold) {
                        const float a = (side == 0 ? o.from - 0.06f : o.to + 0.06f - wide) + wide * static_cast<float>(fold) / 3.0f;
                        const float b = a + wide / 3.0f;
                        const float deep = fold == 1 ? 0.035f : 0.015f;
                        const Color shade = fold == 1 ? cloth : mix(cloth, rgb(0x30281E), 0.22f);
                        if (alongX) {
                            trim({a, bottom + o.bottom - 0.12f, across + in - deep}, {b, bottom + o.top + 0.06f, across + in + deep}, shade, Material::kCloth);
                        } else {
                            trim({across + in - deep, bottom + o.bottom - 0.12f, a}, {across + in + deep, bottom + o.top + 0.06f, b}, shade, Material::kCloth);
                        }
                    }
                }
            }
        }
        piece(at, to, bottom, top);
    }

private:
    Vec3 turned(Vec3 p) const {
        switch (turns_) {
            case 1: p = {p.z, p.y, -p.x}; break;
            case 2: p = {-p.x, p.y, -p.z}; break;
            case 3: p = {-p.z, p.y, p.x}; break;
            default: break;
        }
        return p * scale_ + origin_;
    }

    WorldMap& world_;
    Vec3 origin_;
    int turns_;
    float scale_;
};

float WorldMap::random() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ & 0xFFFFFFu) / 16777216.0f;
}

float WorldMap::roadDistance(float x, float z) const {
    if (kind_ == Kind::kWaiting) {
        // One runway along x.
        return std::max(std::fabs(z - 24.0f) - 3.2f, std::fabs(x) - 52.0f);
    }
    float nearest = std::numeric_limits<float>::max();
    for (const MapPlan::Road& road : plan_.roads) {
        const float dx = road.x1 - road.x0;
        const float dz = road.z1 - road.z0;
        const float t = std::clamp(((x - road.x0) * dx + (z - road.z0) * dz) / (dx * dx + dz * dz),
                                   0.0f, 1.0f);
        nearest = std::min(nearest, std::hypot(x - road.x0 - dx * t, z - road.z0 - dz * t));
    }
    // A little waviness, so roads do not look drawn with a ruler.
    return nearest + (noise(x / 23.0f, z / 23.0f, 21) - 0.5f) * 3.0f;
}

float WorldMap::riverDistance(float x, float z) const {
    float nearest = 1.0e6f;
    for (std::size_t i = 0; i + 1 < flow_.size(); ++i) {
        const MapPlan::Point& a = flow_[i];
        const MapPlan::Point& b = flow_[i + 1];
        const float dx = b.x - a.x;
        const float dz = b.z - a.z;
        const float t = std::clamp(((x - a.x) * dx + (z - a.z) * dz) / std::max(1.0f, dx * dx + dz * dz), 0.0f, 1.0f);
        nearest = std::min(nearest, std::hypot(x - a.x - dx * t, z - a.z - dz * t));
    }
    return nearest;
}

bool WorldMap::nearRiver(float x, float z, float room) const {
    return !flow_.empty() && riverDistance(x, z) < plan_.riverWidth * 0.5f + 13.0f + room;
}

bool WorldMap::bridgeAt(float x, float z, float* height) const {
    if (kind_ != Kind::kIsland) {
        return false;
    }
    for (const MapPlan::Bridge& b : plan_.bridges) {
        if (std::fabs(x - b.x) < b.half && std::fabs(z - b.z) < kBridgeWide - 0.4f) {
            *height = kBridgeHigh;
            return true;
        }
    }
    return false;
}

float WorldMap::shapeAt(float x, float z) const {
    const float r = std::hypot(x, z);
    const float angle = std::atan2(z, x);
    if (kind_ == Kind::kWaiting) {
        const float inland = 80.0f + 5.0f * std::sin(angle * 3.0f + 0.6f) + 3.0f * std::sin(angle * 7.0f) - r;
        return inland < 0.0f ? std::max(inland * 0.16f, -12.0f)
                             : 2.9f * smoothStep(0.0f, 20.0f, inland);
    }
    const float coast = plan_.coast[0] + plan_.coast[1] * std::sin(angle * 3.0f + 1.0f) +
                        plan_.coast[2] * std::sin(angle * 5.0f - 0.7f) + plan_.coast[3] * std::sin(angle * 11.0f);
    const float inland = coast - r;
    if (inland < 0.0f) {
        return std::max(inland * 0.16f, -12.0f);
    }
    float height = 1.9f * smoothStep(0.0f, 26.0f, inland);
    // Every map looks at another part of the same endless hills.
    const auto moved = static_cast<float>(plan_.seed == MapPlan().seed ? 0u : plan_.seed % 977u) * 61.0f;
    const float hill = std::max(0.0f, hills(x + moved, z - moved) - plan_.hillFrom) / (1.0f - plan_.hillFrom);
    height += smoothStep(20.0f, 130.0f, inland) * (plan_.hillBase + plan_.hillMost * hill * hill);
    for (const MapPlan::Lake& lake : plan_.lakes) {
        const float away = std::hypot(x - lake.x, (z - lake.z) * lake.stretch);
        height += (lake.depth - height) * (1.0f - smoothStep(lake.inner, lake.outer, away));
    }
    // Flat ground under every place, with a gentle slope around it.
    for (const Place& place : places_) {
        const float d = std::hypot(x - place.x, z - place.z);
        // The shore of a lake is a wide, gentle slope.
        const float outer = place.height < 0.0f ? place.radius + 44.0f : place.radius + std::max(place.radius * 0.9f, place.height * 1.9f);
        height += (place.height - height) * (1.0f - smoothStep(place.radius, outer, d)) *
                  smoothStep(4.0f, 45.0f, inland);  // the beach stays a beach
    }
    if (!flow_.empty()) {
        const float half = plan_.riverWidth * 0.5f;
        const float d = riverDistance(x, z);
        // A valley first, then the bed of the river in it. The banks are gentle enough to walk out.
        float valley = 2.4f + std::max(0.0f, d - half - 4.0f) * 0.85f;
        for (const Place& place : places_) {
            // Places stay as flat as they are.
            const float keep = 1.0f - smoothStep(place.radius + 2.0f, place.radius + 20.0f, std::hypot(x - place.x, z - place.z));
            valley += std::max(0.0f, height - valley) * keep;
        }
        height = std::min(height, valley);
        const float bed = -3.6f + 0.5f * noise(x / 17.0f, z / 17.0f, 71);
        height += std::min(0.0f, bed - height) * (1.0f - smoothStep(half - 9.0f, half + 7.0f, d));
        for (const MapPlan::Bridge& b : plan_.bridges) {
            // Both ends of a bridge stand on a flat place of the same height.
            const float dx = std::fabs(x - b.x) - b.half;
            const float dz = std::fabs(z - b.z);
            const float along = dx < 0.0f ? smoothStep(-15.0f, -4.0f, dx) : 1.0f - smoothStep(9.0f, 40.0f, dx);
            height += (kBridgeHigh - 0.02f - height) * along * (1.0f - smoothStep(8.0f, 26.0f, dz));
        }
    }
    return height;
}

float WorldMap::cornerHeight(int column, int row) const {
    column = std::clamp(column, 0, cells_);
    row = std::clamp(row, 0, cells_);
    return heights_[static_cast<std::size_t>(row * (cells_ + 1) + column)];
}

float WorldMap::groundAt(float x, float z) const {
    const float gx = std::clamp((x + halfSize()) / kCell, 0.0f, static_cast<float>(cells_) - 0.001f);
    const float gz = std::clamp((z + halfSize()) / kCell, 0.0f, static_cast<float>(cells_) - 0.001f);
    const int column = static_cast<int>(gx);
    const int row = static_cast<int>(gz);
    const float u = gx - static_cast<float>(column);
    const float v = gz - static_cast<float>(row);
    // Every cell is two triangles, cut from the north-west to the south-east corner.
    const float nw = cornerHeight(column, row);
    const float se = cornerHeight(column + 1, row + 1);
    if (u > v) {
        const float ne = cornerHeight(column + 1, row);
        return nw + (ne - nw) * u + (se - ne) * v;
    }
    const float sw = cornerHeight(column, row + 1);
    return nw + (se - sw) * u + (sw - nw) * v;
}

Vec3 WorldMap::groundNormalAt(float x, float z) const {
    constexpr float kStep = 0.8f;
    return normalize({groundAt(x - kStep, z) - groundAt(x + kStep, z), 2.0f * kStep,
                      groundAt(x, z - kStep) - groundAt(x, z + kStep)});
}

Vec3 WorldMap::smoothNormalAt(float x, float z) const {
    constexpr float kStep = 3.2f;
    return normalize({groundAt(x - kStep, z) - groundAt(x + kStep, z), 2.0f * kStep,
                      groundAt(x, z - kStep) - groundAt(x, z + kStep)});
}

bool WorldMap::grassGrowsAt(float x, float z) const {
    if (!plan_.grassGrows || groundAt(x, z) < 1.75f || roadDistance(x, z) < 3.9f || groundNormalAt(x, z).y < 0.81f) {
        return false;
    }
    return std::none_of(places_.begin(), places_.end(), [&](const Place& place) {
        return std::hypot(x - place.x, z - place.z) < place.radius * 0.47f;
    });
}

Vec3 WorldMap::petalsAt(float x, float z) const {
    if (petals_.empty()) {
        return {};
    }
    const float gx = std::clamp((x + halfSize()) * 0.5f - 0.5f, 0.0f, static_cast<float>(petalCells()) - 1.001f);
    const float gz = std::clamp((z + halfSize()) * 0.5f - 0.5f, 0.0f, static_cast<float>(petalCells()) - 1.001f);
    const int column = static_cast<int>(gx);
    const int row = static_cast<int>(gz);
    const float u = gx - static_cast<float>(column);
    const float v = gz - static_cast<float>(row);
    const auto at = [&](int c, int r, int kind) {
        return static_cast<float>(petals_[static_cast<std::size_t>(((row + r) * petalCells() + column + c) * 2 + kind)]) / 255.0f;
    };
    const auto mixed = [&](int kind) {
        const float a = at(0, 0, kind) + (at(1, 0, kind) - at(0, 0, kind)) * u;
        const float b = at(0, 1, kind) + (at(1, 1, kind) - at(0, 1, kind)) * u;
        return a + (b - a) * v;
    };
    return {mixed(0), mixed(1), 0.0f};
}

Color WorldMap::groundColor(float x, float z) const {
    const float height = groundAt(x, z);
    const Vec3 petals = petalsAt(x, z);
    // Petals lie in patches, not everywhere the same.
    const auto strewn = [&](Color color) {
        const float patch = 0.35f + 0.65f * noise(x / 1.7f, z / 1.7f, 51);
        color = mix(color, rgb(0xA48CEC), petals.x * patch * 0.92f);
        return mix(color, rgb(0xFFB4D2), petals.y * patch * 0.92f);
    };
    const float speck = hash(static_cast<int>(std::floor(x * 0.5f)),
                             static_cast<int>(std::floor(z * 0.5f)), 9);
    if (height < -0.1f) {
        return mix(kSeabed, rgb(0x5C8F9E), std::min(1.0f, -height * 0.12f));
    }
    if (height < 1.5f) {
        return mix(plan_.sand, plan_.sandLight, speck * 0.4f);
    }
    if (roadDistance(x, z) < 3.4f) {
        return strewn(mix(plan_.road, plan_.roadLight, speck * 0.5f));
    }
    if (groundNormalAt(x, z).y < 0.80f) {
        return mix(plan_.rock, plan_.rockLight, speck * 0.5f);
    }
    for (const Place& place : places_) {
        const float d = std::hypot(x - place.x, z - place.z);
        if (d < place.radius * 0.45f && place.height > 0.0f) {
            return mix(rgb(0x9A9282), rgb(0xACA494), speck);
        }
    }
    return strewn(mix(plan_.grass, plan_.grassLight, noise(x / 30.0f, z / 30.0f, 14) * 0.6f + speck * 0.35f));
}

void WorldMap::forBuckets(float x, float z, float radius,
                          const std::function<void(const Bucket&)>& visit) const {
    const auto index = [this](float at) {
        return std::clamp(static_cast<int>((at + halfSize()) / kBucketSize), 0, buckets() - 1);
    };
    for (int row = index(z - radius); row <= index(z + radius); ++row) {
        for (int column = index(x - radius); column <= index(x + radius); ++column) {
            visit(buckets_[static_cast<std::size_t>(row * buckets() + column)]);
        }
    }
}

void WorldMap::addBlock(Vec3 low, Vec3 high, Color color) {
    const auto id = static_cast<uint32_t>(blocks_.size());
    blocks_.push_back({low, high, color, material_});
    const auto index = [this](float at) {
        return std::clamp(static_cast<int>((at + halfSize()) / kBucketSize), 0, buckets() - 1);
    };
    for (int row = index(low.z); row <= index(high.z); ++row) {
        for (int column = index(low.x); column <= index(high.x); ++column) {
            buckets_[static_cast<std::size_t>(row * buckets() + column)].blocks.push_back(id);
        }
    }
}

void WorldMap::addPane(const Block& pane) {
    const auto id = static_cast<uint32_t>(panes_.size());
    panes_.push_back(pane);
    const auto index = [this](float at) { return std::clamp(static_cast<int>((at + halfSize()) / kBucketSize), 0, buckets() - 1); };
    for (int row = index(pane.low.z); row <= index(pane.high.z); ++row) {
        for (int column = index(pane.low.x); column <= index(pane.high.x); ++column) {
            buckets_[static_cast<std::size_t>(row * buckets() + column)].panes.push_back(id);
        }
    }
}

void WorldMap::addDoor(Door door) {
    const auto id = static_cast<uint32_t>(doors_.size());
    doors_.push_back(door);
    doorStates_.push_back(DoorState::kOpen);  // until a match begins
    const auto index = [this](float at) { return std::clamp(static_cast<int>((at + halfSize()) / kBucketSize), 0, buckets() - 1); };
    for (int row = index(door.low.z); row <= index(door.high.z); ++row) {
        for (int column = index(door.low.x); column <= index(door.high.x); ++column) {
            buckets_[static_cast<std::size_t>(row * buckets() + column)].doors.push_back(id);
        }
    }
}

void WorldMap::doorsNear(Vec3 feet, float radius, std::vector<uint32_t>* found) const {
    found->clear();
    forBuckets(feet.x, feet.z, radius, [&](const Bucket& bucket) {
        for (const uint32_t id : bucket.doors) {
            const Door& d = doors_[id];
            const float dx = std::max({d.low.x - feet.x, 0.0f, feet.x - d.high.x});
            const float dz = std::max({d.low.z - feet.z, 0.0f, feet.z - d.high.z});
            if (std::hypot(dx, dz) < radius && feet.y > d.low.y - 1.2f && feet.y < d.high.y - 0.6f && std::find(found->begin(), found->end(), id) == found->end()) {
                found->push_back(id);
            }
        }
    });
}

void WorldMap::panesOnWay(Vec3 from, Vec3 way, float range, std::vector<PaneHit>* hits) const {
    hits->clear();
    constexpr float kStride = 6.0f;
    // Nobody sees glass break further away than this.
    range = std::min(range, 260.0f);
    for (float at = 0.0f; at < range; at += kStride) {
        const Vec3 middle = from + way * (at + kStride * 0.5f);
        forBuckets(middle.x, middle.z, kStride * 0.5f + 0.1f, [&](const Bucket& bucket) {
            for (const uint32_t id : bucket.panes) {
                const Block& pane = panes_[id];
                const bool alongX = pane.high.x - pane.low.x > pane.high.z - pane.low.z;
                const float speed = alongX ? way.z : way.x;
                if (std::fabs(speed) < 1e-5f) {
                    continue;
                }
                const float t = ((alongX ? pane.low.z + pane.high.z : pane.low.x + pane.high.x) * 0.5f - (alongX ? from.z : from.x)) / speed;
                const Vec3 p = from + way * t;
                if (t <= 0.0f || t > range || p.y < pane.low.y || p.y > pane.high.y || (alongX ? p.x < pane.low.x || p.x > pane.high.x : p.z < pane.low.z || p.z > pane.high.z)) {
                    continue;
                }
                if (std::none_of(hits->begin(), hits->end(), [id](const PaneHit& h) { return h.pane == id; })) {
                    hits->push_back({id, p});
                }
            }
        });
    }
}

void WorldMap::panesNear(Vec3 place, float radius, std::vector<PaneHit>* hits) const {
    hits->clear();
    forBuckets(place.x, place.z, radius, [&](const Bucket& bucket) {
        for (const uint32_t id : bucket.panes) {
            const Block& pane = panes_[id];
            const Vec3 near{std::clamp(place.x, pane.low.x, pane.high.x), std::clamp(place.y, pane.low.y, pane.high.y), std::clamp(place.z, pane.low.z, pane.high.z)};
            if (length(near - place) < radius && std::none_of(hits->begin(), hits->end(), [id](const PaneHit& h) { return h.pane == id; })) {
                hits->push_back({id, near});
            }
        }
    });
}

void WorldMap::addPillar(const Pillar& pillar) {
    const auto id = static_cast<uint32_t>(pillars_.size());
    pillars_.push_back(pillar);
    const auto index = [this](float at) {
        return std::clamp(static_cast<int>((at + halfSize()) / kBucketSize), 0, buckets() - 1);
    };
    for (int row = index(pillar.z - pillar.radius); row <= index(pillar.z + pillar.radius); ++row) {
        for (int column = index(pillar.x - pillar.radius); column <= index(pillar.x + pillar.radius);
             ++column) {
            buckets_[static_cast<std::size_t>(row * buckets() + column)].pillars.push_back(id);
        }
    }
}

namespace {

// Distance in x and z from a point to a block, 0 inside.
template <typename Box>
float flatDistance(const Box& block, float x, float z) {
    const float dx = std::max({block.low.x - x, 0.0f, x - block.high.x});
    const float dz = std::max({block.low.z - z, 0.0f, z - block.high.z});
    return std::hypot(dx, dz);
}

}  // namespace

float WorldMap::floorAt(float x, float z, float radius, float limit) const {
    float best = groundAt(x, z);
    forBuckets(x, z, radius, [&](const Bucket& bucket) {
        for (const uint32_t id : bucket.blocks) {
            const Block& block = blocks_[id];
            if (block.high.y > best && block.high.y <= limit &&
                flatDistance(block, x, z) < radius) {
                best = block.high.y;
            }
        }
        for (const uint32_t id : bucket.pillars) {
            const Pillar& pillar = pillars_[id];
            if (pillar.top > best && pillar.top <= limit &&
                std::hypot(x - pillar.x, z - pillar.z) < pillar.radius + radius * 0.5f) {
                best = pillar.top;
            }
        }
    });
    return best;
}

float WorldMap::ceilingAt(float x, float z, float radius, float from) const {
    float lowest = std::numeric_limits<float>::max();
    forBuckets(x, z, radius, [&](const Bucket& bucket) {
        for (const uint32_t id : bucket.blocks) {
            const Block& block = blocks_[id];
            if (block.low.y >= from && block.low.y < lowest && flatDistance(block, x, z) < radius) {
                lowest = block.low.y;
            }
        }
    });
    return lowest;
}

Vec3 WorldMap::pushOut(Vec3 feet, float radius, float height, float step) const {
    // A few rounds, because leaving one wall can lead into the next one in a corner.
    for (int round = 0; round < 3; ++round) {
        bool moved = false;
        forBuckets(feet.x, feet.z, radius, [&](const Bucket& bucket) {
            const auto leave = [&](const auto& block) {
                if (block.high.y <= feet.y + step || block.low.y >= feet.y + height) {
                    return;
                }
                const float nearX = std::clamp(feet.x, block.low.x, block.high.x);
                const float nearZ = std::clamp(feet.z, block.low.z, block.high.z);
                float dx = feet.x - nearX;
                float dz = feet.z - nearZ;
                const float distance = std::hypot(dx, dz);
                if (distance >= radius) {
                    return;
                }
                moved = true;
                if (distance > 1e-4f) {
                    feet.x = nearX + dx / distance * radius;
                    feet.z = nearZ + dz / distance * radius;
                    return;
                }
                // The middle is inside: leave through the nearest side.
                const float west = feet.x - block.low.x;
                const float east = block.high.x - feet.x;
                const float north = feet.z - block.low.z;
                const float south = block.high.z - feet.z;
                const float least = std::min({west, east, north, south});
                if (least == west) {
                    feet.x = block.low.x - radius;
                } else if (least == east) {
                    feet.x = block.high.x + radius;
                } else if (least == north) {
                    feet.z = block.low.z - radius;
                } else {
                    feet.z = block.high.z + radius;
                }
            };
            for (const uint32_t id : bucket.blocks) {
                leave(blocks_[id]);
            }
            for (const uint32_t id : bucket.doors) {
                if (doorStops(id)) {
                    leave(doors_[id]);
                }
            }
            for (const uint32_t id : bucket.pillars) {
                const Pillar& pillar = pillars_[id];
                if (pillar.top <= feet.y + step || pillar.bottom >= feet.y + height) {
                    continue;
                }
                const Vec3 away{feet.x - pillar.x, 0.0f, feet.z - pillar.z};
                const float reach = pillar.radius + radius;
                if (length(away) < reach) {
                    const Vec3 direction = normalize(away, {1.0f, 0.0f, 0.0f});
                    feet.x = pillar.x + direction.x * reach;
                    feet.z = pillar.z + direction.z * reach;
                    moved = true;
                }
            }
        });
        if (!moved) {
            break;
        }
    }
    return feet;
}

bool WorldMap::inTheWay(Vec3 feet, float radius, float height, float step) const {
    bool found = false;
    forBuckets(feet.x, feet.z, radius, [&](const Bucket& bucket) {
        for (const uint32_t id : bucket.blocks) {
            const Block& block = blocks_[id];
            found = found || (block.high.y > feet.y + step && block.low.y < feet.y + height && flatDistance(block, feet.x, feet.z) < radius);
        }
        for (const uint32_t id : bucket.doors) {
            const Door& door = doors_[id];
            found = found || (doorStops(id) && door.high.y > feet.y + step && door.low.y < feet.y + height && flatDistance(door, feet.x, feet.z) < radius);
        }
    });
    return found;
}

float WorldMap::clearPath(Vec3 from, Vec3 to, float radius) const {
    constexpr float kStep = 0.12f;
    const int steps = std::max(1, static_cast<int>(length(to - from) / kStep));
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const Vec3 p = mix(from, to, t);
        bool blocked = p.y - radius < groundAt(p.x, p.z);
        forBuckets(p.x, p.z, radius, [&](const Bucket& bucket) {
            for (const uint32_t id : bucket.blocks) {
                const Block& block = blocks_[id];
                blocked = blocked || (p.y + radius > block.low.y && p.y - radius < block.high.y &&
                                      flatDistance(block, p.x, p.z) < radius);
            }
            for (const uint32_t id : bucket.doors) {
                const Door& door = doors_[id];
                blocked = blocked || (doorStops(id) && p.y + radius > door.low.y && p.y - radius < door.high.y && flatDistance(door, p.x, p.z) < radius);
            }
            for (const uint32_t id : bucket.pillars) {
                const Pillar& pillar = pillars_[id];
                blocked = blocked || (p.y > pillar.bottom && p.y < pillar.top &&
                                      std::hypot(p.x - pillar.x, p.z - pillar.z) <
                                          pillar.radius + radius);
            }
        });
        if (blocked) {
            return static_cast<float>(i - 1) / static_cast<float>(steps);
        }
    }
    return 1.0f;
}

RayHit WorldMap::cast(Vec3 from, Vec3 direction, float range) const {
    RayHit best;
    best.distance = range;
    const auto blockTest = [&](const auto& block, int door) {
        float enter = 0.0f;
        float leave = best.distance;
        Vec3 normal{};
        const float start[3] = {from.x, from.y, from.z};
        const float way[3] = {direction.x, direction.y, direction.z};
        const float low[3] = {block.low.x, block.low.y, block.low.z};
        const float high[3] = {block.high.x, block.high.y, block.high.z};
        for (int axis = 0; axis < 3; ++axis) {
            if (std::fabs(way[axis]) < 1e-7f) {
                if (start[axis] < low[axis] || start[axis] > high[axis]) {
                    return;
                }
                continue;
            }
            float a = (low[axis] - start[axis]) / way[axis];
            float b = (high[axis] - start[axis]) / way[axis];
            const float side = a > b ? 1.0f : -1.0f;
            if (a > b) {
                std::swap(a, b);
            }
            if (a > enter) {
                enter = a;
                normal = {axis == 0 ? side : 0.0f, axis == 1 ? side : 0.0f, axis == 2 ? side : 0.0f};
            }
            leave = std::min(leave, b);
            if (enter > leave) {
                return;
            }
        }
        if (enter > 0.0f && enter < best.distance) {
            best = {enter, normal, true, false, door};
        }
    };
    const auto pillarTest = [&](const Pillar& pillar) {
        const float ox = from.x - pillar.x;
        const float oz = from.z - pillar.z;
        const float a = direction.x * direction.x + direction.z * direction.z;
        const float b = ox * direction.x + oz * direction.z;
        const float c = ox * ox + oz * oz - pillar.radius * pillar.radius;
        const float inside = b * b - a * c;
        if (a > 1e-8f && inside > 0.0f) {
            const float t = (-b - std::sqrt(inside)) / a;
            const float y = from.y + direction.y * t;
            if (t > 0.0f && t < best.distance && y > pillar.bottom && y < pillar.top) {
                best = {t, normalize({ox + direction.x * t, 0.0f, oz + direction.z * t}), true, false, -1};
            }
        }
        // The flat top.
        if (direction.y < -1e-6f) {
            const float t = (pillar.top - from.y) / direction.y;
            if (t > 0.0f && t < best.distance &&
                std::hypot(ox + direction.x * t, oz + direction.z * t) < pillar.radius) {
                best = {t, {0.0f, 1.0f, 0.0f}, true, false, -1};
            }
        }
    };
    // Walk through the map in steps shorter than a bucket. Ground is checked more finely.
    constexpr float kStride = 6.0f;
    for (float at = 0.0f; at < best.distance; at += kStride) {
        const Vec3 middle = from + direction * (at + kStride * 0.5f);
        forBuckets(middle.x, middle.z, kStride * 0.5f + 0.1f, [&](const Bucket& bucket) {
            for (const uint32_t id : bucket.blocks) {
                blockTest(blocks_[id], -1);
            }
            for (const uint32_t id : bucket.doors) {
                if (doorStops(id)) {
                    blockTest(doors_[id], static_cast<int>(id));
                }
            }
            for (const uint32_t id : bucket.pillars) {
                pillarTest(pillars_[id]);
            }
        });
    }
    const auto over = [&](float t) {
        const Vec3 p = from + direction * t;
        return p.y - groundAt(p.x, p.z);
    };
    constexpr float kFine = 0.75f;
    for (float t = kFine; t < best.distance + kFine; t += kFine) {
        const float end = std::min(t, best.distance);
        if (over(end) >= 0.0f) {
            continue;
        }
        float low = std::max(0.0f, t - kFine);
        float high = end;
        for (int i = 0; i < 12; ++i) {
            const float half = (low + high) * 0.5f;
            (over(half) < 0.0f ? high : low) = half;
        }
        const Vec3 p = from + direction * high;
        best = {high, groundNormalAt(p.x, p.z), true, true, -1};
        break;
    }
    return best;
}

bool WorldMap::isLevel(float x, float z, float halfX, float halfZ) const {
    const float ground = groundAt(x, z);
    for (int i = 0; i < 4; ++i) {
        const float at = groundAt(x + (i % 2 == 0 ? -halfX : halfX), z + (i < 2 ? -halfZ : halfZ));
        if (at > ground + 0.35f || at < ground - 1.6f) {
            return false;
        }
    }
    return true;
}

bool WorldMap::isFree(float x, float z, float halfX, float halfZ, float margin) const {
    return std::none_of(footprints_.begin(), footprints_.end(), [&](const Footprint& f) {
        return std::fabs(x - f.x) < halfX + f.halfX + margin &&
               std::fabs(z - f.z) < halfZ + f.halfZ + margin;
    });
}

void WorldMap::reserve(float x, float z, float halfX, float halfZ) {
    footprints_.push_back({x, z, halfX, halfZ});
}

void WorldMap::house(float x, float z, float width, float depth, int storeys, int quarterTurns) {
    using Opening = BuildingPlan::Opening;
    constexpr float kStorey = kStoreyHeight;
    constexpr float kSlab = 0.2f;
    constexpr int kSteps = 12;
    constexpr float kTread = 0.30f;
    // The colors of Phnom Penh: sun yellow, cream, sky, mint, coral, lilac. Each has a roof that fits.
    struct Paint {
        Color wall, roof;
    };
    const Paint paints[] = {{rgb(0xF5C242), rgb(0xB4482E)}, {rgb(0xF4E8CC), rgb(0xC05A34)}, {rgb(0x74BCE0), rgb(0x2E5A84)}, {rgb(0x86D6A8), rgb(0x2F6E5E)},
                            {rgb(0xF28E72), rgb(0x8E3A3C)}, {rgb(0xB9A0E4), rgb(0x54488C)}, {rgb(0xF6D9A8), rgb(0x2F6E7E)}, {rgb(0xE8ECEE), rgb(0x3A5C9A)}};
    const Paint& paint = paints[static_cast<int>(random() * 7.999f)];
    const Color wall = paint.wall;
    const Color roof = paint.roof;
    const Color wood = rgb(0xB98A5E);
    const Color stone = rgb(0xA8A6A0);

    const float hx = width * 0.5f * kWide;
    const float hz = depth * 0.5f * kDeep;
    // The floor lies above the highest ground below the house, so grass never comes through it.
    float ground = groundAt(x, z);
    const bool turned = (quarterTurns & 1) != 0;
    for (int row = -2; row <= 2; ++row) {
        for (int column = -2; column <= 2; ++column) {
            ground = std::max(ground, groundAt(x + static_cast<float>(column) * 0.5f * (turned ? hz : hx) * kBig, z + static_cast<float>(row) * 0.5f * (turned ? hx : hz) * kBig));
        }
    }
    const BuildingPlan plan(*this, {x, ground + 0.20f, z}, quarterTurns, kBig);
    material_ = Material::kStone;
    plan.block({-hx - 0.15f, -2.6f, -hz - 0.15f}, {hx + 0.15f, 0.0f, hz + 0.15f}, stone);
    plan.block({-0.9f + hx * 0.35f, -2.6f, hz}, {0.9f + hx * 0.35f, -0.02f, hz + 1.3f}, stone);
    // More steps for doors above lower ground. On flat ground they are below the grass.
    for (int i = 1; i <= 12; ++i) {
        const float down = 0.15f * static_cast<float>(i);
        plan.block({-0.9f + hx * 0.35f, -2.6f, hz}, {0.9f + hx * 0.35f, -0.02f - down, hz + 1.3f + 0.34f * static_cast<float>(i)}, stone);
    }

    // Stairs run along the back wall, on the same side on every floor.
    const float stairStart = -hx + 0.75f;
    const float stairBack = -hz + 0.11f;
    const float stairFront = stairBack + 1.25f;
    const float holeStart = stairStart + kTread * 1.1f;  // head space on the first steps
    const float holeEnd = stairStart + kTread * kSteps;
    const bool climbable = storeys > 1;

    for (int s = 0; s < storeys; ++s) {
        const float y = kStorey * static_cast<float>(s);
        const float top = y + kStorey - kSlab;
        material_ = Material::kPlaster;
        const float door = hx * 0.35f;
        const auto window = [](float middle, float half) { return Opening{middle - half, middle + half, 0.90f, 2.44f}; };
        const std::vector<Opening> front =
            s == 0 ? std::vector<Opening>{window(-hx * 0.66f, 0.85f), window(-hx * 0.18f, 0.85f),
                                          {door - 0.80f, door + 0.80f, 0.0f, 2.45f, 1 + static_cast<int>(static_cast<unsigned>(doors_.size()) / 2 % 3)}, window(hx * 0.78f, 0.60f)}
                   : std::vector<Opening>{window(-hx * 0.66f, 0.85f), window(-hx * 0.18f, 0.85f),
                                          window(hx * 0.28f, 0.85f), window(hx * 0.74f, 0.70f)};
        plan.wall(true, hz, -hx, hx, y, top, front, wall);
        // The stairs cover the left part of the back wall.
        plan.wall(true, -hz, -hx, hx, y, top, {window(hx * 0.26f, 0.90f), window(hx * 0.70f, 0.90f)}, wall);
        plan.wall(false, -hx, -hz, hz, y, top, {window(hz * 0.06f, 0.90f), window(hz * 0.58f, 0.90f)}, wall);
        plan.wall(false, hx, -hz, hz, y, top, {window(-hz * 0.60f, 0.90f), window(hz * 0.10f, 0.90f), window(hz * 0.62f, 0.70f)}, wall);
        // A wall with a wide doorway makes two rooms.
        const Color inside = mix(wall, rgb(0xFFFFFF), 0.30f);
        plan.wall(false, -hx * 0.02f, -hz + 1.75f, hz - 0.11f, y, top, {{hz * 0.05f - 0.85f, hz * 0.05f + 0.85f, 0.0f, 2.45f}},
                  inside);

        // The right side is divided once more: a hall behind the front door and a room at the back.
        plan.wall(true, -hz * 0.22f, -hx * 0.02f + 0.11f, hx - 0.11f, y, top, {{hx * 0.52f - 0.85f, hx * 0.52f + 0.85f, 0.0f, 2.45f, s == 0 ? 3 : 0}}, inside);

        // The slab above, open over the stairs.
        const bool last = s == storeys - 1;
        const float over = last ? 0.35f : 0.0f;
        const float slabTop = top + kSlab;
        const Color slab = last ? roof : wood;
        material_ = last ? Material::kPlaster : Material::kWood;
        if (climbable) {
            plan.block({-hx - over, top, stairFront}, {hx + over, slabTop, hz + over}, slab);
            plan.block({-hx - over, top, -hz - over}, {holeStart, slabTop, stairFront}, slab);
            plan.block({holeEnd, top, -hz - over}, {hx + over, slabTop, stairFront}, slab);
            plan.block({holeStart, top, -hz - over}, {holeEnd, slabTop, stairBack}, slab);
            material_ = Material::kWood;
            for (int i = 0; i < kSteps; ++i) {
                const float stepTop = y + kStorey * static_cast<float>(i + 1) / kSteps;
                const float at = stairStart + kTread * static_cast<float>(i);
                plan.block({at, stepTop - 0.24f, stairBack}, {at + kTread, stepTop, stairFront - 0.1f},
                           mix(wood, rgb(0x6E4A30), 0.35f));
            }
        } else {
            plan.block({-hx - over, top, -hz - over}, {hx + over, slabTop, hz + over}, slab);
        }
        // Free floor in the middle and next to the stairs.
        plan.loot({-hx * 0.42f, y, hz * 0.10f});
        plan.loot({hx * 0.36f, y, hz * 0.22f});
        plan.loot({-hx * 0.30f, y, hz * 0.55f});
        if (s % 2 == 0) {
            plan.loot({hx * 0.70f, y, -hz * 0.45f});
        }
        // Furniture along the walls, clear of doors and stairs.
        const float r = random();
        material_ = Material::kWood;
        if (r < 0.6f) {
            plan.block({hx - 1.15f, y, hz - 2.3f}, {hx - 0.2f, y + 0.55f, hz - 0.35f}, rgb(0x54708C));
            plan.block({hx - 1.15f, y + 0.55f, hz - 0.85f}, {hx - 0.2f, y + 0.70f, hz - 0.40f},
                       rgb(0xF7F7FF));
        } else {
            plan.block({hx - 0.60f, y, hz - 1.9f}, {hx - 0.15f, y + 1.9f, hz - 0.4f}, wood);
        }
        plan.block({-hx + 0.4f, y + 0.62f, hz - 1.25f}, {-hx + 1.7f, y + 0.74f, hz - 0.35f}, wood);
        plan.block({-hx + 0.9f, y, hz - 0.95f}, {-hx + 1.2f, y + 0.62f, hz - 0.65f}, wood);
    }
    const float roofTop = kStorey * static_cast<float>(storeys);
    material_ = Material::kPlaster;
    // Stone corners, a plinth and a molding under the roof give the walls some depth.
    const Color corner = mix(wall, rgb(0xFBF8F0), 0.72f);
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            const float cx = sx * hx;
            const float cz = sz * hz;
            plan.trim({cx - 0.19f, 0.0f, cz - 0.19f}, {cx + 0.19f, roofTop - kSlab, cz + 0.19f}, corner,
                      Material::kStone);
        }
        plan.trim({sx * hx - 0.15f, roofTop - kSlab - 0.22f, -hz}, {sx * hx + 0.15f, roofTop - kSlab, hz},
                  corner, Material::kPlaster);
    }
    for (const float sz : {-1.0f, 1.0f}) {
        plan.trim({-hx, roofTop - kSlab - 0.22f, sz * hz - 0.15f}, {hx, roofTop - kSlab, sz * hz + 0.15f},
                  corner, Material::kPlaster);
    }
    // A darker base against rain from the ground, and a line of stone between the floors.
    const Color base = mix(wall, rgb(0x5C5048), 0.50f);
    const float doorAt = hx * 0.35f;
    for (const float sx : {-1.0f, 1.0f}) {
        plan.trim({sx * hx - 0.145f, 0.0f, -hz}, {sx * hx + 0.145f, 0.42f, hz}, base, Material::kStone);
    }
    plan.trim({-hx, 0.0f, -hz - 0.145f}, {hx, 0.42f, -hz + 0.145f}, base, Material::kStone);
    plan.trim({-hx, 0.0f, hz - 0.145f}, {doorAt - 0.90f, 0.42f, hz + 0.145f}, base, Material::kStone);
    plan.trim({doorAt + 0.90f, 0.0f, hz - 0.145f}, {hx, 0.42f, hz + 0.145f}, base, Material::kStone);
    const Color iron = rgb(0x2E3034);
    const Color zinc = rgb(0x9AA0A4);
    for (int s = 1; s < storeys; ++s) {
        const float y = kStorey * static_cast<float>(s);
        for (const float side : {-1.0f, 1.0f}) {
            plan.trim({-hx - 0.17f, y - 0.20f, side * hz - 0.17f}, {hx + 0.17f, y - 0.04f, side * hz + 0.17f}, corner, Material::kStone);
            plan.trim({side * hx - 0.17f, y - 0.20f, -hz}, {side * hx + 0.17f, y - 0.04f, hz}, corner, Material::kStone);
        }
        // A small balcony with an iron rail in front of a window.
        const float middle = s % 2 == 1 ? -hx * 0.18f : -hx * 0.66f;
        const float a = middle - 1.10f;
        const float b = middle + 1.10f;
        const float out = hz + 0.72f;
        plan.trim({a, y - 0.12f, hz}, {b, y + 0.02f, out}, stone, Material::kStone);
        for (const float at : {a + 0.25f, b - 0.40f}) {
            plan.trim({at, y - 0.42f, hz}, {at + 0.15f, y - 0.12f, hz + 0.45f}, corner, Material::kStone);
        }
        plan.trim({a, y + 0.90f, out - 0.05f}, {b, y + 0.95f, out}, iron, Material::kMetal);
        for (const float at : {a, b - 0.04f}) {
            plan.trim({at, y + 0.90f, hz}, {at + 0.04f, y + 0.95f, out}, iron, Material::kMetal);
        }
        for (int i = 0; i <= 14; ++i) {
            const float at = a + 0.01f + (b - a - 0.04f) * static_cast<float>(i) / 14.0f;
            plan.trim({at, y + 0.02f, out - 0.035f}, {at + 0.02f, y + 0.90f, out - 0.015f}, iron, Material::kMetal);
        }
    }
    // A roof of tiles over the door.
    for (int i = 0; i < 4; ++i) {
        const float k = static_cast<float>(i);
        plan.trim({doorAt - 1.25f, 2.92f - 0.10f * k, hz + 0.26f * k}, {doorAt + 1.25f, 3.00f - 0.10f * k, hz + 0.26f * k + 0.34f}, i % 2 == 0 ? roof : mix(roof, rgb(0x201814), 0.16f), Material::kStone);
    }
    for (const float at : {doorAt - 1.10f, doorAt + 1.02f}) {
        plan.trim({at, 2.45f, hz}, {at + 0.08f, 2.54f, hz + 0.85f}, wood, Material::kWood);
        plan.trim({at, 2.05f, hz}, {at + 0.08f, 2.90f, hz + 0.10f}, wood, Material::kWood);
    }
    // Rain pipes, air conditioners with their fan, and a lamp beside the door.
    plan.trim({-hx + 0.24f, 0.10f, hz + 0.12f}, {-hx + 0.35f, roofTop, hz + 0.23f}, zinc, Material::kMetal);
    plan.trim({hx - 0.35f, 0.10f, -hz - 0.23f}, {hx - 0.24f, roofTop, -hz - 0.12f}, zinc, Material::kMetal);
    for (int s = 0; s < storeys; ++s) {
        const float y = kStorey * static_cast<float>(s) + 0.35f;
        const float at = s % 2 == 0 ? -hz * 0.28f : hz * 0.86f;
        plan.trim({-hx - 0.52f, y, at - 0.42f}, {-hx - 0.12f, y + 0.56f, at + 0.42f}, rgb(0xC9CAC6), Material::kMetal);
        plan.trim({-hx - 0.545f, y + 0.07f, at - 0.32f}, {-hx - 0.52f, y + 0.49f, at + 0.12f}, iron, Material::kMetal);
        plan.trim({-hx - 0.18f, y + 0.56f, at + 0.30f}, {-hx - 0.12f, y + 1.20f, at + 0.36f}, zinc, Material::kMetal);
    }
    plan.trim({doorAt + 1.02f, 1.78f, hz + 0.10f}, {doorAt + 1.16f, 2.00f, hz + 0.24f}, rgb(0xF0D8A0), Material::kFloor);
    if (climbable) {
        // A water tank on short legs, and an antenna.
        const float tx = -hx + 1.1f;
        const float tz = hz - 1.1f;
        material_ = Material::kMetal;
        plan.block({tx - 0.62f, roofTop, tz - 0.62f}, {tx + 0.62f, roofTop + 0.30f, tz + 0.62f}, iron);
        plan.block({tx - 0.55f, roofTop + 0.30f, tz - 0.55f}, {tx + 0.55f, roofTop + 1.45f, tz + 0.55f}, zinc);
        plan.trim({tx - 0.58f, roofTop + 0.62f, tz - 0.58f}, {tx + 0.58f, roofTop + 0.68f, tz + 0.58f}, mix(zinc, iron, 0.4f), Material::kMetal);
        plan.trim({tx - 0.58f, roofTop + 1.08f, tz - 0.58f}, {tx + 0.58f, roofTop + 1.14f, tz + 0.58f}, mix(zinc, iron, 0.4f), Material::kMetal);
        plan.trim({hx - 0.02f, roofTop, hz - 0.02f}, {hx + 0.03f, roofTop + 3.0f, hz + 0.03f}, iron, Material::kMetal);
        for (int i = 0; i < 4; ++i) {
            const float y = roofTop + 2.2f + 0.2f * static_cast<float>(i);
            plan.trim({hx - 0.42f + 0.06f * static_cast<float>(i), y, hz}, {hx + 0.42f - 0.06f * static_cast<float>(i), y + 0.02f, hz + 0.02f}, iron, Material::kMetal);
        }
        material_ = Material::kPlaster;
    }
    if (climbable) {
        plan.loot({hx * 0.45f, roofTop, hz * 0.35f});
        // Low wall around the roof.
        const Color edge = mix(roof, rgb(0xFFFFFF), 0.25f);
        const float a = hx + 0.35f;
        const float b = hz + 0.35f;
        plan.block({-a, roofTop, b - 0.2f}, {a, roofTop + 0.75f, b}, edge);
        plan.block({-a, roofTop, -b}, {a, roofTop + 0.75f, -b + 0.2f}, edge);
        plan.block({-a, roofTop, -b + 0.2f}, {-a + 0.2f, roofTop + 0.75f, b - 0.2f}, edge);
        plan.block({a - 0.2f, roofTop, -b + 0.2f}, {a, roofTop + 0.75f, b - 0.2f}, edge);
    } else {
        // Rows of tiles, each one a little further in, up to the ridge.
        constexpr int kRows = 13;
        const float in = (hz + 0.55f) / (static_cast<float>(kRows) + 0.6f);
        material_ = Material::kStone;
        for (int i = 0; i < kRows; ++i) {
            const float k = static_cast<float>(i);
            const float low = roofTop + 0.165f * k;
            const float ax = hx + 0.55f - in * k * 0.72f;
            const float az = hz + 0.55f - in * k;
            plan.block({-ax, i == 0 ? low - 0.04f : low - 0.01f, -az}, {ax, low + 0.165f, az}, i % 2 == 0 ? roof : mix(roof, rgb(0x201814), 0.13f));
        }
        const float ridge = roofTop + 0.165f * static_cast<float>(kRows);
        const float ax = hx + 0.55f - in * static_cast<float>(kRows - 1) * 0.72f;
        plan.trim({-ax, ridge - 0.02f, -0.14f}, {ax, ridge + 0.12f, 0.14f}, mix(roof, rgb(0x201814), 0.30f), Material::kStone);
        // Chimney of bricks.
        plan.block({hx * 0.42f, roofTop, -hz * 0.62f}, {hx * 0.42f + 0.62f, ridge + 0.35f, -hz * 0.62f + 0.62f}, rgb(0x8C5442));
        plan.trim({hx * 0.42f - 0.06f, ridge + 0.35f, -hz * 0.62f - 0.06f}, {hx * 0.42f + 0.68f, ridge + 0.47f, -hz * 0.62f + 0.68f}, stone, Material::kStone);
    }
    const bool sideways = (quarterTurns & 1) != 0;
    const float outX = (sideways ? hz : hx) * kBig;
    const float outZ = (sideways ? hx : hz) * kBig;
    buildings_.push_back({{x - outX, ground - 0.80f, z - outZ},
                          {x + outX, ground + 0.20f + roofTop * kBig, z + outZ}, wall, roof, kStoreyHeight * kBig});
    reserve(x, z, outX + 0.4f, outZ + 0.4f);
}

void WorldMap::warehouse(float x, float z, int quarterTurns) {
    constexpr float kWidth = 9.0f;
    constexpr float kDepth = 6.5f;
    constexpr float kHeight = 5.6f;
    const Color wall = random() < 0.5f ? rgb(0x5C94B4) : rgb(0xD07A50);
    const Color roof = rgb(0x44586C);
    const float ground = groundAt(x, z);
    const BuildingPlan plan(*this, {x, ground + 0.12f, z}, quarterTurns, kBig);
    material_ = Material::kPlaster;
    plan.block({-kWidth - 0.2f, -1.6f, -kDepth - 0.2f}, {kWidth + 0.2f, 0.0f, kDepth + 0.2f},
               rgb(0xA8A6A0));
    plan.wall(true, kDepth, -kWidth, kWidth, 0.0f, kHeight, {{-2.2f, 2.2f, 0.0f, 3.6f}}, wall);
    plan.wall(true, -kDepth, -kWidth, kWidth, 0.0f, kHeight, {{-2.2f, 2.2f, 0.0f, 3.6f}}, wall);
    plan.wall(false, -kWidth, -kDepth, kDepth, 0.0f, kHeight,
              {{-4.0f, -1.5f, 3.4f, 4.6f}, {1.5f, 4.0f, 3.4f, 4.6f}}, wall);
    plan.wall(false, kWidth, -kDepth, kDepth, 0.0f, kHeight,
              {{-0.7f, 0.7f, 0.0f, 2.35f}, {2.5f, 5.0f, 3.4f, 4.6f}}, wall);
    plan.block({-kWidth - 0.4f, kHeight, -kDepth - 0.4f}, {kWidth + 0.4f, kHeight + 0.3f, kDepth + 0.4f},
               roof);
    plan.block({-kWidth * 0.9f, kHeight + 0.3f, -1.4f}, {kWidth * 0.9f, kHeight + 0.9f, 1.4f},
               mix(roof, rgb(0xFFFFFF), 0.2f));
    const Color crate = rgb(0xC08A4E);
    material_ = Material::kWood;
    for (const Vec3 spot : {Vec3{-3.5f, 0.0f, 0.5f}, Vec3{0.0f, 0.0f, -1.0f}, Vec3{3.8f, 0.0f, -3.0f},
                            Vec3{6.4f, 0.0f, 0.0f}, Vec3{-5.6f, 0.0f, 2.2f}}) {
        plan.loot(spot);
    }
    plan.block({-7.8f, 0.0f, -5.6f}, {-6.0f, 1.4f, -3.8f}, crate);
    plan.block({-5.8f, 0.0f, -5.6f}, {-4.4f, 1.1f, -4.2f}, mix(crate, rgb(0xFFFFFF), 0.15f));
    plan.block({-7.6f, 1.4f, -5.4f}, {-6.4f, 2.5f, -4.2f}, mix(crate, rgb(0xFFFFFF), 0.15f));
    plan.block({5.2f, 0.0f, 3.2f}, {7.6f, 1.2f, 5.6f}, crate);
    plan.block({-7.8f, 0.0f, 3.0f}, {-7.2f, 2.2f, 5.8f}, rgb(0x566068));
    const bool sideways = (quarterTurns & 1) != 0;
    const float outX = (sideways ? kDepth : kWidth) * kBig;
    const float outZ = (sideways ? kWidth : kDepth) * kBig;
    buildings_.push_back({{x - outX, ground - 1.0f, z - outZ},
                          {x + outX, ground + 0.12f + (kHeight + 0.3f) * kBig, z + outZ}, wall, roof});
    reserve(x, z, outX + 0.5f, outZ + 0.5f);
}

void WorldMap::crateStack(float x, float z, int count) {
    if (!isFree(x, z, 1.4f, 1.4f, 0.4f)) {
        return;
    }
    const float ground = groundAt(x, z);
    const Color wood = rgb(0xC08A4E);
    material_ = Material::kWood;
    addBlock({x - 0.6f, ground - 0.4f, z - 0.6f}, {x + 0.6f, ground + 1.1f, z + 0.6f}, wood);
    if (count > 1) {
        addBlock({x + 0.65f, ground - 0.4f, z - 0.4f}, {x + 1.45f, ground + 0.75f, z + 0.4f},
                 mix(wood, rgb(0xFFFFFF), 0.18f));
    }
    if (count > 2) {
        addBlock({x - 0.45f, ground + 1.1f, z - 0.4f}, {x + 0.4f, ground + 1.9f, z + 0.45f},
                 mix(wood, rgb(0xFFFFFF), 0.18f));
    }
    reserve(x + 0.4f, z, 1.2f, 0.8f);
}

void WorldMap::buildTown(const Place& place, int houses, int mostStoreys) {
    int built = 0;
    for (int tries = 0; tries < 3000 && built < houses; ++tries) {
        const float angle = random() * 2.0f * kPi;
        const float r = place.radius * (0.22f + 0.80f * std::sqrt(random()));
        const float x = place.x + std::cos(angle) * r;
        const float z = place.z + std::sin(angle) * r;
        const float width = (11.6f + 3.0f * random()) * plan_.houseSize;
        const float depth = (9.6f + 2.2f * random()) * plan_.houseSize;
        const float outX = width * 0.5f * kWide * kBig;
        const float outZ = depth * 0.5f * kDeep * kBig;
        const float half = std::max(outX, outZ);
        if (roadDistance(x, z) < half + 1.5f || nearRiver(x, z, half) || !isFree(x, z, half, half, 2.6f)) {
            continue;
        }
        const float toX = place.x - x;
        const float toZ = place.z - z;
        const bool sideways = std::fabs(toZ) <= std::fabs(toX);
        if (!isLevel(x, z, sideways ? outZ : outX, sideways ? outX : outZ)) {
            continue;
        }
        // The tallest houses stand in the middle of town, and doors face the center.
        const int storeys = r < place.radius * 0.5f ? 1 + static_cast<int>(random() * static_cast<float>(mostStoreys))
                                                    : 1 + static_cast<int>(random() * 2.0f);
        const int turns = !sideways ? (toZ > 0.0f ? 0 : 2)
                                                          : (toX > 0.0f ? 1 : 3);
        house(x, z, width, depth, std::min(storeys, mostStoreys), turns);
        ++built;
    }
    for (int i = 0; i < houses; ++i) {
        const float angle = random() * 2.0f * kPi;
        const float r = place.radius * (0.2f + 0.7f * random());
        crateStack(place.x + std::cos(angle) * r, place.z + std::sin(angle) * r,
                   1 + static_cast<int>(random() * 3.0f));
    }
}

void WorldMap::buildHarbor(const Place& place) {
    warehouse(place.x + 6.0f, place.z - 20.0f, 0);
    warehouse(place.x + 24.0f, place.z + 6.0f, 1);
    // Containers in rows, some two high.
    const Color colors[] = {rgb(0xA44434), rgb(0x3C6A94), rgb(0xB8843A), rgb(0x4C7C68), rgb(0x6A6E78)};
    for (int row = 0; row < 3; ++row) {
        for (int i = 0; i < 4; ++i) {
            if (random() < 0.2f) {
                continue;
            }
            const float x = place.x - 24.0f + static_cast<float>(i) * 7.6f;
            const float z = place.z + 4.0f + static_cast<float>(row) * 6.2f;
            const float ground = groundAt(x, z);
            const int high = random() < 0.35f ? 2 : 1;
            material_ = Material::kMetal;
            for (int level = 0; level < high; ++level) {
                const float y = ground + 2.5f * static_cast<float>(level);
                addBlock({x - 3.0f, level == 0 ? y - 0.6f : y, z - 1.25f}, {x + 3.0f, y + 2.5f, z + 1.25f},
                         colors[static_cast<int>(random() * 5.0f)]);
            }
            reserve(x, z, 3.2f, 1.5f);
        }
    }
    // Pier: planks on posts that lead out over the sea, with a step from the beach.
    const Vec3 out = normalize({place.x, 0.0f, 0.0f});
    const float start = place.x + out.x * 22.0f;
    const Color wood = rgb(0xB98A5E);
    material_ = Material::kWood;
    for (int i = 0; i < 34; ++i) {
        const float x = start + out.x * static_cast<float>(i) * 2.4f;
        const float level = std::max(1.35f, groundAt(x, place.z) + 0.12f);
        addBlock({x - 1.2f, level - 0.22f, place.z - 1.7f}, {x + 1.2f, level, place.z + 1.7f},
                 i % 2 == 0 ? wood : mix(wood, rgb(0x6E4A30), 0.18f));
        if (i % 3 == 0) {
            for (const float side : {-1.85f, 1.85f}) {
                addBlock({x - 0.15f, -8.0f, place.z + side - 0.15f},
                         {x + 0.15f, level + 0.9f, place.z + side + 0.15f}, rgb(0x6E4A30));
            }
        }
        reserve(x, place.z, 1.3f, 2.2f);
    }
}

void WorldMap::buildTemple(const Place& place) {
    // Wide low steps, a colonnade and five towers. Every step can be walked up.
    const Color stone = rgb(0xA8A294);
    const Color dark = rgb(0x7C766C);
    const Color light = rgb(0xC4BCAC);
    const float ground = groundAt(place.x, place.z);
    const BuildingPlan plan(*this, {place.x, ground, place.z}, 0);
    constexpr float kRise = 0.36f;
    material_ = Material::kStone;
    float y = 0.0f;
    for (int terrace = 0; terrace < 2; ++terrace) {
        const float half = terrace == 0 ? 22.0f : 13.0f;
        const float top = y + kRise * 5.0f;
        plan.block({-half, y - (terrace == 0 ? 2.0f : 0.0f), -half * 0.8f}, {half, top, half * 0.8f},
                   terrace == 0 ? stone : light);
        // Stairs in the middle of the front and the back.
        for (int i = 0; i < 4; ++i) {
            const float stepTop = y + kRise * static_cast<float>(i + 1);
            const float reach = 0.42f * static_cast<float>(4 - i);
            for (const float side : {-1.0f, 1.0f}) {
                const float a = side * half * 0.8f;
                const float b = side * (half * 0.8f + reach);
                plan.block({-2.6f, y - 0.8f, std::min(a, b)}, {2.6f, stepTop, std::max(a, b)}, light);
            }
        }
        y = top;
        const int columns = terrace == 0 ? 8 : 5;
        for (int i = 0; i < columns; ++i) {
            const float x = (static_cast<float>(i) + 0.5f) / static_cast<float>(columns) * 2.0f - 1.0f;
            for (const float side : {-1.0f, 1.0f}) {
                const float px = x * (half - 1.4f);
                const float pz = side * (half * 0.8f - 1.4f);
                if (std::fabs(px) < 2.8f || (terrace == 0 && random() < 0.25f)) {
                    continue;  // the way up stays open, and some columns have fallen
                }
                const float height = random() < 0.3f ? 1.4f : 3.4f;
                plan.block({px - 0.40f, y, pz - 0.40f}, {px + 0.40f, y + height, pz + 0.40f}, dark);
                plan.block({px - 0.55f, y + height, pz - 0.55f}, {px + 0.55f, y + height + 0.3f, pz + 0.55f},
                           light);
            }
        }
    }
    const auto tower = [&](float x, float z, float base, float width, int levels, bool open) {
        float at = base;
        float half = width;
        if (open) {
            // A room with four doorways.
            const float edge = half - 0.11f;
            plan.wall(true, z + edge, x - half, x + half, at, at + 3.6f, {{x - 0.9f, x + 0.9f, 0.0f, 2.7f}}, stone);
            plan.wall(true, z - edge, x - half, x + half, at, at + 3.6f, {{x - 0.9f, x + 0.9f, 0.0f, 2.7f}}, stone);
            plan.wall(false, x + edge, z - half, z + half, at, at + 3.6f, {{z - 0.9f, z + 0.9f, 0.0f, 2.7f}}, stone);
            plan.wall(false, x - edge, z - half, z + half, at, at + 3.6f, {{z - 0.9f, z + 0.9f, 0.0f, 2.7f}}, stone);
            at += 3.6f;
        }
        for (int i = 0; i < levels; ++i) {
            const float height = 1.5f;
            plan.block({x - half, at, z - half}, {x + half, at + height * 0.78f, z + half},
                       i % 2 == 0 ? light : stone);
            plan.block({x - half * 0.86f, at + height * 0.78f, z - half * 0.86f},
                       {x + half * 0.86f, at + height, z + half * 0.86f}, dark);
            at += height;
            half *= 0.80f;
        }
        plan.block({x - half * 0.4f, at, z - half * 0.4f}, {x + half * 0.4f, at + 1.4f, z + half * 0.4f},
                   rgb(0xF0C14E));
    };
    tower(0.0f, 0.0f, y, 4.2f, 7, true);
    for (const Vec3 spot : {Vec3{0.8f, y, 0.8f}, Vec3{-1.2f, y, -0.6f}, Vec3{6.0f, y, 0.0f}, Vec3{-6.0f, y, 1.0f},
                            Vec3{16.5f, y - kRise * 5.0f, 4.0f}, Vec3{-16.5f, y - kRise * 5.0f, -4.0f}}) {
        plan.loot(spot);
    }
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            tower(sx * 10.2f, sz * 7.4f, y, 1.9f, 5, false);
        }
    }
    buildings_.push_back({{place.x - 13.0f, ground, place.z - 10.0f},
                          {place.x + 13.0f, ground + 5.0f, place.z + 10.0f}, stone, light});
    buildings_.push_back({{place.x - 3.4f, ground, place.z - 3.4f},
                          {place.x + 3.4f, ground + 17.0f, place.z + 3.4f}, stone, rgb(0xF0C14E)});
    reserve(place.x, place.z, 25.0f, 21.0f);
}

void WorldMap::buildCamp(const Place& place) {
    house(place.x - 15.0f, place.z - 9.0f, 11.8f, 9.6f, 1, 1);
    house(place.x + 14.0f, place.z + 10.0f, 12.4f, 9.8f, 2, 3);
    // Log seats around a fire place.
    material_ = Material::kWood;
    const float ground = groundAt(place.x, place.z);
    addBlock({place.x - 0.7f, ground - 0.2f, place.z - 0.7f}, {place.x + 0.7f, ground + 0.22f, place.z + 0.7f},
             rgb(0x74726C));
    for (int i = 0; i < 4; ++i) {
        const float a = static_cast<float>(i) * kPi * 0.5f;
        const float x = place.x + std::cos(a) * 2.6f;
        const float z = place.z + std::sin(a) * 2.6f;
        const bool flip = i % 2 == 0;
        addBlock({x - (flip ? 0.25f : 1.0f), ground - 0.2f, z - (flip ? 1.0f : 0.25f)},
                 {x + (flip ? 0.25f : 1.0f), ground + 0.45f, z + (flip ? 1.0f : 0.25f)}, rgb(0x8A5A3C));
    }
    reserve(place.x, place.z, 3.6f, 3.6f);
    crateStack(place.x - 4.0f, place.z + 12.0f, 3);
    crateStack(place.x + 7.0f, place.z - 11.0f, 2);
}

void WorldMap::buildFarm(const Place& place) {
    house(place.x - 17.0f, place.z - 13.0f, 13.4f, 10.4f, 2, 0);
    house(place.x + 22.0f, place.z + 17.0f, 11.8f, 9.6f, 1, 2);
    warehouse(place.x + 16.0f, place.z - 14.0f, 0);
    material_ = Material::kGround;
    // Fields: raised rows of crops, low enough to walk over.
    for (int i = 0; i < 9; ++i) {
        const float z = place.z + 4.0f + static_cast<float>(i) * 2.0f;
        const float ground = groundAt(place.x - 14.0f, z);
        addBlock({place.x - 26.0f, ground - 0.4f, z}, {place.x - 4.0f, ground + 0.22f, z + 1.0f},
                 i % 2 == 0 ? rgb(0xE3C04A) : rgb(0x7CC24E));
    }
    reserve(place.x - 15.0f, place.z + 13.0f, 12.0f, 10.0f);
    for (int i = 0; i < 6; ++i) {
        // Hay bales, good to hide behind.
        const float a = random() * 2.0f * kPi;
        const float x = place.x + std::cos(a) * 9.0f;
        const float z = place.z + std::sin(a) * 9.0f;
        if (isFree(x, z, 1.0f, 0.8f, 0.8f)) {
            const float ground = groundAt(x, z);
            addBlock({x - 0.9f, ground - 0.3f, z - 0.65f}, {x + 0.9f, ground + 1.2f, z + 0.65f},
                     rgb(0xE8C860));
            reserve(x, z, 1.0f, 0.8f);
        }
    }
}

void WorldMap::buildLighthouse(const Place& place) {
    const float ground = groundAt(place.x, place.z);
    decorations_.push_back({Decoration::Kind::kLighthouse, {place.x, ground, place.z}, 1.0f, 0.0f, 0});
    addPillar({place.x, place.z, 4.0f, ground - 2.0f, ground + 28.0f});
    reserve(place.x, place.z, 4.6f, 4.6f);
    house(place.x - 17.0f, place.z + 9.0f, 12.0f, 9.8f, 2, 1);
    house(place.x - 9.0f, place.z - 16.0f, 11.6f, 9.6f, 1, 0);
    crateStack(place.x - 6.5f, place.z + 1.0f, 3);
}

void WorldMap::buildSignalHill(const Place& place) {
    const float ground = groundAt(place.x, place.z);
    decorations_.push_back({Decoration::Kind::kMast, {place.x, ground, place.z}, 1.0f, 0.0f, 0});
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            addPillar({place.x + sx * 1.8f, place.z + sz * 1.8f, 0.22f, ground - 1.0f, ground + 6.0f});
        }
    }
    reserve(place.x, place.z, 2.6f, 2.6f);
    house(place.x + 10.8f, place.z + 4.0f, 11.6f, 9.6f, 1, 3);
    crateStack(place.x - 5.0f, place.z + 5.0f, 2);
}

void WorldMap::scatterHouses() {
    // Lonely houses between the places, on flat ground.
    int built = 0;
    for (int tries = 0; tries < 40000 && built < plan_.lonelyHouses; ++tries) {
        const float x = (random() * 2.0f - 1.0f) * 285.0f * scale();
        const float z = (random() * 2.0f - 1.0f) * 285.0f * scale();
        const bool nearPlace = std::any_of(places_.begin(), places_.end(), [&](const Place& place) {
            return std::hypot(x - place.x, z - place.z) < place.radius + 22.0f;
        });
        const bool nearHouse = std::any_of(buildings_.begin(), buildings_.end(), [&](const Building& b) {
            return std::hypot(x - (b.low.x + b.high.x) * 0.5f, z - (b.low.z + b.high.z) * 0.5f) < 40.0f;
        });
        const float ground = groundAt(x, z);
        if (nearPlace || nearHouse || ground < 2.5f || roadDistance(x, z) < 9.0f || nearRiver(x, z, 11.0f)) {
            continue;
        }
        float low = ground;
        float high = ground;
        for (int i = 0; i < 16; ++i) {
            const float angle = static_cast<float>(i) * kPi / 4.0f;
            const float r = i < 8 ? 9.5f : 14.0f;
            const float at = groundAt(x + std::cos(angle) * r, z + std::sin(angle) * r);
            low = std::min(low, at);
            high = std::max(high, at);
        }
        // The floor is a little above the middle, so the ground may not rise much around it.
        if (high - low > 1.7f || !isFree(x, z, 11.0f, 11.0f, 1.0f)) {
            continue;
        }
        house(x, z, (11.6f + 1.8f * random()) * plan_.houseSize, (9.6f + 1.4f * random()) * plan_.houseSize, 1 + static_cast<int>(random() * 2.0f),
              static_cast<int>(random() * 4.0f));
        crateStack(x + 14.5f, z + 3.0f, 1 + static_cast<int>(random() * 3.0f));
        ++built;
    }
}

float WorldMap::waterDepthAt(float x, float z) const {
    return std::max(0.0f, -groundAt(x, z));
}

// A long bridge of stone with rails, lamps and golden naga heads at its ends, like at the old temples.
void WorldMap::buildBridges() {
    const Color stone = rgb(0xB9B2A2);
    const Color pale = rgb(0xD8D0BC);
    const Color gold = rgb(0xE2B23C);
    for (const MapPlan::Bridge& b : plan_.bridges) {
        const float top = kBridgeHigh;
        const float x0 = b.x - b.half;
        const float x1 = b.x + b.half;
        material_ = Material::kStone;
        // In pieces, so only the near ones are drawn finely.
        const int pieces = std::max(1, static_cast<int>(b.half * 2.0f / 8.0f + 0.5f));
        const float size = (x1 - x0) / static_cast<float>(pieces);
        for (int i = 0; i < pieces; ++i) {
            const float a = x0 + size * static_cast<float>(i);
            addBlock({a, top - 0.55f, b.z - kBridgeWide}, {a + size, top, b.z + kBridgeWide}, stone);
            trims_.push_back({{a, top - 0.02f, b.z - 3.0f}, {a + size, top + 0.012f, b.z + 3.0f}, rgb(0x8E8676), Material::kStone});
            for (const float side : {-1.0f, 1.0f}) {
                const float edge = b.z + side * (kBridgeWide - 0.16f);
                // The rail is solid and low enough to shoot over.
                addBlock({a, top + 0.72f, edge - 0.13f}, {a + size, top + 0.95f, edge + 0.13f}, pale);
                addBlock({a, top, edge - 0.09f}, {a + size, top + 0.18f, edge + 0.09f}, stone);
                for (int k = 0; k < 4; ++k) {
                    const float at = a + size * (static_cast<float>(k) + 0.5f) / 4.0f;
                    trims_.push_back({{at - 0.12f, top + 0.18f, edge - 0.10f}, {at + 0.12f, top + 0.72f, edge + 0.10f}, pale, Material::kStone});
                }
            }
        }
        // Legs in the water, with a wide foot.
        for (float at = b.x - b.half + 14.0f; at < b.x + b.half - 13.0f; at += (b.half * 2.0f - 28.0f) / 3.0f - 0.01f) {
            const float ground = groundAt(at, b.z);
            addBlock({at - 0.75f, ground - 2.0f, b.z - kBridgeWide + 0.5f}, {at + 0.75f, top - 0.55f, b.z + kBridgeWide - 0.5f}, stone);
            trims_.push_back({{at - 1.15f, top - 1.05f, b.z - kBridgeWide}, {at + 1.15f, top - 0.55f, b.z + kBridgeWide}, pale, Material::kStone});
        }
        for (const float end : {-1.0f, 1.0f}) {
            for (const float side : {-1.0f, 1.0f}) {
                // The naga: a body that rises, a fan of heads, gold on the crown.
                const float x = b.x + end * (b.half + 0.1f);
                const float z = b.z + side * (kBridgeWide - 0.16f);
                addBlock({x - 0.42f, top - 1.5f, z - 0.42f}, {x + 0.42f, top + 1.10f, z + 0.42f}, stone);
                trims_.push_back({{x - 0.20f, top + 1.10f, z - 0.62f}, {x + 0.20f, top + 1.65f, z + 0.62f}, pale, Material::kStone});
                trims_.push_back({{x - 0.17f, top + 1.65f, z - 0.48f}, {x + 0.17f, top + 1.98f, z + 0.48f}, pale, Material::kStone});
                trims_.push_back({{x - 0.14f, top + 1.98f, z - 0.26f}, {x + 0.14f, top + 2.24f, z + 0.26f}, gold, Material::kMetal});
                trims_.push_back({{x - 0.07f, top + 2.24f, z - 0.08f}, {x + 0.07f, top + 2.55f, z + 0.08f}, gold, Material::kMetal});
            }
        }
        for (const float t : {-0.6f, 0.0f, 0.6f}) {
            for (const float side : {-1.0f, 1.0f}) {
                const float x = b.x + b.half * t;
                const float z = b.z + side * (kBridgeWide - 0.16f);
                trims_.push_back({{x - 0.05f, top + 0.95f, z - 0.05f}, {x + 0.05f, top + 3.1f, z + 0.05f}, rgb(0x2E3034), Material::kMetal});
                trims_.push_back({{x - 0.17f, top + 3.1f, z - 0.17f}, {x + 0.17f, top + 3.5f, z + 0.17f}, rgb(0xFFE2A0), Material::kFloor});
                trims_.push_back({{x - 0.22f, top + 3.5f, z - 0.22f}, {x + 0.22f, top + 3.58f, z + 0.22f}, gold, Material::kMetal});
            }
        }
        reserve(b.x, b.z, b.half + 7.0f, kBridgeWide + 1.2f);
    }
}

// Boats lie at both banks, their bow to the river's way.
void WorldMap::chooseBoats() {
    if (kind_ == Kind::kWaiting) {
        // One at the beach behind the runway, to try it.
        for (float r = 70.0f; r < 130.0f; r += 1.0f) {
            if (waterDepthAt(0.0f, r) > 1.0f) {
                boats_.push_back({{0.0f, 0.0f, r + 1.0f}, kPi * 0.5f});
                break;
            }
        }
        return;
    }
    float since = 0.0f;
    float side = 1.0f;
    const float apart = 46.0f * std::sqrt(scale());
    for (std::size_t i = 0; i + 1 < flow_.size(); ++i) {
        const MapPlan::Point& a = flow_[i];
        const MapPlan::Point& b = flow_[i + 1];
        const float length = std::max(0.1f, std::hypot(b.x - a.x, b.z - a.z));
        since += length;
        const float mx = (a.x + b.x) * 0.5f;
        const float mz = (a.z + b.z) * 0.5f;
        if (since < apart || std::hypot(mx, mz) > landRadius() - 40.0f) {
            continue;
        }
        const float nx = -(b.z - a.z) / length * side;
        const float nz = (b.x - a.x) / length * side;
        // From the middle to the bank, until it gets shallow.
        for (float off = plan_.riverWidth * 0.5f + 4.0f; off > 4.0f; off -= 0.5f) {
            const float x = mx + nx * off;
            const float z = mz + nz * off;
            const bool bridge = std::any_of(plan_.bridges.begin(), plan_.bridges.end(), [&](const MapPlan::Bridge& at) { return std::fabs(z - at.z) < 10.0f && std::fabs(x - at.x) < at.half; });
            if (!bridge && waterDepthAt(x, z) > 1.05f && waterDepthAt(x + (b.x - a.x) / length * 3.4f, z + (b.z - a.z) / length * 3.4f) > 0.8f &&
                waterDepthAt(x - (b.x - a.x) / length * 3.4f, z - (b.z - a.z) / length * 3.4f) > 0.8f) {
                boats_.push_back({{x, 0.0f, z}, std::atan2(b.x - a.x, -(b.z - a.z))});
                side = -side;
                since = 0.0f;
                break;
            }
        }
    }
}

void WorldMap::choosePlacesToPark() {
    if (kind_ == Kind::kWaiting) {
        // At the runway, to try them.
        for (const float x : {-14.0f, -5.0f, 5.0f}) {
            parking_.push_back({{x, groundAt(x, 24.0f), 24.0f}, -kPi * 0.5f});
            reserve(x, 24.0f, 2.6f, 2.6f);
        }
        return;
    }
    const auto tryPlace = [this](float x, float z, float turn, float apart) {
        const Vec3 normal = groundNormalAt(x, z);
        const bool crowded = std::any_of(parking_.begin(), parking_.end(), [&](const Stand& s) {
            return std::hypot(s.place.x - x, s.place.z - z) < apart;
        });
        if (crowded || groundAt(x, z) < 1.0f || normal.y < 0.97f || !isFree(x, z, 2.8f, 2.8f, 0.8f)) {
            return false;
        }
        // It looks to where the way is free.
        for (int i = 0; i < 4 && !isFree(x + std::sin(turn) * 7.0f, z - std::cos(turn) * 7.0f, 2.4f, 2.4f, 0.2f); ++i) {
            turn += kPi * 0.5f;
        }
        parking_.push_back({{x, groundAt(x, z), z}, turn});
        reserve(x, z, 2.9f, 2.9f);
        return true;
    };
    // Some near every place, so nobody has to walk far.
    for (const Place& place : places_) {
        int left = place.radius > 50.0f ? 5 : 2;
        for (int tries = 0; tries < 600 && left > 0; ++tries) {
            const float a = random() * 2.0f * kPi;
            const float r = place.radius * (0.5f + 0.8f * random());
            left -= tryPlace(place.x + std::cos(a) * r, place.z + std::sin(a) * r, random() * 2.0f * kPi, 14.0f) ? 1 : 0;
        }
    }
    // The others stand along the roads and point where the road goes.
    for (int tries = 0; tries < 6000 && parking_.size() < static_cast<std::size_t>(26.0f * scale()); ++tries) {
        const MapPlan::Road& road = plan_.roads[static_cast<std::size_t>(random() * static_cast<float>(plan_.roads.size()))];
        const float t = random();
        const float dx = road.x1 - road.x0;
        const float dz = road.z1 - road.z0;
        const float size = std::max(1.0f, std::hypot(dx, dz));
        const float side = 3.4f;
        tryPlace(road.x0 + dx * t - dz / size * side, road.z0 + dz * t + dx / size * side, std::atan2(dx, -dz), 55.0f);
    }
}

bool WorldMap::flowerTree(Decoration::Kind kind, float x, float z, float size) {
    const float ground = groundAt(x, z);
    // The crown needs more room than the trunk.
    if (!isFree(x, z, size * 0.26f, size * 0.26f, 0.0f) || ground < 1.6f || groundNormalAt(x, z).y < 0.80f || roadDistance(x, z) < 4.6f) {
        return false;
    }
    decorations_.push_back({kind, {x, ground - 0.15f, z}, size, random() * 2.0f * kPi, static_cast<int>(decorations_.size())});
    addPillar({x, z, size * 0.052f, ground - 0.5f, ground + size * 0.40f});
    reserve(x, z, 1.0f, 1.0f);
    return true;
}

void WorldMap::avenue(float x0, float z0, float x1, float z1, Decoration::Kind kind) {
    const float dx = x1 - x0;
    const float dz = z1 - z0;
    const float size = std::hypot(dx, dz);
    constexpr float kStep = 9.0f;
    for (float at = kStep * 0.5f; at < size; at += kStep) {
        for (const float side : {-1.0f, 1.0f}) {
            const float x = x0 + dx * at / size;
            const float z = z0 + dz * at / size;
            // As near to the road as its waves allow.
            for (float out = 5.6f; out < 9.0f; out += 0.5f) {
                if (flowerTree(kind, x - dz / size * side * out, z + dx / size * side * out, 9.6f + 2.2f * random())) {
                    break;
                }
            }
            // Tulips between the trunks.
            const float on = at + kStep * 0.5f;
            const auto color = static_cast<int>(at / kStep);
            for (int k = -2; k <= 2; ++k) {
                const float px = x0 + dx * (on + static_cast<float>(k) * 1.1f) / size - dz / size * side * 6.2f;
                const float pz = z0 + dz * (on + static_cast<float>(k) * 1.1f) / size + dx / size * side * 6.2f;
                if (grassGrowsAt(px, pz) && isFree(px, pz, 0.5f, 0.5f, 0.0f) && roadDistance(px, pz) > 4.3f) {
                    decorations_.push_back({Decoration::Kind::kTulips, {px, groundAt(px, pz), pz}, 1.2f, 0.0f, color % 8 + (k + 2) * 8});
                }
            }
        }
    }
}

void WorldMap::tulipField(float x, float z, int columns, int rows) {
    constexpr float kPatch = 1.15f;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const float px = x + (static_cast<float>(column) - static_cast<float>(columns - 1) * 0.5f) * kPatch;
            const float pz = z + (static_cast<float>(row) - static_cast<float>(rows - 1) * 0.5f) * (kPatch + 0.25f);
            if (!grassGrowsAt(px, pz) || !isFree(px, pz, 0.5f, 0.5f, 0.1f) || roadDistance(px, pz) < 4.4f) {
                continue;
            }
            // The seed tells the color: every second pair of rows changes it.
            decorations_.push_back({Decoration::Kind::kTulips, {px, groundAt(px, pz), pz}, 1.2f, 0.0f, row / 2 + (column * 7 + row * 13) * 8});
        }
    }
    reserve(x, z, static_cast<float>(columns) * kPatch * 0.5f, static_cast<float>(rows) * (kPatch + 0.25f) * 0.5f);
}

void WorldMap::plantLotus(float x, float z, float radius, int most) {
    int planted = 0;
    for (int tries = 0; tries < most * 30 && planted < most; ++tries) {
        const float a = random() * 2.0f * kPi;
        const float r = radius * std::sqrt(random());
        const float px = x + std::cos(a) * r;
        const float pz = z + std::sin(a) * r;
        const float depth = waterDepthAt(px, pz);
        // They grow in groups near the shore and leave open water in the middle.
        if (depth < 0.30f || noise(px / 9.0f, pz / 9.0f, 61) < 0.42f + 0.10f * std::max(0.0f, depth - 1.2f)) {
            continue;
        }
        decorations_.push_back({Decoration::Kind::kLotus, {px, 0.0f, pz}, 1.15f + 0.6f * random(), random() * 2.0f * kPi, planted++});
    }
}

void WorldMap::plantGardens() {
    using Kind = Decoration::Kind;
    for (const MapPlan::Avenue& a : plan_.avenues) {
        avenue(a.along.x0, a.along.z0, a.along.x1, a.along.z1, a.tree == MapPlan::Tree::kSakura ? Kind::kSakura : Kind::kJacaranda);
    }
    for (const MapPlan::Field& field : plan_.tulips) {
        tulipField(field.x, field.z, field.columns, field.rows);
    }
    // Trees around the lakes.
    const int lakes = static_cast<int>(plan_.rings.size());
    for (int i = 0; i < 13 * lakes; ++i) {
        const float a = (static_cast<float>(i) + 0.5f * random()) / static_cast<float>(13 * lakes) * 2.0f * kPi;
        const MapPlan::Point& middle = plan_.rings[static_cast<std::size_t>(i % lakes)];
        for (float r = 26.0f; r < 70.0f; r += 1.5f) {
            const float x = middle.x + std::cos(a) * r;
            const float z = middle.z + std::sin(a) * r;
            if (groundAt(x, z) > 2.0f) {
                flowerTree(i % 4 < 2 ? Kind::kSakura : Kind::kJacaranda, x, z, 8.0f + 2.5f * random());
                break;
            }
        }
    }
    for (const MapPlan::Lotus& lotus : plan_.lotus) {
        plantLotus(lotus.x, lotus.z, lotus.radius, lotus.most);
    }
}

void WorldMap::spreadPetals() {
    petals_.assign(static_cast<std::size_t>(petalCells() * petalCells() * 2), 0);
    for (const Decoration& d : decorations_) {
        const bool violet = d.kind == Decoration::Kind::kJacaranda;
        if (!violet && d.kind != Decoration::Kind::kSakura) {
            continue;
        }
        const float reach = d.size * 0.72f;
        const auto cell = [this](float at) { return std::clamp(static_cast<int>((at + halfSize()) * 0.5f), 0, petalCells() - 1); };
        for (int row = cell(d.place.z - reach); row <= cell(d.place.z + reach); ++row) {
            for (int column = cell(d.place.x - reach); column <= cell(d.place.x + reach); ++column) {
                const float x = (static_cast<float>(column) + 0.5f) * 2.0f - halfSize();
                const float z = (static_cast<float>(row) + 0.5f) * 2.0f - halfSize();
                const float amount = 1.0f - smoothStep(0.45f, 1.0f, std::hypot(x - d.place.x, z - d.place.z) / reach);
                uint8_t& value = petals_[static_cast<std::size_t>((row * petalCells() + column) * 2 + (violet ? 0 : 1))];
                value = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(value) + amount * 210.0f));
            }
        }
    }
}

void WorldMap::scatterNature() {
    using Kind = Decoration::Kind;
    const auto spot = [&](float margin, float& x, float& z) {
        const float reach = kind_ == WorldMap::Kind::kWaiting ? 82.0f : 345.0f * scale();
        x = (random() * 2.0f - 1.0f) * reach;
        z = (random() * 2.0f - 1.0f) * reach;
        return isFree(x, z, margin, margin, 0.6f);
    };
    float x = 0.0f;
    float z = 0.0f;
    int trees = 0;
    const bool small = kind_ == WorldMap::Kind::kWaiting;
    for (int tries = 0; tries < (small ? 700 : static_cast<int>(20000.0f * scale() * scale())) && trees < (small ? 46 : plan_.trees); ++tries) {
        if (!spot(0.8f, x, z)) {
            continue;
        }
        const float ground = groundAt(x, z);
        if (ground < 0.7f || roadDistance(x, z) < 5.0f || groundNormalAt(x, z).y < 0.82f) {
            continue;
        }
        const float forest = noise(x / 48.0f, z / 48.0f, 31);
        Kind kind = Kind::kPine;
        float size = 0.0f;
        if (ground < 2.2f) {
            if (random() > 0.45f) {
                continue;
            }
            kind = Kind::kPalm;
            size = 5.0f + 2.5f * random();
        } else if (random() > (small ? 0.35f : forest * forest * plan_.forest)) {
            continue;
        } else {
            const float type = noise(x / 70.0f, z / 70.0f, 37);
            kind = type > plan_.pinesFrom ? Kind::kPine : (random() < plan_.blossom ? Kind::kBlossom : Kind::kRoundTree);
            if (!small && plan_.palms + plan_.sugarPalms > 0.0f) {
                const float dice = random();
                kind = dice < plan_.palms ? Kind::kPalm : dice < plan_.palms + plan_.sugarPalms ? Kind::kSugarPalm : kind;
            }
            size = kind == Kind::kPine ? 5.5f + 4.0f * random() : kind == Kind::kSugarPalm ? 9.0f + 5.0f * random() : kind == Kind::kPalm ? 5.0f + 2.5f * random() : 4.2f + 2.2f * random();
            size *= small ? 1.0f : plan_.treeSize;
            // Here and there a large flowering tree.
            if ((kind == Kind::kRoundTree || kind == Kind::kBlossom) && random() < (small ? 0.40f : plan_.flowers)) {
                trees += flowerTree(random() < 0.5f ? Kind::kSakura : Kind::kJacaranda, x, z, 7.5f + 3.0f * random()) ? 1 : 0;
                continue;
            }
        }
        const int seed = trees++;
        decorations_.push_back({kind, {x, ground - 0.12f, z}, size, random() * 2.0f * kPi, seed});
        addPillar({x, z, kind == Kind::kPalm ? 0.20f : kind == Kind::kSugarPalm ? 0.30f : size * 0.05f, ground - 0.5f, ground + size * 0.62f});
        reserve(x, z, 0.8f, 0.8f);
    }
    for (int i = 0; i < (small ? 8 : static_cast<int>(170.0f * scale() * scale())); ++i) {
        const float size = 0.7f + 1.6f * random() * random();
        if (!spot(size, x, z)) {
            continue;
        }
        const float ground = groundAt(x, z);
        if (ground < -1.0f || roadDistance(x, z) < 4.0f + size) {
            continue;
        }
        decorations_.push_back({Kind::kRock, {x, ground, z}, size, random() * 2.0f * kPi, i});
        addPillar({x, z, size * 0.90f, ground - 1.0f, ground + size * 0.62f});
        reserve(x, z, size, size);
    }
    for (int i = 0; i < (small ? 26 : plan_.bushes); ++i) {
        if (!spot(0.4f, x, z) || !grassGrowsAt(x, z)) {
            continue;
        }
        decorations_.push_back({Kind::kBush, {x, groundAt(x, z), z}, 0.6f + 0.5f * random(),
                                random() * 2.0f * kPi, i});
    }
    // Wild tulips in small groups between the trees.
    for (int i = 0; i < (small ? 12 : plan_.wildTulips); ++i) {
        if (!spot(0.5f, x, z) || !grassGrowsAt(x, z)) {
            continue;
        }
        const int color = static_cast<int>(random() * 6.0f);
        const int count = 2 + static_cast<int>(random() * 4.0f);
        for (int k = 0; k < count; ++k) {
            const float px = x + (random() - 0.5f) * 3.4f;
            const float pz = z + (random() - 0.5f) * 3.4f;
            if (grassGrowsAt(px, pz)) {
                decorations_.push_back({Kind::kTulips, {px, groundAt(px, pz), pz}, 1.05f, random() * 2.0f * kPi, color + (i * 5 + k) * 8});
            }
        }
    }
    spreadPetals();
}

void WorldMap::fence(float x0, float z0, float x1, float z1) {
    // Bamboo rails between posts, along x or along z.
    const bool alongX = std::fabs(x1 - x0) > std::fabs(z1 - z0);
    const float length = alongX ? x1 - x0 : z1 - z0;
    const int parts = std::max(1, static_cast<int>(std::fabs(length) / 2.0f + 0.5f));
    material_ = Material::kWood;
    for (int i = 0; i <= parts; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(parts);
        const float x = x0 + (x1 - x0) * t;
        const float z = z0 + (z1 - z0) * t;
        const float ground = groundAt(x, z);
        addBlock({x - 0.075f, ground - 0.4f, z - 0.075f}, {x + 0.075f, ground + 1.0f, z + 0.075f}, rgb(0x8A5A34));
        if (i == parts) {
            break;
        }
        const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(parts);
        const float mx = x0 + (x1 - x0) * u;
        const float mz = z0 + (z1 - z0) * u;
        const float half = std::fabs(length) / static_cast<float>(parts) * 0.5f;
        const float base = groundAt(mx, mz);
        for (int k = 0; k < 3; ++k) {
            const float y = base + 0.28f + 0.29f * static_cast<float>(k);
            addBlock({mx - (alongX ? half : 0.035f), y, mz - (alongX ? 0.035f : half)}, {mx + (alongX ? half : 0.035f), y + 0.07f, mz + (alongX ? 0.035f : half)},
                     k % 2 == 0 ? rgb(0xB98A52) : rgb(0xA87A46));
        }
    }
    reserve((x0 + x1) * 0.5f, (z0 + z1) * 0.5f, std::fabs(x1 - x0) * 0.5f + 0.2f, std::fabs(z1 - z0) * 0.5f + 0.2f);
}

void WorldMap::khmerHouse(float x, float z, int quarterTurns) {
    using Opening = BuildingPlan::Opening;
    constexpr float kFloor = 2.35f;   // room to walk below the house
    constexpr float kHigh = 2.55f;    // of the rooms
    constexpr float hx = 4.6f;
    constexpr float kBack = -3.7f;
    constexpr float kFront = 1.5f;    // wall between the room and the porch
    constexpr float kPorch = 3.8f;
    const Color wood = rgb(0xB5713C);
    const Color post = rgb(0x8E4E2C);
    const Color dark = rgb(0x6E3A22);
    const float ground = groundAt(x, z);
    const BuildingPlan plan(*this, {x, ground, z}, quarterTurns, kBig);
    for (const float px : {-4.35f, -1.45f, 1.45f, 4.35f}) {
        for (const float pz : {-3.45f, -1.0f, 1.45f, 3.60f}) {
            material_ = Material::kStone;
            plan.block({px - 0.26f, -0.6f, pz - 0.26f}, {px + 0.26f, 0.30f, pz + 0.26f}, rgb(0x84827E));
            material_ = Material::kWood;
            // The posts of the porch go up to the roof.
            const bool high = pz > 3.0f;
            plan.block({px - 0.13f, 0.30f, pz - 0.13f}, {px + 0.13f, high ? kFloor + kHigh : kFloor - 0.2f, pz + 0.13f}, post);
        }
    }
    material_ = Material::kWood;
    plan.block({-hx, kFloor - 0.20f, kBack}, {hx, kFloor, kPorch}, rgb(0x9C6236));
    plan.trim({-hx - 0.05f, kFloor - 0.26f, kBack - 0.05f}, {hx + 0.05f, kFloor - 0.06f, kPorch + 0.05f}, dark, Material::kWood);
    const auto window = [](float middle) { return Opening{middle - 0.55f, middle + 0.55f, 0.85f, 2.0f}; };
    const float top = kFloor + kHigh;
    plan.wall(true, kFront, -hx, hx, kFloor, top, {window(-2.9f), {0.35f, 1.65f, 0.0f, 2.15f, 3}, window(3.3f)}, wood, true);
    plan.wall(true, kBack, -hx, hx, kFloor, top, {window(-2.4f), window(2.4f)}, wood, true);
    plan.wall(false, -hx, kBack, kFront, kFloor, top, {window(-1.1f)}, wood, true);
    plan.wall(false, hx, kBack, kFront, kFloor, top, {window(-1.1f)}, wood, true);
    // Upright boards on the outside.
    for (float at = -hx + 0.35f; at < hx; at += 0.46f) {
        for (const float wall : {kBack - 0.115f, kFront + 0.115f}) {
            const bool open = wall > 0.0f ? (at > 0.2f && at < 1.8f) || std::fabs(at + 2.9f) < 1.3f || std::fabs(at - 3.3f) < 1.3f
                                          : std::fabs(std::fabs(at) - 2.4f) < 1.3f;
            if (!open) {
                plan.trim({at - 0.014f, kFloor, wall - 0.012f}, {at + 0.014f, top, wall + 0.012f}, dark, Material::kWood);
            }
        }
    }
    for (float at = kBack + 0.35f; at < kFront; at += 0.46f) {
        for (const float wall : {-hx - 0.115f, hx + 0.115f}) {
            if (std::fabs(at + 1.1f) > 1.3f) {
                plan.trim({wall - 0.012f, kFloor, at - 0.014f}, {wall + 0.012f, top, at + 0.014f}, dark, Material::kWood);
            }
        }
    }
    // Orange curtains tied to both sides of the door.
    for (const float side : {-1.0f, 1.0f}) {
        const float at = 1.0f + 0.50f * side;
        plan.trim({at - 0.13f, kFloor + 0.05f, kFront + 0.12f}, {at + 0.13f, kFloor + 2.10f, kFront + 0.17f}, rgb(0xE8602C), Material::kCloth);
    }
    plan.trim({0.38f, kFloor + 1.95f, kFront + 0.12f}, {1.62f, kFloor + 2.15f, kFront + 0.19f}, rgb(0xF2B53C), Material::kCloth);
    // Porch rail with a gap for the stairs.
    const auto rail = [&](float x0, float z0, float x1, float z1) {
        const bool alongX = std::fabs(x1 - x0) > std::fabs(z1 - z0);
        plan.block({std::min(x0, x1) - 0.05f, kFloor + 0.82f, std::min(z0, z1) - 0.05f}, {std::max(x0, x1) + 0.05f, kFloor + 0.92f, std::max(z0, z1) + 0.05f}, post);
        const float length = alongX ? std::fabs(x1 - x0) : std::fabs(z1 - z0);
        const int bars = static_cast<int>(length / 0.30f);
        for (int i = 0; i <= bars; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(bars);
            const float bx = x0 + (x1 - x0) * t;
            const float bz = z0 + (z1 - z0) * t;
            plan.trim({bx - 0.03f, kFloor, bz - 0.03f}, {bx + 0.03f, kFloor + 0.84f, bz + 0.03f}, post, Material::kWood);
        }
        // Solid below, so nobody falls through between the bars.
        plan.block({std::min(x0, x1) - 0.03f, kFloor + 0.10f, std::min(z0, z1) - 0.03f}, {std::max(x0, x1) + 0.03f, kFloor + 0.18f, std::max(z0, z1) + 0.03f}, post);
    };
    const float edge = kPorch - 0.12f;
    rail(-hx + 0.1f, edge, -3.45f, edge);
    rail(-1.55f, edge, hx - 0.1f, edge);
    rail(-hx + 0.1f, kFront + 0.15f, -hx + 0.1f, edge);
    rail(hx - 0.1f, kFront + 0.15f, hx - 0.1f, edge);
    // Stairs with a stone at the bottom.
    constexpr int kSteps = 9;
    constexpr float kTread = 0.32f;
    material_ = Material::kStone;
    plan.block({-3.55f, -0.6f, kPorch + kTread * (kSteps - 1)}, {-1.45f, 0.14f, kPorch + kTread * kSteps + 0.7f}, rgb(0x9A98A0));
    material_ = Material::kWood;
    for (int i = 0; i < kSteps - 1; ++i) {
        const float height = kFloor * static_cast<float>(kSteps - 1 - i) / kSteps;
        const float at = kPorch + kTread * static_cast<float>(i);
        plan.block({-3.35f, std::max(-0.3f, height - 0.42f), at}, {-1.65f, height, at + kTread}, i % 2 == 0 ? rgb(0xA8683A) : rgb(0x9C6034));
    }
    for (const float side : {-3.42f, -1.58f}) {
        plan.trim({side - 0.07f, 0.14f, kPorch + kTread * kSteps - 0.35f}, {side + 0.07f, 1.10f, kPorch + kTread * kSteps - 0.21f}, post, Material::kWood);
        for (int i = 0; i < kSteps; ++i) {
            const float height = kFloor * static_cast<float>(kSteps - i) / kSteps;
            const float at = kPorch + kTread * static_cast<float>(i);
            plan.trim({side - 0.045f, height + 0.62f, at}, {side + 0.045f, height + 0.86f, at + kTread + 0.02f}, post, Material::kWood);
            plan.trim({side - 0.045f, height - 0.52f, at}, {side + 0.045f, height - 0.16f, at + kTread + 0.02f}, dark, Material::kWood);
        }
    }
    // A low bed, a chest and a mat.
    plan.block({-4.3f, kFloor, -3.45f}, {-2.3f, kFloor + 0.38f, -2.05f}, rgb(0x8E4E2C));
    plan.trim({-4.25f, kFloor + 0.38f, -3.40f}, {-2.35f, kFloor + 0.45f, -2.10f}, rgb(0xE9D9A6), Material::kCloth);
    plan.block({3.4f, kFloor, -3.45f}, {4.35f, kFloor + 0.75f, -2.75f}, rgb(0x7A4226));
    plan.trim({-0.9f, kFloor, -1.9f}, {1.5f, kFloor + 0.02f, -0.3f}, rgb(0xC23A3A), Material::kCloth);
    plan.loot({-1.6f, kFloor, -0.4f});
    plan.loot({2.6f, kFloor, -0.6f});
    plan.loot({3.2f, kFloor, 2.6f});
    plan.loot({0.2f, 0.0f, -2.2f});
    // Ceiling, and steps inside the roof that make it solid.
    const Color tiles = rgb(0xC94E28);
    material_ = Material::kPlaster;
    plan.block({-hx - 0.35f, top, kBack - 0.35f}, {hx + 0.35f, top + 0.10f, kPorch + 0.35f}, rgb(0x9C6236));
    for (int i = 0; i < 5; ++i) {
        const float t = static_cast<float>(i) / 5.0f;
        const float half = 3.75f * (1.0f - t) * (i == 0 ? 1.0f : 0.86f);
        plan.block({-5.0f, top + 0.10f + 2.2f * t, 0.05f - half}, {5.0f, top + 0.10f + 2.2f * (t + 0.2f), 0.05f + half}, tiles);
    }
    const Vec3 middle = plan.at({0.0f, top + 0.12f, 0.05f});
    const float turn = static_cast<float>(quarterTurns & 3) * kPi * 0.5f;
    decorations_.push_back({Decoration::Kind::kKhmerRoof, middle, kBig, turn, 0});
    // Jars beside the stairs, a banana plant at the corner.
    const Vec3 jar = plan.at({5.6f, 0.0f, 2.8f});
    const Vec3 second = plan.at({5.7f, 0.0f, 1.4f});
    for (const auto& [at, size] : {std::pair{jar, 1.15f}, std::pair{second, 0.85f}}) {
        decorations_.push_back({Decoration::Kind::kJar, {at.x, groundAt(at.x, at.z), at.z}, size, 0.0f, static_cast<int>(decorations_.size())});
        addPillar({at.x, at.z, 0.50f * size, ground - 0.5f, groundAt(at.x, at.z) + 1.04f * size});
    }
    const Vec3 banana = plan.at({-6.3f, 0.0f, 0.6f});
    decorations_.push_back({Decoration::Kind::kBanana, {banana.x, groundAt(banana.x, banana.z), banana.z}, 4.6f, random() * 6.0f, static_cast<int>(random() * 90.0f)});
    addPillar({banana.x, banana.z, 0.22f, ground - 0.5f, ground + 2.2f});
    const bool sideways = (quarterTurns & 1) != 0;
    reserve(x, z, (sideways ? 7.4f : 6.6f) * kBig, (sideways ? 6.6f : 7.4f) * kBig);
}

void WorldMap::buildKhmerPhum(const Place& place) {
    // Houses in a loose ring, stairs towards the middle.
    struct Yard {
        float x, z;
        int turns;
    };
    // Turn 0 looks south (+z), 1 east, 2 north, 3 west.
    const Yard yards[] = {{-13.0f, -27.0f, 0}, {8.0f, -29.0f, 0}, {29.0f, -14.0f, 3}, {30.0f, 9.0f, 3},
                          {13.0f, 29.0f, 2},   {-9.0f, 30.0f, 2}, {-31.0f, 15.0f, 1}, {-32.0f, -8.0f, 1}};
    for (const Yard& yard : yards) {
        khmerHouse(place.x + yard.x * kBig, place.z + yard.z * kBig, yard.turns);
    }
    // Fences between the yards, open towards the paths.
    const float x = place.x;
    const float z = place.z;
    fence(x - 2.5f * kBig, z - 36.0f * kBig, x - 2.5f * kBig, z - 24.0f * kBig);
    fence(x - 22.0f * kBig, z - 36.5f * kBig, x - 4.0f * kBig, z - 36.5f * kBig);
    fence(x + 18.5f * kBig, z - 38.0f * kBig, x + 18.5f * kBig, z - 26.0f * kBig);
    fence(x + 38.5f * kBig, z - 3.0f * kBig, x + 25.0f * kBig, z - 3.0f * kBig);
    fence(x + 2.5f * kBig, z + 37.0f * kBig, x + 2.5f * kBig, z + 25.0f * kBig);
    fence(x - 26.0f * kBig, z + 38.5f * kBig, x - 4.0f * kBig, z + 38.5f * kBig);
    fence(x - 40.0f * kBig, z + 3.5f * kBig, x - 27.0f * kBig, z + 3.5f * kBig);
    // A well in the middle, hay, and a table below the trees.
    material_ = Material::kStone;
    const float ground = groundAt(x, z);
    for (const auto& [a, b, c, d] : {std::array{-1.1f, -1.1f, 1.1f, -0.8f}, std::array{-1.1f, 0.8f, 1.1f, 1.1f}, std::array{-1.1f, -0.8f, -0.8f, 0.8f}, std::array{0.8f, -0.8f, 1.1f, 0.8f}}) {
        addBlock({x + a, ground - 0.4f, z + b}, {x + c, ground + 0.85f, z + d}, rgb(0x9A98A0));
    }
    addBlock({x - 0.8f, ground - 0.4f, z - 0.8f}, {x + 0.8f, ground + 0.30f, z + 0.8f}, rgb(0x3E8FC4));
    material_ = Material::kWood;
    addBlock({x - 1.05f, ground + 0.85f, z - 0.08f}, {x - 0.89f, ground + 2.3f, z + 0.08f}, rgb(0x7A4226));
    addBlock({x + 0.89f, ground + 0.85f, z - 0.08f}, {x + 1.05f, ground + 2.3f, z + 0.08f}, rgb(0x7A4226));
    addBlock({x - 1.3f, ground + 2.3f, z - 0.12f}, {x + 1.3f, ground + 2.46f, z + 0.12f}, rgb(0x7A4226));
    reserve(x, z, 2.2f, 2.2f);
    lootSpots_.push_back({x + 2.6f, ground, z + 1.0f});
    const auto put = [&](Decoration::Kind kind, float px, float pz, float size, float radius, float solid) {
        if (!isFree(px, pz, radius, radius, 0.3f) || roadDistance(px, pz) < 3.0f || groundAt(px, pz) < 2.2f) {
            return false;
        }
        const float base = groundAt(px, pz);
        decorations_.push_back({kind, {px, base - 0.05f, pz}, size, random() * 2.0f * kPi, static_cast<int>(random() * 900.0f)});
        addPillar({px, pz, solid, base - 0.5f, base + size * (kind == Decoration::Kind::kHay ? 1.5f : 0.9f)});
        reserve(px, pz, radius, radius);
        return true;
    };
    for (int tries = 0, left = 4; tries < 200 && left > 0; ++tries) {
        const float a = random() * 2.0f * kPi;
        const float r = 9.0f + 12.0f * random();
        left -= put(Decoration::Kind::kHay, x + std::cos(a) * r, z + std::sin(a) * r, 1.5f + 0.5f * random(), 1.6f, 1.35f) ? 1 : 0;
    }
    for (int tries = 0, left = 12; tries < 400 && left > 0; ++tries) {
        const float a = random() * 2.0f * kPi;
        const float r = 8.0f + 36.0f * random();
        left -= put(Decoration::Kind::kBanana, x + std::cos(a) * r, z + std::sin(a) * r, 3.4f + 1.6f * random(), 0.8f, 0.2f) ? 1 : 0;
    }
    // Sugar palms in the village and far out in the fields.
    for (int tries = 0, left = 64; tries < 3000 && left > 0; ++tries) {
        const float a = random() * 2.0f * kPi;
        const float r = 6.0f + 95.0f * std::sqrt(random());
        left -= put(Decoration::Kind::kSugarPalm, x + std::cos(a) * r, z + std::sin(a) * r, 9.0f + 5.5f * random(), 0.6f, 0.30f) ? 1 : 0;
    }
    // Rice fields with low walls of earth around them.
    material_ = Material::kGround;
    for (int row = 0; row < 2; ++row) {
        for (int column = 0; column < 4; ++column) {
            const float fx = x + 52.0f + 13.0f * static_cast<float>(column % 2) + (column > 1 ? -118.0f : 0.0f);
            const float fz = z - 20.0f + 15.0f * static_cast<float>(row) + (column > 1 ? 4.0f : 0.0f);
            const float base = groundAt(fx, fz);
            if (base < 2.0f || groundNormalAt(fx, fz).y < 0.985f || !isFree(fx, fz, 6.0f, 6.6f, 0.4f)) {
                continue;
            }
            for (int k = 0; k < 9; ++k) {
                const float at = fz - 5.6f + 1.4f * static_cast<float>(k);
                const float here = groundAt(fx, at);
                addBlock({fx - 5.4f, here - 0.5f, at - 0.45f}, {fx + 5.4f, here + 0.24f, at + 0.45f}, k % 2 == 0 ? rgb(0x8CC63C) : rgb(0xA6D24E));
            }
            reserve(fx, fz, 6.0f, 6.6f);
        }
    }
}

void WorldMap::buildWaitingIsland(const Place& place) {
    // Two houses, a shooting range with a table of weapons, crates and containers to climb on.
    const float ground = groundAt(0.0f, -18.0f);
    material_ = Material::kWood;
    for (int i = 0; i < 4; ++i) {
        const float x = -9.0f + 6.0f * static_cast<float>(i);
        addBlock({x - 1.5f, ground + 0.62f, -16.4f}, {x + 1.5f, ground + 0.74f, -15.4f}, rgb(0xB98A5E));
        for (const float side : {-1.3f, 1.3f}) {
            addBlock({x + side - 0.08f, ground - 0.3f, -16.2f}, {x + side + 0.08f, ground + 0.62f, -15.6f},
                     rgb(0x6E4A30));
        }
        lootSpots_.push_back({x - 0.9f, ground, -13.8f});
        lootSpots_.push_back({x + 0.9f, ground, -13.4f});
    }
    reserve(0.0f, -15.0f, 13.0f, 3.0f);
    // All weapons in four rows, sorted like the armory.
    weaponStands_.clear();
    for (int i = 0; i < 40; ++i) {
        const float x = -10.8f + 2.4f * static_cast<float>(i % 10);
        const float z = -11.4f + 2.3f * static_cast<float>(i / 10);
        weaponStands_.push_back({x, groundAt(x, z), z});
    }
    reserve(0.0f, -8.0f, 13.0f, 4.6f);
    house(place.x - 35.0f, place.z - 6.0f, 12.4f, 10.0f, 2, 1);
    house(place.x + 37.0f, place.z - 8.0f, 12.4f, 10.0f, 1, 3);
    // Targets at 12, 24 and 36 meters. They look at the tables.
    for (int row = 0; row < 3; ++row) {
        for (int i = 0; i < 4; ++i) {
            const float x = -10.5f + 7.0f * static_cast<float>(i) + (row == 1 ? 2.0f : 0.0f);
            const float z = -28.0f - 12.0f * static_cast<float>(row);
            stands_.push_back({{x, groundAt(x, z), z}, 0.0f + kPi});
        }
    }
    reserve(0.0f, -40.0f, 14.0f, 16.0f);
    material_ = Material::kMetal;
    const Color colors[] = {rgb(0xE8604C), rgb(0x3E8EDE), rgb(0xF2A93B)};
    for (int i = 0; i < 3; ++i) {
        const float x = -22.0f + 9.0f * static_cast<float>(i);
        const float base = groundAt(x, 44.0f);
        addBlock({x - 3.0f, base - 0.6f, 42.75f}, {x + 3.0f, base + 2.5f, 45.25f}, colors[i]);
        reserve(x, 44.0f, 3.2f, 1.5f);
    }
    crateStack(-14.0f, 6.0f, 3);
    crateStack(12.0f, 6.0f, 2);
    crateStack(20.0f, -20.0f, 3);
    crateStack(-24.0f, -26.0f, 1);
    reserve(0.0f, 4.0f, 9.0f, 9.0f);  // where players arrive
}

// Posts of its fence, seen from the middle of the model.
constexpr float kFence[][2] = {
    {-18.2f, 1.4f}, {-18.3f, 5.3f}, {-17.5f, 4.1f}, {-17.5f, 5.9f}, {-17.4f, 2.9f}, {-17.3f, -0.4f}, {-17.0f, 0.6f}, {-17.0f, -3.4f},
    {-17.0f, -1.3f}, {-16.9f, -2.4f}, {-16.8f, -4.4f}, {-16.7f, 6.6f}, {-16.1f, -5.3f}, {-15.9f, -3.3f}, {-15.7f, 7.0f}, {-15.4f, -6.4f},
    {-15.4f, 1.4f}, {-15.1f, -4.3f}, {-14.8f, 2.2f}, {-14.6f, 7.4f}, {-14.6f, -5.1f}, {-14.1f, 3.0f}, {-14.0f, -6.0f}, {-13.5f, 7.8f},
    {-13.3f, 3.9f}, {-13.2f, -6.8f}, {-13.1f, -7.9f}, {-13.1f, -9.5f}, {-12.4f, 4.4f}, {-12.3f, 8.2f}, {-11.6f, -8.8f}, {-11.2f, 8.3f},
    {-10.6f, -10.1f}, {-10.1f, 8.4f}, {-9.4f, -11.5f}, {-9.0f, 8.7f}, {-8.8f, -12.2f}, {-8.3f, -8.9f}, {-7.9f, -10.7f}, {-7.9f, 8.8f},
    {-7.4f, -13.6f}, {-6.8f, 8.9f}, {-6.0f, -14.9f}, {-5.7f, 9.1f}, {-5.2f, -15.5f}, {-4.6f, 9.3f}, {-4.0f, -16.3f}, {-3.1f, -16.8f},
    {-2.1f, -17.3f}, {3.8f, -17.5f}, {4.2f, 9.3f}, {5.1f, -17.4f}, {6.3f, -17.3f}, {7.3f, -16.9f}, {8.3f, -16.5f}, {9.2f, -15.9f},
    {9.4f, 7.8f}, {10.0f, -15.4f}, {10.3f, 7.2f}, {10.9f, -14.9f}, {11.3f, 6.6f}, {11.8f, -14.0f}, {12.2f, 5.9f}, {12.7f, -13.1f},
    {13.1f, 5.1f}, {13.6f, -12.1f}, {13.7f, 4.1f}, {14.2f, 3.1f}, {14.5f, -11.0f}, {14.7f, 2.2f}, {15.1f, -9.8f}, {15.1f, 1.3f},
    {15.3f, -8.7f}, {15.5f, 0.4f}, {15.6f, -0.6f}, {15.6f, -7.8f}, {15.7f, -5.9f}, {15.8f, -1.6f}, {15.9f, -4.9f}, {15.9f, -2.6f},
    {15.9f, -3.7f}};

// What of the model of the haunted house lies outside of its rooms, up to 12 meters: from, to, then a round part
// (x, z, radius, 0) or a box (x, z, wide, deep). Measured from the model by tools/solid_haunted_house.py. Without
// them one could walk into its towers and see it from the inside.
constexpr float kHauntedSolid[][6] = {
    {-2.0f, 1.0f, 6.15f, -13.95f, 3.40f, 0.0f}, {-2.0f, 1.0f, -4.50f, -13.20f, 2.40f, 14.10f}, {-2.0f, 1.0f, 7.80f, -12.30f, 5.10f, 2.70f},
    {-2.0f, 1.0f, -6.15f, -2.85f, 4.13f, 0.0f}, {-2.0f, 1.0f, -1.35f, -12.15f, 2.61f, 0.0f}, {-2.0f, 1.0f, -3.60f, 7.20f, 1.20f, 6.30f},
    {-2.0f, 1.0f, 2.40f, 7.20f, 1.20f, 6.30f}, {-2.0f, 1.0f, -11.25f, 0.15f, 2.60f, 0.0f}, {-2.0f, 1.0f, -5.10f, -10.80f, 18.30f, 0.60f},
    {-2.0f, 1.0f, 11.70f, -7.80f, 0.30f, 10.80f}, {-2.0f, 1.0f, 10.05f, -10.95f, 2.06f, 0.0f}, {-2.0f, 1.0f, -4.80f, -12.60f, 4.80f, 3.90f},
    {-2.0f, 1.0f, -6.90f, -7.50f, 2.40f, 9.00f}, {-2.0f, 1.0f, 7.80f, 2.40f, 4.20f, 0.60f}, {-2.0f, 1.0f, -4.50f, 7.20f, 2.10f, 2.40f},
    {-2.0f, 1.0f, 3.90f, 4.20f, 0.60f, 3.00f}, {-2.0f, 1.0f, -10.65f, -0.45f, 2.73f, 0.0f}, {-2.0f, 1.0f, 4.65f, -14.25f, 2.45f, 0.0f},
    {-2.0f, 1.0f, 2.40f, 7.20f, 1.80f, 2.40f}, {-2.0f, 1.0f, 7.80f, -7.80f, 4.20f, 0.30f}, {-2.0f, 1.0f, 5.85f, -14.85f, 2.82f, 0.0f},
    {-2.0f, 1.0f, 3.90f, 4.20f, 4.20f, 0.30f}, {-2.0f, 1.0f, 8.85f, -15.45f, 0.95f, 0.0f}, {-2.0f, 1.0f, -11.85f, 0.75f, 2.17f, 0.0f},
    {-2.0f, 1.0f, -6.75f, -4.35f, 2.88f, 0.0f}, {-2.0f, 1.0f, 12.45f, -11.55f, 0.95f, 0.0f}, {-2.0f, 1.0f, 7.80f, -16.80f, 0.90f, 7.80f},
    {-2.0f, 1.0f, 9.45f, -13.35f, 0.72f, 0.0f}, {-2.0f, 1.0f, 7.80f, -8.10f, 1.80f, 0.60f}, {-2.0f, 1.0f, -3.75f, -10.35f, 1.55f, 0.0f},
    {-2.0f, 1.0f, 11.25f, -10.65f, 1.58f, 0.0f}, {-2.0f, 1.0f, -6.75f, -2.25f, 3.70f, 0.0f}, {-2.0f, 1.0f, 7.80f, 2.40f, 0.30f, 2.10f},
    {-2.0f, 1.0f, 5.55f, -12.15f, 1.95f, 0.0f}, {-2.0f, 1.0f, -11.25f, 0.45f, 2.52f, 0.0f}, {1.0f, 2.0f, -4.50f, -12.60f, 2.40f, 13.50f},
    {1.0f, 2.0f, 6.45f, -13.95f, 3.06f, 0.0f}, {1.0f, 2.0f, -6.15f, -2.85f, 4.05f, 0.0f}, {1.0f, 2.0f, 9.60f, -12.00f, 3.90f, 2.10f},
    {1.0f, 2.0f, -1.65f, -11.85f, 2.60f, 0.0f}, {1.0f, 2.0f, 2.40f, 7.20f, 1.20f, 5.40f}, {1.0f, 2.0f, -3.60f, 7.20f, 1.20f, 5.40f},
    {1.0f, 2.0f, -4.80f, -10.80f, 12.90f, 0.60f}, {1.0f, 2.0f, 11.70f, -7.80f, 0.30f, 10.80f}, {1.0f, 2.0f, 3.90f, 4.20f, 0.60f, 5.40f},
    {1.0f, 2.0f, 7.80f, -8.10f, 3.90f, 0.60f}, {1.0f, 2.0f, 7.80f, 2.40f, 4.20f, 0.60f}, {1.0f, 2.0f, 4.95f, -14.25f, 2.23f, 0.0f},
    {1.0f, 2.0f, -6.60f, -7.50f, 2.10f, 9.00f}, {1.0f, 2.0f, 4.50f, -17.40f, 3.00f, 7.20f}, {1.0f, 2.0f, -4.50f, 7.20f, 2.10f, 2.40f},
    {1.0f, 2.0f, 8.25f, -12.45f, 1.55f, 0.0f}, {1.0f, 2.0f, -4.80f, -12.00f, 4.80f, 3.30f}, {1.0f, 2.0f, -10.65f, -0.45f, 2.33f, 0.0f},
    {1.0f, 2.0f, 11.25f, -10.65f, 1.55f, 0.0f}, {1.0f, 2.0f, -11.55f, 0.45f, 2.15f, 0.0f}, {1.0f, 2.0f, 3.90f, 4.20f, 4.20f, 0.30f},
    {1.0f, 2.0f, 9.15f, -15.45f, 0.72f, 0.0f}, {1.0f, 2.0f, -6.45f, -4.05f, 3.24f, 0.0f}, {1.0f, 2.0f, 3.45f, 8.25f, 1.25f, 0.0f},
    {1.0f, 2.0f, 5.85f, -15.75f, 1.95f, 0.0f}, {1.0f, 2.0f, -3.30f, 7.20f, 0.60f, 6.30f}, {1.0f, 2.0f, 2.70f, 7.20f, 0.60f, 6.30f},
    {1.0f, 2.0f, -6.45f, -2.25f, 3.67f, 0.0f}, {1.0f, 2.0f, 8.25f, -16.35f, 0.65f, 0.0f}, {1.0f, 2.0f, 7.80f, -16.80f, 0.30f, 9.30f},
    {1.0f, 2.0f, -0.45f, -13.05f, 1.29f, 0.0f}, {1.0f, 2.0f, 10.05f, -11.55f, 0.90f, 0.0f}, {1.0f, 2.0f, 7.80f, 2.40f, 0.30f, 2.10f},
    {1.0f, 2.0f, 11.85f, -10.65f, 1.55f, 0.0f}, {2.0f, 3.5f, -4.50f, -12.30f, 2.40f, 13.20f}, {2.0f, 3.5f, 6.45f, -13.95f, 3.02f, 0.0f},
    {2.0f, 3.5f, -6.15f, -2.85f, 4.13f, 0.0f}, {2.0f, 3.5f, -4.80f, -11.10f, 13.20f, 0.90f}, {2.0f, 3.5f, 11.70f, -8.40f, 0.60f, 11.70f},
    {2.0f, 3.5f, 12.15f, -10.65f, 1.39f, 0.0f}, {2.0f, 3.5f, -3.60f, 7.20f, 1.20f, 4.50f}, {2.0f, 3.5f, 2.40f, 7.20f, 1.20f, 4.50f},
    {2.0f, 3.5f, -1.35f, -11.85f, 2.39f, 0.0f}, {2.0f, 3.5f, 7.80f, -8.40f, 4.50f, 0.90f}, {2.0f, 3.5f, 7.80f, 2.40f, 4.50f, 0.90f},
    {2.0f, 3.5f, 3.90f, 4.20f, 0.60f, 5.40f}, {2.0f, 3.5f, -4.80f, -11.70f, 4.80f, 3.00f}, {2.0f, 3.5f, -4.80f, -7.50f, 0.30f, 15.60f},
    {2.0f, 3.5f, 7.35f, -14.85f, 2.47f, 0.0f}, {2.0f, 3.5f, 3.90f, 4.20f, 4.50f, 0.60f}, {2.0f, 3.5f, -4.50f, 7.20f, 2.10f, 2.40f},
    {2.0f, 3.5f, -6.15f, -3.75f, 3.71f, 0.0f}, {2.0f, 3.5f, 6.15f, -16.35f, 1.55f, 0.0f}, {2.0f, 3.5f, 7.80f, -17.10f, 0.60f, 9.60f},
    {2.0f, 3.5f, -12.00f, -2.40f, 9.90f, 3.30f}, {2.0f, 3.5f, 4.95f, -14.25f, 1.97f, 0.0f}, {2.0f, 3.5f, 2.40f, 7.20f, 1.80f, 2.70f},
    {2.0f, 3.5f, -6.15f, -2.25f, 3.81f, 0.0f}, {2.0f, 3.5f, 6.75f, -13.65f, 3.00f, 0.0f}, {2.0f, 3.5f, 12.75f, -11.85f, 0.72f, 0.0f},
    {2.0f, 3.5f, 3.90f, 4.20f, 0.90f, 2.70f}, {2.0f, 3.5f, -11.55f, 0.45f, 2.06f, 0.0f}, {2.0f, 3.5f, 7.80f, 2.40f, 0.60f, 2.40f},
    {2.0f, 3.5f, 2.70f, 7.20f, 0.30f, 6.30f}, {2.0f, 3.5f, -3.00f, 7.20f, 0.30f, 6.30f}, {2.0f, 3.5f, 9.45f, -15.15f, 0.72f, 0.0f},
    {2.0f, 3.5f, -11.85f, -0.75f, 1.32f, 0.0f}, {2.0f, 3.5f, -3.30f, 12.60f, 0.60f, 0.90f}, {2.0f, 3.5f, 2.70f, 12.60f, 0.60f, 0.90f},
    {3.5f, 5.5f, -4.50f, -12.30f, 2.40f, 13.20f}, {3.5f, 5.5f, -6.15f, -2.85f, 4.13f, 0.0f}, {3.5f, 5.5f, 6.45f, -13.65f, 2.82f, 0.0f},
    {3.5f, 5.5f, 11.70f, -7.20f, 0.90f, 9.30f}, {3.5f, 5.5f, -4.80f, -11.10f, 13.20f, 0.90f}, {3.5f, 5.5f, -4.50f, 7.20f, 2.10f, 2.40f},
    {3.5f, 5.5f, 2.40f, 7.20f, 2.10f, 2.40f}, {3.5f, 5.5f, -3.30f, -13.50f, 3.30f, 4.80f}, {3.5f, 5.5f, 7.80f, -8.40f, 4.50f, 0.90f},
    {3.5f, 5.5f, 7.80f, 2.40f, 4.50f, 0.90f}, {3.5f, 5.5f, 12.45f, -10.65f, 0.95f, 0.0f}, {3.5f, 5.5f, 3.90f, 4.20f, 0.90f, 3.60f},
    {3.5f, 5.5f, -4.80f, -7.50f, 0.30f, 15.60f}, {3.5f, 5.5f, 7.05f, -15.15f, 1.95f, 0.0f}, {3.5f, 5.5f, 3.90f, 4.20f, 4.50f, 0.60f},
    {3.5f, 5.5f, -3.30f, 7.20f, 0.60f, 6.00f}, {3.5f, 5.5f, 2.70f, 7.20f, 0.60f, 6.00f}, {3.5f, 5.5f, 5.85f, -13.95f, 2.60f, 0.0f},
    {3.5f, 5.5f, -5.85f, -4.05f, 3.47f, 0.0f}, {3.5f, 5.5f, -10.95f, -0.45f, 2.21f, 0.0f}, {3.5f, 5.5f, 7.80f, -16.80f, 0.60f, 9.30f},
    {3.5f, 5.5f, -1.35f, -11.85f, 1.95f, 0.0f}, {3.5f, 5.5f, -5.10f, 4.80f, 0.60f, 2.70f}, {3.5f, 5.5f, -6.15f, -2.25f, 3.71f, 0.0f},
    {3.5f, 5.5f, -3.75f, -10.05f, 1.29f, 0.0f}, {3.5f, 5.5f, -11.55f, 0.45f, 2.06f, 0.0f}, {3.5f, 5.5f, 7.80f, 2.40f, 0.60f, 2.40f},
    {3.5f, 5.5f, 12.75f, -10.65f, 0.95f, 0.0f}, {3.5f, 5.5f, 11.70f, -8.40f, 0.60f, 11.70f}, {3.5f, 5.5f, -2.85f, 9.75f, 0.65f, 0.0f},
    {3.5f, 5.5f, 2.85f, 9.75f, 0.65f, 0.0f}, {3.5f, 5.5f, 6.00f, -17.40f, 0.60f, 7.20f}, {3.5f, 5.5f, 4.20f, -16.20f, 5.10f, 0.60f},
    {5.5f, 8.0f, 11.70f, -7.20f, 0.90f, 9.60f}, {5.5f, 8.0f, -4.50f, -12.30f, 4.50f, 3.60f}, {5.5f, 8.0f, 7.05f, -13.35f, 2.47f, 0.0f},
    {5.5f, 8.0f, 3.90f, 4.20f, 0.90f, 3.90f}, {5.5f, 8.0f, -5.10f, -10.50f, 13.20f, 0.30f}, {5.5f, 8.0f, 7.80f, -8.40f, 3.90f, 0.60f},
    {5.5f, 8.0f, 7.80f, 2.70f, 3.90f, 0.60f}, {5.5f, 8.0f, -4.80f, 0.60f, 0.30f, 7.50f}, {5.5f, 8.0f, -3.15f, -9.45f, 1.55f, 0.0f},
    {5.5f, 8.0f, 5.85f, -13.95f, 2.39f, 0.0f}, {5.5f, 8.0f, 12.75f, -10.35f, 0.72f, 0.0f}, {5.5f, 8.0f, 3.90f, 4.20f, 3.90f, 0.60f},
    {5.5f, 8.0f, 2.40f, 8.40f, 1.20f, 1.50f}, {5.5f, 8.0f, -3.30f, 8.40f, 0.90f, 1.80f}, {5.5f, 8.0f, -8.55f, 0.15f, 0.65f, 0.0f},
    {5.5f, 8.0f, 6.00f, -15.90f, 2.10f, 5.70f}, {5.5f, 8.0f, -2.40f, -13.20f, 0.30f, 8.70f}, {5.5f, 8.0f, -5.10f, 4.50f, 0.60f, 3.30f},
    {5.5f, 8.0f, 9.30f, -8.10f, 2.70f, 0.60f}, {5.5f, 8.0f, -7.20f, 0.60f, 3.00f, 0.30f}, {5.5f, 8.0f, -2.55f, -5.55f, 0.65f, 0.0f},
    {5.5f, 8.0f, -6.90f, -6.90f, 2.40f, 0.30f}, {5.5f, 8.0f, -11.70f, -2.70f, 2.40f, 0.30f}, {5.5f, 8.0f, 7.80f, -15.90f, 0.30f, 8.10f},
    {5.5f, 8.0f, -9.60f, -3.90f, 0.30f, 2.10f}, {5.5f, 8.0f, -3.75f, -10.95f, 1.55f, 0.0f}, {5.5f, 8.0f, -13.50f, -0.90f, 0.90f, 2.40f},
    {5.5f, 8.0f, -9.00f, -0.90f, 0.30f, 2.40f}, {5.5f, 8.0f, 9.30f, 2.40f, 1.50f, 0.90f}, {5.5f, 8.0f, -4.50f, 7.20f, 0.30f, 1.50f},
    {5.5f, 8.0f, -12.45f, 1.65f, 0.72f, 0.0f}, {5.5f, 8.0f, -7.50f, -6.60f, 1.20f, 0.30f}, {5.5f, 8.0f, -5.10f, -6.60f, 1.20f, 0.30f},
    {5.5f, 8.0f, -9.00f, 0.30f, 2.10f, 0.30f}, {5.5f, 8.0f, 11.70f, -7.20f, 0.60f, 10.20f}, {5.5f, 8.0f, 7.80f, 2.70f, 0.30f, 1.80f},
    {5.5f, 8.0f, 2.70f, 8.40f, 0.60f, 2.10f}, {5.5f, 8.0f, -2.25f, -10.95f, 2.45f, 0.0f}, {5.5f, 8.0f, -8.10f, -6.30f, 0.90f, 0.30f},
    {5.5f, 8.0f, -4.20f, -6.30f, 0.90f, 0.30f}, {5.5f, 8.0f, -9.00f, -5.40f, 0.30f, 0.90f}, {5.5f, 8.0f, -9.30f, -4.80f, 0.30f, 1.20f},
    {5.5f, 8.0f, -12.00f, -2.40f, 0.90f, 0.30f}, {5.5f, 8.0f, -12.60f, -2.10f, 0.90f, 0.30f}, {5.5f, 8.0f, -4.50f, 8.40f, 2.10f, 0.30f},
    {8.0f, 12.0f, 11.70f, -8.40f, 0.90f, 11.70f}, {8.0f, 12.0f, -5.85f, -2.85f, 3.84f, 0.0f}, {8.0f, 12.0f, 8.25f, -13.35f, 2.15f, 0.0f},
    {8.0f, 12.0f, -2.25f, -11.25f, 2.73f, 0.0f}, {8.0f, 12.0f, -12.00f, -2.70f, 9.90f, 3.30f}, {8.0f, 12.0f, 2.40f, 7.20f, 2.10f, 2.10f},
    {8.0f, 12.0f, -5.10f, -6.60f, 0.60f, 14.70f}, {8.0f, 12.0f, -3.45f, 8.25f, 1.25f, 0.0f}, {8.0f, 12.0f, 7.80f, -8.40f, 4.80f, 0.90f},
    {8.0f, 12.0f, 7.80f, 2.40f, 4.80f, 0.90f}, {8.0f, 12.0f, 3.90f, 4.20f, 0.90f, 3.90f}, {8.0f, 12.0f, -2.70f, -13.80f, 0.60f, 14.70f},
    {8.0f, 12.0f, -5.10f, -10.50f, 13.20f, 0.30f}, {8.0f, 12.0f, -11.85f, -0.45f, 2.15f, 0.0f}, {8.0f, 12.0f, 9.60f, -9.60f, 2.40f, 0.90f},
    {8.0f, 12.0f, 3.90f, 4.20f, 3.90f, 0.60f}, {8.0f, 12.0f, 7.35f, -11.25f, 0.95f, 0.0f}, {8.0f, 12.0f, -2.85f, -10.95f, 2.52f, 0.0f},
    {8.0f, 12.0f, -7.20f, -6.30f, 5.10f, 7.20f}, {8.0f, 12.0f, 7.80f, -9.60f, 0.90f, 2.10f}, {8.0f, 12.0f, 10.95f, -12.75f, 0.65f, 0.0f},
    {8.0f, 12.0f, -5.85f, -3.15f, 3.76f, 0.0f}, {8.0f, 12.0f, -10.05f, -0.75f, 2.33f, 0.0f}, {8.0f, 12.0f, 8.25f, 3.75f, 0.65f, 0.0f},
    {8.0f, 12.0f, -1.65f, -11.55f, 2.39f, 0.0f}, {8.0f, 12.0f, 9.00f, -9.60f, 3.60f, 0.60f}, {8.0f, 12.0f, 9.45f, -14.55f, 0.95f, 0.0f},
    {8.0f, 12.0f, -0.75f, -9.45f, 0.95f, 0.0f}, {8.0f, 12.0f, 10.35f, -12.45f, 0.65f, 0.0f}, {8.0f, 12.0f, -5.40f, -6.60f, 0.90f, 8.70f},
    {8.0f, 12.0f, -10.65f, -0.15f, 2.39f, 0.0f}};

// The haunted house of the Forest: a model shows the outside, real rooms are inside of it. Numbers
// are meters from the middle of the model, which is made by tools/make_haunted_house.py.
void WorldMap::buildHaunted(const Place& place) {
    const float ground = groundAt(place.x, place.z);
    models_.push_back({{place.x, ground, place.z}, 0.0f, 40.0f * kHauntedBig, kHauntedBig});
    constexpr float kFloor = 3.66f;  // above the ground
    constexpr float kLevels[] = {0.0f, 4.6f, 8.8f, 13.0f, 17.2f};
    constexpr float kSlab = 0.2f;
    const BuildingPlan plan(*this, {place.x, ground + kFloor * kHauntedBig, place.z}, 0, kHauntedBig);
    const Color stone = rgb(0x55565E);
    const Color wall = rgb(0x8A8494);
    const Color inside = rgb(0xA0948A);
    const Color floor = rgb(0x6B4A32);
    const Color dark = rgb(0x3E2A20);
    const Color shine = rgb(0xFFB040);

    // Floors are made of these rectangles: back, middle, hall left, hall, right wing.
    struct Part { float x0, z0, x1, z1; bool low; };
    constexpr Part kParts[] = {{0.3f, -10.1f, 7.7f, -8.55f, false}, {-1.9f, -8.55f, 7.7f, 3.95f, false},
                               {-4.2f, 1.2f, -1.9f, 3.95f, true}, {-4.2f, 3.95f, 3.85f, 7.15f, true}, {7.7f, -7.4f, 11.6f, 2.3f, true}};
    material_ = Material::kStone;
    for (const Part& p : kParts) {
        plan.block({p.x0, -kFloor - 1.0f, p.z0}, {p.x1, -kSlab, p.z1}, stone);
    }
    // Every way up starts on the other side: along the left wall, along the back wall, and again.
    constexpr int kSteps = 16;
    constexpr float kTread = 0.36f;
    constexpr float kWide = 1.40f;
    const auto hole = [](int below) {
        return below % 2 == 0 ? Part{-1.79f, 0.2f - kTread * kSteps, -1.79f + kWide, 0.2f - kTread * 3.0f, false}
                              : Part{7.0f - kTread * kSteps, -9.99f, 7.0f - kTread * 3.0f, -9.99f + kWide, false};
    };
    for (int level = 0; level <= 4; ++level) {
        const float top = kLevels[level];
        const bool roof = level == 4;
        material_ = Material::kWood;
        for (const Part& p : kParts) {
            if (p.low && level > 2) {
                continue;
            }
            const Color paint = roof || (p.low && level == 2) ? dark : floor;
            const Part h = level > 0 && !roof ? hole(level - 1) : Part{};
            const float x0 = std::clamp(h.x0, p.x0, p.x1), x1 = std::clamp(h.x1, p.x0, p.x1);
            const float z0 = std::clamp(h.z0, p.z0, p.z1), z1 = std::clamp(h.z1, p.z0, p.z1);
            if (level == 0 || roof || x1 - x0 < 0.01f || z1 - z0 < 0.01f) {
                plan.block({p.x0, top - kSlab, p.z0}, {p.x1, top, p.z1}, paint);
                continue;
            }
            const auto piece = [&](float ax, float az, float bx, float bz) {
                if (bx - ax > 0.02f && bz - az > 0.02f) {
                    plan.block({ax, top - kSlab, az}, {bx, top, bz}, paint);
                }
            };
            piece(p.x0, p.z0, p.x1, z0);
            piece(p.x0, z1, p.x1, p.z1);
            piece(p.x0, z0, x0, z1);
            piece(x1, z0, p.x1, z1);
        }
    }
    for (int level = 0; level < 4; ++level) {
        const float y = kLevels[level];
        const float top = kLevels[level + 1] - kSlab;
        const bool low = level < 2;
        const auto solid = [&](bool alongX, float across, float from, float to, Color paint) {
            plan.wall(alongX, across, from, to, y, top, {}, paint);
        };
        const auto door = [&](bool alongX, float across, float from, float to, float a, float b, float high, Color paint) {
            plan.wall(alongX, across, from, to, y, top, {{a, b, 0.0f, high}}, paint, true);
        };
        material_ = Material::kPlaster;
        solid(true, -10.1f, 0.3f, 7.7f, wall);
        solid(false, 0.3f, -10.1f, -8.6f, wall);
        solid(true, -8.6f, -1.9f, 0.3f, wall);
        solid(false, 7.7f, -10.1f, -7.4f, wall);
        solid(false, 7.7f, 2.3f, 3.95f, wall);
        solid(true, 3.95f, 3.85f, 7.7f, wall);
        if (low) {
            solid(false, -1.9f, -8.6f, 1.2f, wall);
            solid(true, 1.2f, -4.2f, -1.9f, wall);
            solid(false, -4.2f, 1.2f, 7.15f, wall);
            solid(false, 3.85f, 3.95f, 7.15f, wall);
            solid(true, 2.3f, 7.7f, 11.6f, wall);
            solid(false, 11.6f, -7.4f, 2.3f, wall);
            solid(true, -7.4f, 7.7f, 11.6f, wall);
            if (level == 0) {
                plan.wall(true, 7.15f, -4.2f, 3.85f, y, top, {{-1.50f, 1.55f, 0.0f, 4.15f, 4}}, wall, true);
            } else {
                solid(true, 7.15f, -4.2f, 3.85f, wall);
            }
            // The hall and the right wing are open to the middle.
            door(true, 3.95f, -1.9f, 3.85f, -0.4f, 2.6f, 3.0f, inside);
            door(false, 7.7f, -7.4f, 2.3f, -3.4f, -1.4f, 2.7f, inside);
        } else {
            solid(false, -1.9f, -8.6f, 3.95f, wall);
            solid(true, 3.95f, -1.9f, 3.85f, wall);
            solid(false, 7.7f, -7.4f, 2.3f, wall);
        }
        // A wall across the middle makes a front and a back room.
        door(true, -3.6f, 0.2f, 7.7f, 2.6f, 4.6f, 2.6f, inside);

        // The way up.
        if (level < 3) {
            const float high = kLevels[level + 1] - y;
            material_ = Material::kWood;
            for (int i = 0; i < kSteps; ++i) {
                const float at = y + high * static_cast<float>(i + 1) / static_cast<float>(kSteps);
                const float a = static_cast<float>(i) * kTread;
                if (level % 2 == 0) {
                    plan.block({-1.79f, at - 0.30f, 0.2f - a - kTread}, {-1.79f + kWide, at, 0.2f - a}, dark);
                } else {
                    plan.block({7.0f - a - kTread, at - 0.30f, -9.99f}, {7.0f - a, at, -9.99f + kWide}, dark);
                }
            }
        }
        // Windows shine from inside too, and lamps hang from the ceiling.
        const auto window = [&](bool alongX, float across, float at, float side) {
            const auto part = [&](float a, float b, float y0, float y1, float deep, Color paint, Material material) {
                const float d0 = std::min(across, across + side * deep);
                const float d1 = std::max(across, across + side * deep);
                plan.trim(alongX ? Vec3{at + a, y + y0, d0} : Vec3{d0, y + y0, at + a}, alongX ? Vec3{at + b, y + y1, d1} : Vec3{d1, y + y1, at + b}, paint, material);
            };
            part(-0.62f, 0.62f, 1.0f, 2.9f, 0.15f, dark, Material::kWood);
            part(-0.50f, -0.04f, 1.12f, 1.92f, 0.17f, shine, Material::kPlain);
            part(0.04f, 0.50f, 1.12f, 1.92f, 0.17f, shine, Material::kPlain);
            part(-0.50f, -0.04f, 2.0f, 2.78f, 0.17f, shine, Material::kPlain);
            part(0.04f, 0.50f, 2.0f, 2.78f, 0.17f, shine, Material::kPlain);
        };
        window(false, 7.7f, -8.6f, -1.0f);
        window(true, 3.95f, 5.6f, -1.0f);
        window(false, -1.9f, 2.4f, low ? 0.0f : 1.0f);
        if (low) {
            window(false, -4.2f, 3.0f, 1.0f);
            window(false, -4.2f, 5.6f, 1.0f);
            window(false, 3.85f, 5.6f, -1.0f);
            window(false, 11.6f, -5.6f, -1.0f);
            window(false, 11.6f, -2.5f, -1.0f);
            window(false, 11.6f, 0.6f, -1.0f);
        }
        const auto lamp = [&](float x, float z) {
            plan.trim({x - 0.02f, top - 1.0f, z - 0.02f}, {x + 0.02f, top, z + 0.02f}, dark, Material::kMetal);
            plan.trim({x - 0.42f, top - 1.06f, z - 0.42f}, {x + 0.42f, top - 1.0f, z + 0.42f}, dark, Material::kMetal);
            for (const float sx : {-0.34f, 0.34f}) {
                for (const float sz : {-0.34f, 0.34f}) {
                    plan.trim({x + sx - 0.05f, top - 1.0f, z + sz - 0.05f}, {x + sx + 0.05f, top - 0.78f, z + sz + 0.05f}, shine, Material::kPlain);
                }
            }
        };
        lamp(3.4f, 0.4f);
        lamp(3.8f, -6.0f);
        if (low) {
            lamp(-0.2f, 5.6f);
            lamp(9.7f, -2.5f);
        }
        // A carpet, a long table, shelves with books, a bed.
        plan.trim({1.6f, y, -2.8f}, {5.4f, y + 0.02f, 3.2f}, rgb(0x6E2430), Material::kCloth);
        material_ = Material::kWood;
        plan.block({7.0f, y, 0.4f}, {7.55f, y + 2.1f, 2.1f}, dark);
        plan.block({4.9f, y + 0.68f, 0.6f}, {6.3f, y + 0.80f, 2.9f}, floor);
        plan.block({5.4f, y, 1.5f}, {5.8f, y + 0.68f, 2.0f}, dark);
        plan.block({5.7f, y, -7.7f}, {7.5f, y + 0.55f, -5.0f}, dark);
        plan.block({5.75f, y + 0.55f, -7.6f}, {7.45f, y + 0.72f, -5.1f}, rgb(0x7A3A46));
        plan.loot({1.2f, y, 1.8f});
        plan.loot({3.4f, y, -1.2f});
        plan.loot({1.6f, y, -6.4f});
        plan.loot({4.6f, y, -5.2f});
        if (low) {
            plan.block({9.9f, y, -7.2f}, {11.4f, y + 0.9f, -6.4f}, dark);
            plan.loot({-2.8f, y, 5.2f});
            plan.loot({2.4f, y, 5.6f});
            plan.loot({9.6f, y, -4.8f});
            plan.loot({9.6f, y, 0.4f});
        }
    }

    // Steps up to the door. They cover the high ones of the model.
    material_ = Material::kStone;
    constexpr int kOutside = 14;
    for (int i = 0; i <= kOutside; ++i) {
        const float top = -kFloor * static_cast<float>(i) / static_cast<float>(kOutside);
        const float from = i == 0 ? 7.2f : 9.35f + 0.36f * static_cast<float>(i - 1);
        plan.block({i == 0 ? -1.9f : -2.45f, -kFloor - 1.0f, from}, {i == 0 ? 1.95f : 2.45f, top - 0.004f, 9.35f + 0.36f * static_cast<float>(i)}, stone);
    }
    // Both sides of the arch.
    plan.block({-4.2f, -kFloor - 1.0f, 7.26f}, {-1.95f, 8.4f, 8.40f}, stone);
    plan.block({2.0f, -kFloor - 1.0f, 7.26f}, {3.85f, 8.4f, 8.40f}, stone);
    // What is solid below the roofs, so nobody falls into them from the sky.
    for (int i = 0; i < 12; ++i) {
        const float y = 17.2f + static_cast<float>(i);
        const float half = (30.4f - y) * 0.45f - 0.35f;
        plan.block({3.95f - half, y, -10.3f}, {3.95f + half, y + 1.0f, 4.0f}, dark);
    }
    for (int i = 0; i < 6; ++i) {
        const float y = 8.8f + static_cast<float>(i);
        const float half = (15.6f - y) * 0.56f - 0.4f;
        plan.block({-0.3f - half, y, 3.0f}, {-0.3f + half, y + 1.0f, 8.0f}, dark);
    }
    plan.block({7.8f, 8.8f, -7.4f}, {10.0f, 19.6f, 1.2f}, dark);
    plan.block({-0.4f, 20.0f, -4.9f}, {2.0f, 43.6f, -2.3f}, stone);
    plan.block({6.9f, 20.0f, -4.9f}, {9.1f, 33.0f, -2.3f}, stone);
    const auto pillar = [&](float x, float z, float radius, float top) {
        addPillar({place.x + x * kHauntedBig, place.z + z * kHauntedBig, radius * kHauntedBig, ground - 2.0f, ground + top * kHauntedBig});
    };
    pillar(-5.76f, -2.9f, 3.60f, 44.0f);
    pillar(-5.76f, -2.9f, 2.0f, 48.5f);
    pillar(-5.76f, -2.9f, 0.9f, 54.0f);
    pillar(-11.2f, 0.2f, 2.3f, 13.0f);
    pillar(6.2f, -14.0f, 2.4f, 17.0f);
    pillar(-2.7f, -11.8f, 2.4f, 17.0f);
    pillar(12.6f, -10.6f, 0.9f, 10.0f);
    for (const auto& post : kFence) {
        pillar(post[0], post[1], 0.48f, 2.9f);
    }
    for (const auto& part : kHauntedSolid) {
        const float low = ground + part[0] * kHauntedBig;
        const float high = ground + part[1] * kHauntedBig;
        if (part[5] == 0.0f) {
            addPillar({place.x + part[2] * kHauntedBig, place.z + part[3] * kHauntedBig, part[4] * kHauntedBig, low, high});
        } else {
            addBlock({place.x + part[2] * kHauntedBig, low, place.z + part[3] * kHauntedBig},
                     {place.x + (part[2] + part[4]) * kHauntedBig, high, place.z + (part[3] + part[5]) * kHauntedBig}, dark);
            blocks_.back().hidden = true;
        }
    }
    // The roof and a tower of the model reach into two corners of the rooms.
    material_ = Material::kPlaster;
    plan.block({-1.9f, 13.0f, 1.3f}, {-0.25f, 17.0f, 3.95f}, wall);
    for (int level = 0; level < 3; ++level) {
        plan.block({0.3f, kLevels[level], -10.1f}, {0.76f, kLevels[level + 1] - kSlab, -8.6f}, wall);
    }
    // Around it, where one looks for cover.
    plan.loot({9.2f, -kFloor, 12.6f});
    plan.loot({-9.6f, -kFloor, 13.0f});
    plan.loot({0.4f, -kFloor, -20.0f});
    reserve(place.x, place.z, 25.0f, 25.0f);
    crateStack(place.x + 28.5f, place.z + 8.0f, 3);
    crateStack(place.x - 28.5f, place.z - 6.0f, 2);
    // Dead trees and lanterns would be hidden by the woods: keep a wide clearing in front.
    reserve(place.x, place.z + 31.0f, 5.5f, 8.5f);
}

// A very large house with three floors, a stair in the middle hall and six rooms on every floor.
void WorldMap::mansion(float x, float z, int quarterTurns) {
    constexpr float kHx = 14.0f;
    constexpr float kHz = 9.0f;
    constexpr float kHigh = 4.0f;
    constexpr float kSlab = 0.2f;
    constexpr int kFloors = 3;
    constexpr int kSteps = 14;
    constexpr float kTread = 0.36f;
    const Color walls[] = {rgb(0xF4DFA0), rgb(0xF0C0A8), rgb(0xB4D4E4)};
    const Color roofs[] = {rgb(0x34507C), rgb(0xA03C2E), rgb(0x2E6A58)};
    const Color wall = walls[static_cast<int>(random() * 3.0f)];
    const Color roof = roofs[static_cast<int>(random() * 3.0f)];
    const Color stone = rgb(0xA8A6A0);
    const Color wood = rgb(0x9A6E48);
    const Color dark = rgb(0x5C3E2A);
    const Color inside = mix(wall, rgb(0xFFFFFF), 0.30f);
    const float ground = groundAt(x, z);
    const BuildingPlan plan(*this, {x, ground + 0.6f, z}, quarterTurns, kMansionBig);
    using Opening = BuildingPlan::Opening;
    const auto window = [](float middle, float half) { return Opening{middle - half, middle + half, 0.85f, 2.75f}; };
    material_ = Material::kStone;
    plan.block({-kHx - 0.2f, -2.4f, -kHz - 0.2f}, {kHx + 0.2f, 0.0f, kHz + 0.2f}, stone);
    // A porch on four columns over wide steps.
    plan.block({-4.4f, -2.4f, kHz}, {4.4f, -0.01f, kHz + 3.4f}, stone);
    for (int i = 1; i <= 6; ++i) {
        plan.block({-2.6f, -2.4f, kHz + 3.0f}, {2.6f, -0.01f - 0.26f * static_cast<float>(i), kHz + 3.4f + 0.40f * static_cast<float>(i)}, stone);
        for (const float side : {-1.0f, 1.0f}) {
            // The back doors have a few steps as well.
            plan.block({side * 9.0f - 1.2f, -2.4f, -kHz - 0.9f - 0.40f * static_cast<float>(i)}, {side * 9.0f + 1.2f, -0.01f - 0.26f * static_cast<float>(i - 1), -kHz}, stone);
        }
    }
    for (const float at : {-4.0f, -2.6f, 2.6f, 4.0f}) {
        plan.block({at - 0.24f, 0.0f, kHz + 2.7f}, {at + 0.24f, kHigh - 0.3f, kHz + 3.18f}, rgb(0xEDE8DC));
        plan.trim({at - 0.36f, 0.0f, kHz + 2.58f}, {at + 0.36f, 0.30f, kHz + 3.30f}, stone, Material::kStone);
        plan.trim({at - 0.36f, kHigh - 0.62f, kHz + 2.58f}, {at + 0.36f, kHigh - 0.3f, kHz + 3.30f}, stone, Material::kStone);
    }
    plan.block({-4.7f, kHigh - 0.3f, kHz}, {4.7f, kHigh, kHz + 3.5f}, stone);
    // The roof of the porch is a balcony with a stone rail.
    plan.block({-4.7f, kHigh, kHz + 3.3f}, {4.7f, kHigh + 0.95f, kHz + 3.5f}, rgb(0xEDE8DC));
    for (const float side : {-1.0f, 1.0f}) {
        plan.block({side * 4.6f - 0.1f, kHigh, kHz + 0.1f}, {side * 4.6f + 0.1f, kHigh + 0.95f, kHz + 3.3f}, rgb(0xEDE8DC));
    }

    for (int s = 0; s < kFloors; ++s) {
        const float y = kHigh * static_cast<float>(s);
        const float top = y + kHigh - kSlab;
        const bool last = s == kFloors - 1;
        material_ = Material::kPlaster;
        std::vector<Opening> front = {window(-11.6f, 0.95f), window(-8.0f, 0.95f)};
        front.push_back(s == 0 ? window(-3.2f, 0.6f) : window(-2.9f, 0.8f));
        front.push_back(s < 2 ? Opening{-1.2f, 1.2f, 0.0f, 2.85f, s == 0 ? 1 : 2} : window(0.0f, 0.95f));
        front.push_back(s == 0 ? window(3.2f, 0.6f) : window(2.9f, 0.8f));
        front.push_back(window(8.0f, 0.95f));
        front.push_back(window(11.6f, 0.95f));
        plan.wall(true, kHz, -kHx, kHx, y, top, front, wall);
        const auto back = [&](float middle) { return s == 0 ? Opening{middle - 0.8f, middle + 0.8f, 0.0f, 2.6f, 2} : window(middle, 0.9f); };
        plan.wall(true, -kHz, -kHx, kHx, y, top, {window(-12.0f, 0.7f), back(-9.0f), window(-6.0f, 0.7f), window(6.0f, 0.7f), back(9.0f), window(12.0f, 0.7f)}, wall);
        for (const float side : {-1.0f, 1.0f}) {
            plan.wall(false, side * kHx, -kHz, kHz, y, top, {window(-6.4f, 0.9f), window(-2.6f, 0.9f), window(2.6f, 0.9f), window(6.4f, 0.9f)}, wall);
            // The hall lies between two long walls, and every side has a front and a back room.
            plan.wall(false, side * 4.6f, -kHz + 0.11f, kHz - 0.11f, y, top, {{-4.0f, -2.4f, 0.0f, 2.6f}, {3.2f, 5.0f, 0.0f, 2.6f}}, inside);
            plan.wall(true, 0.0f, side > 0.0f ? 4.71f : -kHx + 0.11f, side > 0.0f ? kHx - 0.11f : -4.71f, y, top, {{side * 9.0f - 0.8f, side * 9.0f + 0.8f, 0.0f, 2.6f}}, inside);
        }
        // The slab above is open over the stairs. They run along the walls of the hall, left and right in turn.
        const float slabTop = top + kSlab;
        const float way = s % 2 == 0 ? -1.0f : 1.0f;
        const float x0 = way < 0.0f ? -4.49f : 2.49f;
        const float x1 = x0 + 2.0f;
        const float z0 = 5.0f - 7.4f - kTread * kSteps + 3.4f;
        const float z1 = z0 + kTread * (kSteps - 3);
        material_ = last ? Material::kPlaster : Material::kWood;
        const Color slab = last ? inside : wood;
        if (last) {
            plan.block({-kHx, top, -kHz}, {kHx, slabTop, kHz}, slab);
        } else {
            plan.block({-kHx, top, -kHz}, {kHx, slabTop, z0}, slab);
            plan.block({-kHx, top, z1}, {kHx, slabTop, kHz}, slab);
            plan.block({-kHx, top, z0}, {x0, slabTop, z1}, slab);
            plan.block({x1, top, z0}, {kHx, slabTop, z1}, slab);
            for (int i = 0; i < kSteps; ++i) {
                const float high = y + kHigh * static_cast<float>(i + 1) / static_cast<float>(kSteps);
                const float from = z0 + kTread * static_cast<float>(kSteps - 1 - i);
                plan.block({x0, high - 0.30f, from}, {x1, high, from + kTread}, dark);
            }
            // A rail beside the hole.
            const float rail = way < 0.0f ? x1 : x0;
            plan.block({rail - 0.05f, slabTop + 0.85f, z0}, {rail + 0.05f, slabTop + 0.95f, z1}, dark);
            for (int i = 0; i <= 10; ++i) {
                const float at = z0 + (z1 - z0) * static_cast<float>(i) / 10.0f;
                plan.trim({rail - 0.03f, slabTop, at - 0.03f}, {rail + 0.03f, slabTop + 0.85f, at + 0.03f}, dark, Material::kWood);
            }
        }
        plan.trim({-1.1f, y, -7.6f}, {1.1f, y + 0.02f, 8.4f}, rgb(0x8C2E34), Material::kCloth);
        material_ = Material::kWood;
        for (const float side : {-1.0f, 1.0f}) {
            // Front room: table and shelf. Back room: bed or sofa and a wardrobe.
            const auto box = [&](float ax, float ay, float az, float bx, float by, float bz, Color paint) {
                plan.block({std::min(side * ax, side * bx), y + ay, az}, {std::max(side * ax, side * bx), y + by, bz}, paint);
            };
            box(10.6f, 0.70f, 3.0f, 12.6f, 0.82f, 6.2f, wood);
            box(11.4f, 0.0f, 4.2f, 11.8f, 0.70f, 5.0f, dark);
            box(4.85f, 0.0f, 6.0f, 5.40f, 2.1f, 8.4f, dark);
            box(10.9f, 0.0f, -2.6f, 13.7f, 0.50f, -0.5f, random() < 0.5f ? rgb(0x54708C) : rgb(0x7E4A44));
            box(12.9f, 0.50f, -2.4f, 13.6f, 0.68f, -0.7f, rgb(0xF2F0EA));
            box(4.85f, 0.0f, -8.0f, 5.45f, 2.2f, -6.0f, wood);
            plan.loot({side * 8.0f, y, 5.0f});
            plan.loot({side * 6.6f, y, 2.4f});
            plan.loot({side * 7.4f, y, -4.6f});
            plan.loot({side * 11.4f, y, -5.8f});
        }
        plan.loot({way * 0.2f, y, -6.6f});
        plan.loot({-way * 2.6f, y, 3.4f});
    }
    const float roofTop = kHigh * static_cast<float>(kFloors);
    // Corner stones, a base, lines between the floors.
    for (const float sx : {-1.0f, 1.0f}) {
        for (const float sz : {-1.0f, 1.0f}) {
            plan.trim({sx * kHx - 0.30f, 0.0f, sz * kHz - 0.30f}, {sx * kHx + 0.30f, roofTop - kSlab, sz * kHz + 0.30f}, stone, Material::kStone);
        }
    }
    for (int s = 1; s <= kFloors; ++s) {
        const float y = kHigh * static_cast<float>(s);
        const float out = s == kFloors ? 0.55f : 0.20f;
        for (const float side : {-1.0f, 1.0f}) {
            plan.trim({-kHx - out, y - 0.26f, side * kHz - out}, {kHx + out, y - 0.02f, side * kHz + out}, stone, Material::kStone);
            plan.trim({side * kHx - out, y - 0.26f, -kHz}, {side * kHx + out, y - 0.02f, kHz}, stone, Material::kStone);
        }
    }
    // Rows of tiles up to the ridge, with two chimneys.
    material_ = Material::kPlaster;
    constexpr int kRows = 11;
    for (int i = 0; i < kRows; ++i) {
        const float in = -0.8f + 0.82f * static_cast<float>(i);
        plan.block({-kHx + in, roofTop + 0.36f * static_cast<float>(i), -kHz + in}, {kHx - in, roofTop + 0.36f * static_cast<float>(i + 1), kHz - in},
                   i % 2 == 0 ? roof : mix(roof, rgb(0x000000), 0.10f));
    }
    material_ = Material::kStone;
    for (const float side : {-1.0f, 1.0f}) {
        plan.block({side * 9.0f - 0.55f, roofTop, -3.4f}, {side * 9.0f + 0.55f, roofTop + 4.6f, -2.4f}, rgb(0x8A6A5C));
        plan.trim({side * 9.0f - 0.68f, roofTop + 4.4f, -3.53f}, {side * 9.0f + 0.68f, roofTop + 4.62f, -2.27f}, stone, Material::kStone);
    }
    const Vec3 a = plan.at({-kHx, 0.0f, -kHz});
    const Vec3 b = plan.at({kHx, roofTop, kHz});
    buildings_.push_back({{std::min(a.x, b.x), a.y, std::min(a.z, b.z)}, {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, wall, roof, kHigh * kMansionBig});
    const Vec3 front = plan.at({0.0f, 0.0f, kHz + 4.0f});
    reserve((a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f, std::fabs(a.x - b.x) * 0.5f + 1.9f, std::fabs(a.z - b.z) * 0.5f + 1.9f);
    reserve(front.x, front.z, 6.3f, 6.3f);
}

void WorldMap::buildMansion(const Place& place) {
    // The door looks to the nearest road.
    const float to[4][2] = {{0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {-1.0f, 0.0f}};
    int turns = 0;
    float best = 1.0e9f;
    for (int i = 0; i < 4; ++i) {
        const float d = roadDistance(place.x + to[i][0] * 18.0f, place.z + to[i][1] * 18.0f);
        if (d < best) {
            best = d;
            turns = i;
        }
    }
    mansion(place.x, place.z, turns);
    // Garden houses and boxes around it.
    const float reach = place.radius - 9.5f;
    for (int i = 0; i < 4; ++i) {
        const float a = (static_cast<float>(turns) * -0.5f + 0.25f + 0.5f * static_cast<float>(i)) * kPi;
        const float px = place.x + std::cos(a) * reach;
        const float pz = place.z + std::sin(a) * reach;
        if (i < 2 && isFree(px, pz, 9.2f, 9.2f, 1.0f) && isLevel(px, pz, 10.6f, 10.6f)) {
            house(px, pz, 11.6f, 9.6f, 1 + i, static_cast<int>(random() * 4.0f));
        } else {
            crateStack(px, pz, 2 + i % 2);
        }
    }
}

void WorldMap::buildSpot(const MapPlan::Spot& spot, const Place& place) {
    switch (spot.kind) {
        case MapPlan::Kind::kTown: buildTown(place, spot.houses, spot.storeys); break;
        case MapPlan::Kind::kHarbor: buildHarbor(place); break;
        case MapPlan::Kind::kTemple: buildTemple(place); break;
        case MapPlan::Kind::kCamp: buildCamp(place); break;
        case MapPlan::Kind::kFarm: buildFarm(place); break;
        case MapPlan::Kind::kLighthouse: buildLighthouse(place); break;
        case MapPlan::Kind::kSignal: buildSignalHill(place); break;
        case MapPlan::Kind::kPhum: buildKhmerPhum(place); break;
        case MapPlan::Kind::kLake: break;
        case MapPlan::Kind::kMansion: buildMansion(place); break;
        case MapPlan::Kind::kHaunted: buildHaunted(place); break;
    }
}

void WorldMap::generate(Kind kind, const MapPlan& plan) {
    kind_ = kind;
    plan_ = kind == Kind::kWaiting ? MapPlan::lighthouse() : plan;
    state_ = plan_.seed;
    // Whole pieces of 64 meters.
    cells_ = kind == Kind::kWaiting ? 240 : std::clamp(static_cast<int>(std::lround(15.0f * plan_.scale)) * 16, 240, 400);
    blocks_.clear();
    trims_.clear();
    panes_.clear();
    parking_.clear();
    boats_.clear();
    doors_.clear();
    doorStates_.clear();
    flow_.clear();
    if (kind == Kind::kIsland && plan_.river.size() >= 2) {
        // A soft line through all points.
        const auto& p = plan_.river;
        for (std::size_t i = 0; i + 1 < p.size(); ++i) {
            const MapPlan::Point& a = p[i > 0 ? i - 1 : 0];
            const MapPlan::Point& b = p[i];
            const MapPlan::Point& c = p[i + 1];
            const MapPlan::Point& d = p[std::min(i + 2, p.size() - 1)];
            for (int k = 0; k < 6; ++k) {
                const float t = static_cast<float>(k) / 6.0f;
                const auto bend = [t](float p0, float p1, float p2, float p3) {
                    return 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
                };
                flow_.push_back({bend(a.x, b.x, c.x, d.x), bend(a.z, b.z, c.z, d.z)});
            }
        }
        flow_.push_back(p.back());
    }
    pillars_.clear();
    decorations_.clear();
    buildings_.clear();
    models_.clear();
    footprints_.clear();
    lootSpots_.clear();
    stands_.clear();
    petals_.clear();
    weaponStands_.clear();
    buckets_.assign(static_cast<std::size_t>(buckets() * buckets()), {});
    places_.clear();
    for (const MapPlan::Spot& spot : plan_.spots) {
        places_.push_back({spot.name.c_str(), spot.x, spot.z, spot.radius, spot.height});
    }
    if (kind == Kind::kWaiting) {
        places_ = {{"Waiting Island", 0.0f, 0.0f, 44.0f, 2.9f}};
    }
    heights_.resize(static_cast<std::size_t>((cells_ + 1) * (cells_ + 1)));
    for (int row = 0; row <= cells_; ++row) {
        for (int column = 0; column <= cells_; ++column) {
            heights_[static_cast<std::size_t>(row * (cells_ + 1) + column)] =
                shapeAt(static_cast<float>(column) * kCell - halfSize(),
                        static_cast<float>(row) * kCell - halfSize());
        }
    }
    if (kind == Kind::kWaiting) {
        chooseBoats();
        buildWaitingIsland(places_[0]);
        choosePlacesToPark();
        scatterNature();
        return;
    }
    if (hasRiver()) {
        buildBridges();
        chooseBoats();
    }
    for (std::size_t i = 0; i < plan_.spots.size(); ++i) {
        buildSpot(plan_.spots[i], places_[i]);
    }
    plantGardens();
    scatterHouses();
    choosePlacesToPark();
    scatterNature();
    scatterLoot();
}

// Things also lie outside: in the gardens and streets of every place, along the roads and here and there in the wild.
void WorldMap::scatterLoot() {
    const auto tryPlace = [this](float x, float z, float apart) {
        if (std::hypot(x, z) > swimRadius() * 0.92f || groundAt(x, z) < 0.9f || groundNormalAt(x, z).y < 0.93f || !isFree(x, z, 0.5f, 0.5f, 0.35f)) {
            return false;
        }
        const Vec3 at{x, groundAt(x, z), z};
        const Vec3 free = pushOut(at, 0.6f, 1.6f, 0.3f);
        if (std::hypot(free.x - x, free.z - z) > 0.02f || std::fabs(floorAt(x, z, 0.3f, at.y + 1.0f) - at.y) > 0.08f) {
            return false;
        }
        const bool crowded = std::any_of(lootSpots_.begin(), lootSpots_.end(), [&](const Vec3& s) { return std::fabs(s.x - x) < apart && std::fabs(s.z - z) < apart; });
        if (!crowded) {
            lootSpots_.push_back(at);
        }
        return !crowded;
    };
    for (const Place& place : places_) {
        int left = std::clamp(static_cast<int>(place.radius * 0.30f), 6, 26);
        for (int tries = 0; tries < 400 && left > 0; ++tries) {
            const float a = random() * 2.0f * kPi;
            const float r = place.radius * 1.05f * std::sqrt(random());
            left -= tryPlace(place.x + std::cos(a) * r, place.z + std::sin(a) * r, 5.0f) ? 1 : 0;
        }
    }
    int left = static_cast<int>(26.0f * scale());
    for (int tries = 0; tries < 2000 && left > 0 && !plan_.roads.empty(); ++tries) {
        const MapPlan::Road& road = plan_.roads[static_cast<std::size_t>(random() * static_cast<float>(plan_.roads.size()))];
        const float t = random();
        const float size = std::max(1.0f, std::hypot(road.x1 - road.x0, road.z1 - road.z0));
        const float side = (random() < 0.5f ? -1.0f : 1.0f) * (4.0f + 5.0f * random());
        left -= tryPlace(road.x0 + (road.x1 - road.x0) * t - (road.z1 - road.z0) / size * side, road.z0 + (road.z1 - road.z0) * t + (road.x1 - road.x0) / size * side, 16.0f) ? 1 : 0;
    }
    left = static_cast<int>(30.0f * scale());
    for (int tries = 0; tries < 2000 && left > 0; ++tries) {
        const float a = random() * 2.0f * kPi;
        const float r = halfSize() * std::sqrt(random());
        left -= tryPlace(std::cos(a) * r, std::sin(a) * r, 24.0f) ? 1 : 0;
    }
}

}  // namespace totoyo
