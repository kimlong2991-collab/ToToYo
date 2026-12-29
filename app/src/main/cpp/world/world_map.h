#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/color.h"
#include "core/material.h"
#include "core/vec3.h"
#include "world/map_plan.h"

namespace totoyo {

// A solid block with straight sides. Walls, floors, stairs and furniture are made of these.
struct Block {
    Vec3 low;
    Vec3 high;
    Color color;
    Material material = Material::kPlaster;
    bool hidden = false;  // solid, but a model shows it
};

// A solid upright cylinder: tree trunks, rocks, posts.
struct Pillar {
    float x = 0.0f;
    float z = 0.0f;
    float radius = 0.0f;
    float bottom = 0.0f;
    float top = 0.0f;
};

// Something drawn with a model. Its solid part, if any, is a Pillar or a Block.
struct Decoration {
    enum class Kind { kPine, kPalm, kRoundTree, kBlossom, kRock, kBush, kLighthouse, kMast,
                      kKhmerRoof, kSugarPalm, kBanana, kJar, kHay,
                      kJacaranda, kSakura, kTulips, kLotus };
    Kind kind = Kind::kPine;
    Vec3 place;
    float size = 1.0f;
    float turn = 0.0f;
    int seed = 0;
};

// The outside of a whole building, drawn instead of its blocks when it is far away.
// A place where a model from a file stands. Its rooms and walls are blocks.
struct Landmark {
    Vec3 place;
    float turn = 0.0f;
    float radius = 0.0f;
    float scale = 1.0f;
};

// One leaf of a door. It turns around its hinge. The match opens, closes and breaks it.
struct Door {
    Vec3 low;    // the closed leaf
    Vec3 high;
    Vec3 hinge;  // at its lower end
    float turn = 0.0f;     // around y when closed: the leaf reaches along +x from the hinge
    float swing = 1.0f;    // where it opens to: 1 or -1
    float width = 1.0f;
    int other = -1;        // the second leaf of a wide door
    int style = 0;
};
enum class DoorState : uint8_t { kClosed, kOpen, kBroken };

struct Building {
    Vec3 low;
    Vec3 high;
    Color wall;
    Color roof;
    float storey = 4.0f;  // from floor to floor
};

// Where a straight line first touches the world.
struct RayHit {
    float distance = 0.0f;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    bool hit = false;
    bool ground = false;
    int door = -1;  // which one was hit
};

struct Place {
    const char* name;
    float x;
    float z;
    float radius;
    float height;
};

// The island: ground, buildings and trees, and what the player can stand on or bump into.
// It has no drawing code. The same seed always gives the same island.
//
// Units are meters. y is up, the sea is at y = 0, north is -z and east is +x.
class WorldMap {
public:
    WorldMap() = default;
    // Names of places point into the plan, so an island is never copied.
    WorldMap(const WorldMap&) = delete;
    WorldMap& operator=(const WorldMap&) = delete;

    static constexpr float kCell = 4.0f;
    // How many there are per side. Large islands have more.
    int cells() const { return cells_; }
    // The map goes from - to + this.
    float halfSize() const { return kCell * static_cast<float>(cells_) * 0.5f; }
    // 1 for an island of the usual size.
    float scale() const { return static_cast<float>(cells_) / 240.0f; }

    // The island of the match, or the small one where players wait for it.
    enum class Kind { kIsland, kWaiting };
    void generate(Kind kind = Kind::kIsland, const MapPlan& plan = MapPlan::lighthouse());
    const MapPlan& plan() const { return plan_; }
    // Everything that can be reached is closer to the middle than this.
    float landRadius() const { return kind_ == Kind::kWaiting ? 92.0f : 352.0f * scale(); }
    // Nobody gets further out into the sea.
    float swimRadius() const { return landRadius() + 48.0f; }
    bool ready() const { return !heights_.empty(); }

    // Height of the ground exactly as it is drawn, without buildings.
    float groundAt(float x, float z) const;
    Vec3 groundNormalAt(float x, float z) const;
    // Softer than groundNormalAt, for light on the ground.
    Vec3 smoothNormalAt(float x, float z) const;
    Color groundColor(float x, float z) const;
    bool grassGrowsAt(float x, float z) const;
    float cornerHeight(int column, int row) const;
    // How many petals lie here, from 0 to 1: violet ones in x, pink ones in y.
    Vec3 petalsAt(float x, float z) const;

