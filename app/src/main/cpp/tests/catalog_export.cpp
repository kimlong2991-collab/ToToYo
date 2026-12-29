// Writes everything that is inside the app as a list for the server:
//   catalog_export > server/src/catalog.json
//   catalog_export guns > server/src/guns.json
// With a file name it checks that this file and guns.json beside it are up to date.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "game/battle.h"
#include "game/lucky.h"

using namespace totoyo;

// The most that a weapon can do to one fighter: with one hit, in one second, and how far away.
static std::string guns() {
    std::ostringstream out;
    out << "[";
    for (std::size_t i = 0; i < kGunCount; ++i) {
        const Gun& gun = kGuns[i];
        const float hit = gun.damage * static_cast<float>(gun.pellets) * 1.1f * (gun.pellets > 1 && gun.shot == Shot::kBullet ? kPelletHeadshot : kHeadshot) + (gun.blast > 0.0f ? gun.damage : 0.0f);
        const float second = hit * (1.0f + 1.0f / gun.secondsPerShot);
        out << (i == 0 ? "\n" : ",\n") << R"({"h":)" << static_cast<int>(hit) + 1 << R"(,"m":)" << static_cast<int>(second) + 1 << R"(,"r":)" << static_cast<int>(gun.range + gun.blast) + 1 << "}";
    }
    out << "\n]\n";
    return out.str();
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "guns") {
        std::fputs(guns().c_str(), stdout);
        return 0;
    }
    std::ostringstream out;
    out << "[";
    const char* between = "\n";
    const auto add = [&](const std::string& key, const char* name, int price, int diamonds, Quality quality, bool drawOnly) {
        out << between << R"({"k":")" << key << R"(","n":")" << name << R"(","p":)" << price << R"(,"d":)" << diamonds << R"(,"q":)" << static_cast<int>(quality) << R"(,"x":)" << (drawOnly ? "true" : "false") << "}";
        between = ",\n";
    };
    constexpr const char* kNames[kShelfCount] = {"outfit", "blade", "pet", "sky", "pack", "drop", "hair"};
    for (std::size_t s = 0; s < kShelfCount; ++s) {
        const ItemList list = itemsOn(static_cast<Shelf>(s));
        for (std::size_t i = 0; i < list.count; ++i) {
            add(std::string(kNames[s]) + "/" + list.items[i].id, list.items[i].name, list.items[i].price, list.items[i].diamonds, LuckyDraw::qualityOf(list.items[i].price), false);
        }
    }
    for (const Finish& f : kFinishes) {
        add(std::string("finish/") + f.id, f.name, f.price, f.diamonds, f.quality, f.onlyDrawn());
    }
    for (const Charm& c : kCharms) {
        add(std::string("charm/") + c.id, c.name, c.price, 0, c.quality, false);
    }
    out << "\n]\n";
    if (argc < 2) {
        std::fputs(out.str().c_str(), stdout);
        return 0;
    }
    std::ifstream file(argv[1], std::ios::binary);
    const std::string path = argv[1];
    std::ifstream second(path.substr(0, path.rfind('/') + 1) + "guns.json", std::ios::binary);
    if (std::string{std::istreambuf_iterator<char>(second), {}} != guns()) {
        std::fprintf(stderr, "guns.json is old: run catalog_export guns again\n");
        return 1;
    }
    if (std::string{std::istreambuf_iterator<char>(file), {}} == out.str()) {
        return 0;
    }
    std::fprintf(stderr, "%s is old: run catalog_export again\n", argv[1]);
    return 1;
}
