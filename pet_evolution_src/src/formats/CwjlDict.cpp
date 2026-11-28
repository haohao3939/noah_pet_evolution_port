#include "formats/CwjlDict.h"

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

std::string gbkBytesToUtf8(const std::string& raw) {
    if (raw.empty()) return {};
#ifdef _WIN32
    int wlen = MultiByteToWideChar(936, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    if (wlen <= 0) return raw;
    std::wstring wide(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(936, 0, raw.data(), static_cast<int>(raw.size()), wide.data(), wlen);
    int ulen = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, nullptr, 0, nullptr, nullptr);
    if (ulen <= 0) return raw;
    std::string out(static_cast<size_t>(ulen), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), wlen, out.data(), ulen, nullptr, nullptr);
    return out;
#else
    return raw;
#endif
}

std::string trimSpaces(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (static_cast<unsigned char>(s[b]) <= ' ')) ++b;
    size_t e = s.size();
    while (e > b && (static_cast<unsigned char>(s[e - 1]) <= ' ')) --e;
    return s.substr(b, e - b);
}

// Preserves original multi-line layout while normalizing CRLF/CR to LF and trimming outer whitespace
std::string decodeMultilineGbkUtf8(const std::string& rawGbk) {
    std::string utf8 = gbkBytesToUtf8(rawGbk);
    std::string norm;
    norm.reserve(utf8.size());
    for (size_t i = 0; i < utf8.size(); ++i) {
        char ch = utf8[i];
        if (ch == '\r') {
            norm.push_back('\n');
            if (i + 1 < utf8.size() && utf8[i + 1] == '\n') {
                ++i;
            }
        } else {
            norm.push_back(ch);
        }
    }
    return trimSpaces(norm);
}

bool readU8(std::ifstream& in, uint8_t& out) {
    char c = 0;
    if (!in.read(&c, 1)) return false;
    out = static_cast<uint8_t>(c);
    return true;
}

bool readU16LE(std::ifstream& in, uint16_t& out) {
    uint8_t b[2] = {};
    if (!in.read(reinterpret_cast<char*>(b), 2)) return false;
    out = static_cast<uint16_t>(b[0]) | (static_cast<uint16_t>(b[1]) << 8);
    return true;
}

bool readU24LE(std::ifstream& in, uint32_t& out) {
    uint8_t b[3] = {};
    if (!in.read(reinterpret_cast<char*>(b), 3)) return false;
    out = static_cast<uint32_t>(b[0]) |
          (static_cast<uint32_t>(b[1]) << 8) |
          (static_cast<uint32_t>(b[2]) << 16);
    return true;
}

bool readU32LE(std::ifstream& in, uint32_t& out) {
    uint8_t b[4] = {};
    if (!in.read(reinterpret_cast<char*>(b), 4)) return false;
    out = static_cast<uint32_t>(b[0]) |
          (static_cast<uint32_t>(b[1]) << 8) |
          (static_cast<uint32_t>(b[2]) << 16) |
          (static_cast<uint32_t>(b[3]) << 24);
    return true;
}

bool readUntilMark(std::ifstream& in, uint8_t mark, std::string& out, size_t maxBytes = 4096) {
    out.clear();
    for (size_t i = 0; i < maxBytes; ++i) {
        char c = 0;
        if (!in.read(&c, 1)) return false;
        if (static_cast<uint8_t>(c) == mark) return true;
        out.push_back(c);
    }
    return true;
}

bool seekWordRecord(std::ifstream& in, uint32_t wordId, uint32_t addrTableOff,
                    uint32_t wordDataOff, uint32_t fileSize, uint8_t& outF0, uint8_t& outF1) {
    const uint64_t addrPos = static_cast<uint64_t>(addrTableOff) + static_cast<uint64_t>(wordId) * 4;
    if (addrPos + 4 > fileSize) return false;
    in.clear();
    in.seekg(static_cast<std::streamoff>(addrPos), std::ios::beg);
    uint32_t relAddr = 0;
    if (!readU32LE(in, relAddr)) return false;

    const uint64_t wordPos = static_cast<uint64_t>(wordDataOff) + relAddr;
    if (wordPos + 2 > fileSize) return false;
    in.seekg(static_cast<std::streamoff>(wordPos), std::ios::beg);
    return readU8(in, outF0) && readU8(in, outF1);
}

