#include "formats/SysDict.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace pe {

namespace {

std::filesystem::path fsPathFromUtf8(const std::string& utf8) {
#ifdef _WIN32
    if (utf8.empty()) return {};
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wlen <= 0) return std::filesystem::path(utf8);
    std::wstring w(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), wlen);
    return std::filesystem::path(w);
#else
    return std::filesystem::path(utf8);
#endif
}

std::string resolveDataFile(const std::string& assetsRootDir, const std::string& filename) {
    std::string p1 = assetsRootDir + "/" + filename;
    if (std::filesystem::exists(fsPathFromUtf8(p1))) return p1;
    std::string p2 = assetsRootDir + "/pe/" + filename;
    if (std::filesystem::exists(fsPathFromUtf8(p2))) return p2;
    return {};
}

std::string trimOuterSpaces(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && static_cast<unsigned char>(s[b]) <= ' ') ++b;
    size_t e = s.size();
    while (e > b && static_cast<unsigned char>(s[e - 1]) <= ' ') --e;
    return s.substr(b, e - b);
}

bool readU16LE(const uint8_t* p, uint16_t& out) {
    out = static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
    return true;
}

uint32_t u24LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16);
}

uint32_t u32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool readAt(std::ifstream& in, uint64_t offset, void* dst, size_t len) {
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    return static_cast<bool>(in.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(len)));
}

bool loadHfmCodeTable(std::ifstream& in, uint64_t metaOff, uint32_t fileSize, std::vector<uint8_t>& outTable) {
    uint8_t meta[5] = {};
    if (!readAt(in, metaOff, meta, sizeof(meta))) return false;
    uint32_t tblOff = u24LE(meta) + 0x40u;
    uint16_t tblLen = 0;
    readU16LE(meta + 3, tblLen);
    if (tblLen == 0 || static_cast<uint64_t>(tblOff) + tblLen > fileSize) return false;
    outTable.resize(tblLen);
    return readAt(in, tblOff, outTable.data(), tblLen);
}

bool readBit(const std::vector<uint8_t>& src, uint32_t& bitPos, uint32_t& outBit) {
    const uint32_t byteIdx = bitPos >> 3;
    if (byteIdx >= src.size()) return false;
    outBit = (static_cast<uint32_t>(src[byteIdx]) >> ((~bitPos) & 7u)) & 1u;
    ++bitPos;
    return true;
}

bool unzipByte(const std::vector<uint8_t>& tbl, const std::vector<uint8_t>& src, uint32_t& bitPos, uint8_t& outByte) {
    uint32_t val = 0;
    if (!readBit(src, bitPos, val)) return false;

    size_t p = 0;
    if (p + 6 > tbl.size()) return false;
    uint32_t minCode = u32LE(tbl.data() + p);
    uint16_t baseIdx = 0;
    readU16LE(tbl.data() + p + 4, baseIdx);

    while (val < minCode) {
        uint32_t b = 0;
        if (!readBit(src, bitPos, b)) return false;
        val = (val << 1) | b;
        p += 6;
        if (p + 6 > tbl.size()) return false;
        minCode = u32LE(tbl.data() + p);
        readU16LE(tbl.data() + p + 4, baseIdx);
    }

    const size_t symIdx = static_cast<size_t>(baseIdx) + static_cast<size_t>(val - minCode);
    if (symIdx >= tbl.size()) return false;
    outByte = tbl[symIdx];
    return true;
}

bool unzipMixedString(const std::vector<uint8_t>& t1, const std::vector<uint8_t>& t2, uint8_t switchMark,
                      const std::vector<uint8_t>& src, uint32_t& bitPos, uint8_t endMark,
                      uint32_t maxLen, std::string& out) {
    out.clear();
    const std::vector<uint8_t>* cur = &t1;
    for (uint32_t i = 0; i < maxLen; ++i) {
        uint8_t ch = 0;
        if (!unzipByte(*cur, src, bitPos, ch)) return false;
        if (ch == switchMark) {
            cur = (cur == &t1) ? &t2 : &t1;
        } else if (ch == endMark) {
            return true;
        } else {
            out.push_back(static_cast<char>(ch));
        }
    }
    return false;
}

