#include "game/data_pack.h"

#include <algorithm>
#include <cstring>
#include <fstream>

#include "core/byte_reader.h"

namespace totoyo {
namespace {

constexpr std::size_t kHeadSize = 12;
constexpr std::size_t kNameSize = 48;
constexpr std::size_t kEntrySize = kNameSize + 8;
constexpr uint32_t kMostEntries = 4096;

std::vector<uint8_t> readPart(std::ifstream& file, uint64_t offset, std::size_t size) {
    std::vector<uint8_t> bytes(size);
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
    if (!file) {
        bytes.clear();
    }
    return bytes;
}

}  // namespace

bool DataPack::open(const std::string& path) {
    path_ = path;
    entries_.clear();
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }
    const auto fileSize = static_cast<uint64_t>(file.tellg());
    const std::vector<uint8_t> head = readPart(file, 0, kHeadSize);
    if (head.empty() || std::memcmp(head.data(), "TTYPAK1", 8) != 0) {
        return false;
    }
    uint32_t count = 0;
    std::memcpy(&count, head.data() + 8, sizeof(count));
    if (count == 0 || count > kMostEntries) {
        return false;
    }
    const std::vector<uint8_t> list = readPart(file, kHeadSize, count * kEntrySize);
    ByteReader reader(list);
    std::vector<Entry> entries;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* name = reader.skip(kNameSize);
        Entry entry;
        entry.offset = reader.read<uint32_t>();
        entry.size = reader.read<uint32_t>();
        if (!reader.ok() || uint64_t{entry.offset} + entry.size > fileSize) {
            return false;
        }
        entry.name.assign(reinterpret_cast<const char*>(name),
                          strnlen(reinterpret_cast<const char*>(name), kNameSize));
        entries.push_back(entry);
    }
    entries_ = std::move(entries);
    return true;
}

std::vector<uint8_t> DataPack::load(const std::string& name) const {
    const auto entry = std::find_if(entries_.begin(), entries_.end(),
                                    [&](const Entry& e) { return e.name == name; });
    if (entry == entries_.end()) {
        return {};
    }
    std::ifstream file(path_, std::ios::binary);
    return readPart(file, entry->offset, entry->size);
}

}  // namespace totoyo
