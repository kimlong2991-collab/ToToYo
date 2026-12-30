#include "game/battle.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kPickupReach = 2.0f;
constexpr float kFuse = 2.6f;
constexpr float kFlySeconds = 0.42f;
constexpr float kBlast = 7.5f;
constexpr float kBlastDamage = 130.0f;
constexpr float kWakeSeconds = 0.45f;
constexpr float kLineSeconds = 0.09f;

// How the bullets of a gun look on their way.
struct Trail {
    float speed;
    float tail;
    float thick;
    float bullet;
    bool wake;
};
Trail trailOf(const Gun& gun) {
    switch (gun.section) {
        case Section::kSG: return {170.0f, 2.4f, 0.9f, 1.15f, false};
        case Section::kSMG: return {270.0f, 4.0f, 0.85f, 0.95f, false};
        case Section::kPistol: return {240.0f, 4.5f, 0.95f, 1.0f, false};
        case Section::kLMG: return {290.0f, 8.0f, 1.45f, 1.25f, false};
        case Section::kDMR: return {400.0f, 11.0f, 1.3f, 1.4f, true};
        case Section::kSR: return {520.0f, 16.0f, 1.6f, 1.8f, true};
        default: return {310.0f, 7.0f, 1.2f, 1.2f, false};
    }
}

// Turns +z to the direction.
Mat4 along(Vec3 direction) {
    return Mat4::rotationY(std::atan2(direction.x, direction.z)) *
           Mat4::rotationX(-std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
}

Mat4 evenly(float size) {
    return Mat4::scaling({size, size, size});
}

float segmentGap(Vec3 from, Vec3 direction, Vec3 low, Vec3 high, float* at) {
    // Nearest distance between a line and an upright piece of a post.
    float best = 1e9f;
    constexpr int kParts = 8;
    for (int i = 0; i <= kParts; ++i) {
        const Vec3 p = mix(low, high, static_cast<float>(i) / kParts);
        const float t = std::max(0.0f, dot(p - from, direction));
        const float gap = length(from + direction * t - p);
        if (gap < best) {
            best = gap;
            *at = t;
        }
    }
    return best;
}

constexpr float kSizes[kLootCount] = {1.0f, 1.6f, 1.25f, 1.15f, 2.2f, 1.15f, 1.7f, 1.0f, 1.8f,
                                      1.0f, 1.15f, 1.15f, 1.15f, 1.15f, 1.15f};

const Mesh& modelOf(const BattleModels& models, Loot loot, int amount, int gun, std::size_t packDesign) {
    switch (loot) {
        case Loot::kMainGun:
        case Loot::kSideGun:
        case Loot::kMeleeGun: return models.gear.gun(gun < 0 ? firstGunOf(loot) : gun);
        case Loot::kRifleAmmo: return models.gear[Gear::kRifleAmmo];
        case Loot::kPistolAmmo: return models.gear[Gear::kPistolAmmo];
        case Loot::kShellAmmo: return models.gear[Gear::kShellAmmo];
        case Loot::kHeavyAmmo: return models.gear[Gear::kHeavyAmmo];
        case Loot::kArrowAmmo: return models.gear[Gear::kArrowAmmo];
        case Loot::kCellAmmo: return models.gear[Gear::kCellAmmo];
        case Loot::kRocketAmmo: return models.gear[Gear::kRocketAmmo];
        case Loot::kGrenade: return models.gear[Gear::kGrenade];
        case Loot::kMedkit: return models.gear[Gear::kMedkit];
        case Loot::kDrink: return models.gear[Gear::kDrink];
        case Loot::kScope:
            return models.gear[Inventory::scopeOf(amount) == 0 ? Gear::kHolo : static_cast<Gear>(static_cast<int>(Gear::kScope2) + Inventory::scopeOf(amount) - 1)];
        case Loot::kBackpack: break;
    }
    return models.gear.backpack(packDesign, amount);
}

float fallOf(Shot shot) {
    switch (shot) {
        case Shot::kArrow: return 7.0f;
        case Shot::kKnife: return 8.0f;
        case Shot::kShell: return 4.0f;
        case Shot::kLob: return 14.0f;
        case Shot::kSticky: return 13.0f;
        case Shot::kMist: return 11.0f;
        case Shot::kGravity: return 5.0f;
        case Shot::kFirework: return 2.0f;
        default: return 0.0f;
    }
}

}  // namespace

const char* lootName(Loot loot, int gun) {
    if (isGun(loot)) {
        return gunOf(gun < 0 ? firstGunOf(loot) : gun).name;
    }
    constexpr const char* kNames[kLootCount] = {"", "", "Rifle ammo", "Light ammo", "Grenade", "Medkit", "Energy drink", "Backpack", "Scope",
                                                "", "Shells", "Heavy ammo", "Arrows", "Energy cells", "Rockets"};
    return kNames[static_cast<std::size_t>(loot)];
}

Sound soundOf(const Gun& gun) {
    switch (gun.sound) {
        case GunSound::kPistol: return Sound::kPistol;
        case GunSound::kSmg: return Sound::kSmg;
        case GunSound::kShotgun: return Sound::kShotgun;
        case GunSound::kSniper: return Sound::kSniper;
        case GunSound::kHeavy: return Sound::kHeavy;
        case GunSound::kEnergy: return Sound::kEnergy;
        case GunSound::kPlasma: return Sound::kPlasma;
        case GunSound::kBow: return Sound::kBow;
        case GunSound::kLauncher: return Sound::kLauncher;
        case GunSound::kSwing: return Sound::kSwing;
        case GunSound::kThrow: return Sound::kThrow;
        case GunSound::kRifle: break;
    }
    return Sound::kRifle;
}

std::vector<LootItem> spreadLoot(const WorldMap& world, uint32_t seed) {
    uint32_t state = seed * 2654435761u + 12345u;
    const auto random = [&state] {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state >> 8) / 16777216.0f;
    };
    std::vector<LootItem> items;
    const auto addGun = [&](int id, Vec3 place, bool withAmmo) {
        const Gun& gun = gunOf(id);
        items.push_back({lootOf(gun.slot), gun.magazine, place, false, id});
        // A gun never lies alone.
        if (withAmmo && gun.ammo != Ammo::kNone) {
            const int pile = kAmmoPiles[static_cast<std::size_t>(gun.ammo)];
            items.push_back({lootOf(gun.ammo), pile, place + Vec3{0.55f, 0.0f, 0.20f}, false});
        }
    };
    // The waiting island shows every weapon.
    for (std::size_t i = 0; i < world.weaponStands().size() && i + 1 < kGunCount; ++i) {
        addGun(static_cast<int>(i) + 1, world.weaponStands()[i], false);
    }
    // Guns by how rare they are. The best ones come only with the airdrop.
    std::vector<int> ground;
    for (std::size_t i = 1; i < kGunCount; ++i) {
        if (kGuns[i].grade != Grade::kLegendary) {
            ground.push_back(static_cast<int>(i));
        }
    }
    const auto chooseGun = [&] {
        constexpr float kPart[] = {1.0f, 0.42f, 0.14f};
        float sum = 0.0f;
        for (const int id : ground) {
            sum += kPart[static_cast<int>(gunOf(id).grade)];
        }
        float roll = random() * sum;
        for (const int id : ground) {
            roll -= kPart[static_cast<int>(gunOf(id).grade)];
            if (roll <= 0.0f) {
                return id;
            }
        }
        return ground.back();
    };
    struct Share {
        Loot loot;
        int amount;
        float part;
    };
    // The parts add up to 1. The first one stands for all guns, the second for all ammo.
    constexpr std::array<Share, 7> kShares{{
        {Loot::kMainGun, 0, 0.33f},
        {Loot::kRifleAmmo, 0, 0.21f},
        {Loot::kGrenade, 1, 0.08f},
        {Loot::kMedkit, 1, 0.09f},
        {Loot::kDrink, 2, 0.07f},
        {Loot::kBackpack, 1, 0.09f},
        {Loot::kScope, 1, 0.13f},
    }};
    // Mixes the places, so rare things are in other houses every time.
    std::vector<Vec3> spots = world.lootSpots();
    for (std::size_t i = spots.size(); i > 1; --i) {
        std::swap(spots[i - 1], spots[static_cast<std::size_t>(random() * static_cast<float>(i))]);
    }
    std::size_t number = 0;
    // Many places have a second thing beside the first one.
    const std::size_t first = spots.size();
    for (std::size_t i = 0; i < first && world.weaponStands().empty(); ++i) {
        const float a = random() * 2.0f * kPi;
        if (random() > 0.62f) {
            continue;
        }
        const Vec3 way{std::cos(a) * 1.15f, 0.0f, std::sin(a) * 1.15f};
        const Vec3 up{0.0f, 0.5f, 0.0f};
        const Vec3 to = spots[i] + way;
        if (world.clearPath(spots[i] + up, to + up, 0.28f) >= 1.0f && std::fabs(world.floorAt(to.x, to.z, 0.1f, to.y + 0.6f) - to.y) < 0.12f) {
            spots.push_back({to.x, world.floorAt(to.x, to.z, 0.1f, to.y + 0.6f), to.z});
        }
    }
    for (const Vec3 spot : spots) {
        const Vec3 place = spot + Vec3{(random() - 0.5f) * 0.5f, 0.0f, (random() - 0.5f) * 0.5f};
        const std::size_t turn = number++;
        // On the big island the first places get one of each gun that can lie on the ground, then one of
        // each other thing.
        const bool all = world.weaponStands().empty();
        if (all && turn < ground.size()) {
            addGun(ground[turn], place, true);
            continue;
        }
        const std::size_t after = all ? turn - ground.size() : turn;
        if (after < kAmmoCount) {
            items.push_back({lootOf(static_cast<Ammo>(after)), kAmmoPiles[after], place, false});
            continue;
        }
        std::size_t kind = after - kAmmoCount + 2;
        const bool sure = kind < kShares.size();
        if (!sure) {
            if (random() > 0.94f) {
                continue;
            }
            float roll = random();
            for (kind = 0; kind + 1 < kShares.size() && roll >= kShares[kind].part; ++kind) {
                roll -= kShares[kind].part;
            }
        }
        if (kind == 0) {
            addGun(chooseGun(), place, true);
            continue;
        }
        if (kind == 1) {
            constexpr std::array<float, kAmmoCount> kPart{0.24f, 0.32f, 0.10f, 0.12f, 0.06f, 0.11f, 0.05f};
            std::size_t ammo = 0;
            float roll = random();
            for (; ammo + 1 < kAmmoCount && roll >= kPart[ammo]; ++ammo) {
                roll -= kPart[ammo];
            }
            items.push_back({lootOf(static_cast<Ammo>(ammo)), kAmmoPiles[ammo], place, false});
            continue;
        }
        int amount = kShares[kind].amount;
        if (kShares[kind].loot == Loot::kBackpack || kShares[kind].loot == Loot::kScope) {
            // Better backpacks and scopes are rare. One of the best is on every map.
            const float roll = random();
            amount = sure || roll > 0.85f ? 3 : roll > 0.55f ? 2 : 1;
            if (kShares[kind].loot == Loot::kScope) {
                // From x1 to x8.
                constexpr float kParts[] = {0.22f, 0.21f, 0.18f, 0.16f, 0.08f, 0.07f, 0.04f};
                float left = roll;
                int scope = 0;
                for (; scope < Inventory::kBestScope && left >= kParts[scope]; ++scope) {
                    left -= kParts[scope];
                }
                amount = Inventory::amountOf(sure ? Inventory::kBestScope : scope);
            }
        }
        items.push_back({kShares[kind].loot, amount, place, false});
    }
    return items;
}

float Target::cast(Vec3 from, Vec3 direction, bool* head) const {
    float at = 0.0f;
    const Vec3 face = place + Vec3{0.0f, 1.66f, 0.0f};
    if (segmentGap(from, direction, face, face, &at) < 0.17f) {
        *head = true;
        return at;
    }
    *head = false;
    if (segmentGap(from, direction, place + Vec3{0.0f, 0.62f, 0.0f}, place + Vec3{0.0f, 1.28f, 0.0f},
                   &at) < 0.27f) {
        return at;
    }
    return -1.0f;
}