    // Highest thing to stand on at this place that is not above limit.
    float floorAt(float x, float z, float radius, float limit) const;
    // The road on a bridge, or false if none is here.
    bool bridgeAt(float x, float z, float* height) const;
    // How far the middle of the river is. Very far if there is none.
    float riverDistance(float x, float z) const;
    float riverWidth() const { return plan_.riverWidth; }
    bool hasRiver() const { return !plan_.river.empty() && kind_ == Kind::kIsland; }
    // Lowest thing above the head: the bottom of a block that is higher than from.
    float ceilingAt(float x, float z, float radius, float from) const;
    // Moves the upright cylinder out of everything solid. Blocks with a top at or below
    // feet + step do not push, because they can be stepped on.
    // Something solid is where somebody with this radius and height would stand. Things up to step are walked over.
    bool inTheWay(Vec3 feet, float radius, float height, float step) const;
    Vec3 pushOut(Vec3 feet, float radius, float height, float step) const;
    // How far a small ball gets from one point towards another, from 0 to 1.
    float clearPath(Vec3 from, Vec3 to, float radius) const;

    // direction must have a length of 1.
    RayHit cast(Vec3 from, Vec3 direction, float range) const;

    // Free places on floors where things can lie.
    const std::vector<Vec3>& lootSpots() const { return lootSpots_; }
    // Places that show every weapon. Only on the waiting island.
    const std::vector<Vec3>& weaponStands() const { return weaponStands_; }
    // Free places outside for the training targets, with the way they face.
    struct Stand {
        Vec3 place;
        float turn;
    };
    const std::vector<Stand>& targetStands() const { return stands_; }
    // Free places beside roads where cars and motorcycles stand.
    const std::vector<Stand>& parkingPlaces() const { return parking_; }
    // Free places on the water at the banks, where boats lie.
    const std::vector<Stand>& boatPlaces() const { return boats_; }
    // How deep the water is here. 0 on land.
    float waterDepthAt(float x, float z) const;

    const std::vector<Block>& blocks() const { return blocks_; }
    // Frames and edges that are drawn but too small to bump into.
    const std::vector<Block>& trims() const { return trims_; }
    // Window panes. They can be seen through and shot through, but nobody climbs through them.
    const std::vector<Block>& panes() const { return panes_; }
    // Panes that a bullet goes through, or that are near an explosion. Which ones are broken already is
    // known by the match.
    struct PaneHit {
        uint32_t pane = 0;
        Vec3 place;
    };
    void panesOnWay(Vec3 from, Vec3 way, float range, std::vector<PaneHit>* hits) const;
    void panesNear(Vec3 place, float radius, std::vector<PaneHit>* hits) const;
    const std::vector<Door>& doors() const { return doors_; }
    // Doors are the only thing of an island that changes. Closed ones are walls for everybody.
    DoorState doorState(std::size_t door) const { return doorStates_[door]; }
    void setDoor(std::size_t door, DoorState state) const { doorStates_[door] = state; }
    void closeDoors() const { doorStates_.assign(doors_.size(), DoorState::kClosed); }
    // Doors with a leaf nearer than radius, seen from above, at the height of somebody who stands there.
    void doorsNear(Vec3 feet, float radius, std::vector<uint32_t>* found) const;
    // While this lives, doors stop nobody: the way finding walks through them.
    class WithoutDoors {
    public:
        explicit WithoutDoors(const WorldMap& world) : world_(world), before_(world.doorsStop_) { world_.doorsStop_ = false; }
        ~WithoutDoors() { world_.doorsStop_ = before_; }
        WithoutDoors(const WithoutDoors&) = delete;
        WithoutDoors& operator=(const WithoutDoors&) = delete;
    private:
        const WorldMap& world_;
        bool before_;
    };
    const std::vector<Decoration>& decorations() const { return decorations_; }
    const std::vector<Building>& buildings() const { return buildings_; }
    const std::vector<Landmark>& models() const { return models_; }
    const std::vector<Place>& places() const { return places_; }

private:
    friend class BuildingPlan;