std::string readMainWordFromStream(std::ifstream& in, uint32_t wordId, uint32_t addrTableOff,
                                   uint32_t wordDataOff, uint32_t fileSize) {
    uint8_t f0 = 0, f1 = 0;
    if (!seekWordRecord(in, wordId, addrTableOff, wordDataOff, fileSize, f0, f1)) return {};
    (void)f1;
    if ((f0 & 0x80) != 0) {
        uint8_t picCnt = 0;
        if (!readU8(in, picCnt)) return {};
        in.seekg(static_cast<std::streamoff>(picCnt) * 6, std::ios::cur);
    }
    std::string rawWord;
    if (!readUntilMark(in, 0x08, rawWord)) return {};
    return gbkBytesToUtf8(rawWord);
}

bool decodeWordFromStream(std::ifstream& in, uint32_t wordId, uint32_t addrTableOff,
                          uint32_t wordDataOff, uint32_t exampleDataOff, uint32_t picDataOff,
                          uint32_t fileSize, CwjlWord& outWord) {
    outWord = CwjlWord{};
    outWord.id = wordId;

    uint8_t f0 = 0, f1 = 0;
    if (!seekWordRecord(in, wordId, addrTableOff, wordDataOff, fileSize, f0, f1)) return false;
    (void)f1;
    outWord.flags = f0;

    if ((f0 & 0x80) != 0) {
        uint8_t picCnt = 0;
        if (!readU8(in, picCnt)) return false;
        for (uint8_t p = 0; p < picCnt; ++p) {
            uint16_t picLen = 0;
            uint32_t picRel = 0;
            if (!readU16LE(in, picLen) || !readU32LE(in, picRel)) return false;
            if (p == 0 && picLen > 0) {
                outWord.hasPic = true;
                outWord.picLen = picLen;
                outWord.picOffset = picDataOff + picRel;
            }
        }
    }

    std::string rawWord, s2, s3, s4;
    if (!readUntilMark(in, 0x08, rawWord) ||
        !readUntilMark(in, 0x08, s2) ||
        !readUntilMark(in, 0x08, s3) ||
        !readUntilMark(in, 0x08, s4)) {
        return false;
    }
    outWord.word = trimSpaces(gbkBytesToUtf8(rawWord));
    outWord.phoneticUtf8 = trimSpaces(gbkBytesToUtf8(s2));
    outWord.posUtf8 = trimSpaces(gbkBytesToUtf8(s3));
    outWord.inflectionUtf8 = trimSpaces(gbkBytesToUtf8(s4));

    // 5 related-word buckets controlled by bits 1..5 of f0 (FUN_00688f84)
    std::vector<CwjlRelatedWord>* bucketPtrs[5] = {
        &outWord.bucket1Words,
        &outWord.jinYiWords,
        &outWord.fanYiWords,
        &outWord.xingJinWords,
        &outWord.tongYinWords,
    };
    for (int k = 0; k < 5; ++k) {
        if ((f0 & (1u << (k + 1))) != 0) {
            uint8_t rcnt = 0;
            if (!readU8(in, rcnt)) return false;
            std::vector<uint16_t> relIds(rcnt, 0);
            for (uint8_t r = 0; r < rcnt; ++r) {
                if (!readU16LE(in, relIds[r])) return false;
            }
            for (uint8_t r = 0; r < rcnt; ++r) {
                // Multi-item buckets separate items 0..rcnt-2 by 0x09 ('\t') and the last by 0x08 ('\b')
                const uint8_t mark = (r + 1 < rcnt) ? 0x09 : 0x08;
                std::string rel;
                if (!readUntilMark(in, mark, rel)) return false;
                CwjlRelatedWord item;
                item.wordId = relIds[r];
                item.wordUtf8 = trimSpaces(gbkBytesToUtf8(rel));
                if (item.wordId > 0 || !item.wordUtf8.empty()) {
                    bucketPtrs[k]->push_back(std::move(item));
                }
            }
        } else {
            uint8_t skipByte = 0;
            if (!readU8(in, skipByte)) return false;
        }
    }

    std::string rawExp;
    rawExp.reserve(256);
    uint8_t term = 0;
    for (size_t i = 0; i < 4096; ++i) {
        char c = 0;
        if (!in.read(&c, 1)) break;
        uint8_t uc = static_cast<uint8_t>(c);
        if (uc == 0x00 || uc == 0x04) {
            term = uc;
            break;
        }
        rawExp.push_back(c);
    }
    outWord.explanationUtf8 = decodeMultilineGbkUtf8(rawExp);

    if (term == 0x04) {
        uint32_t relExampleOff = 0;
        if (readU32LE(in, relExampleOff) && exampleDataOff > 0) {
            const uint64_t exPos = static_cast<uint64_t>(exampleDataOff) + relExampleOff;
            if (exPos < fileSize) {
                in.seekg(static_cast<std::streamoff>(exPos), std::ios::beg);
                std::string rawEx;
                readUntilMark(in, 0x00, rawEx, 4096);
                outWord.exampleUtf8 = decodeMultilineGbkUtf8(rawEx);
                outWord.hasExample = !outWord.exampleUtf8.empty();
            }
        }
    }

    return !outWord.word.empty() && !outWord.explanationUtf8.empty();
}

} // namespace