void BattleModels::build() {
    gear.build();
    const auto make = [](Mesh& mesh, const auto& shape) {
        MeshBuilder builder;
        shape(builder);
        mesh.upload(builder);
    };
    make(post, [](MeshBuilder& b) {
        b.material(Material::kWood);
        b.paint(rgb(0x8A6238));
        b.box({0.0f, 0.05f, 0.0f}, {0.75f, 0.10f, 0.12f});
        b.box({0.0f, 0.05f, 0.0f}, {0.12f, 0.10f, 0.75f});
        b.box({0.0f, 0.24f, 0.0f}, {0.09f, 0.34f, 0.09f});
    });
    // The board turns around y = 0, which is at the top of the post.
    make(board, [](MeshBuilder& b) {
        const auto round = [](float x, float y, float rx, float ry) {
            std::vector<Point2> points;
            for (int i = 0; i < 20; ++i) {
                const float a = static_cast<float>(i) / 20.0f * 2.0f * kPi;
                points.push_back({x + rx * std::cos(a), y + ry * std::sin(a)});
            }
            return points;
        };
        b.material(Material::kWood);
        b.paint(rgb(0xC79A62));
        b.plate({{-0.17f, 0.0f}, {0.17f, 0.0f}, {0.26f, 0.45f}, {0.31f, 0.82f}, {0.24f, 0.96f},
                 {0.10f, 1.02f}, {-0.10f, 1.02f}, {-0.24f, 0.96f}, {-0.31f, 0.82f}, {-0.26f, 0.45f}},
                0.050f);
        b.plate(round(0.0f, 1.23f, 0.155f, 0.185f), 0.050f);
        b.box({0.0f, 1.04f, 0.0f}, {0.12f, 0.10f, 0.050f});
        b.material(Material::kPlain);
        // Painted rings on both sides.
        const Color paints[] = {rgb(0xF4F1EA), rgb(0xD9202C), rgb(0xF4F1EA), rgb(0xD9202C)};
        for (int i = 0; i < 4; ++i) {
            const float r = 0.205f - 0.052f * static_cast<float>(i);
            b.paint(paints[i]);
            b.plate(round(0.0f, 0.66f, r, r), 0.054f + 0.004f * static_cast<float>(i));
        }
        b.paint(rgb(0xF4F1EA));
        b.plate(round(0.0f, 1.23f, 0.095f, 0.095f), 0.055f);
        b.paint(rgb(0xD9202C));
        b.plate(round(0.0f, 1.23f, 0.050f, 0.050f), 0.060f);
    });
    const auto ring = [&](Mesh& mesh, Color color) {
        make(mesh, [color](MeshBuilder& b) {
            constexpr int kSides = 28;
            const auto at = [](int i, float r, float y) {
                const float a = static_cast<float>(i) / kSides * 2.0f * kPi;
                return Vec3{std::cos(a) * r, y, -std::sin(a) * r};
            };
            b.paintGlowing(color);
            for (int i = 0; i < kSides; ++i) {
                b.quad(at(i, 0.34f, 0.0f), at(i, 0.40f, 0.0f), at(i + 1, 0.40f, 0.0f),
                       at(i + 1, 0.34f, 0.0f));
                b.quad(at(i, 0.0f, -0.004f), at(i, 0.30f, -0.004f), at(i + 1, 0.30f, -0.004f),
                       at(i + 1, 0.0f, -0.004f));
            }
        });
    };
    ring(ringWeapon, rgb(0xFFB52E));
    ring(ringAmmo, rgb(0x4FB4FF));
    ring(ringHelp, rgb(0x4FE08A));
    const Color tints[kTintCount] = {rgb(0xFFE08A), rgb(0x6FD0FF), rgb(0xFF5A4A), rgb(0xB884FF),
                                     rgb(0xFF9CCB), rgb(0x7CFF9E), rgb(0xFFA54A), rgb(0xF2F8FF)};
    for (std::size_t i = 0; i < kTintCount; ++i) {
        const Color tint = tints[i];
        make(streaks[i], [tint](MeshBuilder& b) {
            b.paintGlowing(mix(tint, rgb(0xFFFFFF), 0.25f));
            b.box({0.0f, 0.0f, 0.5f}, {1.0f, 1.0f, 1.0f});
        });
        make(glows[i], [tint](MeshBuilder& b) {
            b.paintGlowing(tint);
            b.ball({}, {1.0f, 1.0f, 1.0f}, 12, 9);
        });
    }
    make(hole, [](MeshBuilder& b) {
        b.paintGlowing(rgb(0x140A24));
        b.ball({}, {1.0f, 1.0f, 1.0f}, 18, 12);
    });
    make(mist, [](MeshBuilder& b) {
        b.paint(rgb(0x8CF7B4), 0.75f);
        b.ball({}, {1.0f, 0.55f, 1.0f}, 14, 10, true, [](Vec3 p) {
            return p * (1.0f + 0.16f * std::sin(p.x * 5.0f) * std::sin(p.z * 6.0f + 1.0f));
        });
    });
    for (std::size_t k = 0; k < flames.size(); ++k) {
        make(flames[k], [k](MeshBuilder& b) {
            // Tongues of burning gas: a long one ahead and shorter ones through the holes at the sides.
            const auto seed = static_cast<float>(k);
            const auto tongue = [&](float long_, float thick, float lean, float turn, Color root, Color tip) {
                b.place(Mat4::rotationZ(turn) * Mat4::rotationX(lean));
                b.sheet([&](float u, float v) {
                    const float a = u * 2.0f * kPi;
                    const float shape = std::pow(std::sin(std::pow(v, 0.55f) * kPi), 0.8f);
                    const float rough = 1.0f + 0.30f * std::sin(a * 3.0f + v * 9.0f + seed * 2.0f) * v;
                    const float r = thick * shape * rough + 0.0008f;
                    return Vec3{std::cos(a) * r + 0.10f * thick * std::sin(v * 7.0f + seed), std::sin(a) * r, long_ * v};
                }, [&](float, float v) { return mix(root, tip, std::pow(v, 0.8f)); }, 10, 10, 0.0f, 1.0f);
            };
            const Color white = rgb(0xFFF9E4);
            const Color orange = rgb(0xFF8A24);
            tongue(0.30f + 0.10f * seed, 0.034f, 0.0f, 0.0f, white, rgb(0xFFB04A));
            tongue(0.40f + 0.12f * std::sin(seed * 2.0f), 0.056f, 0.0f, 1.0f, rgb(0xFFC860), orange);
            const int sides = k == 1 ? 3 : 4;
            for (int i = 0; i < sides; ++i) {
                const float turn = (static_cast<float>(i) + 0.25f * seed) * 2.0f * kPi / static_cast<float>(sides);
                tongue(0.14f + 0.05f * std::sin(static_cast<float>(i) * 2.3f + seed), 0.022f, -1.05f, turn, rgb(0xFFE6A0), orange);
            }
            b.place(Mat4::identity());
        });
    }
    make(haze, [](MeshBuilder& b) {
        b.paint(rgb(0xC9C6C0), 0.55f);
        b.ball({}, {1.0f, 0.9f, 1.0f}, 14, 10, true, [](Vec3 p) {
            return p * (1.0f + 0.16f * std::sin(p.x * 4.0f + 1.0f) * std::sin(p.y * 5.0f) + 0.08f * std::sin(p.z * 6.0f));
        });
    });
    make(brass, [](MeshBuilder& b) {
        b.material(Material::kMetal);
        b.paint(rgb(0xD8A548));
        b.cylinder({0.0f, -0.0225f, 0.0f}, 0.034f, 0.0060f, 0.0058f, 9);
        b.cylinder({0.0f, 0.0115f, 0.0f}, 0.010f, 0.0044f, 0.0040f, 9);
        b.cylinder({0.0f, -0.0250f, 0.0f}, 0.004f, 0.0068f, 0.0068f, 9);
    });
    make(round, [](MeshBuilder& b) {
        // Points along z. Radius 1, so the size can be chosen.
        b.material(Material::kMetal);
        b.sheet([](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float r = v < 0.45f ? 1.0f : std::sqrt(std::max(0.0f, 1.0f - std::pow((v - 0.45f) / 0.55f, 2.0f)));
            return Vec3{std::cos(a) * r, std::sin(a) * r, -2.0f + 5.0f * v};
        }, [](float, float v) { return v < 0.10f ? rgb(0xC9843C) : mix(rgb(0xB9C6DA), rgb(0xFFFFFF), v); }, 12, 10, 0.0f, 0.45f);
        b.paint(rgb(0xFFD890), 1.0f);
        b.ball({0.0f, 0.0f, -2.0f}, {0.85f, 0.85f, 0.25f}, 10, 6);
    });
    make(shock, [](MeshBuilder& b) {
        constexpr int kSides = 26;
        b.paintGlowing(rgb(0xFFF4E0));
        const auto at = [](int i, float r) {
            const float a = static_cast<float>(i) / kSides * 2.0f * kPi;
            return Vec3{std::cos(a) * r, std::sin(a) * r, 0.0f};
        };
        for (int i = 0; i < kSides; ++i) {
            b.quad(at(i, 0.88f), at(i, 1.0f), at(i + 1, 1.0f), at(i + 1, 0.88f));
            b.quad(at(i + 1, 0.88f), at(i + 1, 1.0f), at(i, 1.0f), at(i, 0.88f));
        }
    });
    make(scar, [](MeshBuilder& b) {
        // Broken plaster around a ring of chrome, a dark hole, and the bullet in it.
        const auto disc = [&](float radius, float z, Color color, float rough) {
            std::vector<Point2> round;
            for (int i = 0; i < 11; ++i) {
                const float a = static_cast<float>(i) / 11.0f * 2.0f * kPi;
                const float r = radius * (1.0f + rough * std::sin(static_cast<float>(i) * 2.7f));
                round.push_back({std::cos(a) * r, std::sin(a) * r});
            }
            b.place(Mat4::translation({0.0f, 0.0f, z}));
            b.paint(color, 0.15f);
            b.plate(round, 0.0016f);
        };
        disc(0.044f, 0.0f, rgb(0xB9B2A6), 0.16f);
        disc(0.031f, 0.0012f, rgb(0x5E6470), 0.14f);
        disc(0.026f, 0.0020f, rgb(0xE9EFF8), 0.03f);
        disc(0.019f, 0.0028f, rgb(0x0E0D10), 0.05f);
        disc(0.0085f, 0.0036f, rgb(0xDCE5F2), 0.02f);
        b.place(Mat4::identity());
    });
    const auto ball = [&](Mesh& mesh, Color color, float glow, float lumps) {
        make(mesh, [=](MeshBuilder& b) {
            b.paint(color, glow);
            b.ball({}, {1.0f, 1.0f, 1.0f}, 16, 12, true, [lumps](Vec3 p) {
                return p * (1.0f + lumps * std::sin(p.x * 5.0f + 1.0f) * std::sin(p.y * 6.0f) *
                                       std::sin(p.z * 5.0f + 2.0f));
            });
        });
    };
    make(splinter, [](MeshBuilder& b) {
        b.paint(rgb(0xD6F0FF), 0.8f);
        b.plate({{-0.5f, -0.6f}, {0.7f, -0.2f}, {-0.1f, 0.9f}}, 0.05f);
    });
    make(rubble, [](MeshBuilder& b) {
        b.material(Material::kStone);
        b.paint(rgb(0x6A5C4C));
        b.box({}, {1.3f, 0.9f, 1.1f}, 0.7f, 0.8f);
    });
    make(plank, [](MeshBuilder& b) {
        b.material(Material::kWood);
        b.paint(rgb(0x9A6236));
        b.plate({{-1.0f, -0.22f}, {0.7f, -0.25f}, {1.1f, 0.05f}, {0.6f, 0.22f}, {-0.9f, 0.18f}}, 0.12f);
    });
    make(burn, [](MeshBuilder& b) {
        // Black in the middle, with rays of soot. Points along z.
        constexpr int kRays = 34;
        for (int ring = 0; ring < 3; ++ring) {
            const float base = 0.42f + 0.29f * static_cast<float>(ring);
            b.paint(rgb(0x120E0A), 0.35f);
            std::vector<Point2> round;
            for (int i = 0; i < kRays; ++i) {
                const float a = static_cast<float>(i) / kRays * 2.0f * kPi;
                const float r = base * (1.0f + 0.20f * std::sin(static_cast<float>(i) * 2.7f + static_cast<float>(ring)) + 0.10f * std::sin(static_cast<float>(i) * 5.3f));
                round.push_back({std::cos(a) * r, std::sin(a) * r});
            }
            b.place(Mat4::translation({0.0f, 0.0f, 0.012f * static_cast<float>(2 - ring)}));
            b.plate(round, 0.002f);
        }
        b.place(Mat4::identity());
    });
    ball(spark, rgb(0xFFD873), 1.0f, 0.0f);
    ball(fire, rgb(0xFF9A2A), 1.0f, 0.22f);
    ball(smoke, rgb(0x8F8C8A), 0.25f, 0.20f);
    ball(dot, rgb(0xFFFFFF), 1.0f, 0.0f);
}

float Battle::random() {
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    return static_cast<float>(random_ >> 8) / 16777216.0f;
}

void Battle::start(const WorldMap& world, uint32_t seed, bool practice) {
    const float botDamage = botDamage_;
    *this = Battle();
    botDamage_ = botDamage;
    practice_ = practice;
    bag_.setEndless(practice);
    random_ = seed | 1u;
    broken_.assign(world.panes().size(), 0);
    loot_ = spreadLoot(world, seed);
    firstLoot_ = loot_.size();
    for (std::size_t i = 0; i < loot_.size(); ++i) {
        loot_[i].id = static_cast<int>(i);
    }
    for (const WorldMap::Stand& stand : world.targetStands()) {
        Target target;
        target.place = stand.place;
        target.turn = stand.turn;
        targets_.push_back(target);
    }
}

void Battle::giveDropGun() {
    const int loaded = gunOf(kDragonId).magazine;
    // Without a bag not all the rounds fit: the small one comes with the gun.
    bag_.take(Loot::kBackpack, 1);
    bag_.take(Loot::kMainGun, loaded, kDragonId);
    bag_.take(Loot::kRifleAmmo, kDropRounds - loaded);
}

void Battle::hurtPlayer(float damage, std::vector<SoundCue>& cues) {
    if (damage <= 0.0f || practice_) {
        return;
    }
    bag_.hurt(damage);
    bag_.stopHealing();
    sinceHurt_ = 0.0f;
    cues.push_back({Sound::kHurt, 1.0f, false, {}});
}

void Battle::lookAround(const WorldMap& world, Vec3 feet) {
    nearby_.clear();
    const auto distance = [&](std::size_t id) {
        return std::hypot(loot_[id].place.x - feet.x, loot_[id].place.z - feet.z);
    };
    for (std::size_t id = 0; id < loot_.size(); ++id) {
        const LootItem& item = loot_[id];
        if (item.taken || std::fabs(item.place.y - feet.y) > 1.0f || distance(id) > kPickupReach) {
            continue;
        }
        // Not through a wall.
        const Vec3 up{0.0f, 0.5f, 0.0f};
        if (world.clearPath(feet + up, item.place + up, 0.02f) >= 1.0f) {
            nearby_.push_back(id);
        }
    }
    if (nearby_.size() > kMostNearby) {
        std::sort(nearby_.begin(), nearby_.end(),
                  [&](std::size_t a, std::size_t b) { return distance(a) < distance(b); });
        nearby_.resize(kMostNearby);
        // Always the same order, so rows do not change places under the finger.
        std::sort(nearby_.begin(), nearby_.end());
    }
}

bool Battle::useless(Loot loot, int amount) const {
    if ((loot != Loot::kScope && ammoOf(loot) == Ammo::kNone) || fits(loot, amount) > 0) {
        return false;
    }
    return bag_.owns(Slot::kMain) || bag_.owns(Slot::kSecond) || bag_.owns(Slot::kSide);
}

