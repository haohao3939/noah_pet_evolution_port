#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace pe {

// Matches RessFileHeader (0x28 bytes) from decompiled loadRessBinFile()
struct RessHeader {
    char magic[4] = {};       // "RES\0"
    uint32_t version = 0;     // 1
    uint32_t runtimeFd = 0;   // runtime fd placeholder in file
    uint32_t idCount = 0;     // item struct count
    uint32_t picIdCount = 0;  // embedded image entry count
    uint32_t idTableOffset = 0;
    uint32_t picIndexOffset = 0;
    uint32_t itemTableOffset = 0;
    uint32_t pngDataOffset = 0;
};

struct RessPicEntry {
    uint32_t picId = 0;
    uint32_t offset = 0;
    uint32_t size = 0;
};

class RessPack {
public:
    bool load(const std::string& utf8Path);

    const RessHeader& header() const { return m_header; }
    const std::vector<RessPicEntry>& entries() const { return m_entries; }
    bool hasPic(uint32_t picId) const;
    uint32_t findPicIdByItemId(uint32_t itemId) const;
    std::vector<uint8_t> getPicBytes(uint32_t picId) const;

private:
    std::string m_path;
    RessHeader m_header{};
    std::vector<RessPicEntry> m_entries;
    std::unordered_map<uint32_t, size_t> m_idToIdx;
    std::unordered_map<uint32_t, uint32_t> m_itemIdToPicId;
};

} // namespace pe
