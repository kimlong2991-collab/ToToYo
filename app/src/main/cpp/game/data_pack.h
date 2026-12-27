#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace totoyo {

// The downloaded file with extra game data, made by tools/build_data_pack.py.
class DataPack {
public:
    // Reads the list of contents. Returns false if the file is missing or damaged.
    bool open(const std::string& path);
    bool isOpen() const { return !entries_.empty(); }
    // Returns an empty result if the name is unknown or the file cannot be read.
    std::vector<uint8_t> load(const std::string& name) const;

private:
    struct Entry {
        std::string name;
        uint32_t offset = 0;
        uint32_t size = 0;
    };
    std::string path_;
    std::vector<Entry> entries_;
};

}  // namespace totoyo
