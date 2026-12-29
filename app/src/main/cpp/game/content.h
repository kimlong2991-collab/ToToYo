#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "world/map_plan.h"

namespace totoyo {

// Everything that came as a download: clothes, finishes, hair, blades, maps, skies, pictures. It changes
// without a new version of the app. It holds only data, never program code.
//
// The folder has the file installed.txt, which names all other files:
//   totoyo-content=1
//   revision=3
//   title=Angkor Dawn
//   news=Two new islands
//   file=<sha-256> <size> catalog.txt
// Each file lies beside it under the name <sha-256>.bin. The app checks sizes and checksums before.
class Content {
public:
    struct File {
        std::string name;
        std::string sum;
        uint64_t size = 0;
    };
    struct List {
        int revision = 0;
        std::string title;
        std::vector<std::string> news;
        std::vector<File> files;
    };
    static constexpr int kFormat = 1;

    // False if the list is damaged or made for another version.
    static bool readList(const std::string& text, List* list);
    // Reads the list of a folder. Without one, only what is inside the app is there.
    bool open(const std::string& folder);
    void close() { list_ = {}; }
    // After an update that stopped the app: only these files are used, everything else is as if it was not there.
    void useOnly(std::vector<std::string> names) { only_ = std::move(names); }
    bool isOpen() const { return !list_.files.empty(); }
    int revision() const { return list_.revision; }
    const List& list() const { return list_; }

    bool has(const std::string& name) const;
    // Empty if the name is unknown or the file cannot be read.
    std::vector<uint8_t> load(const std::string& name) const;

    // Fills the lists of the game: first what is inside the app, then the download. Pointers to things
    // in these lists are old after this. Returns how many entries of the download could not be used.
    int apply();
    // Islands inside the app besides the first one. The download may change them.
    void addOwnMap(const std::vector<uint8_t>& text);
    // At least the island that is inside the app.
    const std::vector<MapPlan>& maps() const { return maps_; }

private:
    int applyCatalog(const std::string& text);

    const File* find(const std::string& name) const;

    std::string folder_;
    std::vector<std::string> only_;
    List list_;
    std::vector<MapPlan> ownMaps_{MapPlan::lighthouse()};
    std::vector<MapPlan> maps_{MapPlan::lighthouse()};
};

}  // namespace totoyo