bool CwjlDict::load(const std::string& utf8Path) {
    m_loaded = false;
    m_path = utf8Path;
    m_rootNameUtf8.clear();
    m_grades.clear();
    m_azIndexTable.clear();
    m_totalWordCount = 0;
    m_azTableOff = 0;
    m_exampleDataOff = 0;
    m_exampleDataSize = 0;
    m_maxWordId = 0;

    std::ifstream in(fsPathFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    auto endPos = in.tellg();
    if (endPos < 0x5c) return false;
    m_fileSize = static_cast<uint32_t>(endPos);
    in.seekg(0, std::ios::beg);

    uint8_t hdr[0x5c] = {};
    if (!in.read(reinterpret_cast<char*>(hdr), sizeof(hdr))) return false;
    if (std::memcmp(hdr, "NOAH", 4) != 0 || std::memcmp(hdr + 0x14, "CWJL", 4) != 0) {
        return false;
    }

    auto u16At = [&](size_t off) -> uint16_t {
        uint16_t v = 0;
        std::memcpy(&v, hdr + off, sizeof(v));
        return v;
    };
    auto u32At = [&](size_t off) -> uint32_t {
        uint32_t v = 0;
        std::memcpy(&v, hdr + off, sizeof(v));
        return v;
    };
    m_dirTableOff = u32At(0x1c);
    m_azTableOff = u32At(0x24);
    m_addrTableOff = u32At(0x28);
    m_totalWordCount = u16At(0x2c);
    m_wordDataOff = u32At(0x30);
    m_exampleDataOff = u32At(0x38);
    m_exampleDataSize = u32At(0x3c);
    m_picDataOff = u32At(0x40);
    if (m_dirTableOff >= m_fileSize || m_addrTableOff >= m_fileSize || m_wordDataOff >= m_fileSize) {
        return false;
    }

    if (m_totalWordCount > 0 &&
        static_cast<uint64_t>(m_azTableOff) + static_cast<uint64_t>(m_totalWordCount) * 4 <= m_fileSize) {
        in.seekg(static_cast<std::streamoff>(m_azTableOff), std::ios::beg);
        m_azIndexTable.resize(m_totalWordCount);
        for (uint32_t i = 0; i < m_totalWordCount; ++i) {
            if (!readU32LE(in, m_azIndexTable[i])) {
                m_azIndexTable.clear();
                break;
            }
        }
    }
    m_maxWordId = m_totalWordCount;

    // Parse root node at m_dirTableOff
    in.seekg(static_cast<std::streamoff>(m_dirTableOff), std::ios::beg);
    uint8_t rootType = 0;
    std::string rawRoot;
    uint8_t rootChildren = 0;
    if (!readU8(in, rootType) || !readUntilMark(in, 0x08, rawRoot) || !readU8(in, rootChildren)) {
        return false;
    }
    m_rootNameUtf8 = gbkBytesToUtf8(rawRoot);
    if (rootType != 1) return false;

    struct ChildDirRef {
        std::string nameUtf8;
        uint32_t offset = 0;
    };
    std::vector<ChildDirRef> gradeRefs;
    gradeRefs.reserve(rootChildren);
    for (uint8_t i = 0; i < rootChildren; ++i) {
        std::string rawName;
        uint32_t rel = 0;
        if (!readUntilMark(in, 0x08, rawName) || !readU32LE(in, rel)) return false;
        gradeRefs.push_back(ChildDirRef{gbkBytesToUtf8(rawName), m_dirTableOff + rel});
    }

    int nextLessonIndex = 0;
    auto collectLessons = [&](auto& self, uint32_t dirOff, const std::string& gradeName,
                              std::vector<CwjlLesson>& outLessons) -> void {
        if (dirOff >= m_fileSize) return;
        in.seekg(static_cast<std::streamoff>(dirOff), std::ios::beg);
        uint8_t nodeType = 0;
        std::string nodeName;
        uint8_t childCnt = 0;
        if (!readU8(in, nodeType) || !readUntilMark(in, 0x08, nodeName) || !readU8(in, childCnt)) {
            return;
        }
        if (nodeType == 1) {
            std::vector<uint32_t> childOffsets;
            childOffsets.reserve(childCnt);
            for (uint8_t i = 0; i < childCnt; ++i) {
                std::string cname;
                uint32_t rel = 0;
                if (!readUntilMark(in, 0x08, cname) || !readU32LE(in, rel)) return;
                childOffsets.push_back(m_dirTableOff + rel);
            }
            for (uint32_t coff : childOffsets) {
                self(self, coff, gradeName, outLessons);
            }
        } else {
            for (uint8_t i = 0; i < childCnt; ++i) {
                std::string rawLesson;
                uint32_t wcnt = 0;
                uint8_t rewardBytes[5] = {};
                uint32_t firstId = 0;
                if (!readUntilMark(in, 0x08, rawLesson) ||
                    !readU32LE(in, wcnt) ||
                    !in.read(reinterpret_cast<char*>(rewardBytes), 5) ||
                    !readU24LE(in, firstId)) {
                    return;
                }
                CwjlLesson lesson;
                lesson.lessonIndex = nextLessonIndex++;
                lesson.gradeUtf8 = gradeName;
                lesson.nameUtf8 = gbkBytesToUtf8(rawLesson);
                lesson.firstWordId = firstId;
                lesson.wordCount = wcnt;
                for (size_t r = 0; r < 5; ++r) {
                    lesson.rewardTable[r] = rewardBytes[r];
                }
                if (wcnt > 0 && firstId + wcnt > m_maxWordId) {
                    m_maxWordId = firstId + wcnt;
                }
                if (wcnt > 0) {
                    outLessons.push_back(std::move(lesson));
                }
            }
        }
    };

    for (const auto& gref : gradeRefs) {
        CwjlGrade g;
        g.nameUtf8 = gref.nameUtf8;
        collectLessons(collectLessons, gref.offset, gref.nameUtf8, g.lessons);
        if (!g.lessons.empty()) {
            m_grades.push_back(std::move(g));
        }
    }

    m_loaded = !m_grades.empty();
    return m_loaded;
}

bool CwjlDict::readWord(uint32_t wordId, CwjlWord& outWord) const {
    if (!m_loaded) return false;
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return false;
    return decodeWordFromStream(in, wordId, m_addrTableOff, m_wordDataOff, m_exampleDataOff,
                                m_picDataOff, m_fileSize, outWord);
}

std::string CwjlDict::readMainWord(uint32_t wordId) const {
    if (!m_loaded) return {};
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return {};
    return readMainWordFromStream(in, wordId, m_addrTableOff, m_wordDataOff, m_fileSize);
}

std::string CwjlDict::readWordExample(uint32_t wordId) const {
    CwjlWord w;
    if (!readWord(wordId, w)) return {};
    return w.exampleUtf8;
}

std::vector<CwjlRelatedWord> CwjlDict::getRelatedWords(uint32_t wordId, int bucket) const {
    CwjlWord w;
    if (!readWord(wordId, w)) return {};
    switch (bucket) {
        case 1: return w.bucket1Words;
        case 2: return w.jinYiWords;
        case 3: return w.fanYiWords;
        case 4: return w.xingJinWords;
        case 5: return w.tongYinWords;
        default: return {};
    }
}

std::vector<CwjlRelatedWord> CwjlDict::getJinYiCi(uint32_t wordId) const {
    return getRelatedWords(wordId, 2);
}

std::vector<CwjlRelatedWord> CwjlDict::getFanYiCi(uint32_t wordId) const {
    return getRelatedWords(wordId, 3);
}

std::vector<CwjlRelatedWord> CwjlDict::getXiJinCi(uint32_t wordId) const {
    return getRelatedWords(wordId, 4);
}

std::vector<CwjlRelatedWord> CwjlDict::getTongYinCi(uint32_t wordId) const {
    return getRelatedWords(wordId, 5);
}

std::string CwjlDict::resolveRelatedWord(const CwjlRelatedWord& rel) const {
    if (rel.wordId > 0) {
        std::string resolved = trimSpaces(readMainWord(rel.wordId));
        if (!resolved.empty()) return resolved;
    }
    return rel.wordUtf8;
}

uint32_t CwjlDict::getAZWordId(size_t azPos) const {
    if (azPos >= m_azIndexTable.size()) return 0;
    return m_azIndexTable[azPos];
}

int CwjlDict::findFirstAZIndexOfWord(const std::string& word) const {
    if (!m_loaded || m_azIndexTable.empty()) return 0;
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return 0;

    int lo = 0;
    int hi = static_cast<int>(m_azIndexTable.size()) - 1;
    int cmp = 0;
    int mid = 0;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        std::string midWord = readMainWordFromStream(
            in, m_azIndexTable[static_cast<size_t>(mid)], m_addrTableOff, m_wordDataOff, m_fileSize);
        cmp = std::strcmp(midWord.c_str(), word.c_str());
        if (cmp == 0) {
            // Walk left to first identical headword (CWJLGetLeftId)
            int left = mid;
            while (left > 0) {
                std::string prevWord = readMainWordFromStream(
                    in, m_azIndexTable[static_cast<size_t>(left - 1)], m_addrTableOff, m_wordDataOff, m_fileSize);
                if (std::strcmp(prevWord.c_str(), word.c_str()) != 0) break;
                --left;
            }
            return left;
        }
        if (cmp > 0) {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    if (cmp > 0) return hi + 1;
    return lo;
}

std::vector<uint32_t> CwjlDict::findWordIds(const std::string& word) const {
    std::vector<uint32_t> out;
    if (!m_loaded || m_azIndexTable.empty()) return out;
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return out;

    const int n = static_cast<int>(m_azIndexTable.size());
    int lo = 0;
    int hi = n - 1;
    int mid = 0;
    int cmp = -1;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        std::string midWord = readMainWordFromStream(
            in, m_azIndexTable[static_cast<size_t>(mid)], m_addrTableOff, m_wordDataOff, m_fileSize);
        cmp = std::strcmp(midWord.c_str(), word.c_str());
        if (cmp == 0) break;
        if (cmp > 0) hi = mid - 1;
        else lo = mid + 1;
    }
    if (cmp != 0) return out;

    int left = mid;
    while (left > 0) {
        std::string prevWord = readMainWordFromStream(
            in, m_azIndexTable[static_cast<size_t>(left - 1)], m_addrTableOff, m_wordDataOff, m_fileSize);
        if (std::strcmp(prevWord.c_str(), word.c_str()) != 0) break;
        --left;
    }
    int right = mid;
    while (right + 1 < n) {
        std::string nextWord = readMainWordFromStream(
            in, m_azIndexTable[static_cast<size_t>(right + 1)], m_addrTableOff, m_wordDataOff, m_fileSize);
        if (std::strcmp(nextWord.c_str(), word.c_str()) != 0) break;
        ++right;
    }
    for (int i = left; i <= right; ++i) {
        out.push_back(m_azIndexTable[static_cast<size_t>(i)]);
    }
    return out;
}

std::vector<uint8_t> CwjlDict::readWordPicBytes(uint32_t wordId) const {
    CwjlWord w;
    if (!readWord(wordId, w) || !w.hasPic || w.picLen == 0) return {};
    if (static_cast<uint64_t>(w.picOffset) + w.picLen > m_fileSize) return {};
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return {};
    in.seekg(static_cast<std::streamoff>(w.picOffset), std::ios::beg);
    std::vector<uint8_t> bytes(w.picLen);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), w.picLen)) return {};
    return bytes;
}