// 1:1 with WipeScript + PreprocHeadword (libDictEngine/_global.c:5399-5424, 13883-13972)
std::string normalizeNkbKey(const std::string& raw) {
    std::string s = raw;
    // WipeScript: truncate at 0xA2 followed by 'r', 's', or 't'
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        if (static_cast<uint8_t>(s[i]) == 0xA2u &&
            (s[i + 1] == 'r' || s[i + 1] == 's' || s[i + 1] == 't')) {
            s.resize(i);
            break;
        }
    }
    // PreprocHeadword: truncate at ',' and lowercase ASCII
    size_t comma = s.find(',');
    if (comma != std::string::npos) {
        s.resize(comma);
    }
    for (char& ch : s) {
        unsigned char uc = static_cast<unsigned char>(ch);
        if (uc >= 'A' && uc <= 'Z') {
            ch = static_cast<char>(uc + ('a' - 'A'));
        }
    }
    return s;
}

std::string asciiLower(const std::string& s) {
    std::string out = s;
    for (char& ch : out) {
        unsigned char uc = static_cast<unsigned char>(ch);
        if (uc >= 'A' && uc <= 'Z') {
            ch = static_cast<char>(uc + ('a' - 'A'));
        }
    }
    return out;
}

// 1:1 with ParserBase::ParsePhonetic + SysDict::getPhon (SysDict.c:143-162)
std::string convertNoahPhonToUtf8(const std::string& rawPhon) {
    std::string ipa;
    ipa.reserve(rawPhon.size() * 2 + 4);
    for (unsigned char c : rawPhon) {
        if (c == 0x03u) continue; // SysDict.c:147-150 strips \x03 delimiters
        switch (c) {
            case '5': ipa += "\xCB\x8C"; break; // ˌ
            case '`': ipa += "\xCB\x88"; break; // ˈ
            case ':': ipa += "\xCB\x90"; break; // ː
            case 'E': ipa += "\xC9\xAA"; break; // ɪ
            case 'F': ipa += "\xC9\x9C"; break; // ɜ
            case 'G': ipa += "\xC9\x91"; break; // ɑ
            case 'H': ipa += "\xC9\x99"; break; // ə
            case 'I': ipa += "\xC9\x94"; break; // ɔ
            case 'K': ipa += "\xC9\x99"; break; // ə
            case 'N': ipa += "\xC3\xA6"; break; // æ
            case 'O': ipa += "\xCA\x8A"; break; // ʊ
            case 'R': ipa += "\xCE\xB8"; break; // θ
            case 'S': ipa += "\xC3\xB0"; break; // ð
            case 'T': ipa += "\xCA\x83"; break; // ʃ
            case 'U': ipa += "\xCA\x92"; break; // ʒ
            case 'V': ipa += "\xC5\x8B"; break; // ŋ
            case 'q': ipa += "\xCA\x8C"; break; // ʌ
            default:
                if (c >= 0x20u && c <= 0x7Eu) {
                    ipa.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    if (ipa.empty()) return {};
    return "[" + ipa + "]";
}

bool readMp3EntryName(std::ifstream& in, uint32_t idxOff, uint32_t strOff, uint32_t fileSize,
                      uint32_t index, std::string& outName) {
    outName.clear();
    const uint64_t idxPos = static_cast<uint64_t>(idxOff) + static_cast<uint64_t>(index) * 3u;
    if (idxPos + 3 > fileSize) return false;
    uint8_t b3[3] = {};
    if (!readAt(in, idxPos, b3, 3)) return false;
    const uint64_t recPos = static_cast<uint64_t>(strOff) + u24LE(b3);
    if (recPos + 2 > fileSize) return false;
    const size_t avail = static_cast<size_t>(std::min<uint64_t>(0x80u, fileSize - recPos));
    uint8_t rec[0x80] = {};
    if (!readAt(in, recPos, rec, avail)) return false;
    uint16_t ulen = 0;
    readU16LE(rec, ulen);
    int16_t rem = static_cast<int16_t>(ulen);
    for (size_t i = 2; i < avail; ++i) {
        if (--rem < 0) break;
        if (rec[i] == '\t') break;
        outName.push_back(static_cast<char>(rec[i]));
    }
    return true;
}

bool readLongmanRecord(std::ifstream& in, uint32_t idxOff, uint32_t strOff, uint32_t fileSize,
                       uint32_t index, std::string& outHead, std::string& outMp3) {
    outHead.clear();
    outMp3.clear();
    const uint64_t idxPos = static_cast<uint64_t>(idxOff) + static_cast<uint64_t>(index) * 3u;
    if (idxPos + 3 > fileSize) return false;
    uint8_t b3[3] = {};
    if (!readAt(in, idxPos, b3, 3)) return false;
    const uint64_t recPos = static_cast<uint64_t>(strOff) + u24LE(b3);
    if (recPos + 2 > fileSize) return false;
    const size_t avail = static_cast<size_t>(std::min<uint64_t>(0x84u, fileSize - recPos));
    uint8_t rec[0x84] = {};
    if (!readAt(in, recPos, rec, avail)) return false;
    const uint8_t recLen = rec[0];
    if (recLen >= 0x83u) return false;
    int16_t rem = static_cast<int16_t>(recLen);
    size_t p = 2;
    while (p < avail && rem > 0) {
        --rem;
        uint8_t c = rec[p++];
        if (c == '\t') break;
        outHead.push_back(static_cast<char>(c));
    }
    while (p < avail && rem > 0) {
        --rem;
        uint8_t c = rec[p++];
        if (c == '\n' || c == '\r') break;
        outMp3.push_back(static_cast<char>(c));
    }
    return true;
}

} // namespace

bool SysDict::init(const std::string& assetsRootDir) {
    shutdown();

    // 1. NewKeBiao.bin (Nkb_DictInit: libDictEngine/_global.c:6027-6144)
    m_nkbPath = resolveDataFile(assetsRootDir, "NewKeBiao.bin");
    if (!m_nkbPath.empty()) {
        std::ifstream in(fsPathFromUtf8(m_nkbPath), std::ios::binary | std::ios::ate);
        if (in.is_open()) {
            auto endPos = in.tellg();
            if (endPos >= 0xa0) {
                m_nkbFileSize = static_cast<uint32_t>(endPos);
                uint8_t hdr[0x9c] = {};
                if (readAt(in, 0, hdr, sizeof(hdr))) {
                    m_nkbEntryCount = u24LE(hdr + 0x5d);
                    if (loadHfmCodeTable(in, 0x60, m_nkbFileSize, m_hfm1) &&
                        loadHfmCodeTable(in, 0x65, m_nkbFileSize, m_hfm2)) {
                        m_nkbIdxOff = u24LE(hdr + 0x83) + 0x40u;
                        m_nkbDataOff = u32LE(hdr + 0x98) + 0x40u;
                        if (m_nkbEntryCount > 0 &&
                            static_cast<uint64_t>(m_nkbIdxOff) + static_cast<uint64_t>(m_nkbEntryCount) * 3u <=
                                m_nkbFileSize &&
                            m_nkbDataOff < m_nkbFileSize) {
                            m_nkbLoaded = true;
                        }
                    }
                }
            }
        }
        if (!m_nkbLoaded) {
            m_hfm1.clear();
            m_hfm2.clear();
            m_nkbEntryCount = 0;
        }
    }

    // 2. realmp3_Sound.bin (Speakword_Init: libspeakword/_global.c:549-564)
    m_mp3Path = resolveDataFile(assetsRootDir, "realmp3_Sound.bin");
    if (!m_mp3Path.empty()) {
        std::ifstream in(fsPathFromUtf8(m_mp3Path), std::ios::binary | std::ios::ate);
        if (in.is_open()) {
            auto endPos = in.tellg();
            if (endPos >= 0xa4) {
                m_mp3FileSize = static_cast<uint32_t>(endPos);
                uint8_t hdr[0xa4] = {};
                if (readAt(in, 0, hdr, sizeof(hdr))) {
                    m_mp3Count = u24LE(hdr + 0x5d);
                    m_mp3IdxOff = u24LE(hdr + 0x83) + 0x40u;
                    m_mp3StrOff = u32LE(hdr + 0x98) + 0x40u;
                    m_mp3KeyOff = u32LE(hdr + 0x9c) + 0x40u;
                    m_mp3DataOff = u32LE(hdr + 0xa0) + 0x40u;
                    if (m_mp3Count > 0 &&
                        static_cast<uint64_t>(m_mp3IdxOff) + static_cast<uint64_t>(m_mp3Count) * 3u <=
                            m_mp3FileSize &&
                        static_cast<uint64_t>(m_mp3KeyOff) + 3u <= m_mp3FileSize &&
                        m_mp3DataOff < m_mp3FileSize &&
                        readAt(in, static_cast<uint64_t>(m_mp3KeyOff) + 2u, &m_mp3BaseKey, 1)) {
                        m_mp3Loaded = true;
                    }
                }
            }
        }
        if (!m_mp3Loaded) {
            m_mp3Count = 0;
        }
    }

    // 3. longman_mp3_index.bin (Speakword_Init: libspeakword/_global.c:565-579)
    m_longmanPath = resolveDataFile(assetsRootDir, "longman_mp3_index.bin");
    if (!m_longmanPath.empty()) {
        std::ifstream in(fsPathFromUtf8(m_longmanPath), std::ios::binary | std::ios::ate);
        if (in.is_open()) {
            auto endPos = in.tellg();
            if (endPos >= 0x9c) {
                m_longmanFileSize = static_cast<uint32_t>(endPos);
                uint8_t hdr[0x9c] = {};
                if (readAt(in, 0, hdr, sizeof(hdr))) {
                    m_longmanCount = u24LE(hdr + 0x5d);
                    m_longmanIdxOff = u24LE(hdr + 0x83) + 0x40u;
                    m_longmanStrOff = u32LE(hdr + 0x98) + 0x40u;
                    if (m_longmanCount > 0 &&
                        static_cast<uint64_t>(m_longmanIdxOff) + static_cast<uint64_t>(m_longmanCount) * 3u <=
                            m_longmanFileSize &&
                        m_longmanStrOff < m_longmanFileSize) {
                        m_longmanLoaded = true;
                    }
                }
            }
        }
        if (!m_longmanLoaded) {
            m_longmanCount = 0;
        }
    }

    return m_nkbLoaded || m_mp3Loaded || m_longmanLoaded;
}

void SysDict::shutdown() {
    m_nkbLoaded = false;
    m_nkbPath.clear();
    m_nkbFileSize = 0;
    m_nkbEntryCount = 0;
    m_nkbIdxOff = 0;
    m_nkbDataOff = 0;
    m_hfm1.clear();
    m_hfm2.clear();

    m_mp3Loaded = false;
    m_mp3Path.clear();
    m_mp3FileSize = 0;
    m_mp3Count = 0;
    m_mp3IdxOff = 0;
    m_mp3StrOff = 0;
    m_mp3KeyOff = 0;
    m_mp3DataOff = 0;
    m_mp3BaseKey = 0;

    m_longmanLoaded = false;
    m_longmanPath.clear();
    m_longmanFileSize = 0;
    m_longmanCount = 0;
    m_longmanIdxOff = 0;
    m_longmanStrOff = 0;
}

bool SysDict::readNkbHeadword(uint32_t idx, std::string& outRaw) const {
    outRaw.clear();
    if (!m_nkbLoaded || idx >= m_nkbEntryCount) return false;
    std::ifstream in(fsPathFromUtf8(m_nkbPath), std::ios::binary);
    if (!in.is_open()) return false;

    uint8_t b3[3] = {};
    if (!readAt(in, static_cast<uint64_t>(m_nkbIdxOff) + static_cast<uint64_t>(idx) * 3u, b3, 3)) {
        return false;
    }
    const uint64_t recPos = static_cast<uint64_t>(m_nkbDataOff) + u24LE(b3);
    if (recPos + 2 > m_nkbFileSize) return false;
    uint8_t szBuf[2] = {};
    if (!readAt(in, recPos, szBuf, 2)) return false;
    uint16_t compLen = 0;
    readU16LE(szBuf, compLen);
    if (compLen == 0 || recPos + 2 + compLen > m_nkbFileSize) return false;

    std::vector<uint8_t> comp(compLen);
    if (!readAt(in, recPos + 2, comp.data(), compLen)) return false;
    uint32_t bitPos = 0;
    if (!unzipMixedString(m_hfm1, m_hfm2, 2, comp, bitPos, 9, 0xff, outRaw)) return false;
    if (!outRaw.empty() && (outRaw[0] == '*' || outRaw[0] == '+')) {
        outRaw.erase(outRaw.begin());
    }
    return true;
}

bool SysDict::readNkbEntry(uint32_t idx, NkbEntry& outEntry) const {
    outEntry = NkbEntry{};
    if (!m_nkbLoaded || idx >= m_nkbEntryCount) return false;
    std::ifstream in(fsPathFromUtf8(m_nkbPath), std::ios::binary);
    if (!in.is_open()) return false;

    uint8_t b3[3] = {};
    if (!readAt(in, static_cast<uint64_t>(m_nkbIdxOff) + static_cast<uint64_t>(idx) * 3u, b3, 3)) {
        return false;
    }
    const uint64_t recPos = static_cast<uint64_t>(m_nkbDataOff) + u24LE(b3);
    if (recPos + 2 > m_nkbFileSize) return false;
    uint8_t szBuf[2] = {};
    if (!readAt(in, recPos, szBuf, 2)) return false;
    uint16_t compLen = 0;
    readU16LE(szBuf, compLen);
    if (compLen == 0 || recPos + 2 + compLen > m_nkbFileSize) return false;

    std::vector<uint8_t> comp(compLen);
    if (!readAt(in, recPos + 2, comp.data(), compLen)) return false;

    uint32_t bitPos = 0;
    if (!unzipMixedString(m_hfm1, m_hfm2, 2, comp, bitPos, 9, 0xff, outEntry.headwordRaw)) {
        return false;
    }
    if (!outEntry.headwordRaw.empty() &&
        (outEntry.headwordRaw[0] == '*' || outEntry.headwordRaw[0] == '+')) {
        outEntry.headwordRaw.erase(outEntry.headwordRaw.begin());
    }
    if (!unzipMixedString(m_hfm1, m_hfm2, 2, comp, bitPos, 9, 0x100, outEntry.mp3NameRaw)) {
        return false;
    }
    for (int f = 0; f < 6; ++f) {
        uint32_t flag = 0;
        if (!readBit(comp, bitPos, flag)) return false;
        if (flag == 1u) {
            bitPos += 32u;
        }
    }
    if (!unzipMixedString(m_hfm1, m_hfm2, 2, comp, bitPos, 9, 0x100, outEntry.rawPhon)) {
        return false;
    }
    return true;
}

int SysDict::findNkbIndex(const std::string& headword) const {
    if (!m_nkbLoaded || m_nkbEntryCount == 0 || headword.empty()) return -1;
    const std::string target = normalizeNkbKey(trimOuterSpaces(headword));
    if (target.empty()) return -1;

    uint32_t lo = 0;
    uint32_t hi = m_nkbEntryCount - 1;
    while (lo <= hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        std::string raw;
        if (!readNkbHeadword(mid, raw)) return -1;
        std::string key = normalizeNkbKey(raw);
        int cmp = std::strcmp(target.c_str(), key.c_str());
        if (cmp == 0) {
            // Walk back to first duplicate match (FUN_00022954)
            while (mid > 0) {
                std::string prevRaw;
                if (!readNkbHeadword(mid - 1u, prevRaw)) break;
                if (std::strcmp(target.c_str(), normalizeNkbKey(prevRaw).c_str()) != 0) break;
                --mid;
            }
            return static_cast<int>(mid);
        }
        if (cmp < 0) {
            if (mid == 0) break;
            hi = mid - 1u;
        } else {
            lo = mid + 1u;
        }
    }
    return -1;
}

std::string SysDict::getPhon(const std::string& headword) const {
    int idx = findNkbIndex(headword);
    if (idx < 0) return {};
    NkbEntry entry;
    if (!readNkbEntry(static_cast<uint32_t>(idx), entry)) return {};
    return convertNoahPhonToUtf8(entry.rawPhon);
}

std::string SysDict::getMP3Name(const std::string& headword) const {
    int idx = findNkbIndex(headword);
    if (idx < 0) return {};
    NkbEntry entry;
    if (!readNkbEntry(static_cast<uint32_t>(idx), entry)) return {};
    return entry.mp3NameRaw;
}

std::string SysDict::lookupLongmanMp3Name(const std::string& headword) const {
    if (!m_longmanLoaded || m_longmanCount == 0 || headword.empty()) return {};
    const std::string target = asciiLower(trimOuterSpaces(headword));
    if (target.empty()) return {};

    std::ifstream in(fsPathFromUtf8(m_longmanPath), std::ios::binary);
    if (!in.is_open()) return {};

    uint32_t lo = 0;
    uint32_t hi = m_longmanCount - 1u;
    while (lo <= hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        std::string recHead, recMp3;
        if (!readLongmanRecord(in, m_longmanIdxOff, m_longmanStrOff, m_longmanFileSize, mid, recHead, recMp3)) {
            return {};
        }
        std::string key = asciiLower(recHead);
        int cmp = std::strcmp(target.c_str(), key.c_str());
        if (cmp == 0) {
            while (mid > 0) {
                std::string prevHead, prevMp3;
                if (!readLongmanRecord(in, m_longmanIdxOff, m_longmanStrOff, m_longmanFileSize,
                                       mid - 1u, prevHead, prevMp3)) {
                    break;
                }
                if (std::strcmp(target.c_str(), asciiLower(prevHead).c_str()) != 0) break;
                --mid;
                recMp3 = std::move(prevMp3);
            }
            return recMp3;
        }
        if (cmp < 0) {
            if (mid == 0) break;
            hi = mid - 1u;
        } else {
            lo = mid + 1u;
        }
    }
    return {};
}

int SysDict::findMp3NameIndex(const std::string& rawMp3Name) const {
    if (!m_mp3Loaded || m_mp3Count == 0 || rawMp3Name.empty()) return -1;
    std::ifstream in(fsPathFromUtf8(m_mp3Path), std::ios::binary);
    if (!in.is_open()) return -1;

    uint32_t lo = 0;
    uint32_t hi = m_mp3Count - 1u;
    while (lo <= hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        std::string name;
        if (!readMp3EntryName(in, m_mp3IdxOff, m_mp3StrOff, m_mp3FileSize, mid, name)) return -1;
        // Compare as unsigned bytes (matches C strcmp on little-endian / unsigned char)
        int cmp = 0;
        const size_t minLen = std::min(name.size(), rawMp3Name.size());
        for (size_t i = 0; i < minLen; ++i) {
            uint8_t a = static_cast<uint8_t>(rawMp3Name[i]);
            uint8_t b = static_cast<uint8_t>(name[i]);
            if (a != b) {
                cmp = (a < b) ? -1 : 1;
                break;
            }
        }
        if (cmp == 0 && rawMp3Name.size() != name.size()) {
            cmp = (rawMp3Name.size() < name.size()) ? -1 : 1;
        }
        if (cmp == 0) return static_cast<int>(mid);
        if (cmp < 0) {
            if (mid == 0) break;
            hi = mid - 1u;
        } else {
            lo = mid + 1u;
        }
    }
    return -1;
}

std::vector<uint8_t> SysDict::extractMp3ByIndex(int index) const {
    if (!m_mp3Loaded || index < 0 || static_cast<uint32_t>(index) >= m_mp3Count) return {};
    std::ifstream in(fsPathFromUtf8(m_mp3Path), std::ios::binary);
    if (!in.is_open()) return {};

    uint8_t b3[3] = {};
    if (!readAt(in, static_cast<uint64_t>(m_mp3IdxOff) + static_cast<uint64_t>(index) * 3u, b3, 3)) {
        return {};
    }
    const uint64_t recPos = static_cast<uint64_t>(m_mp3StrOff) + u24LE(b3);
    if (recPos + 6 > m_mp3FileSize) return {};
    const size_t avail = static_cast<size_t>(std::min<uint64_t>(0x80u, m_mp3FileSize - recPos));
    uint8_t rec[0x80] = {};
    if (!readAt(in, recPos, rec, avail)) return {};

    uint16_t ulen = 0;
    readU16LE(rec, ulen);
    int16_t rem = static_cast<int16_t>(ulen);
    size_t p = 2;
    while (p < avail) {
        if (--rem < 0) break;
        uint8_t c = rec[p++];
        if (c == '\t') break;
    }
    if (p + 4 > avail) return {};
    const uint32_t mp3Rel = u32LE(rec + p);
    const uint64_t mp3Pos = static_cast<uint64_t>(m_mp3DataOff) + mp3Rel;
    if (mp3Pos + 6 > m_mp3FileSize) return {};

    uint8_t mhdr[6] = {};
    if (!readAt(in, mp3Pos, mhdr, 6)) return {};
    const uint32_t mp3Size = u32LE(mhdr);
    if (mp3Size < 2u || mp3Size >= 0x32000u) return {};
    const uint32_t payloadLen = mp3Size - 2u;
    if (mp3Pos + 6u + payloadLen > m_mp3FileSize) return {};

    const uint8_t entryKey = mhdr[5];
    const uint8_t xorKey = m_mp3BaseKey ^ entryKey;
    std::vector<uint8_t> out(payloadLen);
    if (!readAt(in, mp3Pos + 6u, out.data(), payloadLen)) return {};
    for (uint8_t& b : out) {
        b ^= xorKey;
    }
    return out;
}

bool SysDict::canSound(const std::string& headword) const {
    std::string mp3Name = getMP3Name(headword);
    if (!mp3Name.empty() && findMp3NameIndex(mp3Name) >= 0) return true;
    mp3Name = lookupLongmanMp3Name(headword);
    if (!mp3Name.empty() && findMp3NameIndex(mp3Name) >= 0) return true;
    return findMp3NameIndex(trimOuterSpaces(headword)) >= 0;
}

std::vector<uint8_t> SysDict::loadWordMp3(const std::string& headword) const {
    std::string mp3Name = getMP3Name(headword);
    if (!mp3Name.empty()) {
        int idx = findMp3NameIndex(mp3Name);
        if (idx >= 0) return extractMp3ByIndex(idx);
    }
    mp3Name = lookupLongmanMp3Name(headword);
    if (!mp3Name.empty()) {
        int idx = findMp3NameIndex(mp3Name);
        if (idx >= 0) return extractMp3ByIndex(idx);
    }
    int idx = findMp3NameIndex(trimOuterSpaces(headword));
    if (idx >= 0) return extractMp3ByIndex(idx);
    return {};
}

} // namespace pe