int Battle::fits(Loot loot, int amount) const {
    if (loot == Loot::kScope) {
        const auto takes = [&](Slot slot) { return isLarge(slot) && bag_.owns(slot) && Inventory::scopeFits(bag_.gun(slot), Inventory::scopeOf(amount)); };
        return takes(bag_.current()) ? 2 : takes(Slot::kMain) || takes(Slot::kSecond) ? 1 : 0;
    }
    const Ammo ammo = ammoOf(loot);
    if (ammo == Ammo::kNone) {
        return 0;
    }
    if (bag_.owns(bag_.current()) && gunOf(bag_.gun()).ammo == ammo) {
        return 2;
    }
    for (std::size_t i = 0; i < kSlotCount; ++i) {
        const auto slot = static_cast<Slot>(i);
        if (bag_.owns(slot) && gunOf(bag_.gun(slot)).ammo == ammo) {
            return 1;
        }
    }
    return 0;
}

bool Battle::wanted(const LootItem& item) const {
    if (item.taken || item.left || item.amount <= 0 || bag_.room(item.loot, item.amount, item.gun) <= 0) {
        return false;
    }
    switch (item.loot) {
        // Never in the place of a gun that is already there.
        case Loot::kMainGun: return !bag_.owns(Slot::kMain) || !bag_.owns(Slot::kSecond);
        case Loot::kSideGun: return !bag_.owns(Slot::kSide);
        case Loot::kMeleeGun: return bag_.gun(Slot::kMelee) == kFistsId;
        case Loot::kBackpack: return true;
        // Each kind once, and nothing that no gun can use.
        case Loot::kScope: return bag_.scopes(Inventory::scopeOf(item.amount)) == 0 && !useless(item.loot, item.amount);
        // Some of each, so that room for ammo stays.
        case Loot::kMedkit: return bag_.medkits() < 4;
        case Loot::kDrink: return bag_.drinks() < 5;
        case Loot::kGrenade: return bag_.grenades() < 4;
        default: {
            const Ammo ammo = ammoOf(item.loot);
            return fits(item.loot) > 0 && bag_.spareOf(ammo) < kAmmoPiles[static_cast<std::size_t>(ammo)] * 5;
        }
    }
}

void Battle::pick(std::size_t id, std::vector<SoundCue>& cues) {
    LootItem& item = loot_[id];
    const auto tell = [&](std::string text) {
        notes_.push_back({std::move(text), item.loot, 0.0f});
        if (notes_.size() > 4) {
            notes_.erase(notes_.begin());
        }
    };
    const int oldPack = bag_.packLevel();
    const Slot slot = isGun(item.loot) ? bag_.placeFor(item.loot) : Slot::kMain;
    const bool swapped = isGun(item.loot) && bag_.owns(slot) && bag_.gun(slot) != kFistsId;
    const int oldGun = bag_.gun(slot);
    const int oldLoaded = bag_.loaded(slot);
    const int before[] = {bag_.scopeOn(Slot::kMain), bag_.scopeOn(Slot::kSecond)};
    const int taken = bag_.take(item.loot, item.amount, item.gun);
    if (taken == 0) {
        tell(item.loot == Loot::kBackpack                                ? "You have a better backpack"
             : item.loot == Loot::kScope                                 ? "You have two of these scopes"
             : isGun(item.loot)                                          ? "You already have this weapon"
                                                                         : "Backpack is full");
        cues.push_back({Sound::kError, 0.8f, false, {}});
        return;
    }
    cues.push_back({Sound::kPickup, 0.9f, false, {}});
    lootChanges_.push_back(id);
    picked_ = true;
    flying_.push_back({item.loot, item.amount, item.place, 0.0f, item.gun});
    if (item.loot == Loot::kScope) {
        const int kind = Inventory::scopeOf(item.amount);
        const Slot other = bag_.current() == Slot::kSecond ? Slot::kMain : Slot::kSecond;
        const Slot hands = other == Slot::kMain ? Slot::kSecond : Slot::kMain;
        const std::string name = "Scope x" + std::to_string(kind + 1);
        const auto changed = [&](Slot s) { return bag_.scopeOn(s) == kind && before[s == Slot::kMain ? 0 : 1] != kind; };
        tell(changed(hands) || changed(other) ? name + " on " + gunOf(bag_.gun(changed(hands) ? hands : other)).name
             : useless(item.loot, item.amount) ? name + " does not fit your guns" : name + " in the backpack");
        item.taken = true;
        return;
    }
    if (item.loot == Loot::kBackpack) {
        tell("Backpack level " + std::to_string(item.amount));
        if (oldPack > 0) {
            item.amount = oldPack;  // the old one stays on the ground
        } else {
            item.taken = true;
        }
        return;
    }
    if (isGun(item.loot)) {
        tell(lootName(item.loot, item.gun));
        item.taken = !swapped;
        if (swapped) {
            // The old one stays on the ground.
            item.gun = oldGun;
            item.amount = oldLoaded;
            item.left = true;
        }
        return;
    }
    tell("+" + std::to_string(taken) + " " + lootName(item.loot));
    item.amount -= taken;  // what does not fit stays on the ground
    item.taken = item.amount <= 0;
}

bool Battle::drop(const WorldMap& world, Loot loot, int amount, Vec3 feet, float heading,
                  std::vector<SoundCue>& cues) {
    const bool weapon = isGun(loot);
    const int gun = weapon ? bag_.gun(bag_.placeOf(loot)) : -1;
    const int given = bag_.drop(loot, amount);
    if (given < 0 || (given == 0 && !weapon)) {
        return false;
    }
    cues.push_back({Sound::kThrow, 0.5f, false, {}});
    // In front of the player, each time a little beside the last one.
    const float turn = heading + (random() - 0.5f) * 1.6f;
    const Vec3 up{0.0f, 0.5f, 0.0f};
    const Vec3 way = Vec3{std::sin(turn), 0.0f, -std::cos(turn)} * (0.9f + 0.4f * random());
    const float free = world.clearPath(feet + up, feet + up + way, 0.15f);
    Vec3 place = feet + way * free;
    place.y = world.floorAt(place.x, place.z, 0.05f, feet.y + 0.5f);
    // Joins the same thing on the ground instead of making a long list.
    if (!weapon && loot != Loot::kScope) {
        for (const std::size_t id : nearby_) {
            LootItem& item = loot_[id];
            if (!item.taken && item.loot == loot) {
                item.amount += given;
                item.left = true;
                lootChanges_.push_back(id);
                return true;
            }
        }
    }
    loot_.push_back({loot, given, place, false, gun});
    loot_.back().left = true;
    lootChanges_.push_back(loot_.size() - 1);
    lookAround(world, feet);
    return true;
}

void Battle::hitTarget(std::size_t id, float damage, bool head, Vec3 place,
                       std::vector<SoundCue>& cues) {
    Target& target = targets_[id];
    target.health -= damage;
    target.shake = 1.0f;
    sinceHit_ = 0.0f;
    lastHitDown_ = target.health <= 0.0f;
    numbers_.push_back({place, damage, head, 0.0f});
    cues.push_back({head ? Sound::kHeadshot : Sound::kHitTarget, 0.9f, false, {}});
    if (lastHitDown_) {
        target.down = Target::kDownSeconds;
        ++knockedDown_;
        headshots_ += head ? 1 : 0;
        cues.push_back({Sound::kTargetDown, 1.0f, true, target.place});
    }
}

void Battle::useGun(const WorldMap& world, const BattleInput& input, float step, std::vector<SoundCue>& cues) {
    const Gun& gun = bag_.data();
    if (gun.fire != Fire::kCharge) {
        charge_ = 0.0f;
    }
    if (gun.fire != Fire::kBurst) {
        burst_ = 0;
    }
    if (!input.handsFree) {
        charge_ = pending_ = 0.0f;
        burst_ = 0;
        return;
    }
    if (input.fireNew) {
        bag_.stopHealing();
        bag_.stopReload();
    }
    pending_ = input.fireNew ? 0.22f : std::max(0.0f, pending_ - step);
    const auto fired = [this] { return shot_ || punched_; };
    switch (gun.fire) {
        case Fire::kAuto:
        case Fire::kMelee:
            if (input.fire) {
                fire(world, input, 1.0f, cues);
            }
            break;
        case Fire::kSingle:
            if (pending_ > 0.0f) {
                BattleInput once = input;
                once.fireNew = input.fireNew;
                fire(world, once, 1.0f, cues);
                if (fired()) {
                    pending_ = 0.0f;
                }
            }
            break;
        case Fire::kBurst:
            if (pending_ > 0.0f && burst_ == 0 && bag_.ready()) {
                burst_ = 3;
                pending_ = 0.0f;
            }
            if (burst_ > 0) {
                const int before = bag_.loaded(bag_.current());
                fire(world, input, 1.0f, cues);
                if (fired()) {
                    if (--burst_ == 0) {
                        bag_.pause(0.24f);
                    }
                } else if (before == 0) {
                    burst_ = 0;
                }
            }
            break;
        case Fire::kCharge:
            if (input.fire && bag_.ready() && bag_.loaded(bag_.current()) > 0) {
                charge_ += step;
            } else if (input.fireNew) {
                fire(world, input, 1.0f, cues);  // empty: reloads
            } else if (!input.fire && charge_ > 0.0f) {
                const float power = std::min(1.0f, charge_ / kChargeSeconds);
                charge_ = 0.0f;
                if (power > 0.25f) {
                    fire(world, input, power, cues);
                }
            }
            break;
    }
}