std::vector<CwjlWord> CwjlDict::loadLessonWords(const CwjlLesson& lesson) const {
    std::vector<CwjlWord> words;
    if (!m_loaded || lesson.wordCount == 0) return words;
    std::ifstream in(fsPathFromUtf8(m_path), std::ios::binary);
    if (!in.is_open()) return words;
    words.reserve(lesson.wordCount);
    for (uint32_t i = 0; i < lesson.wordCount; ++i) {
        CwjlWord w;
        if (decodeWordFromStream(in, lesson.firstWordId + i, m_addrTableOff, m_wordDataOff,
                                 m_exampleDataOff, m_picDataOff, m_fileSize, w)) {
            words.push_back(std::move(w));
        }
    }
    return words;
}

std::string CwjlDict::getLessonNameByWordId(uint32_t wordId) const {
    for (const auto& g : m_grades) {
        for (const auto& l : g.lessons) {
            if (wordId >= l.firstWordId && wordId < l.firstWordId + l.wordCount) {
                return l.nameUtf8;
            }
        }
    }
    return {};
}

bool CwjlDict::probeDictInfo(const std::string& utf8Path, std::string& outRootNameUtf8) {
    outRootNameUtf8.clear();
    std::ifstream in(fsPathFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return false;
    auto endPos = in.tellg();
    if (endPos < 0x5c) return false;
    const uint32_t fileSize = static_cast<uint32_t>(endPos);
    in.seekg(0, std::ios::beg);

    uint8_t hdr[0x5c] = {};
    if (!in.read(reinterpret_cast<char*>(hdr), sizeof(hdr))) return false;
    if (std::memcmp(hdr, "NOAH", 4) != 0 || std::memcmp(hdr + 0x14, "CWJL", 4) != 0) {
        return false;
    }
    uint32_t dirOff = 0;
    std::memcpy(&dirOff, hdr + 0x1c, sizeof(dirOff));
    if (dirOff >= fileSize) return false;
    in.seekg(static_cast<std::streamoff>(dirOff), std::ios::beg);
    uint8_t rootType = 0;
    std::string rawRoot;
    if (!readU8(in, rootType) || !readUntilMark(in, 0x08, rawRoot)) return false;
    if (rootType != 1) return false;
    outRootNameUtf8 = gbkBytesToUtf8(rawRoot);
    return !outRootNameUtf8.empty();
}

} // namespace pe
