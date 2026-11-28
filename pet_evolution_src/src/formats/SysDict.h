#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pe {

// 1:1 port of Noah SysDict + libDictEngine (NewKeBiao.bin) + libspeakword (realmp3_Sound.bin / longman_mp3_index.bin)
class SysDict {
public:
    bool init(const std::string& assetsRootDir);
    void shutdown();

    bool isNkbLoaded() const { return m_nkbLoaded; }
    bool isRealMp3Loaded() const { return m_mp3Loaded; }
    bool isLongmanIndexLoaded() const { return m_longmanLoaded; }
    uint32_t nkbEntryCount() const { return m_nkbEntryCount; }
    uint32_t mp3EntryCount() const { return m_mp3Count; }
    uint32_t longmanEntryCount() const { return m_longmanCount; }

    // 1:1 with SysDict::getPhon(const char*) (SysDict.c:115-168)
    std::string getPhon(const std::string& headword) const;

    // 1:1 with SysDict::getMP3Name(const char*) (SysDict.c:30-47)
    // Returns raw GBK/ASCII mp3 key as stored in NewKeBiao.bin / realmp3_Sound.bin
    std::string getMP3Name(const std::string& headword) const;

    // 1:1 with libspeakword longman_mp3_index.bin lookup (FUN_000115a4 + FUN_00011040)
    std::string lookupLongmanMp3Name(const std::string& headword) const;

    // 1:1 with SpeakwordExistsByMp3Name / SpeakwordByMp3NameIndex (libspeakword/_global.c:99-197)
    int findMp3NameIndex(const std::string& rawMp3Name) const;
    std::vector<uint8_t> extractMp3ByIndex(int index) const;

    // 1:1 with SysDict::canSound(const char*) + longman fallback
    bool canSound(const std::string& headword) const;
    std::vector<uint8_t> loadWordMp3(const std::string& headword) const;

private:
    struct NkbEntry {
        std::string headwordRaw;
        std::string mp3NameRaw;
        std::string rawPhon;
    };

    int findNkbIndex(const std::string& headword) const;
    bool readNkbHeadword(uint32_t idx, std::string& outRaw) const;
    bool readNkbEntry(uint32_t idx, NkbEntry& outEntry) const;

    bool m_nkbLoaded = false;
    std::string m_nkbPath;
    uint32_t m_nkbFileSize = 0;
    uint32_t m_nkbEntryCount = 0;
    uint32_t m_nkbIdxOff = 0;
    uint32_t m_nkbDataOff = 0;
    std::vector<uint8_t> m_hfm1;
    std::vector<uint8_t> m_hfm2;

    bool m_mp3Loaded = false;
    std::string m_mp3Path;
    uint32_t m_mp3FileSize = 0;
    uint32_t m_mp3Count = 0;
    uint32_t m_mp3IdxOff = 0;
    uint32_t m_mp3StrOff = 0;
    uint32_t m_mp3KeyOff = 0;
    uint32_t m_mp3DataOff = 0;
    uint8_t m_mp3BaseKey = 0;

    bool m_longmanLoaded = false;
    std::string m_longmanPath;
    uint32_t m_longmanFileSize = 0;
    uint32_t m_longmanCount = 0;
    uint32_t m_longmanIdxOff = 0;
    uint32_t m_longmanStrOff = 0;
};

} // namespace pe