    struct Bucket {
        std::vector<uint32_t> blocks;
        std::vector<uint32_t> pillars;
        std::vector<uint32_t> panes;
        std::vector<uint32_t> doors;
    };
    struct Footprint {
        float x, z, halfX, halfZ;
    };
    static constexpr float kBucketSize = 16.0f;
    int buckets() const { return cells_ / 4; }

    float random();
    float shapeAt(float x, float z) const;
    float roadDistance(float x, float z) const;
    // No part of the ground there would come up through a floor, and none is far below it.
    bool isLevel(float x, float z, float halfX, float halfZ) const;
    bool isFree(float x, float z, float halfX, float halfZ, float margin) const;
    void scatterLoot();
    void reserve(float x, float z, float halfX, float halfZ);

    void addBlock(Vec3 low, Vec3 high, Color color);
    void addPillar(const Pillar& pillar);
    void addPane(const Block& pane);
    void addDoor(Door door);
    bool doorStops(uint32_t door) const { return doorsStop_ && doorStates_[door] == DoorState::kClosed; }
    bool nearRiver(float x, float z, float room) const;
    void buildBridges();
    void chooseBoats();
    void forBuckets(float x, float z, float radius,
                    const std::function<void(const Bucket&)>& visit) const;

    void buildTown(const Place& place, int houses, int mostStoreys);
    void buildHarbor(const Place& place);
    void buildTemple(const Place& place);
    void buildCamp(const Place& place);
    void buildFarm(const Place& place);
    void buildLighthouse(const Place& place);
    void buildHaunted(const Place& place);
    void buildMansion(const Place& place);
    void mansion(float x, float z, int quarterTurns);
    void buildSignalHill(const Place& place);
    void buildKhmerPhum(const Place& place);
    // A wooden house on stilts, with stairs to a porch. The stairs look to +z before turning.
    void khmerHouse(float x, float z, int quarterTurns);
    void fence(float x0, float z0, float x1, float z1);
    // Large flowering trees on both sides of a road, from one point to another.
    void avenue(float x0, float z0, float x1, float z1, Decoration::Kind kind);
    bool flowerTree(Decoration::Kind kind, float x, float z, float size);
    // Rows of tulips, each in one color.
    void tulipField(float x, float z, int columns, int rows);
    // Lotus on the water of a lake.
    void plantLotus(float x, float z, float radius, int most);
    void buildSpot(const MapPlan::Spot& spot, const Place& place);
    void plantGardens();
    void spreadPetals();
    void buildWaitingIsland(const Place& place);
    void scatterHouses();
    void choosePlacesToPark();
    void scatterNature();
    void house(float x, float z, float width, float depth, int storeys, int quarterTurns);
    void warehouse(float x, float z, int quarterTurns);
    void crateStack(float x, float z, int count);

    Kind kind_ = Kind::kIsland;
    int cells_ = 240;
    MapPlan plan_;
    std::vector<float> heights_;
    std::vector<Block> blocks_;
    std::vector<Block> trims_;
    std::vector<Block> panes_;
    Material material_ = Material::kPlaster;  // of the next blocks
    std::vector<Pillar> pillars_;
    std::vector<Decoration> decorations_;
    std::vector<Building> buildings_;
    std::vector<Landmark> models_;
    std::vector<Place> places_;
    std::vector<Vec3> lootSpots_;
    std::vector<Stand> stands_;
    std::vector<Vec3> weaponStands_;
    std::vector<Stand> parking_;
    std::vector<Stand> boats_;
    std::vector<Door> doors_;
    mutable std::vector<DoorState> doorStates_;
    mutable bool doorsStop_ = true;
    std::vector<MapPlan::Point> flow_;  // the river as a soft line
    std::vector<Footprint> footprints_;
    std::vector<Bucket> buckets_;
    int petalCells() const { return cells_ * 2; }  // 2 meters each
    std::vector<uint8_t> petals_;                   // two values for each cell
    uint32_t state_ = 1;
};

}  // namespace totoyo
