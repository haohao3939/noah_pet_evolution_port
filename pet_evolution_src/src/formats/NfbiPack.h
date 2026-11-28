#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pe {

// Matches NfbinFile::NfbinFile / getIdLen / getIdContent from NfbinFile.c
class NfbiPack {
public:
    bool load(const std::string& utf8Path);

    uint32_t entryCount() const { return m_count; }
    int32_t entryLength(uint32_t index) const;
    std::vector<uint8_t> getEntryBytes(uint32_t index) const;

private:
    std::string m_path;
    uint32_t m_count = 0;
    std::vector<uint32_t> m_offsets; // size == m_count + 1
};

} // namespace pe