void Battle::fire(const WorldMap& world, const BattleInput& input, float power, std::vector<SoundCue>& cues) {
    const Gun& gun = bag_.data();
    const int id = bag_.gun();
    if (!bag_.fire()) {
        if (input.fireNew && gun.magazine > 0 && !bag_.reloading() && !bag_.healing() &&
            bag_.loaded(bag_.current()) == 0) {
            cues.push_back({Sound::kEmpty, 0.8f, false, {}});
        } else if (bag_.reloading() && bag_.reloadProgress() == 0.0f) {
            cues.push_back({Sound::kReloadOut, 0.9f, false, {}});
        }
        return;
    }
    const bool melee = gun.fire == Fire::kMelee;
    Vec3 aim = input.look;
    if (!melee && gun.pellets == 1) {
        const float angle = random() * 2.0f * kPi;
        const float off = std::sqrt(random()) * spread_;
        const Vec3 side = normalize(cross(aim, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        const Vec3 up = cross(side, aim);
        aim = normalize(aim + side * (std::cos(angle) * off) + up * (std::sin(angle) * off));
    }
    // The camera says what is aimed at, but the bullet starts at the player.
    const Vec3 start = input.eye + input.look * input.reach;
    const Touch seen = firstTouch(world, 0, start, aim, melee ? 4.0f : gun.range);
    const Vec3 wanted = start + aim * std::max(seen.ray.distance, 1.5f);
    const Vec3 way = normalize(wanted - input.chest, input.look);
    if (melee) {
        punched_ = true;
    } else {
        shot_ = true;
        thrown_ = gun.section == Section::kThrow;
    }
    launch(world, 0, id, input.chest, way, input.muzzle, power, cues);
    if (melee) {
        return;
    }
    // Aiming halves the kick.
    const float calm = (input.aiming ? 0.60f : 1.0f) * input.steady * (input.scoped ? 0.62f : 1.0f);
    kickUp_ = gun.kickUp * calm * (0.8f + 0.4f * random());
    kickSide_ = gun.kickSide * calm * (random() * 2.0f - 1.0f);
    bloom_ = std::min(1.0f, bloom_ + 0.16f);
}

void Battle::glow(Vec3 place, Vec3 velocity, float size, float life, Tint tint) {
    puffs_.push_back({Puff::Kind::kGlow, place, velocity, size, 0.0f, life, 0.0f, tint});
}

void Battle::burstOfLight(Vec3 place, Tint tint, int count, float speed) {
    for (int i = 0; i < count; ++i) {
        const Vec3 way = normalize({random() - 0.5f, random() - 0.35f, random() - 0.5f}, {0.0f, 1.0f, 0.0f});
        glow(place, way * (speed * (0.5f + 0.7f * random())), 0.05f + 0.07f * random(), 0.35f + 0.35f * random(), tint);
    }
}

void Battle::strike(int by, int gun, const Touch& touch, float damage, Vec3 place, std::vector<SoundCue>& cues) {
    if (touch.target >= 0) {
        if (by == 0) {
            hitTarget(static_cast<std::size_t>(touch.target), damage, touch.head, place, cues);
            return;
        }
        // Bots use the shooting range too, without marks for the player.
        Target& target = targets_[static_cast<std::size_t>(touch.target)];
        target.health -= damage;
        target.shake = 1.0f;
        if (target.health <= 0.0f) {
            target.down = Target::kDownSeconds;
        }
    } else if (touch.body >= 0) {
        hitBody({by, touch.body, damage, touch.head, place, gun, false}, cues);
    }
}

bool Battle::launch(const WorldMap& world, int by, int id, Vec3 from, Vec3 way, Vec3 muzzle, float power,
                    std::vector<SoundCue>& cues) {
    const Gun& gun = gunOf(id);
    const bool melee = gun.fire == Fire::kMelee;
    if (owned(by)) {
        deeds_.push_back({by, id, melee ? from : muzzle, way});
    }
    // Shots of others are heard from far away. Bows and knives are quiet.
    const bool quiet = gun.sound == GunSound::kBow || gun.sound == GunSound::kThrow || melee;
    const float away = by != 0 && !bodies_.empty() ? length(from - bodies_[0].head) : 0.0f;
    if (by != 0 && !quiet && away > 75.0f) {
        // From far away only the deep part and the echo of the hills arrive.
        cues.push_back({Sound::kShotFar, gun.section == Section::kSR || gun.section == Section::kSG ? 1.3f : 0.95f, true, from, 130.0f});
    } else {
        cues.push_back({id == kFistsId ? Sound::kPunch : soundOf(gun), by == 0 ? (gun.shot == Shot::kBeam ? 0.45f : melee ? 0.8f : 1.0f) : quiet ? 0.8f : 1.25f,
                        by != 0, from, quiet ? 20.0f : 48.0f});
    }
    if (!melee && gun.section != Section::kThrow) {
        const bool powder = gun.shot == Shot::kBullet || gun.shot == Shot::kPierce || gun.shot == Shot::kShell || gun.shot == Shot::kRocket || gun.shot == Shot::kLob;
        const bool scatter = gun.section == Section::kSG;
        const bool heavy = scatter || gun.section == Section::kSR || gun.section == Section::kDMR || gun.damage > 60.0f;
        const bool quick = gun.section == Section::kSMG;
        const float strong = gun.shot == Shot::kBeam ? 0.35f : scatter ? 2.1f : heavy ? 1.7f : quick ? 1.05f : gun.slot == Slot::kSide ? 0.95f : 1.45f;
        // A fast gun flickers, a strong one burns for a moment longer.
        puffs_.push_back({Puff::Kind::kFlash, muzzle, way, strong * (0.75f + 0.5f * random()), 0.0f, quick ? 0.028f : heavy ? 0.075f : 0.040f, random() * 6.0f});
        if (gun.shot == Shot::kBullet) {
            // A star of light, seen past the shoulder of the hero.
            glow(muzzle + way * 0.22f, way * 0.5f, (quick ? 0.060f : heavy ? 0.13f : 0.085f) * (0.8f + 0.4f * random()), quick ? 0.030f : 0.045f, gun.tint);
        }
        if (scatter) {
            // Fire spreads to all sides.
            for (int i = 0; i < 4; ++i) {
                const Vec3 wild{random() - 0.5f, random() - 0.5f, random() - 0.5f};
                puffs_.push_back({Puff::Kind::kFlash, muzzle, normalize(way + wild * 0.75f), 1.1f + 0.5f * random(), 0.0f, 0.055f, random() * 6.0f});
            }
        }
        if (heavy && powder) {
            puffs_.push_back({Puff::Kind::kShock, muzzle + way * 0.18f, way * 3.0f, scatter ? 0.62f : 0.42f, 0.0f, 0.13f, 0.0f});
        }
        if (powder) {
            // Hot gas slows down quickly, then the smoke rises.
            const int clouds = gun.pellets > 5 || gun.damage > 60.0f ? 4 : 1;
            for (int i = 0; i < clouds; ++i) {
                const Vec3 drift{random() - 0.5f, 0.35f + 0.5f * random(), random() - 0.5f};
                puffs_.push_back({Puff::Kind::kHaze, muzzle + way * (0.10f + 0.16f * static_cast<float>(i)), way * (3.0f + 2.5f * random()) + drift * 0.9f,
                                  (0.045f + 0.030f * random()) * std::min(1.4f, strong), 0.0f, 0.40f + 0.35f * random(), random() * 6.0f});
            }
            for (int i = 0; i < (scatter ? 16 : heavy ? 8 : 3); ++i) {
                const Vec3 wild{random() - 0.5f, random() - 0.4f, random() - 0.5f};
                puffs_.push_back({Puff::Kind::kSpark, muzzle + way * 0.12f, way * (7.0f + 9.0f * random()) + wild * 4.0f, 0.007f, 0.0f, 0.06f + 0.08f * random(), 0.0f});
            }
            const bool throwsCase = gun.shot == Shot::kBullet || gun.shot == Shot::kPierce;
            if (throwsCase && (by == 0 || random() < 0.4f) && cases_.size() < 90) {
                const Vec3 right = normalize(cross(way, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
                Case one;
                one.place = muzzle - way * std::min(0.45f, gun.muzzle * 0.75f) + right * 0.05f;
                one.velocity = right * (1.5f + 1.1f * random()) + Vec3{0.0f, 1.7f + 0.9f * random(), 0.0f} - way * (0.5f * random());
                one.turn = random() * 6.0f;
                one.spin = 14.0f + 16.0f * random();
                one.red = gun.ammo == Ammo::kShell;
                one.size = one.red ? 1.7f : gun.ammo == Ammo::kHeavy ? 1.7f : gun.ammo == Ammo::kLight ? 0.8f : 1.1f;
                cases_.push_back(one);
            }
        }
        if (gun.tint != Tint::kGold) {
            glow(muzzle, way * 0.5f, 0.10f, 0.07f, gun.tint);
        }
    }
    const Vec3 side = normalize(cross(way, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    const Vec3 up = cross(side, way);
    // Pellets that hit the same one count together.
    struct Sum {
        Touch touch;
        float damage = 0.0f;
        Vec3 place;
    };
    std::vector<Sum> sums;
    bool wall = false;
    for (int i = 0; i < gun.pellets; ++i) {
        Vec3 go = way;
        if (gun.pellets > 1) {
            // Snakes and petals leave like a fan, pellets like a cone.
            const bool fan = gun.shot == Shot::kSpirit;
            const float angle = random() * 2.0f * kPi;
            // One in the middle, some around it, the rest near the edge: the ring that the crosshair shows.
            const float ring = i == 0 ? 0.0f : i < gun.pellets / 3 + 1 ? 0.25f + 0.30f * random() : 0.60f + 0.40f * random();
            const float off = ring * gun.spread;
            const float turn = (static_cast<float>(i) / static_cast<float>(gun.pellets - 1) - 0.5f) * 2.0f * gun.spread;
            go = normalize(way + (fan ? side * turn + up * (0.05f + 0.06f * random())
                                      : side * (std::cos(angle) * off) + up * (std::sin(angle) * off)));
        }
        if (flies(gun.shot)) {
            Projectile thing;
            thing.by = by;
            thing.gun = id;
            thing.place = from + go * 0.30f;
            thing.velocity = go * (gun.speed * (gun.fire == Fire::kCharge ? 0.45f + 0.55f * power : 1.0f));
            if (gun.shot == Shot::kSticky || gun.shot == Shot::kMist || gun.shot == Shot::kLob) {
                thing.velocity.y += gun.shot == Shot::kLob ? 2.5f : 3.6f;
            }
            thing.damage = gun.damage * power;
            thing.life = gun.range / gun.speed;
            projectiles_.push_back(thing);
            continue;
        }
        Vec3 at = from;
        Vec3 seen = muzzle;
        float left = gun.range;
        for (int through = 0; through < (gun.shot == Shot::kPierce ? 6 : 1) && left > 0.1f; ++through) {
            const Touch touch = firstTouch(world, by, at, go, left);
            const Vec3 place = at + go * touch.ray.distance;
            smash(world, at, go, touch.ray.distance, cues);
            if (touch.ray.door >= 0 && touch.body < 0 && touch.target < 0) {
                doorHits_.push_back({touch.ray.door, by, gun.damage * power, go});
            }
            if (by != 0 && !melee && i == 0 && !bodies_.empty() && bodies_[0].there && bodies_[static_cast<std::size_t>(by)].team != bodies_[0].team && touch.body != 0) {
                // A bullet that flies past the head of the player.
                const float along = dot(bodies_[0].head - at, go);
                const Vec3 near = at + go * along;
                const float gap = length(bodies_[0].head - near);
                if (along > 4.0f && along < touch.ray.distance && gap < 3.2f) {
                    cues.push_back({Sound::kWhiz, 1.0f - gap * 0.22f, true, near});
                }
            }
            const float damage = gun.damage * power * powerAt(gun, gun.range - left + touch.ray.distance) *
                                 (touch.head && !melee ? (gun.pellets > 1 ? kPelletHeadshot : kHeadshot) : 1.0f);
            const bool hit = touch.body >= 0 || touch.target >= 0;
            if (hit) {
                const auto same = std::find_if(sums.begin(), sums.end(), [&](const Sum& s) {
                    return s.touch.body == touch.body && s.touch.target == touch.target;
                });
                if (same == sums.end()) {
                    sums.push_back({touch, damage, place});
                } else {
                    same->damage += damage;
                    same->touch.head = same->touch.head || touch.head;
                }
            } else {
                wall = wall || touch.ray.hit;
            }
            if (!melee) {
                Streak streak;
                streak.from = seen;
                streak.direction = normalize(place - seen, go);
                streak.length = length(place - seen);
                streak.tint = gun.tint;
                streak.beam = gun.shot != Shot::kBullet;
                const Trail trail = trailOf(gun);
                streak.speed = trail.speed;
                streak.tail = trail.tail;
                streak.thick = trail.thick;
                streak.bullet = trail.bullet;
                streak.wake = trail.wake;
                streak.flown = 0.6f;
                streaks_.push_back(streak);
                sparks(touch, place, go);
            } else if (touch.ray.hit || hit) {
                sparks(touch, place, go);
            }
            if (gun.shot == Shot::kPierce) {
                for (float d = 0.0f; d < length(place - seen); d += 2.2f) {
                    glow(seen + go * d, up * 0.4f, 0.06f, 0.45f, gun.tint);
                }
            }
            // Lightning goes on to the next one nearby.
            if (gun.shot == Shot::kChain && touch.body >= 0 && !bodies_.empty()) {
                int next = -1;
                float nearest = 7.5f;
                for (std::size_t k = 0; k < bodies_.size(); ++k) {
                    const Body& other = bodies_[k];
                    const float far = length(mix(other.feet, other.head, 0.6f) - place);
                    if (other.there && static_cast<int>(k) != touch.body && other.team != bodies_[static_cast<std::size_t>(by)].team && far < nearest) {
                        nearest = far;
                        next = static_cast<int>(k);
                    }
                }
                if (next >= 0) {
                    const Vec3 to = mix(bodies_[static_cast<std::size_t>(next)].feet, bodies_[static_cast<std::size_t>(next)].head, 0.6f);
                    Streak jump;
                    jump.from = place;
                    jump.direction = normalize(to - place, go);
                    jump.length = length(to - place);
                    jump.tint = gun.tint;
                    jump.beam = true;
                    streaks_.push_back(jump);
                    Touch second;
                    second.body = next;
                    sums.push_back({second, gun.damage * 0.55f, to});
                }
            }
            if (!hit) {
                break;
            }
            at = seen = place + go * 0.75f;
            left -= touch.ray.distance + 0.75f;
        }
    }
    for (const Sum& sum : sums) {
        strike(by, id, sum.touch, sum.damage, sum.place, cues);
    }
    if (by == 0 && sums.empty() && wall) {
        cues.push_back({Sound::kHitWall, 0.45f, true, from + way * 3.0f});
    }
    return std::any_of(sums.begin(), sums.end(), [](const Sum& s) { return s.touch.body >= 0; });
}

bool Battle::prey(const WorldMap& world, const Projectile& thing, Vec3* place) const {
    const Vec3 way = normalize(thing.velocity);
    float best = 0.35f;  // only what is roughly ahead
    const auto consider = [&](Vec3 at) {
        const Vec3 gap = at - thing.place;
        const float far = length(gap);
        if (far > 45.0f || far < 0.2f) {
            return;
        }
        const float ahead = dot(gap, way) / far - far * 0.008f;
        if (ahead > best && world.clearPath(thing.place, at, 0.03f) >= 1.0f) {
            best = ahead;
            *place = at;
        }
    };
    const float before = best;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const auto me = static_cast<std::size_t>(thing.by);
        if (bodies_[i].there && i != me && bodies_[i].team != bodies_[me].team) {
            consider(mix(bodies_[i].feet, bodies_[i].head, 0.65f));
        }
    }
    for (const Target& target : targets_) {
        if (target.standing()) {
            consider(target.place + Vec3{0.0f, 1.1f, 0.0f});
        }
    }
    return best > before;
}

void Battle::land(const WorldMap& world, Projectile& thing, const Touch& touch, const BattleInput& input, std::vector<SoundCue>& cues) {
    const Gun& gun = gunOf(thing.gun);
    const bool alive = touch.body >= 0 || touch.target >= 0;
    thing.done = true;
    switch (gun.shot) {
        case Shot::kArrow:
        case Shot::kKnife:
            strike(thing.by, thing.gun, touch, thing.damage * (touch.head ? kHeadshot : 1.0f), thing.place, cues);
            if (!alive) {
                // Stays in the wall for a while.
                thing.done = false;
                thing.stuck = true;
                thing.life = thing.age + 5.0f;
                cues.push_back({Sound::kHitWall, 0.5f, true, thing.place});
            }
            break;
        case Shot::kDisc:
            if (!alive && thing.bounces < 4) {
                ++thing.bounces;
                thing.done = false;
                thing.velocity = thing.velocity - touch.ray.normal * (2.0f * dot(thing.velocity, touch.ray.normal));
                thing.place = thing.place + touch.ray.normal * 0.06f;
                burstOfLight(thing.place, gun.tint, 4, 2.0f);
                break;
            }
            strike(thing.by, thing.gun, touch, thing.damage * (touch.head ? kHeadshot : 1.0f), thing.place, cues);
            burstOfLight(thing.place, gun.tint, 10, 4.0f);
            break;
        case Shot::kSticky:
            thing.done = false;
            thing.stuck = true;
            thing.life = thing.age + 1.4f;
            cues.push_back({Sound::kBounce, 0.8f, true, thing.place});
            break;
        case Shot::kSpirit:
            strike(thing.by, thing.gun, touch, thing.damage, thing.place, cues);
            burstOfLight(thing.place, gun.tint, gun.blast > 0.0f ? 12 : 6, 3.0f);
            break;
        case Shot::kPlasma:
            strike(thing.by, thing.gun, touch, thing.damage * (touch.head ? 1.5f : 1.0f), thing.place, cues);
            burstOfLight(thing.place, gun.tint, 12, 4.5f);
            glow(thing.place, {}, 0.8f, 0.16f, gun.tint);
            cues.push_back({Sound::kHitWall, 0.5f, true, thing.place});
            break;
        case Shot::kGravity:
        case Shot::kMist: {
            Field field;
            field.heals = gun.shot == Shot::kMist;
            field.by = thing.by;
            field.gun = thing.gun;
            field.place = thing.place + touch.ray.normal * (field.heals ? 0.2f : 0.9f);
            field.left = kFieldSeconds;
            fields_.push_back(field);
            cues.push_back({field.heals ? Sound::kHeal : Sound::kPlasma, 1.0f, true, thing.place});
            break;
        }
        default:
            explode(world, thing.by, thing.gun, thing.place + touch.ray.normal * 0.08f, input, gun.blast, thing.damage, cues);
            if (gun.shot == Shot::kFirework) {
                for (int i = 0; i < 5; ++i) {
                    burstOfLight(thing.place + Vec3{0.0f, 0.6f, 0.0f}, static_cast<Tint>(i + 1), 14, 11.0f);
                }
            }
            break;
    }
}

void Battle::moveProjectiles(const WorldMap& world, const BattleInput& input, float step, std::vector<SoundCue>& cues) {
    // Landing can start explosions, but never adds new things to this list.
    for (Projectile& thing : projectiles_) {
        const Gun& gun = gunOf(thing.gun);
        thing.age += step;
        if (thing.stuck) {
            if (gun.shot == Shot::kSticky && thing.age >= thing.life) {
                explode(world, thing.by, thing.gun, thing.place, input, gun.blast, thing.damage, cues);
            }
            thing.done = thing.age >= thing.life;
            continue;
        }
        const int steps = std::max(1, static_cast<int>(std::ceil(step * 60.0f - 0.01f)));
        const float dt = step / static_cast<float>(steps);
        for (int i = 0; i < steps && !thing.done && !thing.stuck; ++i) {
            thing.velocity.y -= fallOf(gun.shot) * dt;
            if (gun.shot == Shot::kSpirit && thing.age > 0.10f) {
                Vec3 to;
                if (prey(world, thing, &to)) {
                    const Vec3 now = normalize(thing.velocity);
                    thing.velocity = normalize(now + (normalize(to - thing.place) - now) * std::min(1.0f, dt * 9.0f)) * gun.speed;
                }
            }
            const float speed = length(thing.velocity);
            const Vec3 way = thing.velocity * (1.0f / std::max(speed, 0.01f));
            const float far = speed * dt;
            Touch touch = firstTouch(world, thing.by, thing.place, way, far + 0.04f);
            smash(world, thing.place, way, std::min(far + 0.04f, touch.ray.distance), cues);
            if (touch.ray.hit || touch.body >= 0 || touch.target >= 0) {
                thing.place = thing.place + way * std::max(0.0f, touch.ray.distance - 0.03f);
                if (touch.ray.door >= 0 && touch.body < 0 && touch.target < 0) {
                    doorHits_.push_back({touch.ray.door, thing.by, gunOf(thing.gun).damage, way});
                }
                land(world, thing, touch, input, cues);
            } else {
                thing.place = thing.place + way * far;
                // The sea ends a flight.
                if (thing.place.y < -6.0f) {
                    thing.done = true;
                }
            }
        }
        if (!thing.done && !thing.stuck && thing.age >= thing.life) {
            Touch nothing;
            thing.done = true;
            if (gun.blast > 0.0f && gun.shot != Shot::kSpirit) {
                land(world, thing, nothing, input, cues);
                thing.done = true;
            }
        }
        // A trail of light or smoke.
        thing.puffIn -= step;
        if (!thing.stuck && thing.puffIn <= 0.0f && gun.shot != Shot::kKnife) {
            thing.puffIn = 0.022f;
            const Vec3 back = normalize(thing.velocity) * -0.6f;
            if (gun.shot == Shot::kRocket || gun.shot == Shot::kFirework) {
                puffs_.push_back({Puff::Kind::kSmoke, thing.place + back * 0.6f, back, 0.16f, 0.0f, 0.7f, random() * 6.0f});
                glow(thing.place + back * 0.5f, back * 2.0f, 0.11f, 0.16f, Tint::kOrange);
            } else {
                glow(thing.place, {}, gun.shot == Shot::kArrow || gun.shot == Shot::kShell ? 0.025f : 0.07f, 0.28f, gun.tint);
            }
        }
    }
    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(), [](const Projectile& p) { return p.done; }), projectiles_.end());
}

void Battle::updateFields(const WorldMap& world, float step, std::vector<SoundCue>& cues) {
    for (Field& field : fields_) {
        const Gun& gun = gunOf(field.gun);
        field.left -= step;
        field.tick += step;
        if (random() < step * 26.0f) {
            const float a = random() * 2.0f * kPi;
            const float far = gun.blast * (0.5f + 0.5f * random());
            const Vec3 out{std::cos(a) * far, (field.heals ? 0.3f : 0.0f) + random() * 1.4f, std::sin(a) * far};
            glow(field.place + out, field.heals ? Vec3{0.0f, 1.2f, 0.0f} : out * -1.9f, 0.06f, 0.55f, gun.tint);
        }
        constexpr float kTick = 0.25f;
        if (field.tick < kTick) {
            continue;
        }
        field.tick -= kTick;
        if (!owned(field.by)) {
            continue;
        }
        for (std::size_t i = 0; i < bodies_.size(); ++i) {
            const Body& body = bodies_[i];
            const Vec3 middle = mix(body.feet, body.head, 0.55f);
            const bool friendly = body.team == bodies_[static_cast<std::size_t>(field.by)].team;
            if (!body.there || friendly != field.heals || length(middle - field.place) > gun.blast ||
                world.clearPath(field.place, middle, 0.05f) < 1.0f) {
                continue;
            }
            if (!field.heals) {
                hitBody({field.by, static_cast<int>(i), gun.damage * kTick, false, middle, field.gun, false}, cues);
            } else if (i == 0) {
                bag_.heal(gun.damage * kTick);
            } else {
                heals_.push_back({static_cast<int>(i), gun.damage * kTick});
            }
        }
    }
    fields_.erase(std::remove_if(fields_.begin(), fields_.end(), [](const Field& f) { return f.left <= 0.0f; }), fields_.end());
}

std::vector<std::pair<int, float>> Battle::takeHeals() {
    std::vector<std::pair<int, float>> heals;
    heals.swap(heals_);
    return heals;
}

Battle::Touch Battle::firstTouch(const WorldMap& world, int by, Vec3 from, Vec3 way, float range) const {
    Touch touch;
    touch.ray = world.cast(from, way, range);
    for (std::size_t i = 0; i < targets_.size(); ++i) {
        if (!targets_[i].standing() || length(targets_[i].place - from) > range + 2.5f) {
            continue;
        }
        bool head = false;
        const float at = targets_[i].cast(from, way, &head);
        if (at >= 0.0f && at < touch.ray.distance) {
            touch.ray.distance = at;
            touch.ray.hit = true;
            touch.target = static_cast<int>(i);
            touch.head = head;
        }
    }
    for (const Shield& shield : shields_) {
        // The line as the box sees it.
        const float c = std::cos(shield.turn);
        const float n = std::sin(shield.turn);
        const auto turned = [c, n](Vec3 v) { return Vec3{v.x * c + v.z * n, v.y, -v.x * n + v.z * c}; };
        const Vec3 start = turned(from - shield.middle);
        const Vec3 go = turned(way);
        float enter = 0.0f;
        float leave = touch.ray.distance;
        Vec3 normal{};
        for (int axis = 0; axis < 3; ++axis) {
            const float p = axis == 0 ? start.x : axis == 1 ? start.y : start.z;
            const float v = axis == 0 ? go.x : axis == 1 ? go.y : go.z;
            const float half = axis == 0 ? shield.half.x : axis == 1 ? shield.half.y : shield.half.z;
            if (std::fabs(v) < 1e-6f) {
                leave = std::fabs(p) > half ? -1.0f : leave;
                continue;
            }
            const float a = (-half - p) / v;
            const float b = (half - p) / v;
            if (std::min(a, b) > enter) {
                enter = std::min(a, b);
                const float side = v > 0.0f ? -1.0f : 1.0f;
                normal = axis == 0 ? Vec3{c * side, 0.0f, n * side} : axis == 1 ? Vec3{0.0f, side, 0.0f} : Vec3{-n * side, 0.0f, c * side};
            }
            leave = std::min(leave, std::max(a, b));
        }
        if (enter > 0.0f && enter < leave) {
            touch = {};
            touch.ray = {enter, normal, true, false};
        }
    }
    const std::size_t me = static_cast<std::size_t>(by);
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const Body& body = bodies_[i];
        if (!body.there || i == me || body.team == bodies_[me].team || length(body.feet - from) > range + 2.5f) {
            continue;
        }
        float at = 0.0f;
        const auto closer = [&](float gap, float size, bool head) {
            if (gap < size && at > 0.0f && at < touch.ray.distance) {
                touch.ray.distance = at;
                touch.ray.hit = true;
                touch.target = -1;
                touch.body = static_cast<int>(i);
                touch.head = head;
            }
        };
        closer(segmentGap(from, way, body.head, body.head, &at), 0.17f, true);
        // From the shoulders to the knees. That also fits somebody who lies.
        const Vec3 neck = body.head + Vec3{0.0f, -0.26f, 0.0f};
        closer(segmentGap(from, way, mix(body.feet, neck, 0.22f), neck, &at), 0.25f, false);
    }
    return touch;
}

void Battle::setLoot(const LootItem& item) {
    const auto known = std::find_if(loot_.begin(), loot_.end(), [&](const LootItem& i) { return i.id == item.id; });
    if (known != loot_.end()) {
        *known = item;
    } else if (!item.taken && loot_.size() < 6000) {
        loot_.push_back(item);
    }
}

// Only what came after the start of the match can be in a box.
bool Battle::boxed(std::size_t item) const {
    constexpr float kRoom = 1.5f;
    const Vec3 at = loot_[item].place;
    return item >= firstLoot_ && std::any_of(boxes_.begin(), boxes_.end(), [at](Vec3 b) { return std::hypot(b.x - at.x, b.z - at.z) < kRoom && std::fabs(b.y - at.y) < 2.0f; });
}

bool Battle::inBox(Vec3 box) const {
    for (std::size_t i = firstLoot_; i < loot_.size(); ++i) {
        const Vec3 at = loot_[i].place;
        if (!loot_[i].taken && std::hypot(box.x - at.x, box.z - at.z) < 1.5f && std::fabs(box.y - at.y) < 2.0f) {
            return true;
        }
    }
    return false;
}

void Battle::removeBox(Vec3 place) {
    const auto known = std::find_if(boxes_.begin(), boxes_.end(), [place](Vec3 b) { return length(b - place) < 0.01f; });
    if (known != boxes_.end()) {
        boxes_.erase(known);
    }
}

void Battle::hurtBy(const Hit& hit, std::vector<SoundCue>& cues) {
    if (!practice_) {
        lastHurtBy_ = hit.by;
        lastHurt_ = hit;
        hurtPlayer(hit.damage, cues);
        if (!hit.grenade && !hit.vehicle) {
            cues.push_back({Sound::kBulletHit, 1.0f, false, {}});
        }
    }
}

void Battle::hitBody(const Hit& hit, std::vector<SoundCue>& cues) {
    if (practice_ || !owned(hit.by)) {
        return;
    }
    if (hit.victim == 0) {
        lastHurtBy_ = hit.by;
        lastHurt_ = hit;
        hurtPlayer(hit.damage * botDamage_, cues);
        if (!hit.grenade && !hit.vehicle) {
            cues.push_back({Sound::kBulletHit, 1.0f, false, {}});
        }
        return;
    }
    hits_.push_back(hit);
    if (hit.by == 0) {
        sinceHit_ = 0.0f;
        lastHitDown_ = false;
        damageDone_ += hit.damage;
        numbers_.push_back({hit.place, hit.damage, hit.head, 0.0f});
        cues.push_back({hit.head ? Sound::kHeadshot : Sound::kHitTarget, 0.9f, false, {}});
    }
}

std::vector<Hit> Battle::takeHits() {
    std::vector<Hit> hits;
    hits.swap(hits_);
    return hits;
}

void Battle::confirmKnockout(bool head) {
    lastHitDown_ = true;
    sinceHit_ = 0.0f;
    headshots_ += head ? 1 : 0;
}

void Battle::sparks(const Touch& touch, Vec3 place, Vec3 way) {
    if (!touch.ray.hit) {
        return;
    }
    const bool soft = touch.target >= 0 || touch.body >= 0;
    const Vec3 out = soft ? way * -1.0f : touch.ray.normal;
    puffs_.push_back({Puff::Kind::kDust, place + out * 0.05f, out * 1.1f, soft ? 0.07f : 0.11f, 0.0f, 0.50f, random() * 6.0f});
    if (!soft) {
        puffs_.push_back({Puff::Kind::kHaze, place + out * 0.10f, out * 2.4f + Vec3{0.0f, 0.4f, 0.0f}, 0.10f, 0.0f, 0.9f, random() * 6.0f});
        // Small pieces break off and a mark stays.
        for (int i = 0; i < 5; ++i) {
            const Vec3 fly{random() - 0.5f, random() * 0.9f, random() - 0.5f};
            puffs_.push_back({Puff::Kind::kChip, place + out * 0.04f, out * (1.2f + 1.8f * random()) + fly * 3.2f, 0.010f + 0.012f * random(), 0.0f, 0.45f + 0.35f * random(), random() * 6.0f});
        }
        if (scars_.size() >= 90) {
            scars_.erase(scars_.begin());
        }
        scars_.push_back({place + out * 0.004f, out, random() * 6.0f, 0.75f + 0.5f * random(), 0.0f});
    }
    for (int i = 0; i < 4; ++i) {
        const Vec3 fly{random() - 0.5f, random() * 0.8f, random() - 0.5f};
        puffs_.push_back({Puff::Kind::kSpark, place + out * 0.03f, out * 2.2f + fly * 4.0f, 0.014f, 0.0f,
                          0.18f + 0.14f * random(), 0.0f});
    }
}

bool Battle::shoot(const WorldMap& world, int by, int gun, Vec3 from, Vec3 way, Vec3 muzzle, std::vector<SoundCue>& cues) {
    return launch(world, by, gun, from, way, muzzle, 1.0f, cues);
}

void Battle::shatter(const WorldMap& world, uint32_t id, Vec3 way, std::vector<SoundCue>& cues) {
    if (id >= broken_.size() || broken_[id] != 0) {
        return;
    }
    broken_[id] = 1;
    ++panesBroken_;
    const Block& pane = world.panes()[id];
    const Vec3 size = pane.high - pane.low;
    cues.push_back({Sound::kGlass, 1.0f, true, (pane.low + pane.high) * 0.5f, 22.0f});
    if (!bodies_.empty() && length(pane.low - bodies_[0].feet) > 70.0f) {
        return;  // too far away to see the pieces
    }
    const auto count = static_cast<int>(std::clamp(size.y * std::max(size.x, size.z) * 7.0f, 12.0f, 30.0f));
    for (int i = 0; i < count && puffs_.size() < 700; ++i) {
        const Vec3 at = pane.low + Vec3{size.x * random(), size.y * random(), size.z * random()};
        const Vec3 wild{random() - 0.5f, random() * 0.7f, random() - 0.5f};
        puffs_.push_back({Puff::Kind::kGlass, at, way * (0.8f + 2.6f * random()) + wild * 2.2f, 0.035f + 0.075f * random() * random(), 0.0f, 0.75f + 0.55f * random(), random() * 6.0f});
    }
    // Some of it glitters.
    for (int i = 0; i < 7; ++i) {
        const Vec3 at = pane.low + Vec3{size.x * random(), size.y * random(), size.z * random()};
        puffs_.push_back({Puff::Kind::kEmber, at, way * (1.0f + 2.0f * random()) + Vec3{0.0f, random(), 0.0f}, 0.05f, 0.0f, 0.30f + 0.25f * random(), 0.0f, Tint::kWhite});
    }
}

void Battle::burstDoor(const Door& door, Vec3 way, std::vector<SoundCue>& cues) {
    const Vec3 size = door.high - door.low;
    const Vec3 middle = (door.low + door.high) * 0.5f;
    cues.push_back({Sound::kDoorBreak, 1.0f, true, middle, 30.0f});
    if (!bodies_.empty() && length(middle - bodies_[0].feet) > 80.0f) {
        return;
    }
    way.y = std::max(0.0f, way.y);
    for (int i = 0; i < 22 && puffs_.size() < 700; ++i) {
        const Vec3 at = door.low + Vec3{size.x * random(), size.y * random(), size.z * random()};
        const Vec3 wild{random() - 0.5f, random() * 0.8f, random() - 0.5f};
        puffs_.push_back({Puff::Kind::kPlank, at, way * (1.5f + 3.6f * random()) + wild * 3.0f, 0.10f + 0.20f * random() * random(), 0.0f, 1.3f + 0.9f * random(), random() * 6.0f});
    }
    for (int i = 0; i < 6; ++i) {
        Puff dust{Puff::Kind::kBlast, door.low + Vec3{size.x * random(), size.y * random(), size.z * random()}, way * (1.2f + random()), 0.45f + 0.3f * random(), 0.0f, 0.8f + 0.5f * random(), random() * 9.0f};
        dust.shade = 0.72f;
        puffs_.push_back(dust);
    }
}

void Battle::foam(Vec3 place, Vec3 way, float size) {
    if (puffs_.size() > 600) {
        return;
    }
    Puff puff{Puff::Kind::kBlast, place + Vec3{(random() - 0.5f) * size, 0.05f, (random() - 0.5f) * size}, way + Vec3{0.0f, 0.5f + random(), 0.0f}, size, 0.0f, 0.55f + 0.35f * random(), random() * 9.0f};
    puff.shade = 2.6f;
    puffs_.push_back(puff);
}

void Battle::dust(Vec3 place, Vec3 way, float size) {
    if (puffs_.size() > 500) {
        return;
    }
    Puff puff{Puff::Kind::kBlast, place + Vec3{(random() - 0.5f) * 0.4f, 0.10f, (random() - 0.5f) * 0.4f}, way + Vec3{0.0f, 0.30f + 0.5f * random(), 0.0f}, size, 0.0f, 0.65f + 0.45f * random(), random() * 9.0f};
    puff.shade = 0.95f;
    puffs_.push_back(puff);
}

void Battle::smash(const WorldMap& world, Vec3 from, Vec3 way, float range, std::vector<SoundCue>& cues) {
    world.panesOnWay(from, way, range, &paneHits_);
    for (std::size_t i = 0; i < paneHits_.size(); ++i) {
        shatter(world, paneHits_[i].pane, way, cues);
    }
}

void Battle::touchGlass(const WorldMap& world, Vec3 place, float radius, Vec3 way, std::vector<SoundCue>& cues) {
    world.panesNear(place, radius, &paneHits_);
    for (std::size_t i = 0; i < paneHits_.size(); ++i) {
        shatter(world, paneHits_[i].pane, way * 0.4f, cues);
    }
}

void Battle::throwGrenade(int by, Vec3 from, Vec3 look, std::vector<SoundCue>& cues, float power) {
    grenades_.push_back({by, from + look * 0.35f, throwVelocity(look, power), kFuse, 0.0f});
    if (owned(by)) {
        deeds_.push_back({by, -1, from, look, power});
    }
    cues.push_back({Sound::kThrow, 0.8f, true, from});
}

int Battle::give(std::size_t id, Inventory* bag) {
    LootItem& item = loot_[id];
    if (item.taken) {
        return 0;
    }
    const int old = bag->packLevel();
    const Slot slot = isGun(item.loot) ? bag->placeFor(item.loot) : Slot::kMain;
    const bool swapped = isGun(item.loot) && bag->owns(slot) && bag->gun(slot) != kFistsId;
    const int oldGun = bag->gun(slot);
    const int oldLoaded = bag->loaded(slot);
    const int taken = bag->take(item.loot, item.amount, item.gun);
    if (taken == 0) {
        return 0;
    }
    lootChanges_.push_back(id);
    if (item.loot == Loot::kScope) {
        item.taken = true;
    } else if (item.loot == Loot::kBackpack) {
        item.taken = old == 0;
        item.amount = old > 0 ? old : item.amount;
    } else if (isGun(item.loot)) {
        item.taken = !swapped;
        if (swapped) {
            item.gun = oldGun;
            item.amount = oldLoaded;
        }
    } else {
        item.amount -= taken;
        item.taken = item.amount <= 0;
    }
    return taken;
}

Vec3 Battle::throwVelocity(Vec3 look, float power) {
    // The usual power gives 15.5 and 4.2, the numbers that bots aim with.
    const float part = std::clamp(power, 0.0f, 1.0f) / kUsualThrow;
    return look * (5.0f + 10.5f * part) + Vec3{0.0f, 1.6f + 2.6f * part, 0.0f};
}

bool Battle::fly(const WorldMap& world, Vec3* place, Vec3* velocity, float step) {
    velocity->y -= 14.0f * step;
    const float speed = length(*velocity);
    const float way = speed * step;
    if (way < 1e-5f) {
        return false;
    }
    const Vec3 direction = *velocity * (1.0f / speed);
    constexpr float kSize = 0.06f;
    const RayHit hit = world.cast(*place, direction, way + kSize);
    if (!hit.hit) {
        *place = *place + direction * way;
        if (place->y < -1.2f) {
            // Water slows it down until it lies on the ground.
            velocity->x *= 0.9f;
            velocity->z *= 0.9f;
        }
        return false;
    }
    *place = *place + direction * std::max(0.0f, hit.distance - kSize) + hit.normal * 0.01f;
    const float into = dot(*velocity, hit.normal);
    *velocity = (*velocity - hit.normal * (into * 1.38f)) * 0.68f;
    if (length(*velocity) < 0.8f && hit.normal.y > 0.6f) {
        *velocity = {};
    }
    return -into > 1.2f;
}

void Battle::explode(const WorldMap& world, int by, int gun, Vec3 place, const BattleInput& input, float radius, float power,
                     std::vector<SoundCue>& cues) {
    const float strong = radius > 4.5f ? 1.0f : 0.7f;
    const float away = length(place - input.feet);
    if (gun != 0 && gunOf(gun).shot == Shot::kFirework) {
        cues.push_back({Sound::kFirework, strong, true, place, 45.0f});
    } else if (away > 85.0f) {
        cues.push_back({Sound::kBlastFar, strong * 1.4f, true, place, 180.0f});
    } else {
        cues.push_back({Sound::kExplosion, strong * 1.3f, true, place, 55.0f});
        cues.push_back({Sound::kDebris, 0.7f * strong, true, place, 18.0f});
    }
    shake_ = std::max(shake_, strong * std::clamp(1.35f - away / 32.0f, 0.0f, 1.0f));
    world.panesNear(place + Vec3{0.0f, 0.5f, 0.0f}, radius * 1.35f, &paneHits_);
    for (std::size_t i = 0; i < paneHits_.size(); ++i) {
        const Vec3 out = normalize(paneHits_[i].place - place, {0.0f, 1.0f, 0.0f});
        shatter(world, paneHits_[i].pane, out * 1.8f, cues);
    }
    world.doorsNear(place, radius * 0.75f, &doorsFound_);
    for (const uint32_t id : doorsFound_) {
        const Door& door = world.doors()[id];
        if (world.doorState(id) != DoorState::kBroken) {
            doorHits_.push_back({static_cast<int>(id), by, 1000.0f, normalize((door.low + door.high) * 0.5f - place, {0.0f, 0.0f, 1.0f})});
        }
    }
    const Vec3 from = place + Vec3{0.0f, 0.25f, 0.0f};
    const auto damageAt = [&](Vec3 body) {
        const Vec3 way = body - from;
        const float distance = length(way);
        if (distance >= radius) {
            return 0.0f;
        }
        // Walls protect.
        if (distance > 0.3f && world.cast(from, way * (1.0f / distance), distance - 0.1f).hit) {
            return 0.0f;
        }
        return power * std::min(1.0f, 1.25f * (1.0f - distance / radius));
    };
    for (std::size_t i = 0; i < targets_.size(); ++i) {
        const Vec3 body = targets_[i].place + Vec3{0.0f, 1.0f, 0.0f};
        if (const float damage = damageAt(body); by == 0 && targets_[i].standing() && damage > 0.0f) {
            hitTarget(i, damage, false, body + Vec3{0.0f, 0.4f, 0.0f}, cues);
        }
    }
    const float own = damageAt(input.feet + Vec3{0.0f, 0.7f, 0.0f});
    const bool friendly = !bodies_.empty() && by > 0 && bodies_[static_cast<std::size_t>(by)].team == bodies_[0].team;
    if (own > 0.0f && !friendly && !practice_ && owned(by)) {
        lastHurtBy_ = by;
        lastHurt_ = {by, 0, own, false, from, gun, true};
        hurtPlayer(by == 0 ? own : own * botDamage_, cues);
    }
    for (std::size_t i = 1; i < bodies_.size(); ++i) {
        const Body& body = bodies_[i];
        const bool same = static_cast<int>(i) != by && body.team == bodies_[static_cast<std::size_t>(by)].team;
        if (!body.there || same) {
            continue;
        }
        const Vec3 middle = mix(body.feet, body.head, 0.5f);
        if (const float damage = damageAt(middle); damage > 0.0f) {
            hitBody({by, static_cast<int>(i), damage, false, body.head, gun, true}, cues);
        }
    }

    // A flash, a ball of fire that rolls upwards and cools down to dark smoke, dust along the ground, glowing
    // pieces with a tail, stones, and a burnt place.
    const float big = radius / kBlast;
    puffs_.push_back({Puff::Kind::kFlash, from, {0.0f, 1.0f, 0.0f}, 10.0f * big, 0.0f, 0.06f, 0.0f});
    puffs_.push_back({Puff::Kind::kRing, from + Vec3{0.0f, 0.1f, 0.0f}, {}, radius * 0.95f, 0.0f, 0.28f, 0.0f});
    const auto cloud = [&](Vec3 at, Vec3 way, float size, float delay, float life, float heat, float shade) {
        Puff puff{Puff::Kind::kBlast, at, way, size * big, -delay, life, random() * 9.0f};
        puff.heat = heat;
        puff.shade = shade;
        puffs_.push_back(puff);
    };
    for (int i = 0; i < 11; ++i) {
        const Vec3 way = normalize({random() - 0.5f, 0.10f + random() * 0.75f, random() - 0.5f});
        cloud(from + way * (0.35f * big), way * (4.0f + 5.0f * random()) * big, 0.85f + 0.75f * random(), 0.0f, 0.75f + 0.55f * random(), 1.0f, 0.24f);
    }
    for (int i = 0; i < 9; ++i) {
        // The column of smoke that stays.
        const Vec3 way{(random() - 0.5f) * 1.6f, 1.6f + 1.9f * random(), (random() - 0.5f) * 1.6f};
        cloud(from + Vec3{way.x, 0.4f + 0.5f * random(), way.z} * (0.7f * big), way * big, 1.05f + 0.85f * random(), 0.05f + 0.10f * random(), 2.0f + 1.4f * random(), 0.42f, 0.26f + 0.22f * random());
    }
    for (int i = 0; i < 12; ++i) {
        const float a = (static_cast<float>(i) + random()) / 12.0f * 2.0f * kPi;
        const Vec3 way{std::cos(a), 0.06f, std::sin(a)};
        cloud(place + way * (0.5f * big) + Vec3{0.0f, 0.15f, 0.0f}, way * (7.5f + 3.0f * random()) * big, 0.55f + 0.35f * random(), 0.0f, 0.9f + 0.6f * random(), 0.0f, 0.62f);
    }
    for (int i = 0; i < 34; ++i) {
        const Vec3 way = normalize({random() - 0.5f, random() * 0.95f, random() - 0.5f});
        puffs_.push_back({Puff::Kind::kEmber, from, way * (8.0f + 13.0f * random()) * big, 0.07f, 0.0f, 0.45f + 0.75f * random(), 0.0f, Tint::kOrange});
    }
    for (int i = 0; i < 16; ++i) {
        const Vec3 way = normalize({random() - 0.5f, 0.25f + random() * 0.8f, random() - 0.5f});
        puffs_.push_back({Puff::Kind::kRubble, from, way * (5.0f + 7.0f * random()) * big, 0.025f + 0.040f * random(), 0.0f, 1.1f + 0.7f * random(), random() * 6.0f});
    }
    const float ground = world.floorAt(place.x, place.z, 0.1f, place.y + 0.4f);
    if (place.y - ground < 1.2f && ground > -0.05f) {
        if (scars_.size() >= 90) {
            scars_.erase(scars_.begin());
        }
        const bool open = ground - world.groundAt(place.x, place.z) < 0.03f;
        scars_.push_back({{place.x, ground + 0.03f, place.z}, open ? world.groundNormalAt(place.x, place.z) : Vec3{0.0f, 1.0f, 0.0f}, random() * 6.0f, 1.7f * big, 0.0f, true});
    }
}

void Battle::age(const WorldMap& world, float step) {
    sinceHit_ += step;
    sinceHurt_ += step;
    for (Target& target : targets_) {
        target.shake = std::max(0.0f, target.shake - step * 3.5f);
        if (target.down > 0.0f) {
            target.down -= step;
            if (target.down <= 0.0f) {
                target.down = 0.0f;
                target.health = Target::kFullHealth;
            }
        }
    }
    for (Streak& streak : streaks_) {
        streak.flown += streak.speed * step;
        streak.age += step;
    }
    for (Puff& puff : puffs_) {
        puff.age += step;
        puff.place = puff.place + (puff.kind == Puff::Kind::kFlash || puff.age < 0.0f ? Vec3{} : puff.velocity * step);
        if (puff.kind == Puff::Kind::kSpark || puff.kind == Puff::Kind::kChip) {
            puff.velocity.y -= (puff.kind == Puff::Kind::kChip ? 9.8f : 12.0f) * step;
        } else if (puff.kind == Puff::Kind::kGlass || puff.kind == Puff::Kind::kRubble || puff.kind == Puff::Kind::kPlank || puff.kind == Puff::Kind::kEmber) {
            puff.velocity.y -= 9.8f * step;
            if (puff.age >= 0.0f && puff.velocity.y < 0.0f && puff.kind != Puff::Kind::kEmber) {
                // Falls on the floor and lies there.
                const float floor = world.floorAt(puff.place.x, puff.place.z, 0.02f, puff.place.y + 0.4f) + 0.015f;
                if (puff.place.y < floor) {
                    puff.place.y = floor;
                    puff.velocity = {puff.velocity.x * 0.35f, -puff.velocity.y * 0.22f, puff.velocity.z * 0.35f};
                }
            }
        } else if (puff.kind == Puff::Kind::kBlast) {
            if (puff.age >= 0.0f) {
                puff.velocity = puff.velocity * std::max(0.0f, 1.0f - 3.4f * step);
                puff.velocity.y += (puff.heat > 0.1f ? 2.6f : 0.25f) * step;
            }
        } else {
            puff.velocity = puff.velocity * std::max(0.0f, 1.0f - (puff.kind == Puff::Kind::kHaze ? 4.5f : 3.0f) * step);
            puff.velocity.y += puff.kind == Puff::Kind::kHaze ? 1.1f * step : 0.0f;
        }
    }
    for (Case& one : cases_) {
        one.age += step;
        if (one.lies) {
            continue;
        }
        one.velocity.y -= 9.8f * step;
        one.place = one.place + one.velocity * step;
        one.turn += one.spin * step;
        const float floor = world.floorAt(one.place.x, one.place.z, 0.02f, one.place.y + 0.35f) + 0.008f;
        if (one.place.y <= floor) {
            one.place.y = floor;
            if (one.velocity.y > -1.2f) {
                one.lies = true;
            }
            one.velocity = Vec3{one.velocity.x * 0.45f, -one.velocity.y * 0.32f, one.velocity.z * 0.45f};
            one.spin *= 0.5f;
        }
    }
    for (Scar& mark : scars_) {
        mark.age += step;
    }
    for (Number& number : numbers_) {
        number.age += step;
    }
    for (Note& note : notes_) {
        note.age += step;
    }
    for (Flying& thing : flying_) {
        thing.age += step;
    }
    const auto drop = [](auto& list, const auto& over) {
        list.erase(std::remove_if(list.begin(), list.end(), over), list.end());
    };
    drop(streaks_, [](const Streak& s) { return s.beam ? s.age > 0.09f : s.flown > s.length + s.tail && s.age > (s.wake ? kWakeSeconds : kLineSeconds); });
    drop(cases_, [](const Case& c) { return c.age > 6.0f; });
    drop(scars_, [](const Scar& c) { return c.age > 16.0f; });
    drop(puffs_, [](const Puff& p) { return p.age >= p.life; });
    drop(numbers_, [](const Number& n) { return n.age > 0.8f; });
    drop(flying_, [](const Flying& f) { return f.age > kFlySeconds; });
    drop(notes_, [](const Note& n) { return n.age > 2.6f; });
}

void Battle::update(const WorldMap& world, const BattleInput& input, float stepSeconds,
                    std::vector<SoundCue>& cues) {
    shot_ = punched_ = thrown_ = picked_ = false;
    shake_ = 0.0f;
    kickUp_ = kickSide_ = 0.0f;
    // First the marks of earlier frames, so new ones are drawn from their beginning.
    age(world, stepSeconds);

    if (bag_.update(stepSeconds)) {
        cues.push_back({Sound::kReloadIn, 0.9f, false, {}});
    }
    if (bag_.justHealed()) {
        cues.push_back({Sound::kHeal, 0.9f, false, {}});
    }
    if (input.select >= 0 && bag_.select(static_cast<Slot>(input.select))) {
        bag_.stopHealing();
        cues.push_back({Sound::kSwitch, 0.7f, false, {}});
    }
    if (input.reload && bag_.startReload()) {
        cues.push_back({Sound::kReloadOut, 0.9f, false, {}});
    }
    if (input.heal) {
        if (bag_.healing()) {
            bag_.stopHealing();
        } else if (bag_.startHealing()) {
            cues.push_back({Sound::kSwitch, 0.7f, false, {}});
        }
    }

    bloom_ = std::max(0.0f, bloom_ - stepSeconds * (input.fire ? 0.6f : 3.0f));
    const float moving = std::min(1.0f, input.speed / 7.0f);
    // The tripod only helps when it stands on the ground.
    const float loose = bag_.gun() == kTripodId && input.steady >= 1.0f ? 0.05f : 0.0f;
    spread_ = (bag_.data().spread + (input.aiming ? 0.0f : 0.012f) + moving * 0.022f + bloom_ * 0.016f + loose) *
              (input.aiming ? 0.55f : 1.0f) * input.steady;
    if (bag_.data().shot == Shot::kBeam) {
        spread_ = 0.0f;
    }

    if (input.handsFree) {
        // The row that was touched belongs to the list of the last frame.
        if (input.pick >= 0 && static_cast<std::size_t>(input.pick) < nearby_.size()) {
            pick(nearby_[static_cast<std::size_t>(input.pick)], cues);
            smartWait_ = 0.35f;
        }
        smartWait_ -= stepSeconds;
        if (input.smartPick && smartWait_ <= 0.0f) {
            const auto next = std::find_if(nearby_.begin(), nearby_.end(), [this](std::size_t id) { return wanted(loot_[id]); });
            if (next != nearby_.end()) {
                pick(*next, cues);
                smartWait_ = 0.22f;  // one after the other, so that everybody sees what comes
            }
        }
        lookAround(world, input.feet);
    } else {
        nearby_.clear();
    }
    aimsAt_ = 0.0f;
    if (input.handsFree && bag_.data().fire != Fire::kMelee) {
        const Touch seen = firstTouch(world, 0, input.eye + input.look * input.reach, input.look, bag_.data().range);
        if (seen.body >= 0 || seen.target >= 0) {
            aimsAt_ = powerAt(bag_.data(), seen.ray.distance);
        }
    }
    useGun(world, input, stepSeconds, cues);
    moveProjectiles(world, input, stepSeconds, cues);
    updateFields(world, stepSeconds, cues);

    arc_.clear();
    throwReach_ = 0.0f;
    if (input.handsFree && bag_.grenades() > 0 && (input.holdGrenade || input.throwGrenade)) {
        Vec3 place = input.chest + input.look * 0.35f;
        Vec3 velocity = throwVelocity(input.look, input.throwPower);
        if (input.throwGrenade) {
            if (bag_.useGrenade()) {
                grenades_.push_back({0, place, velocity, kFuse, 0.0f});
                deeds_.push_back({0, -1, input.chest, input.look, input.throwPower});
                thrown_ = true;
                cues.push_back({Sound::kThrow, 0.8f, false, {}});
            }
        } else {
            // Shows the way until the first touch.
            constexpr float kStep = 1.0f / 40.0f;
            for (int i = 0; i < 120; ++i) {
                if (fly(world, &place, &velocity, kStep)) {
                    arc_.push_back(place);
                    break;
                }
                if (i % 3 == 0) {
                    arc_.push_back(place);
                }
            }
            throwReach_ = arc_.empty() ? 0.0f : std::max(0.1f, std::hypot(arc_.back().x - input.feet.x, arc_.back().z - input.feet.z));
        }
    }
    for (Grenade& grenade : grenades_) {
        const int steps = std::max(1, static_cast<int>(std::ceil(stepSeconds * 90.0f)));
        const float step = stepSeconds / static_cast<float>(steps);
        for (int i = 0; i < steps; ++i) {
            const float fast = length(grenade.velocity);
            if (fast > 2.0f && i % 3 == 0) {
                smash(world, grenade.place, grenade.velocity * (1.0f / fast), fast * step * 3.0f, cues);
            }
            if (fly(world, &grenade.place, &grenade.velocity, step)) {
                cues.push_back({Sound::kBounce, 0.8f, true, grenade.place});
            }
        }
        grenade.spin += length(grenade.velocity) * stepSeconds * 1.4f;
        grenade.fuse -= stepSeconds;
        if (grenade.fuse <= 0.0f) {
            explode(world, grenade.by, 0, grenade.place, input, kBlast, kBlastDamage, cues);
        }
    }
    grenades_.erase(std::remove_if(grenades_.begin(), grenades_.end(),
                                   [](const Grenade& g) { return g.fuse <= 0.0f; }),
                    grenades_.end());
}

void Battle::draw(SceneRenderer& renderer, const BattleModels& models, Vec3 eye, float seconds,
                  std::size_t packDesign) const {
    for (std::size_t i = 0; i < loot_.size(); ++i) {
        const LootItem& item = loot_[i];
        const float distance = length(item.place - eye);
        if (item.taken || distance > (renderer.drawingShadows() ? 22.0f : 60.0f) || !renderer.seesThing(item.place + Vec3{0.0f, 0.3f, 0.0f}, 0.6f) || boxed(i)) {
            continue;
        }
        const auto kind = static_cast<std::size_t>(item.loot);
        const float own = static_cast<float>(i) * 1.7f;
        const bool weapon = isGun(item.loot);
        const float lift = (weapon || item.loot == Loot::kGrenade ? 0.42f : 0.22f) +
                           std::sin(seconds * 2.0f + own) * 0.04f;
        const Mesh& model = modelOf(models, item.loot, item.amount, item.gun, packDesign);
        renderer.mesh(model,
                      Mat4::translation(item.place + Vec3{0.0f, lift, 0.0f}) *
                          Mat4::rotationY(seconds * 0.9f + own) *
                          Mat4::rotationZ(weapon ? 0.15f : 0.0f) * evenly(kSizes[kind]));
    }
    for (const Target& target : targets_) {
        if (length(target.place - eye) > 180.0f || !renderer.seesThing(target.place, 2.5f)) {
            continue;
        }
        const Mat4 place = Mat4::translation(target.place) * Mat4::rotationY(kPi - target.turn);
        // Falls quickly, stands up slowly.
        float lean = std::sin(target.shake * 14.0f) * target.shake * 0.10f;
        if (target.down > 0.0f) {
            const float falling = std::min(1.0f, (Target::kDownSeconds - target.down) / 0.30f);
            const float rising = std::min(1.0f, target.down / 0.7f);
            lean = -1.48f * std::min(falling * falling, rising);
        }
        renderer.mesh(models.post, place);
        renderer.mesh(models.board, place * Mat4::translation({0.0f, 0.42f, 0.0f}) * Mat4::rotationX(lean));
    }
    for (const Projectile& thing : projectiles_) {
        const Gun& gun = gunOf(thing.gun);
        const Mat4 at = Mat4::translation(thing.place) * along(normalize(thing.velocity, {0.0f, 0.0f, 1.0f}));
        switch (gun.shot) {
            case Shot::kArrow: renderer.mesh(models.gear[Gear::kArrow], at); break;
            case Shot::kKnife:
                renderer.mesh(models.gear[Gear::kKnife], at * Mat4::rotationX(thing.stuck ? 0.0f : thing.age * 26.0f) * evenly(1.3f));
                break;
            case Shot::kRocket:
            case Shot::kFirework: renderer.mesh(models.gear[Gear::kRocket], at); break;
            case Shot::kShell:
            case Shot::kLob:
            case Shot::kMist: renderer.mesh(models.gear[Gear::kGrenade], at * Mat4::rotationX(thing.age * 9.0f) * evenly(1.2f)); break;
            case Shot::kSticky:
                renderer.mesh(models.gear.gun(thing.gun), at * Mat4::rotationX(thing.stuck ? 0.0f : thing.age * 12.0f) * evenly(1.6f));
                break;
            default: break;  // drawn as light
        }
    }
    for (const Grenade& grenade : grenades_) {
        renderer.mesh(models.gear[Gear::kGrenade],
                      Mat4::translation(grenade.place) * Mat4::rotationY(grenade.spin * 0.7f) *
                          Mat4::rotationX(grenade.spin) * evenly(1.5f));
    }
}

// Fire, smoke and glowing pieces. They are collected here and drawn together after the sky.
void Battle::drawFire(SceneRenderer& renderer) const {
    constexpr Vec3 kHot{1.0f, 0.55f, 0.16f};
    constexpr Vec3 kIce{0.75f, 0.92f, 1.0f};
    bool half = false;
    for (const Puff& puff : puffs_) {
        if (puff.age < 0.0f) {
            continue;
        }
        const float t = puff.age / puff.life;
        if (puff.kind == Puff::Kind::kEmber) {
            Spark spark;
            const bool cold = puff.tint == Tint::kWhite;
            spark.color = cold ? kIce : mix(kHot, Vec3{1.0f, 0.18f, 0.03f}, t);
            spark.size = puff.size * (cold ? 1.0f : 1.2f);
            spark.shape = static_cast<float>(cold ? Spark::Shape::kStar : Spark::Shape::kEmber);
            spark.turn = puff.age * 5.0f;
            // A short tail against the way.
            for (int i = 0; i < (cold ? 1 : 3); ++i) {
                spark.at = puff.place - puff.velocity * (0.014f * static_cast<float>(i));
                spark.light = (1.0f - t * t) * (1.0f - 0.3f * static_cast<float>(i));
                renderer.spark(spark);
            }
        } else if (puff.kind == Puff::Kind::kBlast) {
            // A slow phone draws every second one. Large see-through pictures are the heaviest thing for it.
            half = !half;
            if (half && renderer.quality() == 0) {
                continue;
            }
            Cloud cloud;
            cloud.at = puff.place;
            cloud.size = puff.size * (0.55f + 1.15f * std::sqrt(t));
            cloud.heat = puff.heat * std::max(0.0f, 1.0f - t * (puff.heat > 0.7f ? 1.7f : 3.2f));
            cloud.cover = (puff.heat > 0.1f || puff.shade > 1.5f ? 0.94f : 0.60f) * (1.0f - t) * std::min(1.0f, 0.4f + puff.age * 14.0f);
            cloud.seed = puff.turn + puff.age * 0.10f;
            cloud.shade = puff.shade;
            renderer.cloud(cloud);
        }
    }
}

void Battle::drawFlying(SceneRenderer& renderer, const BattleModels& models, Vec3 chest,
                        std::size_t packDesign) const {
    for (const Flying& thing : flying_) {
        // First up from the ground, then faster and smaller to the player.
        const float t = std::min(1.0f, thing.age / kFlySeconds);
        const float way = t * t * (3.0f - 2.0f * t);
        const Vec3 at = mix(thing.from + Vec3{0.0f, 0.3f, 0.0f}, chest, way) +
                        Vec3{0.0f, 0.55f * std::sin(t * kPi), 0.0f};
        renderer.mesh(modelOf(models, thing.loot, thing.amount, thing.gun, packDesign),
                      Mat4::translation(at) * Mat4::rotationY(thing.age * 11.0f) *
                          evenly(kSizes[static_cast<std::size_t>(thing.loot)] * (1.0f - 0.72f * way)));
    }
}

void Battle::drawEffects(SceneRenderer& renderer, const BattleModels& models, Vec3 eye,
                         float seconds) const {
    const auto clear = [&renderer](const Mesh& mesh, const Mat4& at, float opacity) {
        renderer.clearMesh(mesh, at, opacity, false);
    };
    for (std::size_t i = 0; i < loot_.size(); ++i) {
        const LootItem& item = loot_[i];
        if (item.taken || length(item.place - eye) > 60.0f || !renderer.seesThing(item.place + Vec3{0.0f, 0.1f, 0.0f}, 0.5f) || boxed(i)) {
            continue;
        }
            const bool ammo = ammoOf(item.loot) != Ammo::kNone;
        const bool help = item.loot == Loot::kMedkit || item.loot == Loot::kDrink ||
                          item.loot == Loot::kBackpack || item.loot == Loot::kScope;
        const Mesh& ring = ammo ? models.ringAmmo : help ? models.ringHelp : models.ringWeapon;
        clear(ring, Mat4::translation(item.place + Vec3{0.0f, 0.04f, 0.0f}),
              0.50f + 0.25f * std::sin(seconds * 3.0f + static_cast<float>(i) * 1.7f));
    }
    for (const Case& one : cases_) {
        if (length(one.place - eye) < 16.0f) {
            const Mat4 at = Mat4::translation(one.place) * Mat4::rotationY(one.turn * 0.7f) * Mat4::rotationZ(one.lies ? 1.5707963f : one.turn) * evenly(one.size);
            renderer.mesh(models.brass, one.red ? at * Mat4::scaling({1.3f, 0.9f, 1.3f}) : at);
        }
    }
    for (const Scar& mark : scars_) {
        if (mark.burnt) {
            if (length(mark.place - eye) < 90.0f) {
                clear(models.burn, Mat4::translation(mark.place) * along(mark.normal) * Mat4::rotationZ(mark.turn) * evenly(mark.size), 0.72f * std::min(1.0f, (16.0f - mark.age) * 0.4f));
            }
            continue;
        }
        if (length(mark.place - eye) < 60.0f) {
            if (mark.age < 0.7f) {
                // The metal is still hot.
                const float hot = 1.0f - mark.age / 0.7f;
                clear(models.glows[static_cast<std::size_t>(Tint::kOrange)], Mat4::translation(mark.place) * along(mark.normal) * Mat4::scaling({0.040f, 0.040f, 0.010f}), 0.75f * hot * hot);
            }
            clear(models.scar, Mat4::translation(mark.place) * along(mark.normal) * Mat4::rotationZ(mark.turn) * evenly(mark.size), std::min(0.95f, (16.0f - mark.age) * 0.5f));
        }
    }
    for (const Streak& streak : streaks_) {
        if (streak.beam) {
            const float left = 1.0f - streak.age / 0.09f;
            const float thick = (0.022f + 0.0011f * length(streak.from - eye)) * left;
            clear(models.streaks[static_cast<std::size_t>(streak.tint)], Mat4::translation(streak.from) * along(streak.direction) *
                                                                              Mat4::scaling({thick, thick, streak.length}), 0.9f);
            continue;
        }
        if (streak.wake) {
            // Air that was pushed aside. It gets wider and is gone.
            const float t = std::min(1.0f, streak.age / kWakeSeconds);
            const float wide = (0.010f + 0.0012f * length(streak.from - eye)) * (1.0f + 2.2f * t);
            clear(models.streaks[static_cast<std::size_t>(Tint::kWhite)], Mat4::translation(streak.from) * along(streak.direction) *
                                              Mat4::scaling({wide, wide, std::min(streak.length, streak.flown)}), 0.60f * (1.0f - t) * (1.0f - t));
        } else if (streak.age < kLineSeconds) {
            // The eye keeps the whole way of a bullet for a moment.
            const float t = streak.age / kLineSeconds;
            const float wide = streak.thick * (0.008f + 0.0014f * length(streak.from - eye)) * (1.0f - 0.5f * t);
            clear(models.streaks[static_cast<std::size_t>(streak.tint)], Mat4::translation(streak.from) * along(streak.direction) *
                                              Mat4::scaling({wide, wide, std::min(streak.length, streak.flown)}), 0.85f * (1.0f - t));
        }
        if (streak.flown < streak.length) {
            // The bullet itself shines like chrome. Larger far away, so that it can be seen.
            const Vec3 head = streak.from + streak.direction * streak.flown;
            const float size = streak.bullet * (0.022f + 0.0025f * length(head - eye));
            renderer.mesh(models.round, Mat4::translation(head) * along(streak.direction) * evenly(size));
            clear(models.glows[static_cast<std::size_t>(streak.tint)], Mat4::translation(head) * along(streak.direction) * Mat4::scaling({size * 1.9f, size * 1.9f, size * 4.0f}), 0.30f);
        }
        const float start = std::max(0.0f, streak.flown - streak.tail);
        const float end = std::min(streak.length, streak.flown);
        if (end - start < 0.05f) {
            continue;
        }
        const Vec3 at = streak.from + streak.direction * start;
        // Stays visible far away.
        const float thick = streak.thick * (0.016f + 0.0019f * length(at - eye));
        clear(models.streaks[static_cast<std::size_t>(streak.tint)], Mat4::translation(at) * along(streak.direction) *
                                              Mat4::scaling({thick, thick, end - start}), 0.85f);
    }
    for (const Projectile& thing : projectiles_) {
        const Gun& gun = gunOf(thing.gun);
        const Mesh& light = models.glows[static_cast<std::size_t>(gun.tint)];
        const Mat4 at = Mat4::translation(thing.place) * along(normalize(thing.velocity, {0.0f, 0.0f, 1.0f}));
        if (gun.shot == Shot::kPlasma || gun.shot == Shot::kGravity) {
            clear(light, at * evenly(0.13f + 0.02f * std::sin(thing.age * 40.0f)), 0.95f);
            clear(light, at * evenly(0.26f), 0.35f);
        } else if (gun.shot == Shot::kDisc) {
            clear(light, at * Mat4::scaling({0.20f, 0.035f, 0.20f}), 0.95f);
        } else if (gun.shot == Shot::kSpirit) {
            const float wave = std::sin(thing.age * 16.0f) * 0.12f;
            clear(light, at * Mat4::translation({wave, 0.0f, 0.0f}) * Mat4::rotationZ(thing.age * 8.0f) *
                             Mat4::scaling(gun.blast > 0.0f ? Vec3{0.10f, 0.10f, 0.34f} : Vec3{0.10f, 0.025f, 0.14f}), 0.95f);
        } else if (gun.shot == Shot::kSticky && thing.stuck) {
            clear(light, at * evenly(0.16f + 0.10f * std::fabs(std::sin(thing.age * 18.0f))), 0.5f);
        }
    }
    for (const Field& field : fields_) {
        const Gun& gun = gunOf(field.gun);
        const float grow = std::min({1.0f, (kFieldSeconds - field.left) * 4.0f, field.left * 3.0f});
        if (field.heals) {
            for (int i = 0; i < 5; ++i) {
                const float a = static_cast<float>(i) * 1.257f + seconds * 0.35f;
                clear(models.mist, Mat4::translation(field.place + Vec3{std::cos(a) * gun.blast * 0.45f, 0.35f, std::sin(a) * gun.blast * 0.45f}) *
                                       Mat4::rotationY(a * 2.0f) * evenly(gun.blast * 0.42f * grow), 0.20f);
            }
            continue;
        }
        renderer.mesh(models.hole, Mat4::translation(field.place) * evenly(0.34f * grow));
        for (int i = 0; i < 4; ++i) {
            // Rings of light that fall into the middle.
            const float t = std::fmod(seconds * 1.4f + static_cast<float>(i) * 0.25f, 1.0f);
            clear(models.glows[static_cast<std::size_t>(gun.tint)], Mat4::translation(field.place) * Mat4::rotationY(seconds * 3.0f + static_cast<float>(i)) *
                      Mat4::rotationX(0.5f) * Mat4::scaling({gun.blast * 0.42f * (1.0f - t) * grow, 0.03f, gun.blast * 0.42f * (1.0f - t) * grow}), 0.10f + 0.25f * t);
        }
    }
    for (std::size_t i = 0; i < arc_.size(); ++i) {
        const bool last = i + 1 == arc_.size();
        const float size = last ? 0.12f : 0.022f + 0.0016f * length(arc_[i] - eye);
        clear(last ? models.fire : models.dot, Mat4::translation(arc_[i]) * evenly(size), 0.8f);
    }
    for (const Puff& puff : puffs_) {
        if (puff.age < 0.0f) {
            continue;
        }
        const float t = puff.age / puff.life;
        const Mat4 at = Mat4::translation(puff.place);
        const Mat4 turned = at * Mat4::rotationY(puff.turn) * Mat4::rotationX(puff.turn * 1.7f);
        switch (puff.kind) {
            case Puff::Kind::kFlash:
{
                const auto which = static_cast<std::size_t>(puff.turn * 10.0f) % models.flames.size();
                clear(models.flames[which], at * along(puff.velocity) * Mat4::rotationZ(puff.turn) * evenly(puff.size * (0.85f + 0.35f * t)), 1.0f - 0.6f * t);
                // The air around it lights up.
                renderer.halo(models.dot, Mat4::translation(puff.place + puff.velocity * (0.10f * puff.size)) * evenly(puff.size * 0.05f),
                              Vec3{1.0f, 0.52f, 0.16f} * (0.55f * (1.0f - t)), puff.size * 0.30f);
            }
                break;
            case Puff::Kind::kGlow:
                clear(models.glows[static_cast<std::size_t>(puff.tint)], at * evenly(puff.size * (1.0f - t * t)), 0.80f * (1.0f - 0.5f * t));
                break;
            case Puff::Kind::kHaze:
                clear(models.haze, turned * evenly(puff.size * (0.6f + 2.2f * std::sqrt(t))), 0.075f * (1.0f - t) * std::min(1.0f, t * 8.0f + 0.4f));
                break;
            case Puff::Kind::kShock:
                clear(models.shock, at * along(normalize(puff.velocity, {0.0f, 0.0f, 1.0f})) * evenly(puff.size * (0.15f + 0.85f * std::sqrt(t))), 0.42f * (1.0f - t));
                break;
            case Puff::Kind::kChip:
                renderer.mesh(models.smoke, turned * Mat4::scaling({puff.size, puff.size * 0.5f, puff.size * 0.8f}));
                break;
            case Puff::Kind::kSpark:
                renderer.mesh(models.spark, at * evenly(puff.size * (1.0f - t)));
                break;
            case Puff::Kind::kDust:
                clear(models.smoke, turned * evenly(puff.size * (0.6f + 1.8f * t)), 0.65f * (1.0f - t));
                break;
            case Puff::Kind::kFire:
                clear(models.fire, turned * evenly(puff.size * (0.6f + 1.1f * t)), 1.0f - t * t);
                break;
            case Puff::Kind::kBlast:
            case Puff::Kind::kEmber: break;  // see drawFire()
            case Puff::Kind::kRing:
                clear(models.shock, at * Mat4::rotationX(-kPi * 0.5f) * evenly(puff.size * (0.12f + 0.88f * std::sqrt(t))), 0.32f * (1.0f - t));
                break;
            case Puff::Kind::kGlass:
                clear(models.splinter, turned * Mat4::rotationZ(puff.age * 9.0f) * evenly(puff.size), 0.60f * std::min(1.0f, (1.0f - t) * 3.0f));
                break;
            case Puff::Kind::kPlank:
                renderer.mesh(models.plank, turned * Mat4::rotationZ(puff.velocity.y * 0.5f + puff.turn) * evenly(puff.size * std::min(1.0f, (1.0f - t) * 5.0f)));
                break;
            case Puff::Kind::kRubble:
                renderer.mesh(models.rubble, turned * Mat4::rotationZ(puff.age * 7.0f) * evenly(puff.size * std::min(1.0f, (1.0f - t) * 4.0f)));
                break;
            case Puff::Kind::kSmoke:
                clear(models.smoke, turned * evenly(puff.size * (0.7f + 1.0f * t)), 0.70f * (1.0f - t));
                break;
        }
    }
}

}  // namespace totoyo
