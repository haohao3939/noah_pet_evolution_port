#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pe {

struct CwjlLesson {
    int lessonIndex = 0;
    std::string gradeUtf8;
    std::string nameUtf8;
    uint32_t firstWordId = 0;
    uint32_t wordCount = 0;
    std::array<uint8_t, 5> rewardTable = {10, 10, 10, 10, 10};
};

struct CwjlGrade {
    std::string nameUtf8;
    std::vector<CwjlLesson> lessons;
};

struct CwjlRelatedWord {
    uint16_t wordId = 0;
    std::string wordUtf8;
};

struct CwjlWord {
    uint32_t id = 0;
    uint8_t flags = 0; // raw f0 byte (CWJLGetWordFlagsById)
    std::string word;
    std::string phoneticUtf8;
    std::string posUtf8;
    std::string inflectionUtf8;
    std::string explanationUtf8;
    bool hasExample = false;
    std::string exampleUtf8;
    std::vector<CwjlRelatedWord> bucket1Words;  // f0 & 0x02
    std::vector<CwjlRelatedWord> jinYiWords;    // f0 & 0x04 (GetJinYiCi, bucket 2)
    std::vector<CwjlRelatedWord> fanYiWords;    // f0 & 0x08 (GetFanYiCi, bucket 3)
    std::vector<CwjlRelatedWord> xingJinWords;  // f0 & 0x10 (GetXiJinCi, bucket 4)
    std::vector<CwjlRelatedWord> tongYinWords;  // f0 & 0x20 (GetTongYinCi, bucket 5)
    bool hasPic = false;
    uint32_t picOffset = 0;
    uint16_t picLen = 0;
};

// Native parser for Noah CWJL binary dictionary (assets/usrdisk/dict.bin)
class CwjlDict {
public:
    bool load(const std::string& utf8Path);

    bool isLoaded() const { return m_loaded; }
    const std::string& rootNameUtf8() const { return m_rootNameUtf8; }
    const std::vector<CwjlGrade>& grades() const { return m_grades; }
    uint32_t maxWordId() const { return m_maxWordId; }
    uint32_t totalWordCount() const { return m_totalWordCount; }
    const std::vector<uint32_t>& azIndexTable() const { return m_azIndexTable; }

    bool readWord(uint32_t wordId, CwjlWord& outWord) const;
    std::string readMainWord(uint32_t wordId) const;
    std::string readWordExample(uint32_t wordId) const;
    std::vector<CwjlRelatedWord> getRelatedWords(uint32_t wordId, int bucket) const;
    std::vector<CwjlRelatedWord> getJinYiCi(uint32_t wordId) const;
    std::vector<CwjlRelatedWord> getFanYiCi(uint32_t wordId) const;
    std::vector<CwjlRelatedWord> getXiJinCi(uint32_t wordId) const;
    std::vector<CwjlRelatedWord> getTongYinCi(uint32_t wordId) const;
    std::string resolveRelatedWord(const CwjlRelatedWord& rel) const;

    uint32_t getAZWordId(size_t azPos) const;
    int findFirstAZIndexOfWord(const std::string& word) const;
    std::vector<uint32_t> findWordIds(const std::string& word) const;
    std::string getLessonNameByWordId(uint32_t wordId) const;
    static bool probeDictInfo(const std::string& utf8Path, std::string& outRootNameUtf8);

    std::vector<uint8_t> readWordPicBytes(uint32_t wordId) const;
    std::vector<CwjlWord> loadLessonWords(const CwjlLesson& lesson) const;

private:
    bool m_loaded = false;
    std::string m_path;
    std::string m_rootNameUtf8;
    uint32_t m_fileSize = 0;
    uint32_t m_dirTableOff = 0;
    uint32_t m_azTableOff = 0;
    uint32_t m_addrTableOff = 0;
    uint32_t m_totalWordCount = 0;
    uint32_t m_wordDataOff = 0;
    uint32_t m_exampleDataOff = 0;
    uint32_t m_exampleDataSize = 0;
    uint32_t m_picDataOff = 0;
    uint32_t m_maxWordId = 0;
    std::vector<uint32_t> m_azIndexTable;
    std::vector<CwjlGrade> m_grades;
};

} // namespace pe
