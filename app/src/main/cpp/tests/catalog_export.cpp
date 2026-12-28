// Writes everything that is inside the app as a list for the server:
//   catalog_export > server/src/catalog.json
// With a file name it checks that this file is up to date.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "game/lucky.h"

using namespace totoyo;

int main(int argc, char** argv) {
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
    if (std::string{std::istreambuf_iterator<char>(file), {}} == out.str()) {
        return 0;
    }
    std::fprintf(stderr, "%s is old: run catalog_export again\n", argv[1]);
    return 1;
}
